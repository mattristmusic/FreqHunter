import { describe, expect, it } from 'vitest';
import { dailySeedHex, dayStartUtc, isValidDay, resetsAtUtc, utcDay } from '../src/daily.js';
import { accountSubmissionLimiter, ipSubmissionLimiter } from '../src/ratelimit.js';

describe('daily seed derivation', () => {
  it('is stable for a fixed secret + day (pinned)', () => {
    // Recompute-by-hand pin: first 8 bytes (BE) of
    // HMAC-SHA256("test-secret", "daily:2026-06-12").
    expect(dailySeedHex('test-secret', '2026-06-12')).toBe('19727e739232ce87');
  });

  it('differs across days and across secrets', () => {
    expect(dailySeedHex('test-secret', '2026-06-12')).not.toBe(
      dailySeedHex('test-secret', '2026-06-13')
    );
    expect(dailySeedHex('test-secret', '2026-06-12')).not.toBe(
      dailySeedHex('other-secret', '2026-06-12')
    );
  });
});

describe('UTC day windows (00:00 UTC rollover)', () => {
  it('computes day, start, and reset around midnight UTC', () => {
    const justBefore = new Date('2026-06-12T23:59:59.999Z');
    const justAfter = new Date('2026-06-13T00:00:00.000Z');
    expect(utcDay(justBefore)).toBe('2026-06-12');
    expect(utcDay(justAfter)).toBe('2026-06-13');
    expect(dayStartUtc('2026-06-12').toISOString()).toBe('2026-06-12T00:00:00.000Z');
    expect(resetsAtUtc(justBefore).toISOString()).toBe('2026-06-13T00:00:00.000Z');
  });

  it('validates day strings', () => {
    expect(isValidDay('2026-06-12')).toBe(true);
    expect(isValidDay('2026-6-12')).toBe(false);
    expect(isValidDay('not-a-day')).toBe(false);
  });
});

describe('rate limiters (provisional caps)', () => {
  it('allows 20 submissions/day per account, then limits', () => {
    const limiter = accountSubmissionLimiter();
    const now = new Date('2026-06-12T10:00:00Z');
    for (let i = 0; i < 20; i++) expect(limiter.take('acct', now)).toBe(true);
    expect(limiter.take('acct', now)).toBe(false);
    expect(limiter.take('other-acct', now)).toBe(true); // per-key buckets
  });

  it('allows 60 submissions/hour per IP, then limits, and refills over time', () => {
    const limiter = ipSubmissionLimiter();
    const now = new Date('2026-06-12T10:00:00Z');
    for (let i = 0; i < 60; i++) expect(limiter.take('1.2.3.4', now)).toBe(true);
    expect(limiter.take('1.2.3.4', now)).toBe(false);
    const later = new Date(now.getTime() + 2 * 60 * 1000); // 2 min -> ~2 tokens back
    expect(limiter.take('1.2.3.4', later)).toBe(true);
  });
});
