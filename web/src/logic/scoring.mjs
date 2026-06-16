/*
    rulesetVersion 1 — FROZEN scoring / curve math (shared web/plugin front-end).

    Mirrors app/Source/GameLogic.h exactly (and its TypeScript twin
    server/src/game/scoringV1.ts):
      - octave-distance tiers (inclusive boundaries, tightest-first)
        — docs/specs/gameplay.md -> Scoring
      - level curves (XP wall, Q, gain) — docs/specs/golden-tables.md
      - Speed Run time-attack board scoring — docs/specs/gameplay.md -> Speed Run

    Never edited in place: a retune is a rulesetVersion bump.
*/

export const RULESET_VERSION = 1;

/** Pitch-fair guess error: |log2(guess / target)| in octaves. */
export function octaveDistance(guessHz, targetHz) {
  return Math.abs(Math.log2(guessHz / targetHz));
}

/** Inclusive boundaries, tightest-first: exactly 1/12 octave is PERFECT. */
export function tierForDistance(octaves) {
  if (octaves <= 1.0 / 12.0) return 'perfect';
  if (octaves <= 1.0 / 3.0) return 'good';
  if (octaves <= 1.0) return 'close';
  return 'miss';
}

/** Canonical tier XP (the in-game economy values, MISS = -5). */
export function baseXpForTier(t) {
  switch (t) {
    case 'perfect': return 100;
    case 'good': return 50;
    case 'close': return 10;
    case 'miss': return -5;
  }
  return 0;
}

/**
 * Board tier points: the canonical XP values with MISS worth 0 — the board
 * never goes negative (server-database.md -> Ranking metric).
 */
export function boardTierPoints(t) {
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

export function clampLevel(level) {
  return Math.min(Math.max(Math.trunc(level), 1), MAX_LEVEL);
}

/** threshold(L) = 150 × r^(L−1), r = (2500/150)^(1/19), rounded to whole XP. */
export function xpThresholdForLevel(level) {
  const ratio = (XP_LEVEL_20 / XP_LEVEL_1) ** (1.0 / 19.0);
  return Math.round(XP_LEVEL_1 * ratio ** (clampLevel(level) - 1));
}

export function qForLevel(level) {
  const t = (clampLevel(level) - 1) / 19.0;
  return Q_LEVEL_1 + t * (Q_LEVEL_20 - Q_LEVEL_1);
}

export function gainDbForLevel(level) {
  const t = (clampLevel(level) - 1) / 19.0;
  return GAIN_DB_LEVEL_1 + t * (GAIN_DB_LEVEL_20 - GAIN_DB_LEVEL_1);
}

/** ×1 at level 1 → ×2 at level 20, linear (server-database.md run score). */
export function levelWeight(level) {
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
 * locked 20-level curve, always ending on L20.
 */
export function speedRunLevelForTarget(targetIndex, numTargets = SPEED_RUN_TARGETS) {
  return 1 + Math.round(((targetIndex - 1) * 19.0) / (numTargets - 1));
}

/** Accuracy-gated: a MISS pays nothing regardless of speed. */
export function speedBonus(t, tCommitMs) {
  if (t === 'miss') return 0.0;
  const x = (SPEED_BONUS_ZERO_MS - tCommitMs) / (SPEED_BONUS_ZERO_MS - SPEED_BONUS_FLOOR_MS);
  return SPEED_BONUS_MAX * Math.min(Math.max(x, 0.0), 1.0);
}

export function speedRunTargetScore(t, level, tCommitMs) {
  return boardTierPoints(t) * levelWeight(level) * (1.0 + speedBonus(t, tCommitMs));
}

//==============================================================================
// Survival in-game economy (gameplay.md -> Health / survival bar). The same
// locked tier XP the in-game loop banks as SCORE (the survival ranking metric),
// plus the health/streak layer. Mirrors GameLogic.h (SurvivalRun) and the
// server (scoringV1.survivalStep); pinned by server/test/fixtures/survival-v1.json.

export const HEALTH_MAX = 100;
export const STREAK_ARM = 3;
export const STREAK_MULT = 1.5;

/** Distance-scaled damage, quantised to tier: PERFECT/GOOD safe, CLOSE chips, MISS hits. */
export function tierDamage(t) {
  switch (t) {
    case 'perfect': return 0;
    case 'good': return 0;
    case 'close': return 10;
    case 'miss': return 34;
  }
  return 0;
}

/**
 * One survival guess applied to the running state, mirroring web/index.html
 * commitGuess() exactly (ordering included): score/xp gain with the streak
 * multiplier, then health damage, then a level-up that refills health (can
 * rescue a lethal chip), then the GAME OVER test. State is { level, xpIntoLevel,
 * score, streak, health }.
 */
export function survivalStep(state, tier) {
  let { level, xpIntoLevel: xp, score, streak, health } = state;

  if (tier !== 'miss') streak += 1;
  else streak = 0;
  const mult = streak >= STREAK_ARM ? STREAK_MULT : 1.0;

  let gained = baseXpForTier(tier);
  if (gained > 0) gained = Math.round(gained * mult);
  xp = Math.max(0, xp + gained);
  score = Math.max(0, score + gained);

  health = Math.max(0, health - tierDamage(tier));

  if (xp >= xpThresholdForLevel(level)) {
    if (level < MAX_LEVEL) {
      xp -= xpThresholdForLevel(level);
      level += 1;
    } else {
      xp = xpThresholdForLevel(level);
    }
    health = HEALTH_MAX;
  }

  return { level, xpIntoLevel: xp, score, streak, health };
}
