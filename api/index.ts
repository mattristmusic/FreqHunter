/*
  Vercel serverless entry for the FreqHunter leaderboard API.

  The Express app (server/src/app.ts) is constructed once per cold start against
  managed Postgres (Neon) and exported as the request handler. Vercel's Node
  runtime invokes a default-exported Express app as `(req, res)`.

  Routing: vercel.json rewrites /v1/* to /api, so the app sees its real paths
  (/v1/daily, /v1/board/daily, ...). Env (set in the Vercel project):
    DATABASE_URL    Postgres connection string (Neon)
    SERVER_SECRET   HMAC secret for daily seeds + tokens (>= 16 chars)
    MAGIC_LINK_URL  optional front-end page the magic link points at
    CORS_ORIGIN     optional allow-origin (same-origin here, so unused)
*/

import pg from 'pg';
import { createApp } from '../server/src/app.js';
import { PostgresRepository } from '../server/src/repo/postgres.js';

const { DATABASE_URL, SERVER_SECRET, MAGIC_LINK_URL, CORS_ORIGIN } = process.env;

if (!DATABASE_URL) {
  throw new Error('DATABASE_URL is required');
}
if (!SERVER_SECRET || SERVER_SECRET.length < 16) {
  throw new Error('SERVER_SECRET is required (>= 16 chars)');
}

// Reuse the pool across warm invocations (module scope survives between calls).
const pool = new pg.Pool({ connectionString: DATABASE_URL });

const app = createApp(new PostgresRepository(pool), {
  serverSecret: SERVER_SECRET,
  ...(MAGIC_LINK_URL ? { magicLinkBaseUrl: MAGIC_LINK_URL } : {}),
  ...(CORS_ORIGIN ? { corsOrigin: CORS_ORIGIN } : {}),
});

export default app;
