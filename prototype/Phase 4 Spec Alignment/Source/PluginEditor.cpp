#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "XPManager.h"
#include <cmath>
#include "SpectrumComponent.h"

GamifiedEQAudioProcessorEditor::GamifiedEQAudioProcessorEditor (GamifiedEQAudioProcessor& p)
    : AudioProcessorEditor(p), processor(p)
{
    // Global progression: restore the saved profile before anything reads the
    // level (app.md -> persistence; progression is global, not per-session).
    profile = profileStore.load();
    xpManager.restoreState (profile.bank.level, profile.bank.xpIntoLevel);

    // Spectrum component
    spectrumComponent = std::make_unique<SpectrumComponent>();
    addAndMakeVisible(spectrumComponent.get());

    // Feedback label
    feedbackLabel.setText("", juce::dontSendNotification);
    addAndMakeVisible(feedbackLabel);

    // XPManager component
    addAndMakeVisible(xpManager);

    // Apply a level's difficulty (Q, boost gain, scope display) to the processor + UI.
    // Reused as the level-up callback *and* called once at startup to initialise the
    // (possibly profile-restored) starting level — the callback never fires for it.
    auto applyDifficultyForLevel = [this](int newLevel, float newBoostGain)
    {
        // Clamp level between 1 and 20
        int levelClamped = freqhunter::clampLevel(newLevel);

        // Q from 0.5 at level 1 to 5.0 at level 20
        // (locked ascending Q direction — docs/specs/dsp.md → level mapping).
        currentQ = freqhunter::qForLevel(levelClamped);
        currentGain = newBoostGain;
        processor.setBoostParameters(processor.targetFrequency, currentQ, currentGain);

        // Update SpectrumComponent's peak gain and margin
        spectrumComponent->setPeakGainDB(newBoostGain);
        float newMargin = 1.0f - (levelClamped - 1) * ((1.0f - 0.3f) / 19.0f);
        spectrumComponent->setDifficultyMargin(newMargin);
    };
    xpManager.onLevelUp = [this, applyDifficultyForLevel](int newLevel, float newBoostGain)
    {
        applyDifficultyForLevel(newLevel, newBoostGain);
        // Level-up is a save point (app.md -> persistence).
        syncProfileFromGame();
        saveProfile();
    };

    // SpectrumComponent guess callback: scoring, streak & XP (rules in GameLogic.h)
    spectrumComponent->onGuessSubmitted = [this](double guess)
    {
        using namespace freqhunter;

        const double target = processor.targetFrequency;
        const Tier tier = tierForDistance (octaveDistance (guess, target));

        streak.update (tier);
        const int xpAward = awardedXp (tier, streak);

        const juce::String streakSuffix =
            streak.armed() ? " (Streak: " + juce::String (streak.count) + ", x1.5 bonus)" : "";

        switch (tier)
        {
            case Tier::perfect:
                feedbackLabel.setText ("Perfect!" + streakSuffix, juce::dontSendNotification);
                spectrumComponent->flashBell (juce::Colours::green);
                break;
            case Tier::good:
                feedbackLabel.setText ("Good" + streakSuffix, juce::dontSendNotification);
                spectrumComponent->flashBell (juce::Colours::blue);
                break;
            case Tier::close:
                feedbackLabel.setText ("Close" + streakSuffix, juce::dontSendNotification);
                spectrumComponent->flashBell (juce::Colours::orange);
                break;
            case Tier::miss:
                feedbackLabel.setText ("Miss", juce::dontSendNotification);
                spectrumComponent->flashBell (juce::Colours::red);
                break;
        }
        spectrumComponent->revealTargetFrequency (processor.targetFrequency);

        xpManager.addXP (xpAward);   // may fire onLevelUp (which saves)

        // Keep the on-screen score and streak readouts in sync (score floored at 0).
        score = juce::jmax (0, score + xpAward);
        scoreLabel.setText ("Score: " + juce::String (score), juce::dontSendNotification);
        streakLabel.setText ("Streak: " + juce::String (streak.count), juce::dontSendNotification);

        // Lifetime stats + the every-N-rounds save point (app.md -> persistence).
        syncProfileFromGame();
        profile.lifetime.totalXpEarned += std::max (0, xpAward);
        profile.lifetime.roundsPlayed  += 1;
        profile.lifetime.bestStreak     = std::max (profile.lifetime.bestStreak, streak.count);
        profile.lifetime.tierCounts[(int) tier] += 1;
        if (++roundsSinceSave >= 10)
            saveProfile();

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

    // Source select (host insert <-> pink noise, replace-style) + the pink bed's
    // own trim (dsp.md -> audio source, locked). Prototype controls — the styled
    // source/input drawer is the Reflex UI's job (ux.md).
    pinkNoiseButton.setToggleState(processor.isPinkNoiseActive(), juce::dontSendNotification);
    pinkNoiseButton.onClick = [this]
    {
        processor.setSourceSelect(pinkNoiseButton.getToggleState());
    };
    addAndMakeVisible(pinkNoiseButton);

    noiseTrimSlider.setRange(-36.0, 0.0, 0.1);
    noiseTrimSlider.setValue(-19.0, juce::dontSendNotification);
    noiseTrimSlider.setTextValueSuffix(" dB");
    noiseTrimSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 70, 20);
    noiseTrimSlider.onValueChange = [this]
    {
        processor.setNoiseTrimDb((float) noiseTrimSlider.getValue());
    };
    addAndMakeVisible(noiseTrimSlider);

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

    // Initialise the starting level's difficulty up front (the level-up callback only
    // fires *after* a level change, never for the starting level). This also sends the
    // initial (target, Q, gain) parameter set to the processor.
    applyDifficultyForLevel(xpManager.getCurrentLevel(), xpManager.getCurrentBoostGain());

    setSize(600, 400);
}

GamifiedEQAudioProcessorEditor::~GamifiedEQAudioProcessorEditor()
{
    // Editor close is a save point (app.md -> persistence).
    syncProfileFromGame();
    saveProfile();
}

void GamifiedEQAudioProcessorEditor::syncProfileFromGame()
{
    profile.bank.level       = xpManager.getCurrentLevel();
    profile.bank.xpIntoLevel = xpManager.getCurrentXP();
}

void GamifiedEQAudioProcessorEditor::saveProfile()
{
    profileStore.save (profile);
    roundsSinceSave = 0;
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
    pinkNoiseButton.setBounds(middleArea.removeFromTop(buttonHeight).reduced(0, 2));
    noiseTrimSlider.setBounds(middleArea.removeFromTop(buttonHeight).reduced(0, 2));
    nextLevelButton.setBounds(middleArea.removeFromTop(buttonHeight).reduced(0, 2));

    // Place target frequency label in top-left corner (optional)
    targetFrequencyLabel.setBounds(10, 10, 150, 30);
}
