/*
    Magic-link (passwordless) auth — route-level, in-memory repo, frozen clock,
    and a recording Mailer so the email link can be read back in-test.
*/

import { afterAll, beforeAll, describe, expect, it } from 'vitest';
import type { AddressInfo } from 'node:net';
import type { Server } from 'node:http';
import { createApp } from '../src/app.js';
import { MemoryRepository } from '../src/repo/memory.js';
import type { Mailer } from '../src/auth/mailer.js';

const SECRET = 'test-secret-32-chars-long-enough';

let repo: MemoryRepository;
let server: Server;
let base: string;
let nowValue: Date;
const sent: { email: string; link: string }[] = [];

const recordingMailer: Mailer = {
  async sendMagicLink(email, link) {
    sent.push({ email, link });
  },
};

beforeAll(async () => {
  nowValue = new Date('2026-06-12T10:00:00Z');
  repo = new MemoryRepository();
  const app = createApp(repo, {
    serverSecret: SECRET,
    now: () => nowValue,
    mailer: recordingMailer,
    magicLinkBaseUrl: 'https://play.freqhunter.test/verify',
  });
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

/** The token from the most recent magic link sent to `email`. */
function lastTokenFor(email: string): string {
  const link = [...sent].reverse().find((s) => s.email === email)!.link;
  return new URL(link).searchParams.get('token')!;
}

describe('magic-link auth', () => {
  it('starts, emails a link, verifies, and creates a passwordless account', async () => {
    const start = await api('POST', '/v1/auth/magic/start', {
      email: 'nova@example.com',
      username: 'NOVA',
    });
    expect(start.status).toBe(202);
    expect(sent.at(-1)!.email).toBe('nova@example.com');
    expect(sent.at(-1)!.link).toContain('https://play.freqhunter.test/verify?token=');

    const verify = await api('POST', '/v1/auth/magic/verify', {
      token: lastTokenFor('nova@example.com'),
    });
    expect(verify.status).toBe(200);
    expect(verify.json.username).toBe('NOVA');
    expect(typeof verify.json.accessToken).toBe('string');

    const me = await api('GET', '/v1/me', undefined, verify.json.accessToken);
    expect(me.status).toBe(200);
    expect(me.json.username).toBe('NOVA');
    expect(me.json.verifiedProfile).toEqual({ level: 1, xpIntoLevel: 0 });
  });

  it('burns the token on first use (single-use)', async () => {
    await api('POST', '/v1/auth/magic/start', { email: 'echo@example.com', username: 'ECHO' });
    const token = lastTokenFor('echo@example.com');
    expect((await api('POST', '/v1/auth/magic/verify', { token })).status).toBe(200);
    const second = await api('POST', '/v1/auth/magic/verify', { token });
    expect(second.status).toBe(400);
    expect(second.json.error).toBe('invalid_or_used_token');
  });

  it('rejects an expired token', async () => {
    await api('POST', '/v1/auth/magic/start', { email: 'late@example.com', username: 'LATE' });
    const token = lastTokenFor('late@example.com');
    nowValue = new Date('2026-06-12T11:00:00Z'); // > 30 min TTL later
    const verify = await api('POST', '/v1/auth/magic/verify', { token });
    expect(verify.status).toBe(400);
    expect(verify.json.error).toBe('invalid_or_used_token');
    nowValue = new Date('2026-06-12T10:00:00Z');
  });

  it('rejects a username already owned by a different account', async () => {
    const collide = await api('POST', '/v1/auth/magic/start', {
      email: 'someone-else@example.com',
      username: 'NOVA', // taken in the first test
    });
    expect(collide.status).toBe(409);
    expect(collide.json.error).toBe('username_taken');
  });

  it('logs an existing email into its account, ignoring a new requested handle', async () => {
    // Register a password account, then sign in via magic link with a fresh handle.
    const reg = await api('POST', '/v1/auth/register', {
      username: 'PORT',
      email: 'port@example.com',
      password: 'hunter2hunter2',
    });
    expect(reg.status).toBe(201);

    const start = await api('POST', '/v1/auth/magic/start', {
      email: 'port@example.com',
      username: 'PORTAL', // a different, available handle
    });
    expect(start.status).toBe(202);
    const verify = await api('POST', '/v1/auth/magic/verify', {
      token: lastTokenFor('port@example.com'),
    });
    expect(verify.status).toBe(200);
    expect(verify.json.username).toBe('PORT'); // kept the existing handle
  });
});
