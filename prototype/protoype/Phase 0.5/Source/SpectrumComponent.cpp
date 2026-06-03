#include "SpectrumComponent.h"

SpectrumComponent::SpectrumComponent()
    : guessFrequency(1000.0),
      hoverX(-1.0),
      isMouseHovering(false),
      difficultyMargin(1.0),
      currentBellColour(juce::Colours::yellow),
      mysteryTargetFrequency(0.0),
      revealTarget(false)
{
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

SpectrumComponent::~SpectrumComponent()
{
    stopTimer(); // Ensure the timer is stopped.
}

void SpectrumComponent::setDifficultyMargin(double margin)
{
    difficultyMargin = margin;
    repaint();
}

void SpectrumComponent::flashBell(const juce::Colour& newColour)
{
    // Set the current bell colour to the flash colour.
    currentBellColour = newColour;
    repaint();

    // Start the timer for 300ms; timerCallback will revert the colour.
    startTimer(300);
}

void SpectrumComponent::revealTargetFrequency(double freq)
{
    mysteryTargetFrequency = freq;
    revealTarget = true;
    repaint();

    // Start the timer for 1000ms to clear the reveal.
    startTimer(1000);
}

void SpectrumComponent::timerCallback()
{
    // After the timer, stop revealing the target (if it was revealed)
    // and reset the bell colour back to yellow.
    if (revealTarget)
        revealTarget = false;

    currentBellColour = juce::Colours::yellow;
    stopTimer();
    repaint();
}

void SpectrumComponent::paint(juce::Graphics& g)
{
    auto width  = getWidth();
    auto height = getHeight();

    // Fill background.
    g.fillAll(juce::Colours::black);

    // Draw vertical grid lines and frequency labels.
    std::vector<double> frequencies = { 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000 };
    g.setColour(juce::Colours::darkgrey);

    for (auto freq : frequencies)
    {
        double x = frequencyToX(freq, width);
        g.drawLine((float)x, 0.0f, (float)x, (float)height, 1.0f);

        g.setColour(juce::Colours::white);
        auto label = (freq >= 1000.0) ? juce::String(freq / 1000.0, 1) + "k"
                                     : juce::String((int)freq);
        g.drawText(label, (int)x + 2, height - 20, 40, 20, juce::Justification::left);
        g.setColour(juce::Colours::darkgrey);
    }

    // Draw the interactive bell curve if the mouse is hovering.
    if (isMouseHovering && hoverX >= 0)
    {
        double centerY = height / 2.0;
        // Get frequency corresponding to the mouse pointer.
        double fGuess = xToFrequency(hoverX, width);

        // Calculate an octave range around the guessed frequency.
        double fLower = fGuess / std::pow(2.0, difficultyMargin);
        double fUpper = fGuess * std::pow(2.0, difficultyMargin);

        double xLower = frequencyToX(fLower, width);
        double xUpper = frequencyToX(fUpper, width);

        double bellWidth = xUpper - xLower;
        double sigma     = bellWidth / 2.355;  // Approx: FWHM ≈ 2.355 * sigma
        double amplitude = 20.0;              // Peak height in pixels

        juce::Path bellPath;
        bool firstPoint = true;
        int numPoints = 100;

        for (int i = 0; i <= numPoints; ++i)
        {
            double x  = xLower + (bellWidth * i / (double)numPoints);
            double dx = x - hoverX;
            double yOffset = amplitude * std::exp(-0.5 * (dx * dx) / (sigma * sigma));
            double y = centerY - yOffset;

            if (firstPoint)
            {
                bellPath.startNewSubPath((float)x, (float)y);
                firstPoint = false;
            }
            else
            {
                bellPath.lineTo((float)x, (float)y);
            }
        }

        // Close the path down to the bottom of the component.
        bellPath.lineTo((float)xUpper, (float)height);
        bellPath.lineTo((float)xLower, (float)height);
        bellPath.closeSubPath();

        g.setColour(currentBellColour.withAlpha(0.3f));
        g.fillPath(bellPath);
        g.setColour(currentBellColour);
        g.strokePath(bellPath, juce::PathStrokeType(2.0f));
    }

    // If the target frequency is revealed, draw a vertical marker.
    if (revealTarget)
    {
        double targetX = frequencyToX(mysteryTargetFrequency, width);
        g.setColour(juce::Colours::cyan);
        g.drawLine((float)targetX, 0.0f, (float)targetX, (float)height, 2.0f);
    }
}

void SpectrumComponent::mouseDown(const juce::MouseEvent& event)
{
    updateGuessFromMouse(event);
}

void SpectrumComponent::mouseDrag(const juce::MouseEvent& event)
{
    updateGuessFromMouse(event);
}

void SpectrumComponent::mouseMove(const juce::MouseEvent& event)
{
    // Only update hover position if the target reveal is not active.
    if (! revealTarget)
    {
        hoverX = (double) event.x;
        repaint();
    }
}

void SpectrumComponent::mouseEnter(const juce::MouseEvent& event)
{
    isMouseHovering = true;
    hoverX = (double) event.x;
    repaint();
}

void SpectrumComponent::mouseExit(const juce::MouseEvent& event)
{
    isMouseHovering = false;
    repaint();
}

double SpectrumComponent::getGuessFrequency() const
{
    return guessFrequency;
}

double SpectrumComponent::frequencyToX(double freq, int width)
{
    const double minFreq = 20.0;
    const double maxFreq = 20000.0;
    double minLog = std::log10(minFreq);
    double maxLog = std::log10(maxFreq);
    double freqLog = std::log10(freq);
    double proportion = (freqLog - minLog) / (maxLog - minLog);
    return proportion * (double) width;
}

double SpectrumComponent::xToFrequency(double x, int width)
{
    const double minFreq = 20.0;
    const double maxFreq = 20000.0;
    double minLog = std::log10(minFreq);
    double maxLog = std::log10(maxFreq);
    double proportion = x / (double) width;
    double freqLog = minLog + proportion * (maxLog - minLog);
    return std::pow(10.0, freqLog);
}

void SpectrumComponent::updateGuessFromMouse(const juce::MouseEvent& event)
{
    // If the target marker is currently visible, do not update the guess.
    if (revealTarget)
        return;

    int width = getWidth();
    double newGuess = xToFrequency((double) event.x, width);
    guessFrequency = newGuess;
    hoverX = (double) event.x;
    repaint();

    // Immediately submit the guess via the callback, if one is set.
    if (onGuessSubmitted)
        onGuessSubmitted(guessFrequency);
}
