#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "XPManager.h"
#include "SpectrumComponent.h"
#include <cmath>
#include <deque>

// Max number of recent guesses for performance ratio.
static const int kMaxHistorySize = 20;

GamifiedEQAudioProcessorEditor::GamifiedEQAudioProcessorEditor (GamifiedEQAudioProcessor& p)
    : AudioProcessorEditor(p), processor(p)
{
    // 1) Create and add SpectrumComponent.
    spectrumComponent = std::make_unique<SpectrumComponent>();
    addAndMakeVisible(spectrumComponent.get());

    // 2) Feedback label.
    feedbackLabel.setText("", juce::dontSendNotification);
    addAndMakeVisible(feedbackLabel);

    // 3) XPManager component.
    addAndMakeVisible(xpManager);

    // XPManager callback: update EQ & Spectrum on level-up.
    xpManager.onLevelUp = [this](int newLevel, float newBoostGain)
    {
        int levelClamped = juce::jlimit(1, 20, newLevel);

        // Q factor from 0.5 at level 1 to 5.0 at level 20 (linear).
        float newQ = 0.5f + (levelClamped - 1) * ((5.0f - 0.5f) / 19.0f);
        processor.currentQFactor = newQ;
        processor.boostGainForDifficulty = newBoostGain;
        processor.updateBoostFilter(processor.targetFrequency);

        // Update Spectrum GUI’s bell: amplitude & margin.
        spectrumComponent->setPeakGainDB(newBoostGain);
        float newMargin = 1.0f - (levelClamped - 1) * ((1.0f - 0.3f) / 19.0f);
        spectrumComponent->setDifficultyMargin(newMargin);
    };

    // 4) SpectrumComponent guess callback: handle streaks & dynamic XP penalty.
    spectrumComponent->onGuessSubmitted = [this](double guess)
    {
        double target = processor.targetFrequency;
        double diffOctaves = std::abs(std::log2(guess) - std::log2(target));

        // Thresholds for guess quality.
        const double perfectThreshold = 1.0 / 12.0;  // semitone
        const double goodThreshold    = 1.0 / 3.0;   // 1/3 octave
        const double closeThreshold   = 1.0;         // 1 octave

        bool isCorrect = false;
        int baseXP = 0;

        // Evaluate guess.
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
            // Miss => reset streak
            isCorrect = false;
            currentStreak = 0;
            feedbackLabel.setText("Miss", juce::dontSendNotification);
            spectrumComponent->flashBell(juce::Colours::red);
            spectrumComponent->revealTargetFrequency(processor.targetFrequency);
        }

        // Update streak if correct.
        if (isCorrect)
            ++currentStreak;

        // Award or penalize XP.
        if (isCorrect)
        {
            // 1.5× multiplier if streak ≥ 3.
            float xpMultiplier = (currentStreak >= 3) ? 1.5f : 1.0f;
            int xpAward = (int)std::round(baseXP * xpMultiplier);
            xpManager.addXP(xpAward);
        }
        else
        {
            // Dynamic penalty: 5%, 10%, or 15% of xpThreshold.
            float penaltyFraction = computeMissPenaltyFraction();
            int penaltyXP = (int) std::round(penaltyFraction * xpManager.getCurrentXPThreshold());
            xpManager.addXP(-penaltyXP);
        }

        // Track guess in the rolling history for performance ratio.
        trackGuess(isCorrect);

        // Generate new frequency & update EQ.
        processor.targetFrequency = generateNewTargetFrequency();
        processor.updateBoostFilter(processor.targetFrequency);
        targetFrequencyLabel.setText("Target: " + juce::String(processor.targetFrequency, 2) + " Hz",
                                     juce::dontSendNotification);
    };

    // 5) Score and streak labels (not actively updated by code, but visible).
    scoreLabel.setText("Score: 0", juce::dontSendNotification);
    addAndMakeVisible(scoreLabel);

    streakLabel.setText("Streak: 0", juce::dontSendNotification);
    addAndMakeVisible(streakLabel);

    // 6) Target frequency label.
    targetFrequencyLabel.setText("Target: 1000 Hz", juce::dontSendNotification);
    addAndMakeVisible(targetFrequencyLabel);

    // 7) Bypass button.
    bypassButton.setToggleState(false, juce::dontSendNotification);
    bypassButton.setButtonText("Bypass");
    bypassButton.onClick = [this]
    {
        processor.boostActive = !bypassButton.getToggleState();
    };
    addAndMakeVisible(bypassButton);

    // 8) Debug "Next Level" button.
    nextLevelButton.setButtonText("Next Level");
    nextLevelButton.onClick = [this]
    {
        // Force a level-up by adding enough XP.
        xpManager.addXP(1000);
    };
    addAndMakeVisible(nextLevelButton);

    // 9) Initialize the target frequency & filter.
    processor.targetFrequency = generateNewTargetFrequency();
    processor.updateBoostFilter(processor.targetFrequency);
    targetFrequencyLabel.setText("Target: " + juce::String(processor.targetFrequency, 2) + " Hz",
                                 juce::dontSendNotification);

    setSize(600, 400);
}

GamifiedEQAudioProcessorEditor::~GamifiedEQAudioProcessorEditor()
{
}

//==============================================================================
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
    // We split the UI: top for Spectrum, bottom for XP bar, middle for labels & buttons.
    auto area = getLocalBounds().reduced(10);

    // Top: Spectrum ~ 50% of total height.
    auto spectrumHeight = proportionOfHeight(0.5f);
    spectrumComponent->setBounds(area.removeFromTop(spectrumHeight));

    // Bottom: XP bar (fixed height).
    const int xpBarHeight = 40;
    xpManager.setBounds(area.removeFromBottom(xpBarHeight));

    // Middle: split left (labels) and right (buttons).
    auto middleArea = area;
    auto leftArea = middleArea.removeFromLeft(middleArea.getWidth() / 2);

    const int labelHeight = 30;
    scoreLabel.setBounds(leftArea.removeFromTop(labelHeight));
    streakLabel.setBounds(leftArea.removeFromTop(labelHeight));
    feedbackLabel.setBounds(leftArea.removeFromTop(labelHeight));

    const int buttonHeight = 30;
    bypassButton.setBounds(middleArea.removeFromTop(buttonHeight).reduced(0, 2));
    nextLevelButton.setBounds(middleArea.removeFromTop(buttonHeight).reduced(0, 2));

    // Optionally place target frequency label in the top-left corner.
    targetFrequencyLabel.setBounds(10, 10, 150, 30);
}

//--------------------------------------------------------------
// Helper methods for dynamic XP penalty & guess tracking.

void GamifiedEQAudioProcessorEditor::trackGuess(bool isCorrect)
{
    guessHistory.push_back(isCorrect);
    if ((int)guessHistory.size() > kMaxHistorySize)
        guessHistory.pop_front();
}

float GamifiedEQAudioProcessorEditor::getPerformanceRatio() const
{
    if (guessHistory.empty())
        return 0.0f;

    int correctCount = 0;
    for (bool c : guessHistory)
        if (c) ++correctCount;

    return (float) correctCount / (float) guessHistory.size();
}

float GamifiedEQAudioProcessorEditor::computeMissPenaltyFraction() const
{
    float ratio = getPerformanceRatio();
    if (ratio < 0.3f)
        return 0.05f;  // consistently missing => smaller penalty
    else if (ratio > 0.8f)
        return 0.15f; // performing well => bigger penalty
    else
        return 0.10f; // default
}

double GamifiedEQAudioProcessorEditor::generateNewTargetFrequency()
{
    const double minFreq = 20.0;
    const double maxFreq = 20000.0;
    const double minLog = std::log10(minFreq);
    const double maxLog = std::log10(maxFreq);
    const double rejectionProbability = 0.5;
    double freq = 0.0;

    do
    {
        double randVal = juce::Random::getSystemRandom().nextDouble();
        double biasedRandVal = std::pow(randVal, 2.0);
        double freqLog = minLog + biasedRandVal * (maxLog - minLog);
        freq = std::pow(10.0, freqLog);
    }
    while (freq >= 20.0 && freq < 50.0 &&
           juce::Random::getSystemRandom().nextDouble() < rejectionProbability);

    return freq;
}
