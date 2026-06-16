/*
    PostgreSQL Repository — production storage behind the same interface the
    in-memory fake implements. Schema: migrations/001_init.sql (the spec's
    v1 schema). No ORM, plain parameterized SQL via `pg`.

    Boards are derived on-read (docs/specs/server-database.md -> Leaderboard
    time windows, DECIDED June 2026): peak = MAX(server_score) per account in
    the window, ties broken by the earlier submission that achieved the peak.
*/

import pg from 'pg';
import type { Guess } from '../game/recompute.js';
import {
  Account,
  AccountProgress,
  BoardEntry,
  ConflictError,
  MagicLink,
  maxProfile,
  NewRun,
  PROFILE_FLOOR,
  ProfileSnapshot,
  Repository,
  RunRecord,
  Window,
} from './types.js';

type Queryable = pg.Pool;

function accountFromRow(row: any): Account {
  return {
    id: String(row.id),
    username: row.username,
    email: row.email,
    passwordHash: row.password_hash,
    createdAt: row.created_at,
  };
}

/** WHERE fragment + params for a window over runs.submitted_at. */
function windowClause(w: Window, params: unknown[], alias = 'r'): string {
  const clauses: string[] = [];
  if (w.from != null) {
    params.push(w.from);
    clauses.push(`${alias}.submitted_at >= $${params.length}`);
  }
  if (w.to != null) {
    params.push(w.to);
    clauses.push(`${alias}.submitted_at < $${params.length}`);
  }
  return clauses.length > 0 ? clauses.join(' AND ') : 'TRUE';
}

/** Peak-per-account CTE: best score (earliest achieving run) per account. */
function peaksCte(w: Window, params: unknown[]): string {
  return `
    SELECT DISTINCT ON (r.account_id)
           r.account_id, r.server_score AS score, r.submitted_at AS achieved_at
    FROM runs r
    WHERE ${windowClause(w, params)}
    ORDER BY r.account_id, r.server_score DESC, r.submitted_at ASC`;
}

export class PostgresRepository implements Repository {
  constructor(private readonly db: Queryable) {}

  async createAccount(username: string, email: string, passwordHash: string): Promise<Account> {
    return this.insertAccount(username, email, passwordHash);
  }

  async createAccountPasswordless(username: string, email: string): Promise<Account> {
    return this.insertAccount(username, email, null);
  }

  private async insertAccount(
    username: string,
    email: string,
    passwordHash: string | null
  ): Promise<Account> {
    try {
      const res = await this.db.query(
        `INSERT INTO accounts (username, email, password_hash)
         VALUES ($1, $2, $3)
         RETURNING id, username, email, password_hash, created_at`,
        [username, email, passwordHash]
      );
      return accountFromRow(res.rows[0]);
    } catch (err: any) {
      if (err?.code === '23505') {
        // unique_violation — which index tells us which field collided
        const field = String(err.constraint ?? '').includes('email') ? 'email' : 'username';
        throw new ConflictError(field);
      }
      throw err;
    }
  }

  async createMagicLink(
    tokenHash: string,
    email: string,
    username: string,
    returnTo: string | null,
    expiresAt: Date
  ): Promise<void> {
    await this.db.query(
      `INSERT INTO magic_links (token_hash, email, username, return_to, expires_at)
       VALUES ($1, $2, $3, $4, $5)`,
      [tokenHash, email, username, returnTo, expiresAt]
    );
  }

  async consumeMagicLink(tokenHash: string, now: Date): Promise<MagicLink | null> {
    // Burn atomically: the UPDATE only matches an unused, unexpired row.
    const res = await this.db.query(
      `UPDATE magic_links
          SET used_at = $2
        WHERE token_hash = $1 AND used_at IS NULL AND expires_at > $2
       RETURNING email, username, return_to, expires_at, used_at`,
      [tokenHash, now]
    );
    const row = res.rows[0];
    return row == null
      ? null
      : {
          email: row.email,
          username: row.username,
          returnTo: row.return_to,
          expiresAt: row.expires_at,
          usedAt: row.used_at,
        };
  }

  async getProgress(accountId: string): Promise<AccountProgress> {
    const res = await this.db.query(
      `SELECT verified_level, verified_xp, display_level, display_xp
       FROM account_progress WHERE account_id = $1`,
      [accountId]
    );
    const row = res.rows[0];
    if (row == null) return { verified: { ...PROFILE_FLOOR }, display: { ...PROFILE_FLOOR } };
    return {
      verified: { level: Number(row.verified_level), xpIntoLevel: Number(row.verified_xp) },
      display: { level: Number(row.display_level), xpIntoLevel: Number(row.display_xp) },
    };
  }

  async upsertProgress(
    accountId: string,
    update: { verified?: ProfileSnapshot; display?: ProfileSnapshot },
    now: Date
  ): Promise<AccountProgress> {
    // Max-merge in app code (level/xp ordering is two-field), then write.
    const current = await this.getProgress(accountId);
    const merged: AccountProgress = {
      verified: update.verified ? maxProfile(current.verified, update.verified) : current.verified,
      display: update.display ? maxProfile(current.display, update.display) : current.display,
    };
    await this.db.query(
      `INSERT INTO account_progress
         (account_id, verified_level, verified_xp, display_level, display_xp, updated_at)
       VALUES ($1, $2, $3, $4, $5, $6)
       ON CONFLICT (account_id) DO UPDATE SET
         verified_level = EXCLUDED.verified_level,
         verified_xp    = EXCLUDED.verified_xp,
         display_level  = EXCLUDED.display_level,
         display_xp     = EXCLUDED.display_xp,
         updated_at     = EXCLUDED.updated_at`,
      [
        accountId,
        merged.verified.level,
        merged.verified.xpIntoLevel,
        merged.display.level,
        merged.display.xpIntoLevel,
        now,
      ]
    );
    return merged;
  }

  async consumeRunToken(jti: string, now: Date): Promise<boolean> {
    const res = await this.db.query(
      `INSERT INTO run_tokens (jti, consumed_at) VALUES ($1, $2)
       ON CONFLICT (jti) DO NOTHING`,
      [jti, now]
    );
    return res.rowCount! > 0;
  }

  async findAccountByEmail(email: string): Promise<Account | null> {
    const res = await this.db.query(
      `SELECT id, username, email, password_hash, created_at
       FROM accounts WHERE LOWER(email) = LOWER($1)`,
      [email]
    );
    return res.rows[0] ? accountFromRow(res.rows[0]) : null;
  }

  async findAccountById(id: string): Promise<Account | null> {
    const res = await this.db.query(
      `SELECT id, username, email, password_hash, created_at
       FROM accounts WHERE id = $1`,
      [id]
    );
    return res.rows[0] ? accountFromRow(res.rows[0]) : null;
  }

  async usernameTaken(username: string): Promise<boolean> {
    const res = await this.db.query(
      `SELECT 1 FROM accounts WHERE LOWER(username) = LOWER($1)`,
      [username]
    );
    return res.rowCount! > 0;
  }

  async emailTaken(email: string): Promise<boolean> {
    const res = await this.db.query(
      `SELECT 1 FROM accounts WHERE LOWER(email) = LOWER($1)`,
      [email]
    );
    return res.rowCount! > 0;
  }

  async insertRun(run: NewRun): Promise<RunRecord> {
    const res = await this.db.query(
      `INSERT INTO runs (account_id, submitted_at, ruleset_version, rng_version,
                         seed, run_shape, guesses, server_score, flagged)
       VALUES ($1, $2, $3, $4, $5, $6, $7::jsonb, $8, $9)
       RETURNING id`,
      [
        run.accountId,
        run.submittedAt,
        run.rulesetVersion,
        run.rngVersion,
        run.seed,
        run.runShape,
        JSON.stringify(run.guesses),
        run.serverScore,
        run.flagged,
      ]
    );
    return { ...run, id: String(res.rows[0].id) };
  }

  async bestScore(accountId: string, window: Window): Promise<number | null> {
    const params: unknown[] = [accountId];
    const res = await this.db.query(
      `SELECT MAX(r.server_score) AS best
       FROM runs r
       WHERE r.account_id = $1 AND ${windowClause(window, params)}`,
      params
    );
    const best = res.rows[0]?.best;
    return best == null ? null : Number(best);
  }

  async board(window: Window, limit: number): Promise<BoardEntry[]> {
    const params: unknown[] = [];
    const cte = peaksCte(window, params);
    params.push(limit);
    const res = await this.db.query(
      `WITH peaks AS (${cte})
       SELECT p.account_id, a.username, p.score, p.achieved_at,
              RANK() OVER (ORDER BY p.score DESC, p.achieved_at ASC) AS rank
       FROM peaks p
       JOIN accounts a ON a.id = p.account_id
       ORDER BY p.score DESC, p.achieved_at ASC
       LIMIT $${params.length}`,
      params
    );
    return res.rows.map((row: any) => ({
      accountId: String(row.account_id),
      username: row.username,
      score: Number(row.score),
      achievedAt: row.achieved_at,
      rank: Number(row.rank),
    }));
  }

  async rankFor(
    accountId: string,
    window: Window
  ): Promise<{ rank: number; score: number } | null> {
    const params: unknown[] = [];
    const cte = peaksCte(window, params);
    params.push(accountId);
    const res = await this.db.query(
      `WITH peaks AS (${cte}),
            ranked AS (
              SELECT account_id, score,
                     RANK() OVER (ORDER BY score DESC, achieved_at ASC) AS rank
              FROM peaks)
       SELECT rank, score FROM ranked WHERE account_id = $${params.length}`,
      params
    );
    const row = res.rows[0];
    return row == null ? null : { rank: Number(row.rank), score: Number(row.score) };
  }

  async recordDailySeed(day: string, seedHex: string): Promise<void> {
    await this.db.query(
      `INSERT INTO daily_seeds (day, seed) VALUES ($1, $2)
       ON CONFLICT (day) DO NOTHING`,
      [day, seedHex]
    );
  }
}
