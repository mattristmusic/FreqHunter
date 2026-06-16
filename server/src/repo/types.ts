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
  /** Null for passwordless (magic-link-only) accounts. */
  passwordHash: string | null;
  createdAt: Date;
}

/** A level/xp snapshot — the unit both progression profiles are stored in. */
export interface ProfileSnapshot {
  level: number;
  xpIntoLevel: number;
}

/**
 * Per-account progression. `verified` advances only from accepted recomputable
 * runs and gates the ranked start level; `display` is local-first continuity
 * and never feeds ranked trust (server-database.md -> Profile sync).
 */
export interface AccountProgress {
  verified: ProfileSnapshot;
  display: ProfileSnapshot;
}

/** A pending magic-link record (token stored hashed). */
export interface MagicLink {
  email: string;
  username: string;
  returnTo: string | null;
  expiresAt: Date;
  usedAt: Date | null;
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
  /** Create a magic-link (passwordless) account; password_hash stays NULL. */
  createAccountPasswordless(username: string, email: string): Promise<Account>;
  findAccountByEmail(email: string): Promise<Account | null>;
  findAccountById(id: string): Promise<Account | null>;
  /** Case-insensitive. */
  usernameTaken(username: string): Promise<boolean>;
  emailTaken(email: string): Promise<boolean>;

  // magic links (passwordless auth)
  createMagicLink(
    tokenHash: string,
    email: string,
    username: string,
    returnTo: string | null,
    expiresAt: Date
  ): Promise<void>;
  /** Burn a magic-link atomically: returns it iff unused & unexpired at `now`. */
  consumeMagicLink(tokenHash: string, now: Date): Promise<MagicLink | null>;

  // progression (verified gates ranked start level; display is continuity-only)
  getProgress(accountId: string): Promise<AccountProgress>;
  /**
   * Max-merge a snapshot into one or both profiles (never regresses level/xp).
   * `verified` is passed only for accepted recomputable runs.
   */
  upsertProgress(
    accountId: string,
    update: { verified?: ProfileSnapshot; display?: ProfileSnapshot },
    now: Date
  ): Promise<AccountProgress>;

  // run-start token single-use ledger
  /** Record a jti as spent; false if it was already consumed. */
  consumeRunToken(jti: string, now: Date): Promise<boolean>;

  // runs & boards (peak = MAX(server_score) per account in window;
  // ties rank the EARLIER submission first)
  insertRun(run: NewRun): Promise<RunRecord>;
  bestScore(accountId: string, window: Window): Promise<number | null>;
  board(window: Window, limit: number): Promise<BoardEntry[]>;
  rankFor(accountId: string, window: Window): Promise<{ rank: number; score: number } | null>;

  // daily seed audit copy (server-database.md -> v1 schema, daily_seeds)
  recordDailySeed(day: string, seedHex: string): Promise<void>;
}

/** The progression floor a fresh / anonymous run starts from. */
export const PROFILE_FLOOR: ProfileSnapshot = { level: 1, xpIntoLevel: 0 };

/** Order on progression: higher level wins, then higher xp-into-level. */
export function profileAtLeast(a: ProfileSnapshot, b: ProfileSnapshot): boolean {
  return a.level > b.level || (a.level === b.level && a.xpIntoLevel >= b.xpIntoLevel);
}

/** Max-merge: the further-along of two snapshots (never regresses). */
export function maxProfile(a: ProfileSnapshot, b: ProfileSnapshot): ProfileSnapshot {
  return profileAtLeast(a, b) ? a : b;
}

/** Thrown by createAccount on a username/email uniqueness collision. */
export class ConflictError extends Error {
  constructor(public readonly field: 'username' | 'email') {
    super(`${field} already taken`);
    this.name = 'ConflictError';
  }
}
