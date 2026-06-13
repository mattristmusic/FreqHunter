/*
    rngVersion 1 — FROZEN seed → target algorithm (shared web/plugin front-end).

    Byte-for-byte mirror of the canonical C++ in app/Source/GameLogic.h
    (splitmix64, SeededTargetSequence, targetForRound) and its TypeScript twin
    server/src/game/rngV1.ts. All three are pinned against the SAME fixtures
    (server/test/fixtures/rng-v1.json) so the client draw, the plugin draw, and
    the server recompute can never drift — this is what keeps gameplay
    synchronous across the browser build and the plugin.

    Never edit in place: a change to the seed → target behaviour is an
    rngVersion bump (add rng2.mjs + a new fixture file).
*/

export const RNG_VERSION = 1;

export const MIN_TARGET_HZ = 30.0;
export const MAX_TARGET_HZ = 18000.0;
export const DEDUP_OCTAVES = 1.0 / 3.0;

const MASK64 = (1n << 64n) - 1n;
const GOLDEN = 0x9e3779b97f4a7c15n; // zero-seed remap (never a degenerate stream)

/**
 * splitmix64 — sequential form, exactly as GameLogic.h: the state advances by
 * the golden-ratio increment on every call and the mixed value is returned.
 * BigInt so the 64-bit math is bit-exact with the C++ unsigned ops.
 */
export function splitmix64(state) {
  const next = (state + GOLDEN) & MASK64;
  let z = next;
  z = ((z ^ (z >> 30n)) * 0xbf58476d1ce4e5b9n) & MASK64;
  z = ((z ^ (z >> 27n)) * 0x94d049bb133111ebn) & MASK64;
  z = (z ^ (z >> 31n)) & MASK64;
  return { value: z, state: next };
}

function octaveDistance(aHz, bHz) {
  return Math.abs(Math.log2(aHz / bHz));
}

const DEFAULT_BOUNDS = { minHz: MIN_TARGET_HZ, maxHz: MAX_TARGET_HZ };

/**
 * The deterministic per-seed target stream — mirrors C++'s
 * SeededTargetSequence: one splitmix64 stream per seed, each round drawn
 * octave-uniform within bounds and redrawn (max 64 attempts) while closer than
 * 1/3 octave to the previous emitted target.
 */
export class SeededTargetSequence {
  #state;
  #previousHz = 0.0;
  #bounds;

  constructor(seed, bounds = DEFAULT_BOUNDS) {
    const masked = BigInt.asUintN(64, seed);
    this.#state = masked !== 0n ? masked : GOLDEN;
    this.#bounds = bounds;
  }

  /** 53-bit mantissa in [0, 1). */
  #nextUniform01() {
    const { value, state } = splitmix64(this.#state);
    this.#state = state;
    return Number(value >> 11n) * 2 ** -53;
  }

  next() {
    const minLog2 = Math.log2(this.#bounds.minHz);
    const maxLog2 = Math.log2(this.#bounds.maxHz);

    let freq = 0.0;
    for (let attempt = 0; attempt < 64; attempt++) {
      freq = 2 ** (minLog2 + this.#nextUniform01() * (maxLog2 - minLog2));
      if (this.#previousHz <= 0.0 || octaveDistance(freq, this.#previousHz) >= DEDUP_OCTAVES) {
        break;
      }
    }
    this.#previousHz = freq;
    return freq;
  }
}

/** A run's full target sequence, in order, from round 0. */
export function targetSequence(seed, numTargets, bounds = DEFAULT_BOUNDS) {
  const seq = new SeededTargetSequence(seed, bounds);
  return Array.from({ length: numTargets }, () => seq.next());
}

/** Random-access form: replays the stream to roundIndex (0-based). */
export function targetForRound(seed, roundIndex, bounds = DEFAULT_BOUNDS) {
  return targetSequence(seed, roundIndex + 1, bounds)[roundIndex];
}

/** A fresh 64-bit run seed (casual play). Ranked play takes the server's seed. */
export function makeRunSeed() {
  const hi = BigInt(Math.floor(Math.random() * 2 ** 32));
  const lo = BigInt(Math.floor(Math.random() * 2 ** 32));
  return BigInt.asUintN(64, (hi << 32n) | lo);
}

/** Parse a seed hex string ("0xDEADBEEF" or "deadbeef") to a 64-bit BigInt. */
export function parseSeedHex(hex) {
  const s = hex.startsWith('0x') || hex.startsWith('0X') ? hex.slice(2) : hex;
  if (!/^[0-9a-fA-F]{1,16}$/.test(s)) {
    throw new Error(`invalid seed hex: ${hex}`);
  }
  return BigInt.asUintN(64, BigInt('0x' + s));
}

/** Render a 64-bit seed as a fixed-width 16-char lowercase hex string. */
export function seedToHex(seed) {
  return BigInt.asUintN(64, seed).toString(16).padStart(16, '0');
}
