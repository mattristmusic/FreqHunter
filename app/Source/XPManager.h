#pragma once

#include <JuceHeader.h>
#include <functional>
#include "GameLogic.h"

/**
    This class tracks the player's XP, current level, and handles leveling up.
    The actual rules live in the pure, unit-tested freqhunter::XpBank /
    level-curve functions (GameLogic.h); this component wraps them with the
    XP-bar painting and the level-up callback.
    - XP requirement scales exponentially from ~150 (level 1) to ~2500 (level 20).
    - EQ boost gain scales linearly from +18 dB (level 1) to +0.5 dB (level 20).
*/
class XPManager : public juce::Component
{
public:
    XPManager() = default;
    ~XPManager() override = default;

    // Call this to award (or subtract) XP. e.g. addXP(100) for a perfect guess, etc.
    void addXP (int amount);

    // Returns the current progress [0..1] toward the next level.
    float getXPProgress() const            { return bank.progress(); }

    // Returns the current level [1..20].
    int getCurrentLevel() const            { return bank.level; }

    // XP banked into the current level (for persistence).
    int getCurrentXP() const               { return bank.xpIntoLevel; }

    // Returns the current EQ boost gain (dB) for the active level.
    float getCurrentBoostGain() const      { return freqhunter::gainDbForLevel (bank.level); }

    // Restore from the saved profile (no level-up callback fires).
    void restoreState (int level, int xpIntoLevel);

    // Callback triggered upon leveling up. Provides (newLevel, newBoostGain).
    std::function<void(int newLevel, float newBoostGain)> onLevelUp;

    //==============================================================================
    // JUCE Component overrides:
    void paint (juce::Graphics& g) override;
    void resized() override {}

private:
    freqhunter::XpBank bank;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (XPManager)
};
