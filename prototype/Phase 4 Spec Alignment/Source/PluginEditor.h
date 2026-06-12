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
    juce::ToggleButton pinkNoiseButton { "Pink Noise" };   // source select (dsp.md)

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
    // seeded form (docs/specs/app.md -> game<->dsp control contract: "game logic
    // owns the seed and the draw"). The per-round draw is a pure function of
    // (seed, roundIndex), so a ranked run is reproducible from its seed alone —
    // the leaderboard recompute prerequisite. The seed is system-random per run
    // here (casual play); a ranked run would take the server's seed instead. No
    // system RNG sits on the per-round draw path any more.
    static std::uint64_t makeRunSeed()
    {
        return (std::uint64_t) juce::Random::getSystemRandom().nextInt64();
    }

    std::uint64_t runSeed = makeRunSeed();
    freqhunter::SeededTargetSequence targetSequence { runSeed };

    double generateNewTargetFrequency()
    {
        return targetSequence.next();
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GamifiedEQAudioProcessorEditor)
};
