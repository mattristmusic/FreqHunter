/*
    Server-side recompute: the submission is the replay. Synthetic runs are
    constructed from a known seed's target sequence, so every expected score is
    derived from the same frozen pure functions the recompute uses — and the
    rejection paths for unknown versions/shapes are pinned.
*/

import { describe, expect, it } from 'vitest';
import {
  CONSECUTIVE_PERFECT_FLAG_LIMIT,
  exceedsConsecutivePerfects,
  recomputeRun,
  type Guess,
} from '../src/game/recompute.js';
import { parseSeedHex, targetSequence } from '../src/game/rngV1.js';
import {
  levelWeight,
  speedRunLevelForTarget,
  type Tier,
} from '../src/game/scoringV1.js';

const SEED = parseSeedHex('0x4672657148756E74');
const N = 10;

describe('recomputeRun', () => {
  it('scores an all-PERFECT fast run as Σ 100 × levelWeight × 1.5', () => {
    const targets = targetSequence(SEED, N);
    const guesses: Guess[] = targets.map((hz) => ({ hz, tCommitMs: 1500 }));
    const result = recomputeRun(SEED, guesses, 'timeattack-10', 1, 1);

    let expected = 0;
    for (let i = 1; i <= N; i++) expected += 100 * levelWeight(speedRunLevelForTarget(i, N)) * 1.5;

    expect(result.runScore).toBeCloseTo(expected, 9);
    expect(result.perTarget).toHaveLength(N);
    expect(result.perTarget.every((t) => t.tier === 'perfect')).toBe(true);
    expect(result.flagged).toBe(false); // 10 < the 20-consecutive flag limit
  });

  it('honours the tier bands on the recomputed targets', () => {
    const targets = targetSequence(SEED, N);
    // Guess just inside the PERFECT band above each target. (The exact ±1/12
    // boundary is pinned on tierForDistance directly in scoringV1.test.ts —
    // reconstructing it through hz multiplication is ±1 ulp by nature.)
    const guesses: Guess[] = targets.map((hz) => ({ hz: hz * 2 ** (1 / 12 - 1e-9), tCommitMs: 20000 }));
    const result = recomputeRun(SEED, guesses, 'timeattack-10', 1, 1);
    expect(result.perTarget.every((t) => t.tier === 'perfect')).toBe(true);
    // 20 s commits: slow-but-accurate still pays the base accuracy score.
    expect(result.perTarget.every((t) => t.speedBonus === 0)).toBe(true);
  });

  it('pays a MISS nothing regardless of speed', () => {
    const targets = targetSequence(SEED, N);
    // Guess > 1 octave off every time (clamped into the scope range).
    const guesses: Guess[] = targets.map((hz) => ({
      hz: hz > 1000 ? hz / 4 : hz * 4,
      tCommitMs: 1500,
    }));
    const result = recomputeRun(SEED, guesses, 'timeattack-10', 1, 1);
    expect(result.perTarget.every((t) => t.tier === 'miss')).toBe(true);
    expect(result.runScore).toBe(0); // the board never goes negative
  });

  it('rejects unknown versions and shapes, and wrong guess counts', () => {
    const guesses: Guess[] = Array.from({ length: N }, () => ({ hz: 1000, tCommitMs: 2000 }));
    expect(() => recomputeRun(SEED, guesses, 'timeattack-10', 2, 1)).toThrow(/rulesetVersion/);
    expect(() => recomputeRun(SEED, guesses, 'timeattack-10', 1, 2)).toThrow(/rngVersion/);
    expect(() => recomputeRun(SEED, guesses, 'endless', 1, 1)).toThrow(/runShape/);
    expect(() => recomputeRun(SEED, guesses.slice(0, 9), 'timeattack-10', 1, 1)).toThrow(/count/);
  });
});

describe('consecutive-PERFECT plausibility flag', () => {
  const tiers = (s: string): Tier[] =>
    [...s].map((c) => (c === 'P' ? 'perfect' : 'good') as Tier);

  it('flags only runs beyond the limit, and a non-PERFECT resets the chain', () => {
    const limit = CONSECUTIVE_PERFECT_FLAG_LIMIT;
    expect(exceedsConsecutivePerfects(tiers('P'.repeat(limit)), limit)).toBe(false);
    expect(exceedsConsecutivePerfects(tiers('P'.repeat(limit + 1)), limit)).toBe(true);
    expect(
      exceedsConsecutivePerfects(tiers('P'.repeat(limit) + 'g' + 'P'.repeat(limit)), limit)
    ).toBe(false);
  });
});
