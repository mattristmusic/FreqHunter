#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "SpectrumComponent.h"
#include "XPManager.h"
#include "GameLogic.h"
#include "ProfileStore.h"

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

    // Game state (the rules live in GameLogic.h):
    freqhunter::Streak streak;
    int score = 0;

    // Global progression profile (app.md -> persistence): loaded at editor
    // open, merged-saved on level-up, every ~10 rounds, and at editor close.
    ProfileStore profileStore;
    freqhunter::ProfileData profile;
    int roundsSinceSave = 0;

    void syncProfileFromGame();
    void saveProfile();

    // The active level's filter parameters (mirrored so a new round can re-send
    // the full parameter set to the processor).
    float currentQ    = 0.5f;
    float currentGain = 18.0f;

    // Spec-locked target RNG (docs/specs/dsp.md -> target-frequency RNG) —
    // the draw itself is freqhunter::drawTarget; this wraps it with the
    // system RNG and the previous-target memory.
    double generateNewTargetFrequency()
    {
        const double freq = freqhunter::drawTarget (
            [] { return juce::Random::getSystemRandom().nextDouble(); },
            previousTargetFrequency);
        previousTargetFrequency = freq;
        return freq;
    }

    double previousTargetFrequency = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GamifiedEQAudioProcessorEditor)
};
