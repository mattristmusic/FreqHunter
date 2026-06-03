#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "SpectrumComponent.h"
#include "XPManager.h"

class GamifiedEQAudioProcessorEditor  : public juce::AudioProcessorEditor
{
public:
    GamifiedEQAudioProcessorEditor (GamifiedEQAudioProcessor&);
    ~GamifiedEQAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    GamifiedEQAudioProcessor& processor;

    // GUI Components:
    juce::Slider frequencySlider;
    juce::Label frequencyLabel;
    juce::TextButton submitButton { "Submit Guess" };
    
    juce::Label scoreLabel;
    juce::Label streakLabel;
    juce::Label targetFrequencyLabel;
    juce::ToggleButton bypassButton { "Bypass" };

    // SpectrumComponent for the frequency display.
    std::unique_ptr<SpectrumComponent> spectrumComponent;

    // XP Manager for tracking XP and levels.
    XPManager xpManager;

    // Temporary button for debugging level changes.
    juce::TextButton nextLevelButton { "Next Level" };

    // Feedback label for guess quality.
    juce::Label feedbackLabel;

    // Game state variables:
    int currentStreak = 0;
    int score = 0;

    // Utility function: generate a new random target frequency.
    double generateNewTargetFrequency()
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

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GamifiedEQAudioProcessorEditor)
};
