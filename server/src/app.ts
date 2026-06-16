/*
    HTTP API — REST + JSON (docs/specs/server-database.md -> Stack):
      GET  /v1/daily          today's seed + run shape + versions
      POST /v1/auth/register  { username, email, password }
      POST /v1/auth/login     { email, password }
      POST /v1/auth/refresh   { refreshToken }
      POST /v1/runs           (auth) submit a run; server recomputes the score
      GET  /v1/board/daily    top peaks for a UTC day (+ caller rank if authed)
      GET  /v1/board/alltime  the hall-of-fame column (+ caller rank if authed)
      GET  /v1/me             (auth) account + bests

    The app is constructed against the Repository interface and an injectable
    clock, so the route tests run on the in-memory fake with frozen time.
*/

import { randomBytes, randomUUID } from 'node:crypto';
import express, { type Request, type Response, type NextFunction } from 'express';
import { dailySeed, dailySeedHex, dayStartUtc, isValidDay, resetsAtUtc, utcDay } from './daily.js';
import {
  KNOWN_RNG_VERSIONS,
  KNOWN_RULESET_VERSIONS,
  RUN_SHAPES,
  SURVIVAL_MAX_GUESSES,
  SURVIVAL_RUN_SHAPE,
  recomputeRun,
  recomputeSurvival,
  RunRejected,
  type Guess,
  type StartProfile,
} from './game/recompute.js';
import { RNG_VERSION, parseSeedHex, seedToHex } from './game/rngV1.js';
import { RULESET_VERSION, clampLevel, xpThresholdForLevel } from './game/scoringV1.js';
import { hashPassword, verifyPassword } from './auth/passwords.js';
import { issueToken, signPayload, verifyPayload, verifyToken } from './auth/tokens.js';
import { validateUsername } from './auth/username.js';
import { ConsoleMailer, type Mailer } from './auth/mailer.js';
import { hashMagicToken, MAGIC_LINK_TTL_MS, newMagicToken } from './auth/magic.js';
import { accountSubmissionLimiter, ipSubmissionLimiter, type TokenBucketLimiter } from './ratelimit.js';
import {
  ALL_TIME,
  ConflictError,
  PROFILE_FLOOR,
  type ProfileSnapshot,
  type Repository,
  type Window,
} from './repo/types.js';

/** Self-contained survival run-start token (HMAC-signed via signPayload). */
interface RunStartToken {
  jti: string;
  shape: typeof SURVIVAL_RUN_SHAPE;
  seed: string; // 16-char hex
  rulesetVersion: number;
  rngVersion: number;
  startProfile: StartProfile;
  accountId: string | null; // null = minted anonymously (web, pre-signup)
  iat: number;
  exp: number; // epoch seconds
}

/** A survival run can run long; give the token a generous life. */
const RUN_TOKEN_TTL_SECONDS = 6 * 60 * 60;

export interface AppConfig {
  serverSecret: string;
  /** Injectable clock (tests freeze it); defaults to wall time. */
  now?: () => Date;
  boardLimit?: number;
  accountLimiter?: TokenBucketLimiter;
  ipLimiter?: TokenBucketLimiter;
  /** Magic-link delivery; defaults to ConsoleMailer (logs the link). */
  mailer?: Mailer;
  /** Front-end page the magic link points at (reads ?token= and verifies). */
  magicLinkBaseUrl?: string;
  /** CORS allow-origin for the browser build's cross-origin fetches (default '*'). */
  corsOrigin?: string;
}

const DAILY_RUN_SHAPE = 'timeattack-10';
const BOARD_LIMIT_DEFAULT = 100;

// Guess bounds: the scope's display range, wider than the draw bounds — a
// player may legitimately guess outside 60 Hz–14 kHz (it just scores a MISS).
const HZ_MIN = 20.0;
const HZ_MAX = 20000.0;

// Sanity bounds (spec -> Submission integrity, provisional): sub-1.5 s commits
// are rejected as sub-plausible; 10 min per round is the absurdity ceiling.
const T_COMMIT_MIN_MS = 1500;
const T_COMMIT_MAX_MS = 600000;

const EMAIL_RE = /^[^\s@]+@[^\s@]+\.[^\s@]+$/;
const PASSWORD_MIN_LENGTH = 8;

function fail(res: Response, status: number, error: string, message?: string): void {
  res.status(status).json({ error, ...(message ? { message } : {}) });
}

/**
 * Per-guess sanity bounds shared by every run shape. Returns an error code or
 * null. `minCommitMs` is the plausibility floor — the timed Speed Run enforces
 * 1.5 s (its score is speed-weighted), but survival passes 0: its score is
 * timing-independent, so quick clicks are legitimate.
 */
function validateGuessBounds(
  guesses: unknown,
  minCommitMs: number = T_COMMIT_MIN_MS
): { code: string; message?: string } | null {
  if (!Array.isArray(guesses)) return { code: 'bad_guesses' };
  for (const g of guesses as Guess[]) {
    if (typeof g?.hz !== 'number' || !Number.isFinite(g.hz) || g.hz < HZ_MIN || g.hz > HZ_MAX)
      return { code: 'guess_out_of_range', message: `hz must be ${HZ_MIN}–${HZ_MAX}` };
    if (typeof g.tCommitMs !== 'number' || !Number.isFinite(g.tCommitMs) || g.tCommitMs > T_COMMIT_MAX_MS)
      return { code: 'invalid_commit_time' };
    if (g.tCommitMs < minCommitMs)
      return { code: 'sub_plausible_commit', message: `commits under ${minCommitMs} ms are rejected` };
  }
  return null;
}

export function createApp(repo: Repository, config: AppConfig): express.Express {
  const now = config.now ?? (() => new Date());
  const boardLimit = config.boardLimit ?? BOARD_LIMIT_DEFAULT;
  const accountLimiter = config.accountLimiter ?? accountSubmissionLimiter();
  const ipLimiter = config.ipLimiter ?? ipSubmissionLimiter();
  const mailer = config.mailer ?? new ConsoleMailer();
  const magicLinkBaseUrl = config.magicLinkBaseUrl ?? 'http://localhost:8080/verify';

  const app = express();

  // CORS: the browser build fetches the API cross-origin (board reads + ranked
  // submit + auth). Auth rides in the Authorization header (Bearer tokens, not
  // cookies), so a wildcard origin is safe here — no credentialed requests.
  const corsOrigin = config.corsOrigin ?? '*';
  app.use((req, res, next) => {
    res.header('Access-Control-Allow-Origin', corsOrigin);
    res.header('Vary', 'Origin');
    res.header('Access-Control-Allow-Headers', 'authorization, content-type');
    res.header('Access-Control-Allow-Methods', 'GET, POST, OPTIONS');
    if (req.method === 'OPTIONS') {
      res.sendStatus(204);
      return;
    }
    next();
  });

  app.use(express.json({ limit: '64kb' }));

  /** Bearer access-token auth; sets res.locals.accountId. */
  function requireAuth(req: Request, res: Response, next: NextFunction): void {
    const header = req.header('authorization') ?? '';
    const token = header.startsWith('Bearer ') ? header.slice(7) : null;
    const accountId = token ? verifyToken(config.serverSecret, token, 'access', now()) : null;
    if (accountId == null) {
      fail(res, 401, 'unauthorized');
      return;
    }
    res.locals.accountId = accountId;
    next();
  }

  /** Optional auth (boards): caller rank if a valid token rides along. */
  function optionalAuth(req: Request, res: Response, next: NextFunction): void {
    const header = req.header('authorization') ?? '';
    const token = header.startsWith('Bearer ') ? header.slice(7) : null;
    if (token != null) {
      res.locals.accountId = verifyToken(config.serverSecret, token, 'access', now()) ?? undefined;
    }
    next();
  }

  function dailyWindow(day: string): Window {
    const from = dayStartUtc(day);
    const to = new Date(from.getTime() + 24 * 60 * 60 * 1000);
    return { from, to };
  }

  //---------------------------------------------------------------- daily seed
  app.get('/v1/daily', (req, res) => {
    const at = now();
    const day = utcDay(at);
    res.json({
      day,
      seed: dailySeedHex(config.serverSecret, day),
      runShape: DAILY_RUN_SHAPE,
      rulesetVersion: RULESET_VERSION,
      rngVersion: RNG_VERSION,
      resetsAtUtc: resetsAtUtc(at).toISOString(),
    });
  });

  //---------------------------------------------------------------------- auth
  app.post('/v1/auth/register', async (req, res) => {
    const { username, email, password } = req.body ?? {};
    const usernameError = validateUsername(username);
    if (usernameError != null) return fail(res, 400, `username_${usernameError}`);
    if (typeof email !== 'string' || !EMAIL_RE.test(email)) return fail(res, 400, 'invalid_email');
    if (typeof password !== 'string' || password.length < PASSWORD_MIN_LENGTH)
      return fail(res, 400, 'password_too_short', `minimum ${PASSWORD_MIN_LENGTH} characters`);

    try {
      const account = await repo.createAccount(username, email.toLowerCase(), await hashPassword(password));
      res.status(201).json({
        accessToken: issueToken(config.serverSecret, account.id, 'access', now()),
        refreshToken: issueToken(config.serverSecret, account.id, 'refresh', now()),
        username: account.username,
      });
    } catch (err) {
      if (err instanceof ConflictError) return fail(res, 409, `${err.field}_taken`);
      throw err;
    }
  });

  app.post('/v1/auth/login', async (req, res) => {
    const { email, password } = req.body ?? {};
    if (typeof email !== 'string' || typeof password !== 'string')
      return fail(res, 400, 'invalid_credentials');
    const account = await repo.findAccountByEmail(email);
    // Same failure either way — never reveal whether the email exists (or that
    // it's a passwordless, magic-link-only account with no password set).
    if (
      account == null ||
      account.passwordHash == null ||
      !(await verifyPassword(password, account.passwordHash))
    )
      return fail(res, 401, 'invalid_credentials');
    res.json({
      accessToken: issueToken(config.serverSecret, account.id, 'access', now()),
      refreshToken: issueToken(config.serverSecret, account.id, 'refresh', now()),
      username: account.username,
    });
  });

  app.post('/v1/auth/refresh', async (req, res) => {
    const { refreshToken } = req.body ?? {};
    const accountId =
      typeof refreshToken === 'string'
        ? verifyToken(config.serverSecret, refreshToken, 'refresh', now())
        : null;
    if (accountId == null || (await repo.findAccountById(accountId)) == null)
      return fail(res, 401, 'invalid_refresh_token');
    res.json({ accessToken: issueToken(config.serverSecret, accountId, 'access', now()) });
  });

  //--------------------------------------------------- magic-link (passwordless)
  // Start: stash a single-use token (stored hashed) and email the link. We
  // always 202 the same way whether or not the email already has an account —
  // never leak email existence. The username is only used when the link later
  // CREATES a new account; a username already owned by someone else is rejected
  // up front (usernames are public on the board anyway).
  app.post('/v1/auth/magic/start', async (req, res) => {
    const { email, username, returnTo } = req.body ?? {};
    if (typeof email !== 'string' || !EMAIL_RE.test(email)) return fail(res, 400, 'invalid_email');
    const usernameError = validateUsername(username);
    if (usernameError != null) return fail(res, 400, `username_${usernameError}`);
    if (returnTo != null && typeof returnTo !== 'string') return fail(res, 400, 'invalid_return_to');

    if (await repo.usernameTaken(username)) {
      const existing = await repo.findAccountByEmail(email);
      if (existing == null || existing.username.toLowerCase() !== username.toLowerCase())
        return fail(res, 409, 'username_taken');
    }

    const { token, tokenHash } = newMagicToken();
    const expiresAt = new Date(now().getTime() + MAGIC_LINK_TTL_MS);
    await repo.createMagicLink(tokenHash, email.toLowerCase(), username, returnTo ?? null, expiresAt);

    // `magic=1` marks the link so the web build can distinguish this from a
    // leaderboard API token in the same `token` query slot.
    const params = new URLSearchParams({ token, magic: '1' });
    if (returnTo) params.set('returnTo', returnTo);
    await mailer.sendMagicLink(email, `${magicLinkBaseUrl}?${params.toString()}`);
    res.status(202).json({ ok: true });
  });

  // Verify: burn the token (one-use, unexpired), then log into the existing
  // account for that email, or create a fresh passwordless one with the handle.
  app.post('/v1/auth/magic/verify', async (req, res) => {
    const { token } = req.body ?? {};
    if (typeof token !== 'string' || token.length === 0) return fail(res, 400, 'invalid_token');
    const link = await repo.consumeMagicLink(hashMagicToken(token), now());
    if (link == null) return fail(res, 400, 'invalid_or_used_token');

    let account = await repo.findAccountByEmail(link.email);
    if (account == null) {
      try {
        account = await repo.createAccountPasswordless(link.username, link.email.toLowerCase());
      } catch (err) {
        if (err instanceof ConflictError) return fail(res, 409, `${err.field}_taken`);
        throw err;
      }
    }
    res.json({
      accessToken: issueToken(config.serverSecret, account.id, 'access', now()),
      refreshToken: issueToken(config.serverSecret, account.id, 'refresh', now()),
      username: account.username,
    });
  });

  //-------------------------------------------------- survival run-start token
  // A ranked survival run must begin with a server-signed token: it pins the
  // seed AND the server-verified start profile, so a client cannot inflate its
  // start level (which would earn easier level-ups / health refills -> higher
  // score). Anonymous (web, pre-signup) starts from the floor; once signed in
  // the start profile is the account's verified progression.
  app.post('/v1/runs/start', optionalAuth, async (req, res) => {
    const at = now();
    const runShape = (req.body?.runShape as string) ?? SURVIVAL_RUN_SHAPE;
    if (runShape !== SURVIVAL_RUN_SHAPE) return fail(res, 400, 'unknown_run_shape');

    const accountId = res.locals.accountId as string | undefined;
    const startProfile: ProfileSnapshot = accountId
      ? (await repo.getProgress(accountId)).verified
      : { ...PROFILE_FLOOR };

    const seedHex = randomBytes(8).toString('hex');
    const iat = Math.floor(at.getTime() / 1000);
    const payload: RunStartToken = {
      jti: randomUUID(),
      shape: SURVIVAL_RUN_SHAPE,
      seed: seedHex,
      rulesetVersion: RULESET_VERSION,
      rngVersion: RNG_VERSION,
      startProfile,
      accountId: accountId ?? null,
      iat,
      exp: iat + RUN_TOKEN_TTL_SECONDS,
    };
    res.status(201).json({
      runStartToken: signPayload(config.serverSecret, payload),
      seed: seedHex,
      rulesetVersion: RULESET_VERSION,
      rngVersion: RNG_VERSION,
      runShape: SURVIVAL_RUN_SHAPE,
      startProfile,
    });
  });

  //--------------------------------------------------------------- submissions
  app.post('/v1/runs', requireAuth, async (req, res) => {
    const accountId = res.locals.accountId as string;
    const at = now();

    // Rate limits before any recompute work (token buckets, provisional caps).
    const ip = req.ip ?? 'unknown';
    if (!ipLimiter.take(ip, at)) return fail(res, 429, 'ip_rate_limited');
    if (!accountLimiter.take(accountId, at)) return fail(res, 429, 'account_rate_limited');

    // Branch: a survival run carries a signed run-start token; the daily
    // time-attack path is unchanged (server seed, fixed shape).
    if (typeof req.body?.runStartToken === 'string') {
      return submitSurvival(req, res, accountId, at);
    }

    const { rulesetVersion, rngVersion, runShape, day: dayRaw, guesses } = req.body ?? {};

    // Unknown versions are rejected outright (spec -> Versioning, hard rule).
    if (!KNOWN_RULESET_VERSIONS.includes(rulesetVersion))
      return fail(res, 400, 'unknown_ruleset_version');
    if (!KNOWN_RNG_VERSIONS.includes(rngVersion)) return fail(res, 400, 'unknown_rng_version');
    const shape = RUN_SHAPES[runShape as string];
    if (shape == null) return fail(res, 400, 'unknown_run_shape');

    const today = utcDay(at);
    const day = dayRaw ?? today;
    if (typeof day !== 'string' || !isValidDay(day)) return fail(res, 400, 'invalid_day');
    if (day !== today) return fail(res, 400, 'not_today', 'daily runs must be for the current UTC day');

    if (!Array.isArray(guesses) || guesses.length !== shape.numTargets)
      return fail(res, 400, 'bad_guess_count', `${runShape} takes exactly ${shape.numTargets} guesses`);
    const boundsError = validateGuessBounds(guesses);
    if (boundsError) return fail(res, 400, boundsError.code, boundsError.message);

    // The server's OWN seed for the day — a client seed is never trusted.
    const seed = dailySeed(config.serverSecret, day);
    const seedHex = dailySeedHex(config.serverSecret, day);
    await repo.recordDailySeed(day, seedHex);

    const result = recomputeRun(seed, guesses as Guess[], runShape, rulesetVersion, rngVersion);

    await repo.insertRun({
      accountId,
      submittedAt: at,
      rulesetVersion,
      rngVersion,
      seed: seedHex,
      runShape,
      guesses: guesses as Guess[],
      serverScore: result.runScore,
      flagged: result.flagged,
    });

    const dailyBest = await repo.bestScore(accountId, dailyWindow(day));
    res.status(201).json({
      runScore: result.runScore,
      perTarget: result.perTarget,
      dailyBest,
      flagged: result.flagged,
    });
  });

  /** Submit a ranked survival run: verify+consume the token, replay, record. */
  async function submitSurvival(
    req: Request,
    res: Response,
    accountId: string,
    at: Date
  ): Promise<void> {
    const token = verifyPayload<RunStartToken>(config.serverSecret, req.body.runStartToken);
    if (token == null || token.shape !== SURVIVAL_RUN_SHAPE)
      return fail(res, 400, 'invalid_run_token');
    if (at.getTime() / 1000 >= token.exp) return fail(res, 400, 'run_token_expired');
    // A token minted for a specific account can only be spent by that account;
    // an anonymous token (web pre-signup) is claimable by the now-signed-in user.
    if (token.accountId != null && token.accountId !== accountId)
      return fail(res, 403, 'run_token_account_mismatch');

    const { guesses } = req.body ?? {};
    if (!Array.isArray(guesses) || guesses.length === 0 || guesses.length > SURVIVAL_MAX_GUESSES)
      return fail(res, 400, 'bad_guess_count');
    const boundsError = validateGuessBounds(guesses, 0); // survival score is timing-independent
    if (boundsError) return fail(res, 400, boundsError.code, boundsError.message);

    // Single-use: burn the jti before recording (idempotency / replay guard).
    if (!(await repo.consumeRunToken(token.jti, at))) return fail(res, 409, 'run_already_submitted');

    let result;
    try {
      result = recomputeSurvival(
        parseSeedHex(token.seed),
        token.startProfile,
        guesses as Guess[],
        token.rulesetVersion,
        token.rngVersion
      );
    } catch (err) {
      if (err instanceof RunRejected) return fail(res, 400, `survival_${err.reason}`);
      throw err;
    }

    await repo.insertRun({
      accountId,
      submittedAt: at,
      rulesetVersion: token.rulesetVersion,
      rngVersion: token.rngVersion,
      seed: token.seed,
      runShape: SURVIVAL_RUN_SHAPE,
      guesses: guesses as Guess[],
      serverScore: result.runScore,
      flagged: result.flagged,
    });

    // Accepted run advances BOTH profiles (verified is now trustworthy here).
    await repo.upsertProgress(
      accountId,
      { verified: result.finalProfile, display: result.finalProfile },
      at
    );

    const allTimeRank = await repo.rankFor(accountId, ALL_TIME);
    const today = utcDay(at);
    res.status(201).json({
      runScore: result.runScore,
      finalProfile: result.finalProfile,
      guessCount: result.guessCount,
      dailyBest: await repo.bestScore(accountId, dailyWindow(today)),
      allTimeBest: await repo.bestScore(accountId, ALL_TIME),
      rank: allTimeRank?.rank ?? null,
      flagged: result.flagged,
    });
  }

  //-------------------------------------------------------------------- boards
  // The two v1 board columns (spec -> Board view: DAILY | ALL-TIME, one screen).
  app.get('/v1/board/daily', optionalAuth, async (req, res) => {
    const day = (req.query.day as string | undefined) ?? utcDay(now());
    if (!isValidDay(day)) return fail(res, 400, 'invalid_day');
    const window = dailyWindow(day);
    const entries = await repo.board(window, boardLimit);
    const accountId = res.locals.accountId as string | undefined;
    const you = accountId ? await repo.rankFor(accountId, window) : null;
    res.json({ window: 'daily', day, resetsAtUtc: resetsAtUtc(now()).toISOString(), entries, you });
  });

  app.get('/v1/board/alltime', optionalAuth, async (req, res) => {
    const entries = await repo.board(ALL_TIME, boardLimit);
    const accountId = res.locals.accountId as string | undefined;
    const you = accountId ? await repo.rankFor(accountId, ALL_TIME) : null;
    res.json({ window: 'alltime', entries, you });
  });

  //------------------------------------------------------------------- account
  app.get('/v1/me', requireAuth, async (req, res) => {
    const accountId = res.locals.accountId as string;
    const account = await repo.findAccountById(accountId);
    if (account == null) return fail(res, 401, 'unauthorized');
    const today = utcDay(now());
    const progress = await repo.getProgress(accountId);
    res.json({
      username: account.username,
      createdAt: account.createdAt.toISOString(),
      boardBests: {
        daily: await repo.bestScore(accountId, dailyWindow(today)),
        allTime: await repo.bestScore(accountId, ALL_TIME),
      },
      // back-compat: keep the flat fields the v1 clients already read
      dailyBest: await repo.bestScore(accountId, dailyWindow(today)),
      allTimeBest: await repo.bestScore(accountId, ALL_TIME),
      verifiedProfile: progress.verified,
      displayProfile: progress.display,
    });
  });

  // Local-first continuity: a client pushes its locally-tracked progression so
  // it follows the account across devices. This advances ONLY the display
  // profile (max-merge) — it can never raise the verified profile, so an
  // imported local climb can't inflate a future ranked run's start level.
  app.post('/v1/profile/sync', requireAuth, async (req, res) => {
    const accountId = res.locals.accountId as string;
    const profile = req.body?.profile;
    const level = profile?.level;
    const xpIntoLevel = profile?.xpIntoLevel;
    if (
      typeof level !== 'number' || !Number.isInteger(level) ||
      typeof xpIntoLevel !== 'number' || !Number.isFinite(xpIntoLevel) || xpIntoLevel < 0
    )
      return fail(res, 400, 'invalid_profile');
    const clamped: ProfileSnapshot = {
      level: clampLevel(level),
      xpIntoLevel: Math.min(Math.trunc(xpIntoLevel), xpThresholdForLevel(clampLevel(level)) - 1),
    };
    const merged = await repo.upsertProgress(accountId, { display: clamped }, now());
    res.json({ displayProfile: merged.display, verifiedProfile: merged.verified });
  });

  app.get('/healthz', (_req, res) => {
    res.json({ ok: true });
  });

  return app;
}
