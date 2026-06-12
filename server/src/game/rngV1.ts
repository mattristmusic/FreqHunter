/*
    rngVersion 1 — FROZEN seed → target algorithm.

    Direct TypeScript port of the canonical C++ in
    prototype/Phase 4 Spec Alignment/Source/GameLogic.h (splitMix64,
    seededUniform01, drawTarget/drawTargetSeeded). Pinned bit-for-bit against
    server/test/fixtures/rng-v1.json.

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

/** SplitMix64 — 64-bit avalanche mix, exactly as GameLogic.h's splitMix64. */
export function splitMix64(x: bigint): bigint {
  x = (x + 0x9e3779b97f4a7c15n) & MASK64;
  x = ((x ^ (x >> 30n)) * 0xbf58476d1ce4e5b9n) & MASK64;
  x = ((x ^ (x >> 27n)) * 0x94d049bb133111ebn) & MASK64;
  return (x ^ (x >> 31n)) & MASK64;
}

/**
 * Uniform [0, 1) from (seed, roundIndex, attempt) — counter-based, so any
 * round is reproducible without replaying the stream. Top 53 bits feed the
 * double mantissa: exact in IEEE-754, identical to the C++.
 */
export function seededUniform01(
  seed: bigint,
  roundIndex: bigint | number,
  attempt: bigint | number
): number {
  let h = splitMix64(seed & MASK64);
  h = splitMix64(h ^ (BigInt(roundIndex) & MASK64));
  h = splitMix64(h ^ (BigInt(attempt) & MASK64));
  return Number(h >> 11n) * 2 ** -53;
}

const LOG2 = Math.log2;

/** |log2(a/b)| — duplicated from scoringV1 to keep this module self-frozen. */
function octaveDistance(aHz: number, bHz: number): number {
  return Math.abs(LOG2(aHz / bHz));
}

/**
 * One round's target draw: octave-uniform over [30 Hz, 18 kHz], redrawing
 * anything closer than 1/3 octave to the previous target (exactly 1/3 away is
 * allowed). Bounded at 64 attempts — the last draw stands (never spins).
 */
export function drawTargetSeeded(
  seed: bigint,
  roundIndex: number,
  previousTargetHz: number
): number {
  const minLog2 = LOG2(MIN_TARGET_HZ);
  const maxLog2 = LOG2(MAX_TARGET_HZ);

  let freq = 0.0;
  for (let attempt = 0; attempt < 64; attempt++) {
    const u = seededUniform01(seed, roundIndex, attempt);
    freq = 2 ** (minLog2 + u * (maxLog2 - minLog2));
    if (previousTargetHz <= 0.0 || octaveDistance(freq, previousTargetHz) >= DEDUP_OCTAVES) {
      break;
    }
  }
  return freq;
}

/**
 * A run's full target sequence: chain from round 0 with previous = 0, each
 * accepted target becoming `previous` for the next round.
 */
export function targetSequence(seed: bigint, numTargets: number): number[] {
  const targets: number[] = [];
  let previous = 0.0;
  for (let round = 0; round < numTargets; round++) {
    const t = drawTargetSeeded(seed, round, previous);
    targets.push(t);
    previous = t;
  }
  return targets;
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
