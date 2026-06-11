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

    // The active level's filter parameters (mirrored so a new round can re-send
    // the full parameter set to the processor).
    float currentQ    = 0.5f;
    float currentGain = 18.0f;

    // Spec-locked target RNG (docs/specs/dsp.md -> target-frequency RNG):
    // octave-uniform (log-uniform) over a tighter musical range, with
    // consecutive-target de-duplication — redraw anything closer than 1/3 octave
    // to the previous round's target (exactly 1/3 octave away is allowed).
    double generateNewTargetFrequency()
    {
        const double minFreq = 30.0;
        const double maxFreq = 18000.0;
        const double minLog2 = std::log2 (minFreq);
        const double maxLog2 = std::log2 (maxFreq);
        const double deDupOctaves = 1.0 / 3.0;

        auto& rng = juce::Random::getSystemRandom();
        double freq = 0.0;
        for (int attempt = 0; attempt < 64; ++attempt)   // bounded redraw, never spins
        {
            freq = std::exp2 (minLog2 + rng.nextDouble() * (maxLog2 - minLog2));
            if (previousTargetFrequency <= 0.0
                || std::abs (std::log2 (freq / previousTargetFrequency)) >= deDupOctaves)
                break;
        }
        previousTargetFrequency = freq;
        return freq;
    }

    double previousTargetFrequency = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GamifiedEQAudioProcessorEditor)
};
