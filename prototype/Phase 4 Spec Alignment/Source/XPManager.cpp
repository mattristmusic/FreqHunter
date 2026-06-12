#include "XPManager.h"

void XPManager::addXP (int amount)
{
    const bool levelled = bank.add (amount);

    if (levelled && onLevelUp)
        onLevelUp (bank.level, freqhunter::gainDbForLevel (bank.level));

    repaint();
}

void XPManager::restoreState (int level, int xpIntoLevel)
{
    bank.level = freqhunter::clampLevel (level);
    bank.xpIntoLevel = juce::jlimit (0, freqhunter::xpThresholdForLevel (bank.level),
                                     xpIntoLevel);
    repaint();
}

void XPManager::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    // Background
    g.setColour (juce::Colours::darkgrey);
    g.fillRect (bounds);

    // Filled portion
    float progress = getXPProgress();
    auto filledArea = bounds.withWidth (bounds.getWidth() * progress);
    g.setColour (juce::Colours::green);
    g.fillRect (filledArea);

    // Border
    g.setColour (juce::Colours::white);
    g.drawRect (bounds, 2.0f);

    // Text: Level and XP
    const int threshold = freqhunter::xpThresholdForLevel (bank.level);
    juce::String levelText = "Level " + juce::String (bank.level);
    juce::String xpText = juce::String (bank.xpIntoLevel) + " / " + juce::String (threshold) + " XP";
    g.setColour (juce::Colours::white);
    g.setFont (14.0f);
    g.drawText (levelText, bounds.reduced (4), juce::Justification::topLeft,     true);
    g.drawText (xpText,    bounds.reduced (4), juce::Justification::bottomRight, true);
}
