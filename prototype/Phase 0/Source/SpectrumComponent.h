#pragma once

#include <JuceHeader.h>
#include <cmath>
#include <vector>
#include <functional>

class SpectrumComponent : public juce::Component,
                          public juce::Timer
{
public:
    SpectrumComponent();
    ~SpectrumComponent() override;

    void paint (juce::Graphics& g) override;

    // Mouse events.
    void mouseDown (const juce::MouseEvent& event) override;
    void mouseDrag (const juce::MouseEvent& event) override;
    void mouseMove (const juce::MouseEvent& event) override;
    void mouseEnter (const juce::MouseEvent& event) override;
    void mouseExit (const juce::MouseEvent& event) override;
    
    // Returns the current guessed frequency.
    double getGuessFrequency() const;
    
    // Callback invoked when a guess is submitted.
    std::function<void(double)> onGuessSubmitted;
    
    // Set the difficulty margin (in octaves) affecting the bell width.
    void setDifficultyMargin(double margin);
    
    // Flash the bell curve with a specified colour.
    void flashBell(const juce::Colour& newColour);
    
    // Reveal the target frequency on the spectrum.
    void revealTargetFrequency(double freq);
    
    // Timer callback.
    void timerCallback() override;
    
    // Set the peak boost (in dB) that the bell curve should display.
    void setPeakGainDB(float newPeakDB)
    {
        peakGainDB = newPeakDB;
        repaint();
    }
    
private:
    double guessFrequency = 1000.0; // Last confirmed guess.
    double hoverX = -1.0;           // Current mouse x–position.
    bool isMouseHovering = false;   // True when the mouse is over the component.
    
    // Difficulty margin in octaves (e.g., 1.0 for Easy, 0.67 for Medium, etc.).
    double difficultyMargin = 1.0;  // Default value.
    
    // Color used for the bell curve (flashes on guess).
    juce::Colour currentBellColour = juce::Colours::yellow;
    
    // For target frequency reveal.
    double mysteryTargetFrequency = 0.0;
    bool revealTarget = false;
    
    // The boost gain in dB to be displayed at the peak.
    float peakGainDB = 12.0f;  // Default; will be updated via setPeakGainDB().
    
    // Internal helpers for mapping.
    double frequencyToX(double freq, int width);
    double xToFrequency(double x, int width);
    void updateGuessFromMouse(const juce::MouseEvent& event);
    
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpectrumComponent)
};
