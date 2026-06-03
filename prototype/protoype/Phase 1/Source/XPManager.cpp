#include "XPManager.h"

//==============================================================================
XPManager::XPManager()
{
    // Initialize the XP requirement for level 1.
    xpThreshold = getXPThresholdForLevel(currentLevel);
}

XPManager::~XPManager()
{
}

void XPManager::addXP(int amount)
{
    currentXP += amount;
    if (currentXP < 0)
        currentXP = 0;

    // Check for one or more level-ups
    while (currentXP >= xpThreshold)
    {
        currentXP -= xpThreshold;
        currentLevel++;

        // If we've reached (or exceeded) level 20, clamp and stop.
        if (currentLevel > 20)
        {
            currentLevel = 20;
            currentXP = xpThreshold; // effectively "max out" the XP bar
            break;
        }

        // Update the EQ boost gain (linearly from 18 dB to 0.5 dB).
        currentBoostGain = getBoostGainForLevel(currentLevel);

        // Update the XP threshold for the *new* level.
        xpThreshold = getXPThresholdForLevel(currentLevel);

        // Notify listeners so they can update filters, UI, etc.
        if (onLevelUp)
            onLevelUp(currentLevel, currentBoostGain);
    }

    repaint();
}

float XPManager::getXPProgress() const
{
    // Fraction of XP toward the next level [0..1].
    // If already at level 20, show the bar as "full".
    if (currentLevel >= 20)
        return 1.0f;

    return static_cast<float>(currentXP) / static_cast<float>(xpThreshold);
}

void XPManager::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    // Background
    g.setColour(juce::Colours::darkgrey);
    g.fillRect(bounds);

    // Filled portion
    float progress = getXPProgress();
    auto filledArea = bounds.withWidth(bounds.getWidth() * progress);
    g.setColour(juce::Colours::green);
    g.fillRect(filledArea);

    // Border
    g.setColour(juce::Colours::white);
    g.drawRect(bounds, 2.0f);

    // Text: Level and XP
    juce::String levelText = "Level " + juce::String(currentLevel);
    juce::String xpText = juce::String(currentXP) + " / " + juce::String(xpThreshold) + " XP";
    g.setColour(juce::Colours::white);
    g.setFont(14.0f);
    g.drawText(levelText, bounds.reduced(4), juce::Justification::topLeft,   true);
    g.drawText(xpText,   bounds.reduced(4), juce::Justification::bottomRight, true);
}

void XPManager::resized()
{
    // No child components to layout
}

//==============================================================================
// Helper functions

/** 
    Returns the XP needed to go from `level` to `level+1`, using an exponential scale:
    - Level 1 ~ 300 XP
    - Level 20 ~ 4000 XP
*/
int XPManager::getXPThresholdForLevel(int level) const
{
    // Clamp level [1..20]
    if (level < 1)  level = 1;
    if (level > 20) level = 20;

    // At level=1 => ~300 XP
    // At level=20 => ~4000 XP
    static const double xpLevel1  = 300.0;
    static const double xpLevel20 = 4000.0;

    // ratio^(19) = xpLevel20 / xpLevel1 => ratio
    static const double ratio = std::pow(xpLevel20 / xpLevel1, 1.0 / 19.0);

    // Exponential interpolation:
    //   xp(level) = xpLevel1 * ratio^(level - 1)
    double xp = xpLevel1 * std::pow(ratio, level - 1);
    return (int)std::round(xp);
}

/**
    Returns a linearly interpolated boost gain (dB) for the given level:
    - Level 1 => +18 dB
    - Level 20 => +0.5 dB
*/
float XPManager::getBoostGainForLevel(int level) const
{
    // Clamp level [1..20]
    if (level < 1)  level = 1;
    if (level > 20) level = 20;

    const float startDB = 18.0f;   // level=1
    const float endDB   = 0.5f;    // level=20

    // "t" in [0..1] across levels 1..20
    float t = (float)(level - 1) / 19.0f;
    return startDB + t * (endDB - startDB);
}

