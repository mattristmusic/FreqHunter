#include "SpectrumComponent.h"
#include <cmath>

namespace
{
    // Map frequency (20 Hz to 20 kHz) to an x–coordinate (logarithmic scale).
    float freqToX_ProQ(double freq, float width)
    {
        const double minFreq = 20.0, maxFreq = 20000.0;
        double minLog = std::log10(minFreq);
        double maxLog = std::log10(maxFreq);
        double freqLog = std::log10(freq);
        double proportion = (freqLog - minLog) / (maxLog - minLog);
        return static_cast<float>(proportion * width);
    }
    
    // Map a dB value to a y–coordinate (top = +12 dB, bottom = -12 dB).
    float dBToY_ProQ(float dB, float height)
    {
        const float topDB = 12.0f, botDB = -12.0f;
        float proportion = juce::jmap(dB, topDB, botDB, 0.0f, 1.0f);
        return proportion * height;
    }
    
    /** 
        Returns a smooth Gaussian-shaped gain (in dB) for the bell curve.
        - At freq == centerFreq, the gain equals peakGainDB.
        - The gain tapers off smoothly in octaves.
        - 'difficultyMargin' controls how far (in octaves) from centerFreq the gain drops.
    */
    static float getGaussianGainDB(double freq, double centerFreq, float peakGainDB, float difficultyMargin)
    {
        if (peakGainDB <= 0.0f)
            return 0.0f;
        if (difficultyMargin <= 0.0)
            difficultyMargin = 0.001;
        
        double distOct = std::log2(freq / centerFreq);
        // Choose sigma so that the gain falls to ~1% of peakGainDB at |distOct| = difficultyMargin.
        float k = std::sqrt(-2.f * std::log(0.01f)); // approximately 3.034
        float sigma = (float)difficultyMargin / k;
        float gain = peakGainDB * std::exp(-0.5f * (float)(distOct * distOct) / (sigma * sigma));
        if (gain < 0.001f)
            gain = 0.0f;
        return gain;
    }
}

SpectrumComponent::SpectrumComponent()
    : guessFrequency(1000.0), hoverX(-1.0), isMouseHovering(false),
      difficultyMargin(1.0), currentBellColour(juce::Colours::yellow),
      mysteryTargetFrequency(0.0), revealTarget(false), peakGainDB(12.0f)
{
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

SpectrumComponent::~SpectrumComponent()
{
    stopTimer();
}

void SpectrumComponent::setDifficultyMargin(double margin)
{
    difficultyMargin = margin;
    repaint();
}

void SpectrumComponent::flashBell(const juce::Colour& newColour)
{
    currentBellColour = newColour;
    repaint();
    startTimer(300);
}

void SpectrumComponent::revealTargetFrequency(double freq)
{
    mysteryTargetFrequency = freq;
    revealTarget = true;
    repaint();
    startTimer(1000);
}

void SpectrumComponent::timerCallback()
{
    if (revealTarget)
        revealTarget = false;
    currentBellColour = juce::Colours::yellow;
    stopTimer();
    repaint();
}

void SpectrumComponent::paint(juce::Graphics& g)
{
    const float w = (float)getWidth();
    const float h = (float)getHeight();
    
    // 1) Draw Background Gradient.
    {
        juce::ColourGradient bgGrad(juce::Colours::black, 0, 0,
                                      juce::Colour::fromRGB(30, 30, 30), 0, h, false);
        g.setGradientFill(bgGrad);
        g.fillRect(getLocalBounds());
    }
    
    // 2) Draw Horizontal dB Grid Lines (+12 dB to -12 dB, every 3 dB).
    {
        g.setColour(juce::Colours::darkgrey.withAlpha(0.4f));
        std::vector<float> dBValues = {12.f, 9.f, 6.f, 3.f, 0.f, -3.f, -6.f, -9.f, -12.f};
        for (auto dB : dBValues)
        {
            float y = dBToY_ProQ(dB, h);
            g.drawLine(0, y, w, y, 1.0f);
            g.setColour(juce::Colours::grey);
            g.drawText(juce::String(dB, 0) + " dB", (int)w - 40, (int)y - 8, 40, 16, juce::Justification::centredRight);
            g.setColour(juce::Colours::darkgrey.withAlpha(0.4f));
        }
    }
    
    // 3) Draw Vertical Frequency Grid Lines (20 Hz to 20 kHz, log scale).
    {
        g.setColour(juce::Colours::darkgrey.withAlpha(0.4f));
        std::vector<double> freqMarkers = {20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000};
        for (auto freq : freqMarkers)
        {
            float x = freqToX_ProQ(freq, w);
            g.drawLine(x, 0, x, h, 1.0f);
            g.setColour(juce::Colours::grey);
            juce::String label = (freq >= 1000.0) ? juce::String(freq/1000.0, 1) + "k" : juce::String(freq, 0);
            g.drawText(label, (int)x - 15, (int)h - 18, 30, 16, juce::Justification::centred);
            g.setColour(juce::Colours::darkgrey.withAlpha(0.4f));
        }
    }
    
    // 4) Draw the Guess Bell Curve using a Gaussian shape.
    {
        float usedPeakGainDB = peakGainDB;
        float widthInOctaves = (float)difficultyMargin;
        float baselineDB = 0.0f;
        float baselineY = dBToY_ProQ(baselineDB, h);
        
        juce::Path strokePath, fillPath;
        const int steps = 200;
        
        // Stroke Path: full Gaussian curve for the guess bell.
        {
            float xStart = freqToX_ProQ(20.0, w);
            float dBStart = getGaussianGainDB(20.0, guessFrequency, usedPeakGainDB, widthInOctaves);
            dBStart = juce::jlimit(-12.f, 12.f, dBStart);
            float yStart = dBToY_ProQ(dBStart, h);
            strokePath.startNewSubPath(xStart, yStart);
            for (int i = 1; i <= steps; ++i)
            {
                double t = (double)i / steps;
                double freq = 20.0 * std::pow(20000.0 / 20.0, t);
                float dBval = getGaussianGainDB(freq, guessFrequency, usedPeakGainDB, widthInOctaves);
                dBval = juce::jlimit(-12.f, 12.f, dBval);
                float x = freqToX_ProQ(freq, w);
                float y = dBToY_ProQ(dBval, h);
                strokePath.lineTo(x, y);
            }
        }
        
        // Fill Path: fill only the region above the 0 dB baseline.
        {
            float xStart = freqToX_ProQ(20.0, w);
            fillPath.startNewSubPath(xStart, baselineY);
            for (int i = 0; i <= steps; ++i)
            {
                double t = (double)i / steps;
                double freq = 20.0 * std::pow(20000.0 / 20.0, t);
                float dBval = getGaussianGainDB(freq, guessFrequency, usedPeakGainDB, widthInOctaves);
                dBval = juce::jlimit(-12.f, 12.f, dBval);
                float x = freqToX_ProQ(freq, w);
                float y = dBToY_ProQ(dBval, h);
                if (dBval < baselineDB)
                    y = baselineY;
                fillPath.lineTo(x, y);
            }
            float xEnd = freqToX_ProQ(20000.0, w);
            fillPath.lineTo(xEnd, baselineY);
            fillPath.closeSubPath();
        }
        
        g.setColour(currentBellColour.withAlpha(0.3f));
        g.fillPath(fillPath);
        g.setColour(currentBellColour);
        g.strokePath(strokePath, juce::PathStrokeType(2.0f));
    }
    
    // 5) Draw the Target Bell Curve (revealed on an incorrect guess) as a Gaussian curve.
    //    Only the stroke is drawn in white (no fill) to avoid the diagonal opaque fill artifact.
    if (revealTarget)
    {
        float usedPeakGainDB = peakGainDB;
        float widthInOctaves = (float)difficultyMargin;
        
        juce::Path targetStrokePath;
        const int steps = 200;
        
        {
            float xStart = freqToX_ProQ(20.0, w);
            float dBStart = getGaussianGainDB(20.0, mysteryTargetFrequency, usedPeakGainDB, widthInOctaves);
            dBStart = juce::jlimit(-12.f, 12.f, dBStart);
            float yStart = dBToY_ProQ(dBStart, h);
            targetStrokePath.startNewSubPath(xStart, yStart);
            for (int i = 1; i <= steps; ++i)
            {
                double t = (double)i / steps;
                double freq = 20.0 * std::pow(20000.0 / 20.0, t);
                float dBval = getGaussianGainDB(freq, mysteryTargetFrequency, usedPeakGainDB, widthInOctaves);
                dBval = juce::jlimit(-12.f, 12.f, dBval);
                float x = freqToX_ProQ(freq, w);
                float y = dBToY_ProQ(dBval, h);
                targetStrokePath.lineTo(x, y);
            }
        }
        
        g.setColour(juce::Colours::white);
        g.strokePath(targetStrokePath, juce::PathStrokeType(2.0f));
    }
}

void SpectrumComponent::mouseDown(const juce::MouseEvent& event)
{
    // Press + drag only move the crosshair; the guess commits on release.
    updatePreviewFromMouse(event);
}

void SpectrumComponent::mouseDrag(const juce::MouseEvent& event)
{
    updatePreviewFromMouse(event);
}

void SpectrumComponent::mouseUp(const juce::MouseEvent& event)
{
    if (revealTarget)
        return;

    updatePreviewFromMouse(event);

    // Commit exactly once, on release (hover-preview + click-to-commit).
    if (onGuessSubmitted)
        onGuessSubmitted(guessFrequency);
}

void SpectrumComponent::mouseMove(const juce::MouseEvent& event)
{
    if (!revealTarget)
    {
        hoverX = event.x;
        int width = getWidth();
        double newGuess = xToFrequency(event.x, width);
        guessFrequency = newGuess;
        repaint();
    }
}

void SpectrumComponent::mouseEnter(const juce::MouseEvent& event)
{
    isMouseHovering = true;
    hoverX = event.x;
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
    const double minFreq = 20.0, maxFreq = 20000.0;
    double minLog = std::log10(minFreq);
    double maxLog = std::log10(maxFreq);
    double freqLog = std::log10(freq);
    double proportion = (freqLog - minLog) / (maxLog - minLog);
    return proportion * width;
}

double SpectrumComponent::xToFrequency(double x, int width)
{
    const double minFreq = 20.0, maxFreq = 20000.0;
    double minLog = std::log10(minFreq);
    double maxLog = std::log10(maxFreq);
    double proportion = x / static_cast<double>(width);
    double freqLog = minLog + proportion * (maxLog - minLog);
    return std::pow(10.0, freqLog);
}

void SpectrumComponent::updatePreviewFromMouse(const juce::MouseEvent& event)
{
    if (revealTarget)
        return;
    int width = getWidth();
    // Clamp to the component so a drag/release captured outside still maps in-range.
    double x = juce::jlimit(0.0, (double) width, (double) event.x);
    double newGuess = xToFrequency(x, width);
    guessFrequency = newGuess;
    hoverX = x;
    repaint();
}
