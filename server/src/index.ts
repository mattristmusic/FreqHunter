/*
    Service entry point: one stateless process in front of managed Postgres
    (docs/specs/server-database.md -> Stack). Env:
      DATABASE_URL   Postgres connection string (required)
      SERVER_SECRET  HMAC secret for daily seeds + tokens (required)
      PORT           listen port (default 8080)
*/

import pg from 'pg';
import { createApp } from './app.js';
import { PostgresRepository } from './repo/postgres.js';

const { DATABASE_URL, SERVER_SECRET, PORT } = process.env;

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
const app = createApp(new PostgresRepository(pool), { serverSecret: SERVER_SECRET });

const port = Number(PORT ?? 8080);
app.listen(port, () => {
  console.log(`freqhunter-server listening on :${port}`);
});
