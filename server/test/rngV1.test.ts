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
  SeededTargetSequence,
  parseSeedHex,
  seedToHex,
  splitmix64,
  targetForRound,
  targetSequence,
} from '../src/game/rngV1.js';
import fixtures from './fixtures/rng-v1.json';

const octaves = (a: number, b: number) => Math.abs(Math.log2(a / b));

describe('rngVersion 1 fixture parity', () => {
  it('reproduces the pinned splitmix64 streams bit-exactly', () => {
    for (const stream of fixtures.splitmix64Streams) {
      let state = parseSeedHex(stream.initialState);
      for (const expected of stream.outputs) {
        const r = splitmix64(state);
        state = r.state;
        expect(r.value.toString()).toBe(expected);
      }
    }
  });

  it('reproduces all pinned 10-round target sequences (incl. the zero-seed remap)', () => {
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

  it('is deterministic per seed, and targetForRound matches the walked stream', () => {
    const a = targetSequence(seed, 50);
    const b = targetSequence(seed, 50);
    expect(a).toEqual(b);
    expect(targetForRound(seed, 17)).toBe(a[17]);
  });

  it('stays in bounds and respects the 1/3-octave de-dup over a long stream', () => {
    const seq = new SeededTargetSequence(seed);
    let prev = 0;
    for (let round = 0; round < 2000; round++) {
      const f = seq.next();
      expect(f).toBeGreaterThanOrEqual(MIN_TARGET_HZ);
      expect(f).toBeLessThanOrEqual(MAX_TARGET_HZ);
      if (prev > 0) expect(octaves(f, prev)).toBeGreaterThanOrEqual(DEDUP_OCTAVES - 1e-12);
      prev = f;
    }
  });

  it('diverges across seeds, and seed 0 equals the golden-constant seed', () => {
    expect(targetSequence(seed, 1)[0]).not.toBe(targetSequence(seed + 1n, 1)[0]);
    expect(targetSequence(0n, 5)).toEqual(targetSequence(0x9e3779b97f4a7c15n, 5));
  });

  it('round-trips seed hex', () => {
    const hex = fixtures.targetSequences[1].seed;
    expect('0x' + seedToHex(parseSeedHex(hex))).toBe(hex.toLowerCase());
  });
});
