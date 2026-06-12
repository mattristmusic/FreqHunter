/*
    Repository interface — the only seam between the routes and storage.
    Two implementations: PostgresRepository (production, src/repo/postgres.ts)
    and MemoryRepository (src/repo/memory.ts, used by the route-level tests so
    the suite runs without a database).
*/

import type { Guess } from '../game/recompute.js';

export interface Account {
  id: string;
  username: string;
  email: string;
  passwordHash: string;
  createdAt: Date;
}

export interface RunRecord {
  id: string;
  accountId: string;
  submittedAt: Date;
  rulesetVersion: number;
  rngVersion: number;
  seed: string; // 16-char hex
  runShape: string;
  guesses: Guess[];
  serverScore: number;
  flagged: boolean;
}

export type NewRun = Omit<RunRecord, 'id'>;

export interface BoardEntry {
  accountId: string;
  username: string;
  score: number;
  /** Earliest submission that achieved this peak — the tie-break key. */
  achievedAt: Date;
  rank: number;
}

/**
 * A board window: runs with submittedAt >= from (and < to, when bounded).
 * from = null means all-time. Windows are derived on-read, per the spec.
 */
export interface Window {
  from: Date | null;
  to: Date | null;
}

export const ALL_TIME: Window = { from: null, to: null };

export interface Repository {
  // accounts
  createAccount(username: string, email: string, passwordHash: string): Promise<Account>;
  findAccountByEmail(email: string): Promise<Account | null>;
  findAccountById(id: string): Promise<Account | null>;
  /** Case-insensitive. */
  usernameTaken(username: string): Promise<boolean>;
  emailTaken(email: string): Promise<boolean>;

  // runs & boards (peak = MAX(server_score) per account in window;
  // ties rank the EARLIER submission first)
  insertRun(run: NewRun): Promise<RunRecord>;
  bestScore(accountId: string, window: Window): Promise<number | null>;
  board(window: Window, limit: number): Promise<BoardEntry[]>;
  rankFor(accountId: string, window: Window): Promise<{ rank: number; score: number } | null>;

  // daily seed audit copy (server-database.md -> v1 schema, daily_seeds)
  recordDailySeed(day: string, seedHex: string): Promise<void>;
}

/** Thrown by createAccount on a username/email uniqueness collision. */
export class ConflictError extends Error {
  constructor(public readonly field: 'username' | 'email') {
    super(`${field} already taken`);
    this.name = 'ConflictError';
  }
}
