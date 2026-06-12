#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

/*
    Pure game logic — the spec'd formulas with no JUCE (or any other)
    dependency, so the unit tests (Tests/GameLogicTests.cpp) pin the exact
    code the plugin runs against docs/specs/golden-tables.md.

    Canonical owners:
      scoring tiers / XP economy . docs/specs/gameplay.md
      target RNG / level mapping . docs/specs/dsp.md
      profile merge .............. docs/specs/app.md
*/
namespace freqhunter
{

//==============================================================================
// Scoring (gameplay.md -> scoring; boundaries inclusive, tightest-first)

enum class Tier { perfect = 0, good = 1, close = 2, miss = 3 };

inline double octaveDistance (double guessHz, double targetHz)
{
    return std::abs (std::log2 (guessHz / targetHz));
}

inline Tier tierForDistance (double octaves)
{
    if (octaves <= 1.0 / 12.0) return Tier::perfect;
    if (octaves <= 1.0 / 3.0)  return Tier::good;
    if (octaves <= 1.0)        return Tier::close;
    return Tier::miss;
}

inline int baseXpForTier (Tier t)
{
    switch (t)
    {
        case Tier::perfect: return 100;
        case Tier::good:    return 50;
        case Tier::close:   return 10;
        case Tier::miss:    return -5;
    }
    return 0;
}

//==============================================================================
// Streak & multiplier (gameplay.md -> streak: any non-MISS counts, MISS
// resets, flat 1.5x from the arming round onward)

struct Streak
{
    int count = 0;

    void update (Tier t)
    {
        if (t == Tier::miss)
            count = 0;
        else
            ++count;
    }

    bool armed() const            { return count >= 3; }
    float multiplier() const      { return armed() ? 1.5f : 1.0f; }
};

// XP for a guess, given the streak state *after* update() for that guess
// (so the arming round itself is multiplied). A MISS always resets first,
// so the multiplier never applies to the -5.
inline int awardedXp (Tier t, const Streak& streakAfterUpdate)
{
    return (int) std::lround (baseXpForTier (t) * streakAfterUpdate.multiplier());
}

//==============================================================================
// Level curves (gameplay.md -> XP economy; dsp.md -> level mapping)

constexpr int    kMaxLevel      = 20;
constexpr double kXpLevel1      = 150.0;
constexpr double kXpLevel20     = 2500.0;
constexpr float  kQLevel1       = 0.5f;    // wide  (locked ascending Q)
constexpr float  kQLevel20      = 5.0f;    // narrow
constexpr float  kGainDbLevel1  = 18.0f;
constexpr float  kGainDbLevel20 = 0.5f;

inline int clampLevel (int level)
{
    return std::clamp (level, 1, kMaxLevel);
}

// threshold(L) = 150 x r^(L-1), r = (2500/150)^(1/19), rounded to whole XP
inline int xpThresholdForLevel (int level)
{
    const double ratio = std::pow (kXpLevel20 / kXpLevel1, 1.0 / 19.0);
    return (int) std::lround (kXpLevel1 * std::pow (ratio, clampLevel (level) - 1));
}

inline float qForLevel (int level)
{
    const float t = (float) (clampLevel (level) - 1) / 19.0f;
    return kQLevel1 + t * (kQLevel20 - kQLevel1);
}

inline float gainDbForLevel (int level)
{
    const float t = (float) (clampLevel (level) - 1) / 19.0f;
    return kGainDbLevel1 + t * (kGainDbLevel20 - kGainDbLevel1);
}

//==============================================================================
// XP bank (gameplay.md: surplus rolls over; within-level XP floored at 0;
// the level counter never decreases; clamp at level 20)

struct XpBank
{
    int level = 1;
    int xpIntoLevel = 0;

    // Returns true if one or more level-ups happened.
    bool add (int amount)
    {
        bool levelled = false;
        xpIntoLevel = std::max (0, xpIntoLevel + amount);

        while (level < kMaxLevel && xpIntoLevel >= xpThresholdForLevel (level))
        {
            xpIntoLevel -= xpThresholdForLevel (level);
            ++level;
            levelled = true;
        }

        if (level >= kMaxLevel)   // cap: the bar holds at (or below) full, no wrap
            xpIntoLevel = std::min (xpIntoLevel, xpThresholdForLevel (kMaxLevel));

        return levelled;
    }

    float progress() const
    {
        return (float) xpIntoLevel / (float) xpThresholdForLevel (level);
    }
};

//==============================================================================
// Target RNG (dsp.md, locked: octave-uniform over 30 Hz-18 kHz; redraw
// anything closer than 1/3 octave to the previous target — exactly 1/3
// octave away is allowed). `uniform01` supplies the randoms so tests can
// drive the draw deterministically.

constexpr double kMinTargetHz  = 30.0;
constexpr double kMaxTargetHz  = 18000.0;
constexpr double kDeDupOctaves = 1.0 / 3.0;

template <typename UniformFn>
double drawTarget (UniformFn&& uniform01, double previousTargetHz)
{
    const double minLog2 = std::log2 (kMinTargetHz);
    const double maxLog2 = std::log2 (kMaxTargetHz);

    double freq = 0.0;
    for (int attempt = 0; attempt < 64; ++attempt)   // bounded redraw, never spins
    {
        freq = std::exp2 (minLog2 + uniform01() * (maxLog2 - minLog2));
        if (previousTargetHz <= 0.0
            || octaveDistance (freq, previousTargetHz) >= kDeDupOctaves)
            break;
    }
    return freq;
}

//==============================================================================
// Profile data & merge (app.md -> persistence, locked: lexicographic max on
// (level, xpIntoLevel); per-counter max on lifetime stats. Every field is
// monotone, so merge is commutative and racing instances converge.)

constexpr int kProfileSchemaVersion = 1;

struct LifetimeStats
{
    std::int64_t totalXpEarned = 0;
    std::int64_t roundsPlayed  = 0;
    int          bestStreak    = 0;
    std::int64_t tierCounts[4] = { 0, 0, 0, 0 };   // indexed by (int) Tier
};

struct ProfileData
{
    int schemaVersion = kProfileSchemaVersion;
    XpBank bank;
    LifetimeStats lifetime;
};

inline ProfileData merge (const ProfileData& a, const ProfileData& b)
{
    ProfileData out = a;

    if (b.bank.level > a.bank.level
        || (b.bank.level == a.bank.level && b.bank.xpIntoLevel > a.bank.xpIntoLevel))
        out.bank = b.bank;

    out.lifetime.totalXpEarned = std::max (a.lifetime.totalXpEarned, b.lifetime.totalXpEarned);
    out.lifetime.roundsPlayed  = std::max (a.lifetime.roundsPlayed,  b.lifetime.roundsPlayed);
    out.lifetime.bestStreak    = std::max (a.lifetime.bestStreak,    b.lifetime.bestStreak);
    for (int i = 0; i < 4; ++i)
        out.lifetime.tierCounts[i] = std::max (a.lifetime.tierCounts[i], b.lifetime.tierCounts[i]);

    return out;
}

} // namespace freqhunter
