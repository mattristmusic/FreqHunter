/*
    Route-level tests: the real Express app on an ephemeral port, backed by the
    in-memory Repository and a frozen, controllable clock — no database, no
    network beyond localhost.
*/

import { afterAll, beforeAll, describe, expect, it } from 'vitest';
import type { AddressInfo } from 'node:net';
import type { Server } from 'node:http';
import { createApp } from '../src/app.js';
import { MemoryRepository } from '../src/repo/memory.js';
import { parseSeedHex, targetSequence } from '../src/game/rngV1.js';
import { levelWeight, speedRunLevelForTarget } from '../src/game/scoringV1.js';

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

afterAll(() => {
  server.close();
});

async function api(
  method: string,
  path: string,
  body?: unknown,
  token?: string
): Promise<{ status: number; json: any }> {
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

/** A full run of guesses landing exactly on the day's targets. */
async function perfectGuesses(tCommitMs = 1500): Promise<{ hz: number; tCommitMs: number }[]> {
  const daily = (await api('GET', '/v1/daily')).json;
  return targetSequence(parseSeedHex(daily.seed), 10).map((hz) => ({ hz, tCommitMs }));
}

function perfectFastRunScore(): number {
  let total = 0;
  for (let i = 1; i <= 10; i++) total += 100 * levelWeight(speedRunLevelForTarget(i, 10)) * 1.5;
  return total;
}

const RUN_BODY = { rulesetVersion: 1, rngVersion: 1, runShape: 'timeattack-10' };

describe('GET /v1/daily', () => {
  it('serves the day, seed, shape, versions, and reset time', async () => {
    const { status, json } = await api('GET', '/v1/daily');
    expect(status).toBe(200);
    expect(json.day).toBe('2026-06-12');
    expect(json.seed).toMatch(/^[0-9a-f]{16}$/);
    expect(json.runShape).toBe('timeattack-10');
    expect(json.rulesetVersion).toBe(1);
    expect(json.rngVersion).toBe(1);
    expect(json.resetsAtUtc).toBe('2026-06-13T00:00:00.000Z');
  });
});

describe('auth', () => {
  it('registers, logs in, refreshes, and serves /v1/me', async () => {
    const token = await register('KAJ', 'kaj@example.com');
    const me = await api('GET', '/v1/me', undefined, token);
    expect(me.status).toBe(200);
    expect(me.json.username).toBe('KAJ');
    expect(me.json.dailyBest).toBeNull();

    const login = await api('POST', '/v1/auth/login', {
      email: 'kaj@example.com',
      password: 'hunter2hunter2',
    });
    expect(login.status).toBe(200);

    const refreshed = await api('POST', '/v1/auth/refresh', {
      refreshToken: login.json.refreshToken,
    });
    expect(refreshed.status).toBe(200);
    expect(typeof refreshed.json.accessToken).toBe('string');
  });

  it('rejects bad usernames, duplicate names (case-insensitive), and bad logins', async () => {
    const bad = await api('POST', '/v1/auth/register', {
      username: 'x',
      email: 'x@example.com',
      password: 'hunter2hunter2',
    });
    expect(bad.status).toBe(400);

    const dupe = await api('POST', '/v1/auth/register', {
      username: 'kaj',
      email: 'kaj2@example.com',
      password: 'hunter2hunter2',
    });
    expect(dupe.status).toBe(409);
    expect(dupe.json.error).toBe('username_taken');

    const wrong = await api('POST', '/v1/auth/login', {
      email: 'kaj@example.com',
      password: 'wrong-password',
    });
    expect(wrong.status).toBe(401);

    expect((await api('GET', '/v1/me')).status).toBe(401);
  });
});

describe('POST /v1/runs', () => {
  it('recomputes server-side and reports the daily best', async () => {
    const token = await register('RIN', 'rin@example.com');
    const submit = await api(
      'POST', '/v1/runs',
      { ...RUN_BODY, guesses: await perfectGuesses() },
      token
    );
    expect(submit.status).toBe(201);
    expect(submit.json.runScore).toBeCloseTo(perfectFastRunScore(), 9);
    expect(submit.json.perTarget).toHaveLength(10);
    expect(submit.json.flagged).toBe(false);
    expect(submit.json.dailyBest).toBeCloseTo(perfectFastRunScore(), 9);

    // A worse resubmission never lowers the daily best (peak ranking).
    const slow = await api(
      'POST', '/v1/runs',
      { ...RUN_BODY, guesses: await perfectGuesses(9000) },
      token
    );
    expect(slow.status).toBe(201);
    expect(slow.json.runScore).toBeLessThan(submit.json.runScore);
    expect(slow.json.dailyBest).toBeCloseTo(perfectFastRunScore(), 9);
  });

  it('rejects unknown versions, bad shapes, wrong counts, and sub-plausible commits', async () => {
    const token = await register('M4X', 'm4x@example.com');
    const guesses = await perfectGuesses();

    const cases: Array<[object, string]> = [
      [{ ...RUN_BODY, rulesetVersion: 99, guesses }, 'unknown_ruleset_version'],
      [{ ...RUN_BODY, rngVersion: 99, guesses }, 'unknown_rng_version'],
      [{ ...RUN_BODY, runShape: 'endless', guesses }, 'unknown_run_shape'],
      [{ ...RUN_BODY, guesses: guesses.slice(0, 9) }, 'bad_guess_count'],
      [{ ...RUN_BODY, day: '2026-06-11', guesses }, 'not_today'],
      [
        { ...RUN_BODY, guesses: guesses.map((g, i) => (i === 0 ? { ...g, tCommitMs: 900 } : g)) },
        'sub_plausible_commit',
      ],
      [
        { ...RUN_BODY, guesses: guesses.map((g, i) => (i === 0 ? { ...g, hz: 25000 } : g)) },
        'guess_out_of_range',
      ],
    ];
    for (const [body, error] of cases) {
      const res = await api('POST', '/v1/runs', body, token);
      expect(res.status, error).toBe(400);
      expect(res.json.error).toBe(error);
    }

    expect((await api('POST', '/v1/runs', { ...RUN_BODY, guesses })).status).toBe(401);
  });

  it('rate-limits the account after 20 submissions in a day', async () => {
    const token = await register('BEX', 'bex@example.com');
    const guesses = await perfectGuesses(8000);
    let limited = 0;
    for (let i = 0; i < 21; i++) {
      const res = await api('POST', '/v1/runs', { ...RUN_BODY, guesses }, token);
      if (res.status === 429) limited++;
      else expect(res.status).toBe(201);
    }
    expect(limited).toBe(1);
  });
});

describe('boards (the two v1 columns)', () => {
  it('ranks peaks per account, breaks ties by earlier submission, reports caller rank', async () => {
    // RIN holds the perfect-fast peak from the submission tests above; add a
    // slower competitor and check both columns.
    const tokenVox = await register('VOX', 'vox@example.com');
    const submitted = await api(
      'POST', '/v1/runs',
      { ...RUN_BODY, guesses: await perfectGuesses(5000) },
      tokenVox
    );
    expect(submitted.status).toBe(201);

    const daily = await api('GET', '/v1/board/daily', undefined, tokenVox);
    expect(daily.status).toBe(200);
    expect(daily.json.day).toBe('2026-06-12');
    const usernames = daily.json.entries.map((e: any) => e.username);
    expect(usernames[0]).toBe('RIN'); // the fastest perfect run
    expect(usernames).toContain('VOX');
    expect(daily.json.you.rank).toBeGreaterThan(1);
    expect(daily.json.entries.every((e: any, i: number) => e.rank === i + 1)).toBe(true);

    const alltime = await api('GET', '/v1/board/alltime');
    expect(alltime.status).toBe(200);
    expect(alltime.json.entries[0].username).toBe('RIN');
    expect(alltime.json.you).toBeNull(); // unauthenticated: no caller rank

    // Next UTC day: the daily column resets, all-time keeps the peaks.
    nowValue = new Date('2026-06-13T10:00:00Z');
    const tomorrow = await api('GET', '/v1/board/daily');
    expect(tomorrow.json.day).toBe('2026-06-13');
    expect(tomorrow.json.entries).toHaveLength(0);
    const alltimeStill = await api('GET', '/v1/board/alltime');
    expect(alltimeStill.json.entries.length).toBeGreaterThan(0);
    nowValue = new Date('2026-06-12T10:00:00Z');
  });
});
