#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>
#include "SpectrumComponent.h"

GamifiedEQAudioProcessorEditor::GamifiedEQAudioProcessorEditor (GamifiedEQAudioProcessor& p)
    : AudioProcessorEditor(p), processor(p)
{
    // Configure the frequency slider.
  //  frequencySlider.setRange (20, 20000, 1);
  //  frequencySlider.setValue (1000);
  //  frequencySlider.setSkewFactorFromMidPoint (1000); // 1000 Hz is the midpoint in the logarithmic scale.
 //   frequencySlider.setTextValueSuffix (" Hz");
 //   addAndMakeVisible (frequencySlider);

  //  frequencyLabel.setText ("Your Guess:", juce::dontSendNotification);
 //   addAndMakeVisible (frequencyLabel);
    
        // Create and add the SpectrumComponent.
    spectrumComponent = std::make_unique<SpectrumComponent>();
    addAndMakeVisible(spectrumComponent.get());

    spectrumComponent->onGuessSubmitted = [this](double guess)
{
    double target = processor.targetFrequency;
    // Calculate the octave difference.
    double diffOctaves = std::abs(std::log2(guess) - std::log2(target));
    
    // Choose the margin based on the current difficulty.
    float currentMargin = (currentDifficulty == Easy) ? marginEasy :
                          (currentDifficulty == Medium) ? marginMedium : marginHard;
    
    if (diffOctaves <= currentMargin)
    {
         // Correct guess: update streak and score.
         currentStreak++;
         score += currentStreak;
         spectrumComponent->flashBell(juce::Colours::green);
    }
    else
    {
         // Incorrect guess: reset the streak.
         currentStreak = 0;
         // Optionally, reset the score as well.
         // score = 0;
         spectrumComponent->flashBell(juce::Colours::red);
         spectrumComponent->revealTargetFrequency(processor.targetFrequency);

    }
    
    // Update GUI labels.
    scoreLabel.setText("Score: " + juce::String(score), juce::dontSendNotification);
    streakLabel.setText("Streak: " + juce::String(currentStreak), juce::dontSendNotification);
    
    // Generate a new target frequency, update the boost filter, and update the display.
    processor.targetFrequency = generateNewTargetFrequency();
    processor.updateBoostFilter(processor.targetFrequency);
    targetFrequencyLabel.setText("Target: " + juce::String(processor.targetFrequency, 2) + " Hz", juce::dontSendNotification);
};



    // Configure the difficulty combo box.
    difficultyComboBox.addItem ("Easy", 1); //±1 octave + 8db
    difficultyComboBox.addItem ("Medium", 2); // (±2/3 octave) + 6db
    difficultyComboBox.addItem ("Hard", 3); //(±1/2 octave) +3db
    difficultyComboBox.setSelectedId (2); // default to Medium
    difficultyComboBox.addListener (this);
    addAndMakeVisible (difficultyComboBox);

    // Configure score and streak labels.
    scoreLabel.setText ("Score: 0", juce::dontSendNotification);
    addAndMakeVisible (scoreLabel);

    streakLabel.setText ("Streak: 0", juce::dontSendNotification);
    addAndMakeVisible (streakLabel);

    // Configure target frequency label.
    targetFrequencyLabel.setText ("Target: 1000 Hz", juce::dontSendNotification);
    addAndMakeVisible (targetFrequencyLabel);

    // Set an initial target frequency and update the boost filter.
    processor.targetFrequency = generateNewTargetFrequency();
    processor.updateBoostFilter(processor.targetFrequency);
    targetFrequencyLabel.setText ("Target: " + juce::String(processor.targetFrequency, 2) + " Hz", juce::dontSendNotification);

    setSize (600, 400);
    
    bypassButton.setToggleState(false, juce::dontSendNotification); // false = boost active by default
    bypassButton.setButtonText("Bypass");
    bypassButton.onClick = [this]
{
    // When toggled on, bypass the boost filter (i.e., boostActive = false).
    processor.boostActive = !bypassButton.getToggleState();
};
addAndMakeVisible(bypassButton);
    
    
    
}

GamifiedEQAudioProcessorEditor::~GamifiedEQAudioProcessorEditor()
{
}

void GamifiedEQAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::darkgrey);
    // You could add additional visuals (like a frequency grid) here.
}

void GamifiedEQAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced(10);
    
    // Place the SpectrumComponent at the top.
    spectrumComponent->setBounds(area.removeFromTop(300));
    
    // Allocate a row for the labels (score and streak).
    auto labelsRow = area.removeFromTop(50);
    scoreLabel.setBounds(labelsRow.removeFromLeft(150));
    streakLabel.setBounds(labelsRow.removeFromLeft(150));
    
    // Allocate a row for the controls (bypass button and difficulty combo).
    auto controlsRow = area.removeFromTop(50);
    bypassButton.setBounds(controlsRow.removeFromLeft(150).reduced(5));
    // Increase width for the difficulty combo box:
    difficultyComboBox.setBounds(controlsRow.removeFromLeft(200).reduced(10));
}


void GamifiedEQAudioProcessorEditor::comboBoxChanged (juce::ComboBox* comboBoxThatHasChanged)
{
    if (comboBoxThatHasChanged == &difficultyComboBox)
    {
        int selectedId = difficultyComboBox.getSelectedId();
        if (selectedId == 1) // Easy
        {
            currentDifficulty = Easy;
            processor.boostGainForDifficulty = 8.0f;   // e.g. 8 dB for Easy
            spectrumComponent->setDifficultyMargin(1.0);
            spectrumComponent->setPeakGainDB(processor.boostGainForDifficulty);
        }
        else if (selectedId == 2) // Medium
        {
            currentDifficulty = Medium;
            processor.boostGainForDifficulty = 6.0f;   // e.g. 6 dB
            spectrumComponent->setDifficultyMargin(0.67);
            spectrumComponent->setPeakGainDB(processor.boostGainForDifficulty);
        }
        else if (selectedId == 3) // Hard
        {
            currentDifficulty = Hard;
            processor.boostGainForDifficulty = 3.0f;   // e.g. 3 dB
            spectrumComponent->setDifficultyMargin(0.5);
            spectrumComponent->setPeakGainDB(processor.boostGainForDifficulty);
        }

        // Optionally update your filter immediately:
        processor.updateBoostFilter(processor.targetFrequency);
    }
}