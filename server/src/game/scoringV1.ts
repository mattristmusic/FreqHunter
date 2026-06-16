/*
    rulesetVersion 1 — FROZEN scoring / curve math.

    Mirrors app/Source/GameLogic.h exactly:
      - octave-distance tiers (inclusive boundaries, tightest-first)
        — docs/specs/gameplay.md -> Scoring
      - level curves (XP wall, Q, gain) — docs/specs/golden-tables.md
      - Speed Run time-attack board scoring — docs/specs/gameplay.md ->
        Speed Run; docs/specs/server-database.md -> Ranking metric

    Per docs/specs/server-database.md -> "Versioning": never edited in place.
    A retune is a rulesetVersion bump — add scoringV2.ts, keep this callable.
*/

export const RULESET_VERSION = 1;

export type Tier = 'perfect' | 'good' | 'close' | 'miss';

/** Pitch-fair guess error: |log2(guess / target)| in octaves. */
export function octaveDistance(guessHz: number, targetHz: number): number {
  return Math.abs(Math.log2(guessHz / targetHz));
}

/** Inclusive boundaries, tightest-first: exactly 1/12 octave is PERFECT. */
export function tierForDistance(octaves: number): Tier {
  if (octaves <= 1.0 / 12.0) return 'perfect';
  if (octaves <= 1.0 / 3.0) return 'good';
  if (octaves <= 1.0) return 'close';
  return 'miss';
}

/** Canonical tier XP (the in-game economy values, MISS = -5). */
export function baseXpForTier(t: Tier): number {
  switch (t) {
    case 'perfect': return 100;
    case 'good': return 50;
    case 'close': return 10;
    case 'miss': return -5;
  }
}

/**
 * Board tier points: the canonical XP values with MISS worth 0 — the board
 * never goes negative (server-database.md -> Ranking metric).
 */
export function boardTierPoints(t: Tier): number {
  return t === 'miss' ? 0 : baseXpForTier(t);
}

//==============================================================================
// Level curves (golden-tables.md, ruleset v1)

export const MAX_LEVEL = 20;
const XP_LEVEL_1 = 150.0;
const XP_LEVEL_20 = 2500.0;
const Q_LEVEL_1 = 0.5;
const Q_LEVEL_20 = 5.0;
const GAIN_DB_LEVEL_1 = 18.0;
const GAIN_DB_LEVEL_20 = 0.5;

export function clampLevel(level: number): number {
  return Math.min(Math.max(Math.trunc(level), 1), MAX_LEVEL);
}

/** threshold(L) = 150 × r^(L−1), r = (2500/150)^(1/19), rounded to whole XP. */
export function xpThresholdForLevel(level: number): number {
  const ratio = (XP_LEVEL_20 / XP_LEVEL_1) ** (1.0 / 19.0);
  return Math.round(XP_LEVEL_1 * ratio ** (clampLevel(level) - 1));
}

export function qForLevel(level: number): number {
  const t = (clampLevel(level) - 1) / 19.0;
  return Q_LEVEL_1 + t * (Q_LEVEL_20 - Q_LEVEL_1);
}

export function gainDbForLevel(level: number): number {
  const t = (clampLevel(level) - 1) / 19.0;
  return GAIN_DB_LEVEL_1 + t * (GAIN_DB_LEVEL_20 - GAIN_DB_LEVEL_1);
}

/** ×1 at level 1 → ×2 at level 20, linear (server-database.md run score). */
export function levelWeight(level: number): number {
  return 1.0 + (clampLevel(level) - 1) / 19.0;
}

//==============================================================================
// Speed Run time-attack scoring (gameplay.md -> Speed Run; board points only,
// never feeds the XP bank; NO streak multiplier in this format)

export const SPEED_RUN_TARGETS = 10;
export const SPEED_BONUS_MAX = 0.5; // +50% at the plausibility floor
export const SPEED_BONUS_FLOOR_MS = 1500.0; // server min-plausible commit
export const SPEED_BONUS_ZERO_MS = 10000.0; // slow-but-accurate pays base

/**
 * level(i) = 1 + round((i−1) × 19 / (N−1)), 1-indexed — an even sweep of the
 * locked 20-level curve, always ending on L20. At N = 10 that plays levels
 * 1 · 3 · 5 · 7 · 9 · 12 · 14 · 16 · 18 · 20.
 */
export function speedRunLevelForTarget(
  targetIndex: number,
  numTargets: number = SPEED_RUN_TARGETS
): number {
  return 1 + Math.round(((targetIndex - 1) * 19.0) / (numTargets - 1));
}

/** Accuracy-gated: a MISS pays nothing regardless of speed. */
export function speedBonus(t: Tier, tCommitMs: number): number {
  if (t === 'miss') return 0.0;
  const x =
    (SPEED_BONUS_ZERO_MS - tCommitMs) / (SPEED_BONUS_ZERO_MS - SPEED_BONUS_FLOOR_MS);
  return SPEED_BONUS_MAX * Math.min(Math.max(x, 0.0), 1.0);
}

export function speedRunTargetScore(t: Tier, level: number, tCommitMs: number): number {
  return boardTierPoints(t) * levelWeight(level) * (1.0 + speedBonus(t, tCommitMs));
}

//==============================================================================
// Survival in-game economy (gameplay.md -> Health / survival bar; the values
// the free build plays with — web/index.html). Formalised here so the server
// can replay a survival run; mirrors the inline game and GameLogic.h exactly.
// These are the same locked tier XP (100/50/10/-5) the in-game loop banks as
// the player's SCORE (the survival ranking metric), plus the health/streak
// layer. Health is never the ranking metric — the server simulates it only to
// validate where a run legitimately ends (server-database.md -> survival-v1).

export const HEALTH_MAX = 100;
/** A streak of >= this many non-MISS tiers arms the XP/score multiplier. */
export const STREAK_ARM = 3;
export const STREAK_MULT = 1.5;

/** Distance-scaled damage, quantised to tier: PERFECT/GOOD safe, CLOSE chips, MISS hits. */
export function tierDamage(t: Tier): number {
  switch (t) {
    case 'perfect': return 0;
    case 'good': return 0;
    case 'close': return 10;
    case 'miss': return 34;
  }
}

/**
 * One survival guess applied to the running state, mirroring
 * web/index.html commitGuess() exactly (including ordering): score/xp gain with
 * the streak multiplier, then health damage, then a level-up that refills
 * health (which can rescue a lethal chip), then the GAME OVER test.
 *
 * `gameOver` is true once health has hit zero with no level-up rescue.
 */
export interface SurvivalState {
  level: number;
  xpIntoLevel: number;
  score: number;
  streak: number;
  health: number;
}

export function survivalStep(state: SurvivalState, tier: Tier): SurvivalState {
  let { level, xpIntoLevel: xp, score, streak, health } = state;

  // streak: any non-MISS extends it; a MISS resets to zero
  if (tier !== 'miss') streak += 1;
  else streak = 0;
  const mult = streak >= STREAK_ARM ? STREAK_MULT : 1.0;

  let gained = baseXpForTier(tier);
  if (gained > 0) gained = Math.round(gained * mult);
  xp = Math.max(0, xp + gained);
  score = Math.max(0, score + gained);

  // health damage (orthogonal to XP) — applied before the level-up refill
  health = Math.max(0, health - tierDamage(tier));

  // level-up refills health to full (the only heal; can save a lethal chip)
  if (xp >= xpThresholdForLevel(level)) {
    if (level < MAX_LEVEL) {
      xp -= xpThresholdForLevel(level); // surplus carries
      level += 1;
    } else {
      xp = xpThresholdForLevel(level); // top of the ladder: park XP at the wall
    }
    health = HEALTH_MAX;
  }

  return { level, xpIntoLevel: xp, score, streak, health };
}
