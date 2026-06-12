/*
    rngVersion 1 — FROZEN seed → target algorithm.

    Direct TypeScript port of the canonical C++ in
    prototype/Phase 4 Spec Alignment/Source/GameLogic.h (splitmix64,
    SeededTargetSequence, targetForRound). Pinned against
    server/test/fixtures/rng-v1.json, which is generated from that C++.

    Per docs/specs/server-database.md -> "Versioning — never silently rescore
    old runs": this module is NEVER edited in place. Any change to the
    seed -> target behaviour is an rngVersion bump — add rngV2.ts (and a new
    fixture file) and keep this one callable forever.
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
 */
export function splitmix64(state: bigint): { value: bigint; state: bigint } {
  const next = (state + GOLDEN) & MASK64;
  let z = next;
  z = ((z ^ (z >> 30n)) * 0xbf58476d1ce4e5b9n) & MASK64;
  z = ((z ^ (z >> 27n)) * 0x94d049bb133111ebn) & MASK64;
  z = (z ^ (z >> 31n)) & MASK64;
  return { value: z, state: next };
}

function octaveDistance(aHz: number, bHz: number): number {
  return Math.abs(Math.log2(aHz / bHz));
}

export interface TargetBounds {
  minHz: number;
  maxHz: number;
}

const DEFAULT_BOUNDS: TargetBounds = { minHz: MIN_TARGET_HZ, maxHz: MAX_TARGET_HZ };

/**
 * The deterministic per-seed target stream — mirrors C++'s
 * SeededTargetSequence: one splitmix64 stream per seed, each round drawn
 * octave-uniform within bounds and redrawn (max 64 attempts) while closer than
 * 1/3 octave to the previous emitted target.
 */
export class SeededTargetSequence {
  private state: bigint;
  private previousHz = 0.0;
  private readonly bounds: TargetBounds;

  constructor(seed: bigint, bounds: TargetBounds = DEFAULT_BOUNDS) {
    const masked = seed & MASK64;
    this.state = masked !== 0n ? masked : GOLDEN;
    this.bounds = bounds;
  }

  /** 53-bit mantissa in [0, 1). */
  private nextUniform01(): number {
    const { value, state } = splitmix64(this.state);
    this.state = state;
    return Number(value >> 11n) * 2 ** -53;
  }

  next(): number {
    const minLog2 = Math.log2(this.bounds.minHz);
    const maxLog2 = Math.log2(this.bounds.maxHz);

    let freq = 0.0;
    for (let attempt = 0; attempt < 64; attempt++) {
      freq = 2 ** (minLog2 + this.nextUniform01() * (maxLog2 - minLog2));
      if (this.previousHz <= 0.0 || octaveDistance(freq, this.previousHz) >= DEDUP_OCTAVES) {
        break;
      }
    }
    this.previousHz = freq;
    return freq;
  }
}

/** A run's full target sequence, in order, from round 0. */
export function targetSequence(
  seed: bigint,
  numTargets: number,
  bounds: TargetBounds = DEFAULT_BOUNDS
): number[] {
  const seq = new SeededTargetSequence(seed, bounds);
  return Array.from({ length: numTargets }, () => seq.next());
}

/** Random-access form: replays the stream to roundIndex (0-based). */
export function targetForRound(
  seed: bigint,
  roundIndex: number,
  bounds: TargetBounds = DEFAULT_BOUNDS
): number {
  return targetSequence(seed, roundIndex + 1, bounds)[roundIndex];
}

/** Parse a seed hex string ("0xDEADBEEF" or "deadbeef") to a 64-bit BigInt. */
export function parseSeedHex(hex: string): bigint {
  const s = hex.startsWith('0x') || hex.startsWith('0X') ? hex.slice(2) : hex;
  if (!/^[0-9a-fA-F]{1,16}$/.test(s)) {
    throw new Error(`invalid seed hex: ${hex}`);
  }
  return BigInt('0x' + s) & MASK64;
}

/** Render a 64-bit seed as a fixed-width 16-char lowercase hex string. */
export function seedToHex(seed: bigint): string {
  return (seed & MASK64).toString(16).padStart(16, '0');
}
