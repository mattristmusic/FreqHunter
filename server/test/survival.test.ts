/*
    survival-v1 ranked run — the Game Over -> Leaderboard flow.

    Two layers:
      - recomputeSurvival (pure): hand-computed deterministic runs, plus the
        validity rejections (padded run / not-game-over / bad start profile).
      - the routes: /v1/runs/start mints a server-trusted token; /v1/runs
        branches to the survival path; verified progress advances only from
        accepted runs and gates a later run's start level.

    The in-game survival score (tier XP w/ the ×1.5 streak, floored at 0) is the
    ranking metric; health is simulated only to validate where the run ends.
*/

import { afterAll, beforeAll, describe, expect, it } from 'vitest';
import type { AddressInfo } from 'node:net';
import type { Server } from 'node:http';
import { createApp } from '../src/app.js';
import { MemoryRepository } from '../src/repo/memory.js';
import { recomputeSurvival, RunRejected, type Guess } from '../src/game/recompute.js';
import { parseSeedHex, SeededTargetSequence } from '../src/game/rngV1.js';
import type { Tier } from '../src/game/scoringV1.js';

type TierName = Tier;

/** Build guesses that force a chosen tier per round against the seeded targets. */
function buildGuesses(seedHex: string, tiers: TierName[], tCommitMs = 2000): Guess[] {
  const seq = new SeededTargetSequence(parseSeedHex(seedHex));
  return tiers.map((tier) => {
    const target = seq.next();
    let hz: number;
    if (tier === 'perfect') hz = target;
    else if (tier === 'good') hz = target * 2 ** 0.2; // 0.2 oct ∈ (1/12, 1/3]
    else if (tier === 'close') hz = target * 2 ** 0.5; // 0.5 oct ∈ (1/3, 1]
    else hz = target * 4 <= 20000 ? target * 4 : target / 4; // 2 oct -> MISS, in bounds
    return { hz, tCommitMs };
  });
}

const close = (n: number): TierName[] => Array(n).fill('close');

describe('recomputeSurvival (pure)', () => {
  const SEED = '0123456789abcdef';
  const START = { level: 1, xpIntoLevel: 0 };

  it('scores a hand-computed 10-CLOSE run that dies exactly on the last chip', () => {
    // CLOSE: +10 XP (×1.5 once streak >= 3), −10 health. From 100 HP, ten CLOSEs
    // land on 0 at guess 10; XP never reaches the 150 wall, so no level-up:
    //   score = 10+10+15+15+15+15+15+15+15+15 = 140
    const res = recomputeSurvival(parseSeedHex(SEED), START, buildGuesses(SEED, close(10)), 1, 1);
    expect(res.runScore).toBe(140);
    expect(res.guessCount).toBe(10);
    expect(res.finalProfile).toEqual({ level: 1, xpIntoLevel: 140 });
    expect(res.flagged).toBe(false);
  });

  it('a 3-MISS run dies fast and banks zero', () => {
    const res = recomputeSurvival(parseSeedHex(SEED), START, buildGuesses(SEED, Array(3).fill('miss')), 1, 1);
    expect(res.runScore).toBe(0);
    expect(res.guessCount).toBe(3);
  });

  it('rejects a run that continued past GAME OVER (padded)', () => {
    expect(() => recomputeSurvival(parseSeedHex(SEED), START, buildGuesses(SEED, close(11)), 1, 1))
      .toThrowError(RunRejected);
  });

  it('rejects a run that never reached GAME OVER', () => {
    expect(() => recomputeSurvival(parseSeedHex(SEED), START, buildGuesses(SEED, close(5)), 1, 1))
      .toThrowError(RunRejected);
  });

  it('rejects an out-of-band start profile (xp at/over its level wall)', () => {
    expect(() => recomputeSurvival(parseSeedHex(SEED), { level: 1, xpIntoLevel: 999 }, buildGuesses(SEED, close(10)), 1, 1))
      .toThrowError(RunRejected);
  });
});

//============================================================================ routes

const SECRET = 'test-secret-32-chars-long-enough';
let repo: MemoryRepository;
let server: Server;
let base: string;
let nowValue: Date;

beforeAll(async () => {
  nowValue = new Date('2026-06-12T10:00:00Z');
  repo = new MemoryRepository();
  const app = createApp(repo, { serverSecret: SECRET, now: () => nowValue });
  server = app.listen(0);
  await new Promise<void>((resolve) => server.once('listening', resolve));
  base = `http://127.0.0.1:${(server.address() as AddressInfo).port}`;
});

afterAll(() => server.close());

async function api(method: string, path: string, body?: unknown, token?: string) {
  const res = await fetch(base + path, {
    method,
    headers: {
      'content-type': 'application/json',
      ...(token ? { authorization: `Bearer ${token}` } : {}),
    },
    body: body == null ? undefined : JSON.stringify(body),
  });
  return { status: res.status, json: await res.json() };
}

async function register(username: string, email: string): Promise<string> {
  const res = await api('POST', '/v1/auth/register', { username, email, password: 'hunter2hunter2' });
  expect(res.status).toBe(201);
  return res.json.accessToken as string;
}

async function startRun(token?: string, extra: object = {}) {
  return api('POST', '/v1/runs/start', { runShape: 'survival-v1', ...extra }, token);
}

describe('survival routes', () => {
  it('mints a server-trusted token (client cannot set the start profile)', async () => {
    const token = await register('SURV', 'surv@example.com');
    // The client tries to claim a level-20 start; the server overrides it.
    const res = await startRun(token, { startProfile: { level: 20, xpIntoLevel: 0 } });
    expect(res.status).toBe(201);
    expect(res.json.startProfile).toEqual({ level: 1, xpIntoLevel: 0 });
    expect(res.json.runShape).toBe('survival-v1');
    expect(typeof res.json.runStartToken).toBe('string');
  });

  it('accepts a ranked run, ranks it, and advances ONLY via accepted runs', async () => {
    const token = await register('ACE', 'ace@example.com');
    const start = (await startRun(token)).json;
    const guesses = buildGuesses(start.seed, close(10));

    // A spoofed client score is ignored — the server transmits/uses its replay.
    const submit = await api('POST', '/v1/runs', { runStartToken: start.runStartToken, guesses, score: 999999 }, token);
    expect(submit.status).toBe(201);
    expect(submit.json.runScore).toBe(140);
    expect(submit.json.finalProfile).toEqual({ level: 1, xpIntoLevel: 140 });
    expect(submit.json.rank).toBe(1);

    const me = await api('GET', '/v1/me', undefined, token);
    expect(me.json.verifiedProfile).toEqual({ level: 1, xpIntoLevel: 140 });

    // Same token can't be spent twice (single-use ledger).
    const replay = await api('POST', '/v1/runs', { runStartToken: start.runStartToken, guesses }, token);
    expect(replay.status).toBe(409);
    expect(replay.json.error).toBe('run_already_submitted');
  });

  it('rejects padded, non-terminal, and tampered runs', async () => {
    const token = await register('REJ', 'rej@example.com');

    const padded = (await startRun(token)).json;
    const paddedRes = await api('POST', '/v1/runs', { runStartToken: padded.runStartToken, guesses: buildGuesses(padded.seed, close(11)) }, token);
    expect(paddedRes.status).toBe(400);
    expect(paddedRes.json.error).toBe('survival_run_continued_past_game_over');

    const short = (await startRun(token)).json;
    const shortRes = await api('POST', '/v1/runs', { runStartToken: short.runStartToken, guesses: buildGuesses(short.seed, close(5)) }, token);
    expect(shortRes.status).toBe(400);
    expect(shortRes.json.error).toBe('survival_run_not_game_over');

    const tamper = (await startRun(token)).json;
    const badToken = tamper.runStartToken.slice(0, -2) + (tamper.runStartToken.endsWith('A') ? 'B' : 'A');
    const tamperRes = await api('POST', '/v1/runs', { runStartToken: badToken, guesses: buildGuesses(tamper.seed, close(10)) }, token);
    expect(tamperRes.status).toBe(400);
    expect(tamperRes.json.error).toBe('invalid_run_token');
  });

  it('lets a signed-in user claim an anonymously-started run', async () => {
    const anon = (await startRun()).json; // no auth -> anonymous token
    expect(anon.startProfile).toEqual({ level: 1, xpIntoLevel: 0 });
    const token = await register('LATER', 'later@example.com');
    const submit = await api('POST', '/v1/runs', { runStartToken: anon.runStartToken, guesses: buildGuesses(anon.seed, close(10)) }, token);
    expect(submit.status).toBe(201);
    expect(submit.json.runScore).toBe(140);
  });

  it('profile/sync advances display only — it cannot raise verified or a ranked start level', async () => {
    const token = await register('SYNC', 'sync@example.com');
    const start = (await startRun(token)).json;
    await api('POST', '/v1/runs', { runStartToken: start.runStartToken, guesses: buildGuesses(start.seed, close(10)) }, token);
    // verified is now { 1, 140 }; push a wildly higher LOCAL profile.
    const sync = await api('POST', '/v1/profile/sync', { profile: { level: 20, xpIntoLevel: 50 } }, token);
    expect(sync.status).toBe(200);
    expect(sync.json.displayProfile).toEqual({ level: 20, xpIntoLevel: 50 });
    expect(sync.json.verifiedProfile).toEqual({ level: 1, xpIntoLevel: 140 });
    // A fresh ranked run still starts from VERIFIED, not the inflated display.
    const next = (await startRun(token)).json;
    expect(next.startProfile).toEqual({ level: 1, xpIntoLevel: 140 });
  });
});
