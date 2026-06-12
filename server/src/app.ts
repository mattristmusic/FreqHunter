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

import express, { type Request, type Response, type NextFunction } from 'express';
import { dailySeed, dailySeedHex, dayStartUtc, isValidDay, resetsAtUtc, utcDay } from './daily.js';
import {
  KNOWN_RNG_VERSIONS,
  KNOWN_RULESET_VERSIONS,
  RUN_SHAPES,
  recomputeRun,
  type Guess,
} from './game/recompute.js';
import { RNG_VERSION } from './game/rngV1.js';
import { RULESET_VERSION } from './game/scoringV1.js';
import { hashPassword, verifyPassword } from './auth/passwords.js';
import { issueToken, verifyToken } from './auth/tokens.js';
import { validateUsername } from './auth/username.js';
import { accountSubmissionLimiter, ipSubmissionLimiter, type TokenBucketLimiter } from './ratelimit.js';
import { ALL_TIME, ConflictError, type Repository, type Window } from './repo/types.js';

export interface AppConfig {
  serverSecret: string;
  /** Injectable clock (tests freeze it); defaults to wall time. */
  now?: () => Date;
  boardLimit?: number;
  accountLimiter?: TokenBucketLimiter;
  ipLimiter?: TokenBucketLimiter;
}

const DAILY_RUN_SHAPE = 'timeattack-10';
const BOARD_LIMIT_DEFAULT = 100;

// Guess bounds: the scope's display range, wider than the draw bounds — a
// player may legitimately guess outside 30 Hz–18 kHz (it just scores a MISS).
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

export function createApp(repo: Repository, config: AppConfig): express.Express {
  const now = config.now ?? (() => new Date());
  const boardLimit = config.boardLimit ?? BOARD_LIMIT_DEFAULT;
  const accountLimiter = config.accountLimiter ?? accountSubmissionLimiter();
  const ipLimiter = config.ipLimiter ?? ipSubmissionLimiter();

  const app = express();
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
    // Same failure either way — never reveal whether the email exists.
    if (account == null || !(await verifyPassword(password, account.passwordHash)))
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

  //--------------------------------------------------------------- submissions
  app.post('/v1/runs', requireAuth, async (req, res) => {
    const accountId = res.locals.accountId as string;
    const at = now();

    // Rate limits before any recompute work (token buckets, provisional caps).
    const ip = req.ip ?? 'unknown';
    if (!ipLimiter.take(ip, at)) return fail(res, 429, 'ip_rate_limited');
    if (!accountLimiter.take(accountId, at)) return fail(res, 429, 'account_rate_limited');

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
    for (const g of guesses as Guess[]) {
      if (typeof g?.hz !== 'number' || !Number.isFinite(g.hz) || g.hz < HZ_MIN || g.hz > HZ_MAX)
        return fail(res, 400, 'guess_out_of_range', `hz must be ${HZ_MIN}–${HZ_MAX}`);
      if (typeof g.tCommitMs !== 'number' || !Number.isFinite(g.tCommitMs) || g.tCommitMs > T_COMMIT_MAX_MS)
        return fail(res, 400, 'invalid_commit_time');
      if (g.tCommitMs < T_COMMIT_MIN_MS)
        return fail(res, 400, 'sub_plausible_commit', `commits under ${T_COMMIT_MIN_MS} ms are rejected`);
    }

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
    res.json({
      username: account.username,
      createdAt: account.createdAt.toISOString(),
      dailyBest: await repo.bestScore(accountId, dailyWindow(today)),
      allTimeBest: await repo.bestScore(accountId, ALL_TIME),
    });
  });

  app.get('/healthz', (_req, res) => {
    res.json({ ok: true });
  });

  return app;
}
