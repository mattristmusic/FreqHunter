#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "SpectrumComponent.h"


//==============================================================================
class GamifiedEQAudioProcessorEditor  : public juce::AudioProcessorEditor,
                                        
                                          public juce::ComboBox::Listener
{
public:
    GamifiedEQAudioProcessorEditor (GamifiedEQAudioProcessor&);
    ~GamifiedEQAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    // Button and ComboBox callbacks.

    void comboBoxChanged (juce::ComboBox* comboBoxThatHasChanged) override;
    
   

private:
    GamifiedEQAudioProcessor& processor;

    // GUI Components:
    juce::Slider frequencySlider;
    juce::Label frequencyLabel;
    juce::TextButton submitButton { "Submit Guess" };
    juce::ComboBox difficultyComboBox;
    juce::Label scoreLabel;
    juce::Label streakLabel;
    juce::Label targetFrequencyLabel; // for display/debugging
    
        // Inside your GamifiedEQAudioProcessorEditor class:
juce::ToggleButton bypassButton { "Bypass" };

// Inside your GamifiedEQAudioProcessorEditor class:
std::unique_ptr<SpectrumComponent> spectrumComponent;

    // Game state variables:
    int currentStreak = 0;
    int score = 0;
    // Difficulty represented as margins in octaves:
    enum Difficulty { Easy, Medium, Hard };
    Difficulty currentDifficulty = Medium;
    // Acceptable margin (in octaves) for each difficulty:
    float marginEasy = 1.0f;    // ±1 octave
    float marginMedium = 0.67f; // ±2/3 octave
    float marginHard = 0.5f;    // ±0.5 octave

    // Utility function: generate a new random target frequency (20 Hz to 20,000 Hz)
double generateNewTargetFrequency()
{
    const double minFreq = 20.0;
    const double maxFreq = 20000.0;
    const double minLog = std::log10(minFreq);
    const double maxLog = std::log10(maxFreq);
    const double rejectionProbability = 0.5; // 50% chance to reject a candidate in 20-50 Hz

    double freq = 0.0;
    do
    {
        double randVal = juce::Random::getSystemRandom().nextDouble(); // uniform in [0, 1)
        double biasedRandVal = std::pow(randVal, 2.0); // square it to bias toward lower frequencies
        double freqLog = minLog + biasedRandVal * (maxLog - minLog);
        freq = std::pow(10.0, freqLog);
    }
    // If freq is in 20-50 Hz, then with 'rejectionProbability' reject it and re-sample.
    while (freq >= 20.0 && freq < 50.0 &&
           juce::Random::getSystemRandom().nextDouble() < rejectionProbability);

    return freq;
}


    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GamifiedEQAudioProcessorEditor)
};
