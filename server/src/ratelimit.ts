/*
    In-memory token buckets (docs/specs/server-database.md -> Submission rate
    limiting: standard token-bucket; 20 submissions/day/account, 60/hour/IP).

    v1 simplification: state lives in process memory, which is fine for the
    spec's "one stateless instance in front of Postgres" deployment. Scaling
    past one instance moves these buckets to a shared store (e.g. Postgres or
    Redis) — flagged in server/README.md.
*/

interface BucketState {
  tokens: number;
  lastRefillMs: number;
}

export class TokenBucketLimiter {
  private buckets = new Map<string, BucketState>();

  /**
   * @param capacity   max tokens (burst size)
   * @param refillPerMs tokens regained per millisecond
   */
  constructor(
    private readonly capacity: number,
    private readonly refillPerMs: number
  ) {}

  /** Take one token for `key` at time `now`. False = rate limited. */
  take(key: string, now: Date): boolean {
    const nowMs = now.getTime();
    let b = this.buckets.get(key);
    if (b == null) {
      b = { tokens: this.capacity, lastRefillMs: nowMs };
      this.buckets.set(key, b);
    } else {
      const elapsed = Math.max(0, nowMs - b.lastRefillMs);
      b.tokens = Math.min(this.capacity, b.tokens + elapsed * this.refillPerMs);
      b.lastRefillMs = nowMs;
    }
    if (b.tokens < 1) return false;
    b.tokens -= 1;
    return true;
  }
}

const HOUR_MS = 60 * 60 * 1000;
const DAY_MS = 24 * HOUR_MS;

/** 20 submissions / day / account (provisional, per spec). */
export function accountSubmissionLimiter(capacity = 20): TokenBucketLimiter {
  return new TokenBucketLimiter(capacity, capacity / DAY_MS);
}

/** 60 submissions / hour / IP (provisional, per spec). */
export function ipSubmissionLimiter(capacity = 60): TokenBucketLimiter {
  return new TokenBucketLimiter(capacity, capacity / HOUR_MS);
}
