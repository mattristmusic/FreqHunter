#pragma once

#include <JuceHeader.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include <juce_dsp/juce_dsp.h>
#include <optional>
#include <vector>
#include "PluginProcessor.h"
#include "ProfileStore.h"

/*
    The editor is now a thin host for the shared WebView UI (the same
    HTML/Canvas/JS front-end as the free browser build, bundled under web/ and
    served from a local origin — app.md -> integration shape). The JUCE-native
    SpectrumComponent/XPManager UI is gone; all game flow, scoring, and rendering
    live in the WebView. This class only:

      • serves the bundled UI assets (resource provider over BinaryData),
      • bridges control events JS -> C++ (fhControl) to the DSP,
      • runs the FFT off the audio thread and pushes spectrum frames C++ -> JS
        (fhSpectrum), so the plugin scope matches the browser build's,
      • loads/saves the global profile through ProfileStore.

    ⚠️ The WebView bridge follows the JUCE 8 juce_gui_extra API; it can't be
    compiled in this environment (needs JUCE + WebKitGTK/WebView2). CI is the
    first real build — pin any API drift there.
*/
class GamifiedEQAudioProcessorEditor  : public juce::AudioProcessorEditor,
                                        private juce::Timer
{
public:
    explicit GamifiedEQAudioProcessorEditor (GamifiedEQAudioProcessor&);
    ~GamifiedEQAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;                            // C++ -> JS spectrum push
    void handleControlEvent (const juce::var& payload);       // JS -> C++ control
    std::optional<juce::WebBrowserComponent::Resource> provideResource (const juce::String& path) const;
    static const char* mimeForExtension (const juce::String& ext);

    GamifiedEQAudioProcessor& processorRef;
    ProfileStore profileStore;

    // Spectrum analysis on the message thread (the audio thread only fills the
    // processorRef's ring; we read + FFT here). Grid matches web/src/logic/spectrum.mjs.
    static constexpr int kFftOrder    = 12;          // 4096-point
    static constexpr int kFftSize     = 1 << kFftOrder;
    static constexpr int kDisplayBins = 256;         // == DISPLAY_BINS in the web UI
    static constexpr float kDisplayFMin = 20.0f;
    static constexpr float kDisplayFMax = 20000.0f;
    static constexpr float kDbFloor   = -100.0f;

    juce::dsp::FFT fft { kFftOrder };
    juce::dsp::WindowingFunction<float> window { (size_t) kFftSize,
                                                 juce::dsp::WindowingFunction<float>::hann };
    std::vector<float> fftTime;    // kFftSize windowed samples
    std::vector<float> fftWork;    // 2*kFftSize FFT scratch (magnitudes in first half)
    std::vector<float> displayDb;  // kDisplayBins display-ready magnitudes

    // Parameter reconciliation cache for fhParams
    float lastInputTrim = -1000.0f;
    float lastNoiseTrim = -1000.0f;
    bool  lastSourcePink = false;
    bool  lastAutoGain = false;
    bool  lastBoostActive = true;
    bool  lastMuted = false;

    std::unique_ptr<juce::WebBrowserComponent> webView;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GamifiedEQAudioProcessorEditor)
};
