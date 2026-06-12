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
    juce::ToggleButton pinkNoiseButton { "Pink noise" };
    juce::Slider noiseTrimSlider;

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

    // Spec-locked target RNG (docs/specs/dsp.md -> target-frequency RNG),
    // seeded pure-function form (rngVersion 1; app.md -> who draws the target).
    // Casual play seeds randomly per editor session; ranked play hands in the
    // server's daily seed instead and replays the identical chain.
    double generateNewTargetFrequency()
    {
        const double freq = freqhunter::drawTargetSeeded (
            sessionSeed, roundIndex++, previousTargetFrequency);
        previousTargetFrequency = freq;
        return freq;
    }

    std::uint64_t sessionSeed =
        (std::uint64_t) juce::Random::getSystemRandom().nextInt64();
    int roundIndex = 0;
    double previousTargetFrequency = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GamifiedEQAudioProcessorEditor)
};
