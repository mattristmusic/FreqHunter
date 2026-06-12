/*
    In-memory Repository fake — backs the route-level tests so the whole suite
    runs without a database. Implements the same peak/tie-break semantics the
    Postgres queries encode: peak = MAX(server_score) per account per window,
    ties broken by the EARLIER submission that achieved the peak.
*/

import {
  Account,
  ALL_TIME,
  BoardEntry,
  ConflictError,
  NewRun,
  Repository,
  RunRecord,
  Window,
} from './types.js';

function inWindow(at: Date, w: Window): boolean {
  if (w.from != null && at < w.from) return false;
  if (w.to != null && at >= w.to) return false;
  return true;
}

interface Peak {
  accountId: string;
  username: string;
  score: number;
  achievedAt: Date;
}

export class MemoryRepository implements Repository {
  private accounts: Account[] = [];
  private runs: RunRecord[] = [];
  private dailySeeds = new Map<string, string>();
  private nextAccountId = 1;
  private nextRunId = 1;

  async createAccount(username: string, email: string, passwordHash: string): Promise<Account> {
    if (await this.usernameTaken(username)) throw new ConflictError('username');
    if (await this.emailTaken(email)) throw new ConflictError('email');
    const account: Account = {
      id: String(this.nextAccountId++),
      username,
      email,
      passwordHash,
      createdAt: new Date(),
    };
    this.accounts.push(account);
    return account;
  }

  async findAccountByEmail(email: string): Promise<Account | null> {
    const lower = email.toLowerCase();
    return this.accounts.find((a) => a.email.toLowerCase() === lower) ?? null;
  }

  async findAccountById(id: string): Promise<Account | null> {
    return this.accounts.find((a) => a.id === id) ?? null;
  }

  async usernameTaken(username: string): Promise<boolean> {
    const lower = username.toLowerCase();
    return this.accounts.some((a) => a.username.toLowerCase() === lower);
  }

  async emailTaken(email: string): Promise<boolean> {
    const lower = email.toLowerCase();
    return this.accounts.some((a) => a.email.toLowerCase() === lower);
  }

  async insertRun(run: NewRun): Promise<RunRecord> {
    const record: RunRecord = { ...run, id: String(this.nextRunId++) };
    this.runs.push(record);
    return record;
  }

  async bestScore(accountId: string, window: Window): Promise<number | null> {
    let best: number | null = null;
    for (const r of this.runs) {
      if (r.accountId !== accountId || !inWindow(r.submittedAt, window)) continue;
      if (best == null || r.serverScore > best) best = r.serverScore;
    }
    return best;
  }

  /** Peak per account in window, ordered by score desc then achievedAt asc. */
  private peaks(window: Window): Peak[] {
    const byAccount = new Map<string, Peak>();
    for (const r of this.runs) {
      if (!inWindow(r.submittedAt, window)) continue;
      const existing = byAccount.get(r.accountId);
      const better =
        existing == null ||
        r.serverScore > existing.score ||
        (r.serverScore === existing.score && r.submittedAt < existing.achievedAt);
      if (better) {
        const account = this.accounts.find((a) => a.id === r.accountId);
        byAccount.set(r.accountId, {
          accountId: r.accountId,
          username: account?.username ?? '?',
          score: r.serverScore,
          achievedAt: r.submittedAt,
        });
      }
    }
    return [...byAccount.values()].sort(
      (a, b) => b.score - a.score || a.achievedAt.getTime() - b.achievedAt.getTime()
    );
  }

  async board(window: Window = ALL_TIME, limit: number): Promise<BoardEntry[]> {
    return this.peaks(window)
      .slice(0, limit)
      .map((p, i) => ({ ...p, rank: i + 1 }));
  }

  async rankFor(
    accountId: string,
    window: Window
  ): Promise<{ rank: number; score: number } | null> {
    const peaks = this.peaks(window);
    const i = peaks.findIndex((p) => p.accountId === accountId);
    return i < 0 ? null : { rank: i + 1, score: peaks[i].score };
  }

  async recordDailySeed(day: string, seedHex: string): Promise<void> {
    if (!this.dailySeeds.has(day)) this.dailySeeds.set(day, seedHex);
  }

  // test helpers
  getDailySeed(day: string): string | undefined {
    return this.dailySeeds.get(day);
  }

  getRuns(): readonly RunRecord[] {
    return this.runs;
  }
}
