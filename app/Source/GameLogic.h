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
// Target RNG (dsp.md, locked: octave-uniform over 60 Hz-14 kHz; redraw
// anything closer than 1/3 octave to the previous target — exactly 1/3
// octave away is allowed). `uniform01` supplies the randoms so tests can
// drive the draw deterministically.

constexpr double kMinTargetHz  = 60.0;
constexpr double kMaxTargetHz  = 14000.0;
constexpr double kDeDupOctaves = 1.0 / 3.0;

template <typename UniformFn>
double drawTarget (UniformFn&& uniform01, double previousTargetHz,
                   double minHz = kMinTargetHz, double maxHz = kMaxTargetHz)
{
    const double minLog2 = std::log2 (minHz);
    const double maxLog2 = std::log2 (maxHz);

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
// Seeded target draw (app.md -> game<->dsp control contract: "game logic owns
// the seed and the draw. The RNG is a pure function `(seed, roundIndex, bounds)
// -> targetHz` in DSP-Core code, so the same code can run server-side for ranked
// recompute"). This wraps the locked draw above (octave-uniform + 1/3-octave
// consecutive de-dup) with a deterministic, content-blind PRNG so a ranked round
// is fully reproducible from its seed alone — the leaderboard anti-cheat
// prerequisite (dsp.md -> cross-spec conflict; ranked = pink-noise only).
//
// The de-dup chains round-to-round (each target stays >= 1/3 octave from the
// *previous emitted* target), so the stream is generated in order:
// SeededTargetSequence carries the PRNG state + previous target (O(1)/round, the
// live client path). targetForRound() replays the sequence to an index for
// random-access recompute. Both share one code path so client and server can't
// drift apart.

struct TargetBounds
{
    double minHz = kMinTargetHz;
    double maxHz = kMaxTargetHz;
};

// splitmix64 — a small, portable, well-distributed 64-bit mixer. Fixed-width
// unsigned ops only, so it produces the same stream bit-for-bit on every
// platform/compiler (client and server must agree exactly).
inline std::uint64_t splitmix64 (std::uint64_t& state)
{
    std::uint64_t z = (state += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

class SeededTargetSequence
{
public:
    explicit SeededTargetSequence (std::uint64_t seed, TargetBounds b = {})
        : state (seed != 0 ? seed : 0x9E3779B97F4A7C15ull), bounds (b) {}

    // The next round's target: octave-uniform within bounds, kept >= 1/3 octave
    // from the previous draw (drawTarget's locked redraw rule).
    double next()
    {
        const double freq = drawTarget ([this] { return nextUniform01(); },
                                        previousHz, bounds.minHz, bounds.maxHz);
        previousHz = freq;
        ++index;
        return freq;
    }

    std::uint64_t roundsDrawn() const { return index; }

private:
    // 53-bit mantissa in [0, 1).
    double nextUniform01()
    {
        return (double) (splitmix64 (state) >> 11) * (1.0 / 9007199254740992.0);
    }

    std::uint64_t state;
    TargetBounds  bounds;
    double        previousHz = 0.0;
    std::uint64_t index = 0;
};

// Random-access form matching the app.md signature `(seed, roundIndex, bounds)
// -> targetHz`. Replays the deterministic sequence to `roundIndex` (0-based) and
// returns that round's target. O(roundIndex); server recompute that walks a run
// in order should prefer SeededTargetSequence (O(1) per round) — this is the
// convenience/verification entry point.
inline double targetForRound (std::uint64_t seed, std::uint64_t roundIndex,
                              TargetBounds bounds = {})
{
    SeededTargetSequence seq (seed, bounds);
    double freq = 0.0;
    for (std::uint64_t i = 0; i <= roundIndex; ++i)
        freq = seq.next();
    return freq;
}

//==============================================================================
// Speed Run time-attack scoring (gameplay.md -> speed run; provisional baseline,
// tune before the board ships). Board points only — never feeds the XP bank,
// and the v1 streak multiplier does NOT apply in-format (the speed bonus is its
// replacement there). Mirrored by the server recompute (server/), pinned by the
// shared fixtures in server/test/fixtures/rng-v1.json.

constexpr int    kSpeedRunTargets   = 10;
constexpr double kSpeedBonusMax     = 0.5;       // +50% at the plausibility floor
constexpr double kSpeedBonusFloorMs = 1500.0;    // server min-plausible commit
constexpr double kSpeedBonusZeroMs  = 10000.0;   // slow-but-accurate pays base

// level(i) = 1 + round((i-1) x 19 / (N-1)), 1-indexed: an even sweep of the
// locked 20-level curve, always ending on L20.
inline int speedRunLevelForTarget (int targetIndex, int numTargets = kSpeedRunTargets)
{
    return 1 + (int) std::lround ((double) (targetIndex - 1) * 19.0
                                  / (double) (numTargets - 1));
}

inline double levelWeight (int level)
{
    return 1.0 + (double) (clampLevel (level) - 1) / 19.0;
}

// Board tier points: the canonical XP values with MISS worth 0 (the board
// never goes negative — server-database.md -> ranking metric).
inline int boardTierPoints (Tier t)
{
    return t == Tier::miss ? 0 : baseXpForTier (t);
}

// Accuracy-gated: a MISS pays nothing regardless of speed.
inline double speedBonus (Tier t, double tCommitMs)
{
    if (t == Tier::miss)
        return 0.0;
    const double x = (kSpeedBonusZeroMs - tCommitMs)
                     / (kSpeedBonusZeroMs - kSpeedBonusFloorMs);
    return kSpeedBonusMax * std::clamp (x, 0.0, 1.0);
}

inline double speedRunTargetScore (Tier t, int level, double tCommitMs)
{
    return boardTierPoints (t) * levelWeight (level) * (1.0 + speedBonus (t, tCommitMs));
}

//==============================================================================
// Survival run (gameplay.md -> health / survival bar; the free build's in-game
// loop). The ranked metric is the in-game SCORE at GAME OVER; health is
// simulated only to bound the run (server-database.md -> survival-v1). Mirrors
// web/index.html commitGuess() and the server (scoringV1.survivalStep), pinned
// by server/test/fixtures/survival-v1.json.

constexpr int kHealthMax = 100;

// Distance-scaled damage, quantised to tier: PERFECT/GOOD safe, CLOSE chips,
// MISS hits hard (gameplay.md -> damage baseline).
inline int tierDamage (Tier t)
{
    switch (t)
    {
        case Tier::perfect: return 0;
        case Tier::good:    return 0;
        case Tier::close:   return 10;
        case Tier::miss:    return 34;
    }
    return 0;
}

struct SurvivalRun
{
    XpBank bank;          // level + xpIntoLevel (the persistent climb)
    Streak streak;
    int    score    = 0;  // the run's banked SCORE — the survival ranking metric
    int    health   = kHealthMax;
    bool   gameOver = false;

    // Apply one guess's tier, mirroring commitGuess(): score/xp gain (streak
    // multiplied), health damage, then a level-up refills health (rescuing a
    // lethal chip), then the GAME OVER test. A level-up's refill overrides the
    // damage applied this guess, so the order matches the JS exactly.
    void apply (Tier t)
    {
        streak.update (t);
        const int gained = awardedXp (t, streak);
        score = std::max (0, score + gained);
        const bool levelled = bank.add (gained);
        health = std::max (0, health - tierDamage (t));
        if (levelled)
            health = kHealthMax;
        if (health <= 0)
            gameOver = true;
    }
};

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
