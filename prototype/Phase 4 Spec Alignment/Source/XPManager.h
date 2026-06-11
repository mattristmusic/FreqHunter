#pragma once

#include <JuceHeader.h>
#include <functional>

/** 
    This class tracks the player's XP, current level, and handles leveling up.
    - XP requirement scales exponentially from ~150 (level 1) to ~2500 (level 20).
    - EQ boost gain scales linearly from +18 dB (level 1) to +0.5 dB (level 20).
*/
class XPManager : public juce::Component
{
public:
    XPManager();
    ~XPManager() override;

    // Call this to award (or subtract) XP. e.g. addXP(100) for a perfect guess, etc.
    void addXP(int amount);

    // Returns the current progress [0..1] toward the next level.
    float getXPProgress() const;

    // Returns the current level [1..20].
    int getCurrentLevel() const { return currentLevel; }

    // Returns the current EQ boost gain (dB) for the active level.
    float getCurrentBoostGain() const { return currentBoostGain; }

    // Callback triggered upon leveling up. Provides (newLevel, newBoostGain).
    std::function<void(int newLevel, float newBoostGain)> onLevelUp;

    //==============================================================================
    // JUCE Component overrides:
    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    int currentXP      = 0;  ///< Accumulated XP at the current level.
    int currentLevel   = 1;  ///< The player's current level (1..20).
    int xpThreshold    = 0;  ///< XP needed to advance from currentLevel to currentLevel+1.

    // Current EQ boost gain (dB), decreasing linearly from +18 dB at level 1 to +0.5 dB at level 20.
    float currentBoostGain = 18.0f;

    // Helper functions to compute thresholds/gain for a given level.
    int   getXPThresholdForLevel   (int level) const;
    float getBoostGainForLevel     (int level) const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (XPManager)
};
