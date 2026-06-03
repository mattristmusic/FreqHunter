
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
    
    // Returns the current guessed frequency (set on click).
    double getGuessFrequency() const;
    
    // Callback invoked when a guess is submitted.
    std::function<void(double)> onGuessSubmitted;
    
    // Set the difficulty margin (in octaves) that will affect the bell curve width.
    void setDifficultyMargin(double margin);
    
    // Flash the bell curve with a specified colour (for correct/incorrect feedback).
    void flashBell(const juce::Colour& newColour);
    
    // Reveal the target (mystery) frequency on the spectrum.
    void revealTargetFrequency(double freq);
    
    // Timer callback (only one implementation here).
    void timerCallback() override;
    
private:
    double guessFrequency = 1000.0; // Last confirmed guess.
    double hoverX = -1.0;           // Current mouse x–position.
    bool isMouseHovering = false;   // True when the mouse is over the component.
    
    // Difficulty margin in octaves (e.g., 1.0 for Easy, 0.67 for Medium, 0.5 for Hard).
    double difficultyMargin = 1.0; // Default to Easy.
    
    // Current bell curve colour; default is yellow.
    juce::Colour currentBellColour = juce::Colours::yellow;
    
    // For target frequency reveal.
    double mysteryTargetFrequency = 0.0;
    bool revealTarget = false;

    // Utility functions for logarithmic mapping.
    double frequencyToX(double freq, int width);
    double xToFrequency(double x, int width);
    
    // Update the guess based on a mouse event (called on mouseDown/Drag).
    void updateGuessFromMouse(const juce::MouseEvent& event);
};
