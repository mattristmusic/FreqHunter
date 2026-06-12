/*
    rulesetVersion-1 scoring pinned against docs/specs/golden-tables.md and the
    shared fixtures — mirroring the C++ unit tests (GameLogicTests.cpp) so the
    two implementations are provably the same math.
*/

import { describe, expect, it } from 'vitest';
import {
  baseXpForTier,
  boardTierPoints,
  gainDbForLevel,
  levelWeight,
  qForLevel,
  speedBonus,
  speedRunLevelForTarget,
  speedRunTargetScore,
  tierForDistance,
  xpThresholdForLevel,
  type Tier,
} from '../src/game/scoringV1.js';
import fixtures from './fixtures/rng-v1.json';

// docs/specs/golden-tables.md (ruleset v1)
const GOLDEN_XP = [150, 174, 202, 234, 271, 315, 365, 423, 490, 569,
                   659, 765, 887, 1028, 1192, 1383, 1603, 1859, 2156, 2500];
const GOLDEN_Q = [0.5, 0.7368, 0.9737, 1.2105, 1.4474, 1.6842, 1.9211, 2.1579,
                  2.3947, 2.6316, 2.8684, 3.1053, 3.3421, 3.5789, 3.8158,
                  4.0526, 4.2895, 4.5263, 4.7632, 5.0];
const GOLDEN_GAIN = [18.0, 17.0789, 16.1579, 15.2368, 14.3158, 13.3947, 12.4737,
                     11.5526, 10.6316, 9.7105, 8.7895, 7.8684, 6.9474, 6.0263,
                     5.1053, 4.1842, 3.2632, 2.3421, 1.4211, 0.5];

describe('golden tables (ruleset v1)', () => {
  it('matches XP / Q / gain for all 20 levels', () => {
    for (let level = 1; level <= 20; level++) {
      expect(xpThresholdForLevel(level)).toBe(GOLDEN_XP[level - 1]);
      expect(qForLevel(level)).toBeCloseTo(GOLDEN_Q[level - 1], 4);
      expect(gainDbForLevel(level)).toBeCloseTo(GOLDEN_GAIN[level - 1], 4);
    }
  });
});

describe('tier boundaries (inclusive, tightest-first)', () => {
  it('classifies exactly like the gameplay spec', () => {
    const semitone = 1 / 12;
    const third = 1 / 3;
    expect(tierForDistance(0)).toBe('perfect');
    expect(tierForDistance(semitone)).toBe('perfect'); // exactly 1/12 -> PERFECT
    expect(tierForDistance(semitone + 1e-12)).toBe('good');
    expect(tierForDistance(third)).toBe('good'); // exactly 1/3 -> GOOD
    expect(tierForDistance(third + 1e-12)).toBe('close');
    expect(tierForDistance(1)).toBe('close'); // exactly 1 -> CLOSE
    expect(tierForDistance(1 + 1e-12)).toBe('miss');
  });

  it('keeps the canonical XP values and the never-negative board points', () => {
    expect(baseXpForTier('perfect')).toBe(100);
    expect(baseXpForTier('good')).toBe(50);
    expect(baseXpForTier('close')).toBe(10);
    expect(baseXpForTier('miss')).toBe(-5);
    expect(boardTierPoints('miss')).toBe(0);
  });
});

describe('Speed Run baseline (fixture parity)', () => {
  it('plays the pinned N=10 level ramp', () => {
    fixtures.speedRun.rampLevels.forEach((level, i) => {
      expect(speedRunLevelForTarget(i + 1, fixtures.speedRun.numTargets)).toBe(level);
    });
  });

  it('weights levels x1 -> x2 linearly', () => {
    expect(levelWeight(1)).toBe(1.0);
    expect(levelWeight(20)).toBe(2.0);
  });

  it('gates the speed bonus on accuracy and clamps at the plausibility floor', () => {
    expect(speedBonus('perfect', 1500)).toBeCloseTo(0.5, 12);
    expect(speedBonus('perfect', 100)).toBeCloseTo(0.5, 12); // faster never pays more
    expect(speedBonus('good', 5750)).toBeCloseTo(0.25, 12);
    expect(speedBonus('good', 10000)).toBe(0);
    expect(speedBonus('close', 60000)).toBe(0);
    expect(speedBonus('miss', 1500)).toBe(0);
  });

  it('reproduces the pinned per-target scores', () => {
    for (const c of fixtures.speedRun.targetScores) {
      const got = speedRunTargetScore(c.tier as Tier, c.level, c.tCommitMs);
      expect(Math.abs(got - c.score)).toBeLessThan(1e-9);
    }
  });
});
