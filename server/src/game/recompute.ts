/*
    Server-side run recompute — the anti-cheat core
    (docs/specs/server-database.md -> Anti-cheat / Scoring replay).

    The submission IS the replay: given (seed, guesses) the server recomputes
    the target sequence with the declared rngVersion's frozen module and scores
    with the declared rulesetVersion's frozen path. The client's idea of its
    score is never trusted (and never even transmitted).

    This module is pure (no I/O) so it is testable without a database and
    portable across rng/ruleset versions: dispatch on version happens here.
*/

import * as rngV1 from './rngV1.js';
import * as scoringV1 from './scoringV1.js';
import type { Tier } from './scoringV1.js';

export interface Guess {
  hz: number;
  tCommitMs: number;
}

export interface PerTargetResult {
  index: number; // 1-based target index
  level: number;
  targetHz: number;
  guessHz: number;
  tCommitMs: number;
  octaveDistance: number;
  tier: Tier;
  speedBonus: number;
  score: number;
}

export interface RecomputeResult {
  runScore: number;
  perTarget: PerTargetResult[];
  flagged: boolean;
}

/** Run shapes the server knows how to recompute. v1: the daily time-attack. */
export const RUN_SHAPES: Record<string, { numTargets: number }> = {
  'timeattack-10': { numTargets: 10 },
};

export const KNOWN_RULESET_VERSIONS = [scoringV1.RULESET_VERSION];
export const KNOWN_RNG_VERSIONS = [rngV1.RNG_VERSION];

/**
 * Plausibility flag (server-database.md -> Submission integrity): more than
 * `limit` consecutive PERFECTs marks the run for review — flag, don't reject.
 * Generic over run length (impossible at N = 10, but the recompute path is
 * shape-agnostic and longer shapes will come).
 */
export function exceedsConsecutivePerfects(tiers: Tier[], limit: number): boolean {
  let run = 0;
  for (const t of tiers) {
    run = t === 'perfect' ? run + 1 : 0;
    if (run > limit) return true;
  }
  return false;
}

export const CONSECUTIVE_PERFECT_FLAG_LIMIT = 20;

/**
 * Recompute a run server-side. Caller has already validated shape, versions,
 * guess count and per-guess bounds; the seed is the SERVER's seed for the day
 * (a client-supplied seed is never trusted).
 *
 * v1 dispatch is trivial (one rng version, one ruleset); the signature keeps
 * the versions explicit so v2 modules slot in beside — never instead of — v1.
 */
export function recomputeRun(
  seed: bigint,
  guesses: Guess[],
  runShape: string,
  rulesetVersion: number,
  rngVersion: number
): RecomputeResult {
  if (rngVersion !== rngV1.RNG_VERSION) {
    throw new Error(`unknown rngVersion: ${rngVersion}`);
  }
  if (rulesetVersion !== scoringV1.RULESET_VERSION) {
    throw new Error(`unknown rulesetVersion: ${rulesetVersion}`);
  }
  const shape = RUN_SHAPES[runShape];
  if (shape == null) {
    throw new Error(`unknown runShape: ${runShape}`);
  }
  if (guesses.length !== shape.numTargets) {
    throw new Error(
      `guess count ${guesses.length} does not match ${runShape} (${shape.numTargets})`
    );
  }

  const targets = rngV1.targetSequence(seed, shape.numTargets);

  const perTarget: PerTargetResult[] = targets.map((targetHz, i) => {
    const index = i + 1;
    const level = scoringV1.speedRunLevelForTarget(index, shape.numTargets);
    const { hz, tCommitMs } = guesses[i];
    const dist = scoringV1.octaveDistance(hz, targetHz);
    const tier = scoringV1.tierForDistance(dist);
    const bonus = scoringV1.speedBonus(tier, tCommitMs);
    const score = scoringV1.speedRunTargetScore(tier, level, tCommitMs);
    return {
      index,
      level,
      targetHz,
      guessHz: hz,
      tCommitMs,
      octaveDistance: dist,
      tier,
      speedBonus: bonus,
      score,
    };
  });

  const runScore = perTarget.reduce((sum, t) => sum + t.score, 0);
  const flagged = exceedsConsecutivePerfects(
    perTarget.map((t) => t.tier),
    CONSECUTIVE_PERFECT_FLAG_LIMIT
  );

  return { runScore, perTarget, flagged };
}
