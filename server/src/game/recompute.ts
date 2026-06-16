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

/** The variable-length survival shape (token-gated, not part of the daily race). */
export const SURVIVAL_RUN_SHAPE = 'survival-v1';
/** Absurdity ceiling on a survival run length — bounds recompute work. */
export const SURVIVAL_MAX_GUESSES = 1000;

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

//==============================================================================
// survival-v1 — the ranked survival run (Game Over -> Leaderboard flow).
//
// The ranking metric is the in-game SCORE at GAME OVER (owner decision), so the
// recompute replays the exact in-game loop (scoringV1.survivalStep) from the
// server-verified start profile over the recorded guesses, and validates that
// the run ended in GAME OVER precisely at the last guess. Health is simulated
// only for that validity check — it never feeds the score.

export interface StartProfile {
  level: number;
  xpIntoLevel: number;
}

export interface SurvivalResult {
  runScore: number;
  finalProfile: StartProfile;
  guessCount: number;
  tiers: Tier[];
  flagged: boolean;
}

/** Thrown when a survival run is implausible / inconsistent — route maps to 400. */
export class RunRejected extends Error {
  constructor(public readonly reason: string) {
    super(reason);
    this.name = 'RunRejected';
  }
}

export function recomputeSurvival(
  seed: bigint,
  start: StartProfile,
  guesses: Guess[],
  rulesetVersion: number,
  rngVersion: number
): SurvivalResult {
  if (rngVersion !== rngV1.RNG_VERSION) throw new Error(`unknown rngVersion: ${rngVersion}`);
  if (rulesetVersion !== scoringV1.RULESET_VERSION)
    throw new Error(`unknown rulesetVersion: ${rulesetVersion}`);
  if (guesses.length === 0) throw new RunRejected('empty_run');
  if (guesses.length > SURVIVAL_MAX_GUESSES) throw new RunRejected('run_too_long');

  const startLevel = scoringV1.clampLevel(start.level);
  if (start.xpIntoLevel < 0 || start.xpIntoLevel >= scoringV1.xpThresholdForLevel(startLevel))
    throw new RunRejected('bad_start_profile');

  const sequence = new rngV1.SeededTargetSequence(seed);
  let state: scoringV1.SurvivalState = {
    level: startLevel,
    xpIntoLevel: start.xpIntoLevel,
    score: 0,
    streak: 0,
    health: scoringV1.HEALTH_MAX,
  };

  const tiers: Tier[] = [];
  for (let i = 0; i < guesses.length; i++) {
    const targetHz = sequence.next();
    const tier = scoringV1.tierForDistance(scoringV1.octaveDistance(guesses[i].hz, targetHz));
    tiers.push(tier);
    state = scoringV1.survivalStep(state, tier);

    const isLast = i === guesses.length - 1;
    if (state.health <= 0 && !isLast) throw new RunRejected('run_continued_past_game_over');
    if (state.health > 0 && isLast) throw new RunRejected('run_not_game_over');
  }

  return {
    runScore: state.score,
    finalProfile: { level: state.level, xpIntoLevel: state.xpIntoLevel },
    guessCount: guesses.length,
    tiers,
    flagged: exceedsConsecutivePerfects(tiers, CONSECUTIVE_PERFECT_FLAG_LIMIT),
  };
}
