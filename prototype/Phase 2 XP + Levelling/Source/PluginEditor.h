#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "XPManager.h"
#include "SpectrumComponent.h"
#include <deque>

class GamifiedEQAudioProcessorEditor  : public juce::AudioProcessorEditor
{
public:
    GamifiedEQAudioProcessorEditor (GamifiedEQAudioProcessor&);
    ~GamifiedEQAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    GamifiedEQAudioProcessor& processor;

    // The Spectrum GUI.
    std::unique_ptr<SpectrumComponent> spectrumComponent;

    // XP Manager for tracking XP and levels.
    XPManager xpManager;

    // Rolling history of correct guesses (for dynamic XP penalty).
    std::deque<bool> guessHistory;
    static const int kMaxHistorySize = 20;

    // Streak system: consecutive correct guesses.
    int currentStreak = 0;

    // UI elements.
    juce::Label feedbackLabel;
    juce::Label scoreLabel;
    juce::Label streakLabel;
    juce::Label targetFrequencyLabel;
    juce::ToggleButton bypassButton { "Bypass" };
    juce::TextButton nextLevelButton { "Next Level" };

    // Helper methods:
    void trackGuess(bool isCorrect);           
    float getPerformanceRatio() const;         
    float computeMissPenaltyFraction() const;  
    double generateNewTargetFrequency();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GamifiedEQAudioProcessorEditor)
};
