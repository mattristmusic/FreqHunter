/*
    XP bank, streak/multiplier, and profile merge (shared web/plugin front-end).

    Mirrors the structs in app/Source/GameLogic.h:
      - Streak: any non-MISS counts, MISS resets, flat 1.5x from the arming round
      - XpBank: surplus rolls over; within-level XP floored at 0; level counter
        never decreases; clamp at level 20
      - merge(): lexicographic max on (level, xpIntoLevel), per-counter max on
        lifetime stats (app.md -> persistence)
*/

import { baseXpForTier, xpThresholdForLevel, MAX_LEVEL } from './scoring.mjs';

export const PROFILE_SCHEMA_VERSION = 1;

//==============================================================================
// Streak & multiplier

export class Streak {
  count = 0;

  update(tier) {
    if (tier === 'miss') this.count = 0;
    else this.count += 1;
  }

  get armed() {
    return this.count >= 3;
  }

  get multiplier() {
    return this.armed ? 1.5 : 1.0;
  }
}

/**
 * XP for a guess, given the streak state *after* update() for that guess (so the
 * arming round itself is multiplied). A MISS always resets first, so the
 * multiplier never applies to the −5. Mirrors GameLogic.h awardedXp().
 */
export function awardedXp(tier, streakAfterUpdate) {
  return Math.round(baseXpForTier(tier) * streakAfterUpdate.multiplier);
}

//==============================================================================
// XP bank

export class XpBank {
  level = 1;
  xpIntoLevel = 0;

  /** Returns true if one or more level-ups happened. */
  add(amount) {
    let levelled = false;
    this.xpIntoLevel = Math.max(0, this.xpIntoLevel + amount);

    while (this.level < MAX_LEVEL && this.xpIntoLevel >= xpThresholdForLevel(this.level)) {
      this.xpIntoLevel -= xpThresholdForLevel(this.level);
      this.level += 1;
      levelled = true;
    }

    if (this.level >= MAX_LEVEL) {
      // cap: the bar holds at (or below) full, no wrap
      this.xpIntoLevel = Math.min(this.xpIntoLevel, xpThresholdForLevel(MAX_LEVEL));
    }

    return levelled;
  }

  get progress() {
    return this.xpIntoLevel / xpThresholdForLevel(this.level);
  }
}

//==============================================================================
// Profile data, JSON (the app.md schema), and monotone merge

export function emptyProfile() {
  return {
    schemaVersion: PROFILE_SCHEMA_VERSION,
    level: 1,
    xpIntoLevel: 0,
    lifetime: {
      totalXpEarned: 0,
      roundsPlayed: 0,
      bestStreak: 0,
      tierCounts: { perfect: 0, good: 0, close: 0, miss: 0 },
    },
    updatedAtUtc: new Date().toISOString(),
  };
}

/** Lexicographic max on (level, xpIntoLevel); per-counter max on lifetime. */
export function mergeProfiles(a, b) {
  const out = structuredClone(a);

  if (b.level > a.level || (b.level === a.level && b.xpIntoLevel > a.xpIntoLevel)) {
    out.level = b.level;
    out.xpIntoLevel = b.xpIntoLevel;
  }

  const la = a.lifetime;
  const lb = b.lifetime;
  out.lifetime.totalXpEarned = Math.max(la.totalXpEarned, lb.totalXpEarned);
  out.lifetime.roundsPlayed = Math.max(la.roundsPlayed, lb.roundsPlayed);
  out.lifetime.bestStreak = Math.max(la.bestStreak, lb.bestStreak);
  for (const t of ['perfect', 'good', 'close', 'miss']) {
    out.lifetime.tierCounts[t] = Math.max(la.tierCounts[t], lb.tierCounts[t]);
  }
  return out;
}
