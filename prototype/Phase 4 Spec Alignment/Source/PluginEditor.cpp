#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "XPManager.h"
#include <cmath>
#include "SpectrumComponent.h"

GamifiedEQAudioProcessorEditor::GamifiedEQAudioProcessorEditor (GamifiedEQAudioProcessor& p)
    : AudioProcessorEditor(p), processor(p)
{
    // Spectrum component
    spectrumComponent = std::make_unique<SpectrumComponent>();
    addAndMakeVisible(spectrumComponent.get());

    // Feedback label
    feedbackLabel.setText("", juce::dontSendNotification);
    addAndMakeVisible(feedbackLabel);

    // XPManager component
    addAndMakeVisible(xpManager);

    // Apply a level's difficulty (Q, boost gain, scope display) to the processor + UI.
    // Reused as the level-up callback *and* called once at startup to initialise level 1 —
    // the callback never fires for the starting level, so without this the first level
    // would play at the default 12 dB instead of the level-1 boost.
    auto applyDifficultyForLevel = [this](int newLevel, float newBoostGain)
    {
        // Clamp level between 1 and 20
        int levelClamped = juce::jlimit(1, 20, newLevel);

        // Compute Q factor from 0.5 at level 1 to 5.0 at level 20
        // (locked ascending Q direction — docs/specs/dsp.md → level mapping).
        currentQ = 0.5f + (levelClamped - 1) * ((5.0f - 0.5f) / 19.0f);
        currentGain = newBoostGain;
        processor.setBoostParameters(processor.targetFrequency, currentQ, currentGain);

        // Update SpectrumComponent's peak gain and margin
        spectrumComponent->setPeakGainDB(newBoostGain);
        float newMargin = 1.0f - (levelClamped - 1) * ((1.0f - 0.3f) / 19.0f);
        spectrumComponent->setDifficultyMargin(newMargin);
    };
    xpManager.onLevelUp = applyDifficultyForLevel;

    // SpectrumComponent guess callback: handle streak system & XP
spectrumComponent->onGuessSubmitted = [this](double guess)
{
    double target = processor.targetFrequency;
    double diffOctaves = std::abs(std::log2(guess) - std::log2(target));

    const double perfectThreshold = 1.0 / 12.0;  // Within one semitone
    const double goodThreshold    = 1.0 / 3.0;    // Within 1/3 octave
    const double closeThreshold   = 1.0;          // Within 1 octave

    bool isCorrect = false;
    int baseXP = 0;

    // For correct guesses, calculate what the new streak would be.
    if (diffOctaves <= perfectThreshold)
    {
        isCorrect = true;
        baseXP = 100;
        int newStreak = currentStreak + 1;
        if (newStreak >= 3)
            feedbackLabel.setText("Perfect! (Streak: " + juce::String(newStreak) + ", x1.5 bonus)", juce::dontSendNotification);
        else
            feedbackLabel.setText("Perfect!", juce::dontSendNotification);
        spectrumComponent->flashBell(juce::Colours::green);
        spectrumComponent->revealTargetFrequency(processor.targetFrequency);
    }
    else if (diffOctaves <= goodThreshold)
    {
        isCorrect = true;
        baseXP = 50;
        int newStreak = currentStreak + 1;
        if (newStreak >= 3)
            feedbackLabel.setText("Good! (Streak: " + juce::String(newStreak) + ", x1.5 bonus)", juce::dontSendNotification);
        else
            feedbackLabel.setText("Good", juce::dontSendNotification);
        spectrumComponent->flashBell(juce::Colours::blue);
        spectrumComponent->revealTargetFrequency(processor.targetFrequency);
    }
    else if (diffOctaves <= closeThreshold)
    {
        isCorrect = true;
        baseXP = 10;
        int newStreak = currentStreak + 1;
        if (newStreak >= 3)
            feedbackLabel.setText("Close! (Streak: " + juce::String(newStreak) + ", x1.5 bonus)", juce::dontSendNotification);
        else
            feedbackLabel.setText("Close", juce::dontSendNotification);
        spectrumComponent->flashBell(juce::Colours::orange);
        spectrumComponent->revealTargetFrequency(processor.targetFrequency);
    }
    else
    {
        baseXP = -5;
        currentStreak = 0;
        feedbackLabel.setText("Miss", juce::dontSendNotification);
        spectrumComponent->flashBell(juce::Colours::red);
        spectrumComponent->revealTargetFrequency(processor.targetFrequency);
    }

    if (isCorrect)
        ++currentStreak;

    // Apply a 1.5x multiplier if the streak is 3 or more.
    float xpMultiplier = (currentStreak >= 3) ? 1.5f : 1.0f;
    int xpAward = (int)std::round(baseXP * xpMultiplier);
    xpManager.addXP(xpAward);

    // Keep the on-screen score and streak readouts in sync (score floored at 0).
    score = juce::jmax(0, score + xpAward);
    scoreLabel.setText("Score: " + juce::String(score), juce::dontSendNotification);
    streakLabel.setText("Streak: " + juce::String(currentStreak), juce::dontSendNotification);

    // Generate a new target frequency and update the EQ filter (smoothed apply).
    processor.targetFrequency = generateNewTargetFrequency();
    processor.setBoostParameters(processor.targetFrequency, currentQ, currentGain);
    targetFrequencyLabel.setText("Target: " + juce::String(processor.targetFrequency, 2) + " Hz",
                                 juce::dontSendNotification);
};


    // Score & streak labels
    scoreLabel.setText("Score: 0", juce::dontSendNotification);
    addAndMakeVisible(scoreLabel);

    streakLabel.setText("Streak: 0", juce::dontSendNotification);
    addAndMakeVisible(streakLabel);

    // Target frequency label
    targetFrequencyLabel.setText("Target: 1000 Hz", juce::dontSendNotification);
    addAndMakeVisible(targetFrequencyLabel);

    // Bypass button (in-game A/B — the processor ramps the wet mix, click-free)
    bypassButton.setToggleState(false, juce::dontSendNotification);
    bypassButton.setButtonText("Bypass");
    bypassButton.onClick = [this]
    {
        processor.setBoostActive(!bypassButton.getToggleState());
    };
    addAndMakeVisible(bypassButton);

    // Temporary "Next Level" debug button
    nextLevelButton.setButtonText("Next Level");
    nextLevelButton.onClick = [this]
    {
        // Force a level-up by adding enough XP (assumes 1000 XP threshold).
        xpManager.addXP(1000);
    };
    addAndMakeVisible(nextLevelButton);

    // Initialize target frequency
    processor.targetFrequency = generateNewTargetFrequency();
    targetFrequencyLabel.setText("Target: " + juce::String(processor.targetFrequency, 2) + " Hz",
                                 juce::dontSendNotification);

    // Initialise level-1 difficulty up front (the level-up callback only fires *after* a
    // level change, never for the starting level). This also sends the initial
    // (target, Q, gain) parameter set to the processor.
    applyDifficultyForLevel(xpManager.getCurrentLevel(), xpManager.getCurrentBoostGain());

    setSize(600, 400);
}

GamifiedEQAudioProcessorEditor::~GamifiedEQAudioProcessorEditor()
{
}

void GamifiedEQAudioProcessorEditor::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.fillAll(juce::Colours::darkgrey);
    g.setColour(juce::Colours::black);
    g.fillRoundedRectangle(bounds, 10.0f);
    g.setFont(juce::Font(bounds.getHeight() * 0.05f, juce::Font::bold));
}

void GamifiedEQAudioProcessorEditor::resized()
{
    // Three sections: top (Spectrum), middle (labels/buttons), bottom (XP bar)
    auto area = getLocalBounds().reduced(10);

    // 1) Spectrum (top 50%)
    auto spectrumHeight = proportionOfHeight(0.5f);
    spectrumComponent->setBounds(area.removeFromTop(spectrumHeight));

    // 3) XP bar (bottom 40 px)
    const int xpBarHeight = 40;
    xpManager.setBounds(area.removeFromBottom(xpBarHeight));

    // 2) Middle area for labels on left, buttons on right
    auto middleArea = area;
    auto leftArea = middleArea.removeFromLeft(middleArea.getWidth() / 2);
    const int labelHeight = 30;
    scoreLabel.setBounds(leftArea.removeFromTop(labelHeight));
    streakLabel.setBounds(leftArea.removeFromTop(labelHeight));
    feedbackLabel.setBounds(leftArea.removeFromTop(labelHeight));

    const int buttonHeight = 30;
    bypassButton.setBounds(middleArea.removeFromTop(buttonHeight).reduced(0, 2));
    nextLevelButton.setBounds(middleArea.removeFromTop(buttonHeight).reduced(0, 2));

    // Place target frequency label in top-left corner (optional)
    targetFrequencyLabel.setBounds(10, 10, 150, 30);
}
