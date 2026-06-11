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
    void mouseUp (const juce::MouseEvent& event) override;
    void mouseMove (const juce::MouseEvent& event) override;
    void mouseEnter (const juce::MouseEvent& event) override;
    void mouseExit (const juce::MouseEvent& event) override;
    
    // Returns the current guessed frequency.
    double getGuessFrequency() const;
    
    // Callback invoked when a guess is submitted.
    std::function<void(double)> onGuessSubmitted;
    
    // Set the difficulty margin (in octaves) that affects the bell curve width.
    void setDifficultyMargin(double margin);
    
    // Flash the bell curve with a specified colour (for feedback).
    void flashBell(const juce::Colour& newColour);
    
    // Reveal the target frequency on the spectrum.
    void revealTargetFrequency(double freq);
    
    // Timer callback.
    void timerCallback() override;
    
    // Set the peak boost gain (in dB) for the bell curve.
    void setPeakGainDB(float newPeakDB) { peakGainDB = newPeakDB; repaint(); }
    
private:
    double guessFrequency = 1000.0; // Last confirmed guess.
    double hoverX = -1.0;           // Current mouse x–position.
    bool isMouseHovering = false;   // Whether the mouse is over the component.
    
    // Difficulty margin in octaves (e.g. 1.0 for Easy, 0.67 for Medium, etc.).
    double difficultyMargin = 1.0;
    
    // Current bell curve colour for the guess (flashes on feedback).
    juce::Colour currentBellColour = juce::Colours::yellow;
    
    // For target frequency reveal.
    double mysteryTargetFrequency = 0.0;
    bool revealTarget = false;
    
    // The peak boost gain (in dB) to be displayed by the Gaussian curve.
    float peakGainDB = 12.0f;
    
    // Utility functions for logarithmic mapping.
    double frequencyToX(double freq, int width);
    double xToFrequency(double x, int width);
    
    // Move the guess crosshair to a mouse position (preview only — does not commit).
    void updatePreviewFromMouse(const juce::MouseEvent& event);
    
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpectrumComponent)
};
