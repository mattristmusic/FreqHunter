// Unit tests pinning Source/GameLogic.h to the canonical specs:
//   docs/specs/golden-tables.md (ruleset v1) — XP/Q/gain values
//   docs/specs/gameplay.md — scoring boundaries, streak, XP economy
//   docs/specs/dsp.md — target RNG bounds + de-dup
//   docs/specs/app.md — profile max-XP merge

#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>
#include <random>
#include "../Source/GameLogic.h"

using namespace freqhunter;
using Catch::Approx;

//==============================================================================
TEST_CASE ("Octave distance is symmetric and pitch-fair", "[scoring]")
{
    CHECK (octaveDistance (2000.0, 1000.0) == Approx (1.0));
    CHECK (octaveDistance (500.0,  1000.0) == Approx (1.0));   // same interval below
    CHECK (octaveDistance (1000.0, 1000.0) == Approx (0.0));
    // The same Hz offset matters less higher up:
    CHECK (octaveDistance (300.0, 200.0) > octaveDistance (10100.0, 10000.0));
}

TEST_CASE ("Tier boundaries are inclusive, tightest-first", "[scoring]")
{
    const double semitone = 1.0 / 12.0;
    const double third    = 1.0 / 3.0;

    CHECK (tierForDistance (0.0)              == Tier::perfect);
    CHECK (tierForDistance (semitone)         == Tier::perfect);   // exactly 1/12 -> PERFECT
    CHECK (tierForDistance (semitone + 1e-12) == Tier::good);
    CHECK (tierForDistance (third)            == Tier::good);      // exactly 1/3 -> GOOD
    CHECK (tierForDistance (third + 1e-12)    == Tier::close);
    CHECK (tierForDistance (1.0)              == Tier::close);     // exactly 1 -> CLOSE
    CHECK (tierForDistance (1.0 + 1e-12)      == Tier::miss);

    CHECK (baseXpForTier (Tier::perfect) == 100);
    CHECK (baseXpForTier (Tier::good)    == 50);
    CHECK (baseXpForTier (Tier::close)   == 10);
    CHECK (baseXpForTier (Tier::miss)    == -5);
}

//==============================================================================
TEST_CASE ("Golden tables: XP / Q / gain for all 20 levels", "[curves][golden]")
{
    // docs/specs/golden-tables.md (ruleset v1)
    static const int    goldenXp[20]   = { 150, 174, 202, 234, 271, 315, 365, 423, 490, 569,
                                           659, 765, 887, 1028, 1192, 1383, 1603, 1859, 2156, 2500 };
    static const double goldenQ[20]    = { 0.5000, 0.7368, 0.9737, 1.2105, 1.4474,
                                           1.6842, 1.9211, 2.1579, 2.3947, 2.6316,
                                           2.8684, 3.1053, 3.3421, 3.5789, 3.8158,
                                           4.0526, 4.2895, 4.5263, 4.7632, 5.0000 };
    static const double goldenGain[20] = { 18.0000, 17.0789, 16.1579, 15.2368, 14.3158,
                                           13.3947, 12.4737, 11.5526, 10.6316,  9.7105,
                                            8.7895,  7.8684,  6.9474,  6.0263,  5.1053,
                                            4.1842,  3.2632,  2.3421,  1.4211,  0.5000 };

    for (int level = 1; level <= 20; ++level)
    {
        INFO ("level " << level);
        CHECK (xpThresholdForLevel (level) == goldenXp[level - 1]);
        CHECK (qForLevel (level)      == Approx (goldenQ[level - 1]).margin (1e-4));
        CHECK (gainDbForLevel (level) == Approx (goldenGain[level - 1]).margin (1e-4));
    }

    // Q ascends (locked direction), gain falls — monotone the whole way.
    for (int level = 2; level <= 20; ++level)
    {
        CHECK (qForLevel (level) > qForLevel (level - 1));
        CHECK (gainDbForLevel (level) < gainDbForLevel (level - 1));
    }
}

//==============================================================================
TEST_CASE ("Streak: any non-MISS counts, arming round multiplied, MISS resets", "[streak]")
{
    Streak s;

    s.update (Tier::perfect);  CHECK (! s.armed());  CHECK (awardedXp (Tier::perfect, s) == 100);
    s.update (Tier::close);    CHECK (! s.armed());  CHECK (awardedXp (Tier::close, s)   == 10);
    s.update (Tier::good);     // 3rd in a row -> armed; the arming round is multiplied
    CHECK (s.armed());
    CHECK (awardedXp (Tier::good, s) == 75);

    s.update (Tier::close);    // CLOSE keeps a streak alive (locked)
    CHECK (s.armed());
    CHECK (awardedXp (Tier::close, s) == 15);

    s.update (Tier::miss);     // MISS breaks it; the -5 is never multiplied
    CHECK (s.count == 0);
    CHECK (awardedXp (Tier::miss, s) == -5);
}

//==============================================================================
TEST_CASE ("XP bank: roll-over, floor at 0, multi-level-up, no de-level", "[economy]")
{
    XpBank bank;

    SECTION ("surplus rolls over")
    {
        bank.add (200);                       // threshold(1) = 150
        CHECK (bank.level == 2);
        CHECK (bank.xpIntoLevel == 50);
    }

    SECTION ("within-level XP floors at 0; the level never decreases")
    {
        bank.add (-5);
        CHECK (bank.level == 1);
        CHECK (bank.xpIntoLevel == 0);

        bank.add (160);                       // -> level 2 with 10 in
        bank.add (-5); bank.add (-5); bank.add (-5);
        CHECK (bank.level == 2);              // floored at 0, still level 2
        CHECK (bank.xpIntoLevel == 0);
    }

    SECTION ("one big award can clear several walls")
    {
        const bool levelled = bank.add (150 + 174 + 202 + 30);
        CHECK (levelled);
        CHECK (bank.level == 4);
        CHECK (bank.xpIntoLevel == 30);
    }
}

TEST_CASE ("Level 20 clamps: no wrap, no overflow, bar holds", "[economy][endstate]")
{
    XpBank bank;
    bank.level = 19;
    bank.xpIntoLevel = xpThresholdForLevel (19) - 1;

    bank.add (1 + 100000);                    // clear L19 with a huge surplus
    CHECK (bank.level == 20);
    CHECK (bank.xpIntoLevel == xpThresholdForLevel (20));   // capped at full

    bank.add (100000);                        // more XP at the cap: still 20, still full
    CHECK (bank.level == 20);
    CHECK (bank.xpIntoLevel == xpThresholdForLevel (20));
    CHECK (bank.progress() == Approx (1.0f));

    bank.add (-5);                            // play continues; a miss dents the bar
    CHECK (bank.level == 20);                 // ...but never the level
}

//==============================================================================
TEST_CASE ("Target RNG: bounds, de-dup, ~octave-uniform", "[rng]")
{
    std::mt19937 gen (20260611u);
    std::uniform_real_distribution<double> dist (0.0, 1.0);
    auto uniform01 = [&] { return dist (gen); };

    const int numDraws = 20000;
    const double octavesSpanned = std::log2 (kMaxTargetHz / kMinTargetHz);   // ~7.87
    const int numFullBins = (int) octavesSpanned;                            // 7 full octaves
    int binCounts[16] = {};

    double previous = 0.0;
    for (int i = 0; i < numDraws; ++i)
    {
        const double f = drawTarget (uniform01, previous);

        REQUIRE (f >= kMinTargetHz);
        REQUIRE (f <= kMaxTargetHz);

        if (previous > 0.0)   // never closer than 1/3 octave to the previous target
            REQUIRE (octaveDistance (f, previous) >= kDeDupOctaves - 1e-12);

        const int bin = (int) (std::log2 (f / kMinTargetHz));
        if (bin >= 0 && bin < numFullBins)
            ++binCounts[bin];

        previous = f;
    }

    // Loose uniformity: each full-octave bin within +/-15% of its expected share.
    const double expectedPerBin = numDraws / octavesSpanned;
    for (int b = 0; b < numFullBins; ++b)
    {
        INFO ("octave bin " << b);
        CHECK ((double) binCounts[b] > expectedPerBin * 0.85);
        CHECK ((double) binCounts[b] < expectedPerBin * 1.15);
    }

    // Determinism: the same uniform stream reproduces the same draws.
    std::mt19937 genA (42u), genB (42u);
    auto uA = [&] { return std::uniform_real_distribution<double> (0.0, 1.0) (genA); };
    auto uB = [&] { return std::uniform_real_distribution<double> (0.0, 1.0) (genB); };
    double prevA = 0.0, prevB = 0.0;
    for (int i = 0; i < 100; ++i)
    {
        prevA = drawTarget (uA, prevA);
        prevB = drawTarget (uB, prevB);
        REQUIRE (prevA == prevB);
    }
}

//==============================================================================
TEST_CASE ("Seeded target draw: seed-deterministic, indexable, ranked-reproducible", "[rng][seed]")
{
    // app.md -> control contract: the draw is a pure function of (seed, roundIndex)
    // so ranked rounds recompute server-side. dsp.md -> the leaderboard prerequisite.

    SECTION ("same seed reproduces the same stream bit-for-bit")
    {
        SeededTargetSequence a (0xC0FFEEu), b (0xC0FFEEu);
        for (int i = 0; i < 500; ++i)
            REQUIRE (a.next() == b.next());
    }

    SECTION ("random-access targetForRound() matches the live sequence")
    {
        SeededTargetSequence seq (777u);
        for (std::uint64_t i = 0; i < 64; ++i)
            REQUIRE (seq.next() == targetForRound (777u, i));
    }

    SECTION ("different seeds give different first targets")
    {
        CHECK (targetForRound (1u, 0) != targetForRound (2u, 0));
    }

    SECTION ("seeded stream still honours the locked bounds + 1/3-octave de-dup")
    {
        SeededTargetSequence seq (0xDEADBEEFu);
        double previous = 0.0;
        for (int i = 0; i < 5000; ++i)
        {
            const double f = seq.next();
            REQUIRE (f >= kMinTargetHz);
            REQUIRE (f <= kMaxTargetHz);
            if (previous > 0.0)
                REQUIRE (octaveDistance (f, previous) >= kDeDupOctaves - 1e-12);
            previous = f;
        }
    }

    SECTION ("custom bounds are respected")
    {
        const TargetBounds bounds { 100.0, 1000.0 };
        SeededTargetSequence seq (42u, bounds);
        for (int i = 0; i < 1000; ++i)
        {
            const double f = seq.next();
            REQUIRE (f >= bounds.minHz);
            REQUIRE (f <= bounds.maxHz);
        }
    }
}

//==============================================================================
TEST_CASE ("Seeded draw: frozen rngVersion-1 fixtures (cross-language parity)", "[rng][seed][golden]")
{
    // The exact sequence pinned in server/test/fixtures/rng-v1.json — the
    // server's TypeScript port must reproduce it too. A failure here means the
    // draw changed: that is an rngVersion bump, not a fix-the-test.
    static const double expected[10] = {
        1134.1458062481722,  72.127892666380859, 109.1112196720775,
        4703.728405616177,   7205.9646495543511, 458.62779903297479,
        2365.3981711409392,  310.66346382911564, 12409.74303918714,
        3236.5522029367407 };

    SeededTargetSequence seq (0x4672657148756e74ull);
    for (int round = 0; round < 10; ++round)
    {
        INFO ("round " << round);
        CHECK (seq.next() == Approx (expected[round]).epsilon (1e-12));
    }

    // Zero seed remaps to the golden constant — never a degenerate stream.
    SeededTargetSequence zero (0ull), golden (0x9E3779B97F4A7C15ull);
    for (int i = 0; i < 5; ++i)
        REQUIRE (zero.next() == golden.next());
}

//==============================================================================
TEST_CASE ("Speed Run baseline: ramp, level weight, accuracy-gated speed bonus", "[speedrun]")
{
    // level(i) = 1 + round((i-1) x 19 / 9) for the N = 10 baseline
    // (gameplay.md -> speed run, provisional baseline).
    static const int rampN10[10] = { 1, 3, 5, 7, 9, 12, 14, 16, 18, 20 };
    for (int i = 1; i <= 10; ++i)
        CHECK (speedRunLevelForTarget (i) == rampN10[i - 1]);

    CHECK (levelWeight (1)  == Approx (1.0));
    CHECK (levelWeight (20) == Approx (2.0));

    // Bonus: +50% at the 1.5 s plausibility floor (faster never pays more),
    // zero at >= 10 s, linear between; a MISS pays nothing regardless of speed.
    CHECK (speedBonus (Tier::perfect, 1500.0)  == Approx (0.5));
    CHECK (speedBonus (Tier::perfect, 100.0)   == Approx (0.5));
    CHECK (speedBonus (Tier::good,    5750.0)  == Approx (0.25));
    CHECK (speedBonus (Tier::good,    10000.0) == Approx (0.0));
    CHECK (speedBonus (Tier::close,   60000.0) == Approx (0.0));
    CHECK (speedBonus (Tier::miss,    1500.0)  == Approx (0.0));

    // Board points never go negative; per-target scores match the frozen
    // fixtures (server/test/fixtures/rng-v1.json -> speedRun.targetScores).
    CHECK (boardTierPoints (Tier::miss) == 0);
    CHECK (speedRunTargetScore (Tier::perfect, 20, 1500.0)  == Approx (300.0));
    CHECK (speedRunTargetScore (Tier::perfect, 1,  800.0)   == Approx (150.0));
    CHECK (speedRunTargetScore (Tier::good,    12, 5750.0)  == Approx (98.68421052631578));
    CHECK (speedRunTargetScore (Tier::close,   1,  12000.0) == Approx (10.0));
    CHECK (speedRunTargetScore (Tier::miss,    20, 1500.0)  == Approx (0.0));
}

//==============================================================================
TEST_CASE ("Survival run: score / streak / level-up / health (survival-v1 parity)", "[survival][golden]")
{
    // The frozen survival-v1.json cases — the server (scoringV1.survivalStep)
    // and the web front-end (web/src/logic/scoring.mjs) must reproduce these.
    // A failure here is a rulesetVersion bump, not a fix-the-test.
    auto run = [] (std::initializer_list<Tier> tiers, int startLevel, int startXp)
    {
        SurvivalRun s;
        s.bank = { startLevel, startXp };
        for (Tier t : tiers) s.apply (t);
        return s;
    };

    SECTION ("ten CLOSE chips die exactly on the last (no level-up): score 140")
    {
        auto s = run ({ Tier::close, Tier::close, Tier::close, Tier::close, Tier::close,
                        Tier::close, Tier::close, Tier::close, Tier::close, Tier::close }, 1, 0);
        CHECK (s.score == 140);
        CHECK (s.bank.level == 1);
        CHECK (s.bank.xpIntoLevel == 140);
        CHECK (s.health == 0);
        CHECK (s.gameOver);
    }

    SECTION ("three MISSes die fast and bank zero")
    {
        auto s = run ({ Tier::miss, Tier::miss, Tier::miss }, 1, 0);
        CHECK (s.score == 0);
        CHECK (s.bank.level == 1);
        CHECK (s.bank.xpIntoLevel == 0);
        CHECK (s.health == 0);
        CHECK (s.gameOver);
    }

    SECTION ("three PERFECTs: streak x1.5 on the third, two level-ups, score != xp")
    {
        auto s = run ({ Tier::perfect, Tier::perfect, Tier::perfect }, 1, 0);
        CHECK (s.score == 350);
        CHECK (s.bank.level == 3);
        CHECK (s.bank.xpIntoLevel == 26);
        CHECK (s.health == 100);
        CHECK_FALSE (s.gameOver);
    }
}

//==============================================================================
TEST_CASE ("Profile merge: lexicographic (level, xp), per-counter max, commutative", "[profile]")
{
    ProfileData a, b;
    a.bank = { 5, 100 };
    b.bank = { 5, 200 };
    a.lifetime.totalXpEarned = 4000;  b.lifetime.totalXpEarned = 3500;
    a.lifetime.roundsPlayed  = 90;    b.lifetime.roundsPlayed  = 96;
    a.lifetime.bestStreak    = 11;    b.lifetime.bestStreak    = 7;
    a.lifetime.tierCounts[0] = 12;    b.lifetime.tierCounts[0] = 14;

    SECTION ("same level: higher XP wins")
    {
        const auto m = merge (a, b);
        CHECK (m.bank.level == 5);
        CHECK (m.bank.xpIntoLevel == 200);
    }

    SECTION ("higher level beats higher XP at a lower level")
    {
        b.bank = { 6, 0 };
        a.bank = { 5, 9999 };
        const auto m = merge (a, b);
        CHECK (m.bank.level == 6);
        CHECK (m.bank.xpIntoLevel == 0);
    }

    SECTION ("lifetime counters merge field-wise; merge is commutative")
    {
        const auto ab = merge (a, b);
        const auto ba = merge (b, a);

        CHECK (ab.lifetime.totalXpEarned == 4000);
        CHECK (ab.lifetime.roundsPlayed  == 96);
        CHECK (ab.lifetime.bestStreak    == 11);
        CHECK (ab.lifetime.tierCounts[0] == 14);

        CHECK (ab.bank.level == ba.bank.level);
        CHECK (ab.bank.xpIntoLevel == ba.bank.xpIntoLevel);
        CHECK (ab.lifetime.totalXpEarned == ba.lifetime.totalXpEarned);
        CHECK (ab.lifetime.roundsPlayed  == ba.lifetime.roundsPlayed);
        CHECK (ab.lifetime.bestStreak    == ba.lifetime.bestStreak);
        for (int i = 0; i < 4; ++i)
            CHECK (ab.lifetime.tierCounts[i] == ba.lifetime.tierCounts[i]);
    }
}
