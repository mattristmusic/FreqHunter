/*
    Cross-language parity gate: the TypeScript rngVersion-1 port must reproduce
    the frozen fixtures generated from the canonical C++ (GameLogic.h).
    A failure here means the port drifted — fix the port, never the fixtures
    (a deliberate draw change is an rngVersion bump + a NEW fixture file).
*/

import { describe, expect, it } from 'vitest';
import {
  DEDUP_OCTAVES,
  MAX_TARGET_HZ,
  MIN_TARGET_HZ,
  drawTargetSeeded,
  parseSeedHex,
  seedToHex,
  seededUniform01,
  targetSequence,
} from '../src/game/rngV1.js';
import fixtures from './fixtures/rng-v1.json';

const octaves = (a: number, b: number) => Math.abs(Math.log2(a / b));

describe('rngVersion 1 fixture parity', () => {
  it('reproduces the pinned uniforms', () => {
    for (const u of fixtures.uniform01) {
      const got = seededUniform01(parseSeedHex(u.seed), u.roundIndex, u.attempt);
      expect(got).toBeCloseTo(u.value, 12);
      expect(Math.abs(got - u.value) / u.value).toBeLessThan(1e-12);
    }
  });

  it('reproduces both pinned 10-round target sequences', () => {
    for (const seq of fixtures.targetSequences) {
      const got = targetSequence(parseSeedHex(seq.seed), seq.targetsHz.length);
      seq.targetsHz.forEach((expected, i) => {
        expect(Math.abs(got[i] - expected) / expected).toBeLessThan(1e-9);
      });
    }
  });
});

describe('rngVersion 1 contract properties', () => {
  const seed = parseSeedHex(fixtures.targetSequences[0].seed);

  it('is deterministic per (seed, roundIndex, previous)', () => {
    let prevA = 0;
    let prevB = 0;
    for (let round = 0; round < 100; round++) {
      prevA = drawTargetSeeded(seed, round, prevA);
      prevB = drawTargetSeeded(seed, round, prevB);
      expect(prevA).toBe(prevB);
    }
  });

  it('stays in bounds and respects the 1/3-octave de-dup over a long chain', () => {
    let prev = 0;
    for (let round = 0; round < 2000; round++) {
      const f = drawTargetSeeded(seed, round, prev);
      expect(f).toBeGreaterThanOrEqual(MIN_TARGET_HZ);
      expect(f).toBeLessThanOrEqual(MAX_TARGET_HZ);
      if (prev > 0) expect(octaves(f, prev)).toBeGreaterThanOrEqual(DEDUP_OCTAVES - 1e-12);
      prev = f;
    }
  });

  it('diverges across seeds', () => {
    expect(drawTargetSeeded(seed, 0, 0)).not.toBe(drawTargetSeeded(seed + 1n, 0, 0));
  });

  it('round-trips seed hex', () => {
    const hex = fixtures.targetSequences[1].seed;
    expect('0x' + seedToHex(parseSeedHex(hex))).toBe(hex.toLowerCase());
  });
});
