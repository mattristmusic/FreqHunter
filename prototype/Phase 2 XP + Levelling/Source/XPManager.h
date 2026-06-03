#pragma once

#include <JuceHeader.h>
#include <functional>

class XPManager : public juce::Component
{
public:
    XPManager();
    ~XPManager() override;

    void addXP(int amount);

    // Returns fraction [0..1] of XP progress toward next level
    float getXPProgress() const;

    // Returns the current level [1..20]
    int getCurrentLevel() const { return currentLevel; }

    // Let other code see the XP threshold for the current level
    int getCurrentXPThreshold() const { return xpThreshold; }

    // Called when leveling up: onLevelUp(newLevel, newBoostGain)
    std::function<void(int newLevel, float newBoostGain)> onLevelUp;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    int currentXP = 0;
    int currentLevel = 1;
    int xpThreshold = 300;  // e.g. starts at 300 for level 1

   
    // Current EQ boost gain (dB), decreasing linearly from +18 dB at level 1 to +0.5 dB at level 20.
    float currentBoostGain = 18.0f;

    // Helper functions to compute thresholds/gain for a given level.
    int   getXPThresholdForLevel   (int level) const;
    float getBoostGainForLevel     (int level) const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (XPManager)
};
