/*
    Service entry point: one stateless process in front of managed Postgres
    (docs/specs/server-database.md -> Stack). Env:
      DATABASE_URL    Postgres connection string (required)
      SERVER_SECRET   HMAC secret for daily seeds + tokens (required)
      PORT            listen port (default 8080)
      MAGIC_LINK_URL  front-end page the magic link points at (reads ?token=)
      CORS_ORIGIN     allow-origin for the browser build's fetches (default '*')
*/

import pg from 'pg';
import { createApp } from './app.js';
import { PostgresRepository } from './repo/postgres.js';

const { DATABASE_URL, SERVER_SECRET, PORT, MAGIC_LINK_URL, CORS_ORIGIN } = process.env;

if (!DATABASE_URL) {
  console.error('DATABASE_URL is required');
  process.exit(1);
}
if (!SERVER_SECRET || SERVER_SECRET.length < 16) {
  // The secret derives every daily seed and signs every token — a weak one
  // breaks both the board's fairness and auth.
  console.error('SERVER_SECRET is required (>= 16 chars)');
  process.exit(1);
}

const pool = new pg.Pool({ connectionString: DATABASE_URL });
// Mailer is left at the ConsoleMailer default (logs the link) until a provider
// is wired — production provider selection stays separate from this flow.
const app = createApp(new PostgresRepository(pool), {
  serverSecret: SERVER_SECRET,
  ...(MAGIC_LINK_URL ? { magicLinkBaseUrl: MAGIC_LINK_URL } : {}),
  ...(CORS_ORIGIN ? { corsOrigin: CORS_ORIGIN } : {}),
});

const port = Number(PORT ?? 8080);
app.listen(port, () => {
  console.log(`freqhunter-server listening on :${port}`);
});
