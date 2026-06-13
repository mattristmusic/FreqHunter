#include "PluginEditor.h"
#include "BinaryData.h"
#include <cmath>
#include <cstring>

namespace
{
    constexpr const char* kControlEvent  = "fhControl";
    constexpr const char* kSpectrumEvent = "fhSpectrum";
}

GamifiedEQAudioProcessorEditor::GamifiedEQAudioProcessorEditor (GamifiedEQAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    fftTime.assign ((size_t) kFftSize, 0.0f);
    fftWork.assign ((size_t) kFftSize * 2, 0.0f);
    displayDb.assign ((size_t) kDisplayBins, kDbFloor);

    using Options = juce::WebBrowserComponent::Options;
    webView = std::make_unique<juce::WebBrowserComponent> (
        Options{}
            .withNativeIntegrationEnabled()
            .withResourceProvider ([this] (const auto& url) { return provideResource (url); })
            // Startup data the UI reads from window.__JUCE__.initialisationData.
            .withInitialisationData ("sampleRate", processor.getCurrentSampleRate())
            .withInitialisationData ("fftSize",    kFftSize)
            .withInitialisationData ("profile",    profileStore.loadProfileJson())
            // JS -> C++ control (one channel, dispatched by cmd in handleControlEvent).
            .withEventListener (kControlEvent,
                                [this] (const juce::var& v) { handleControlEvent (v); }));

    addAndMakeVisible (*webView);
    webView->goToURL (webView->getResourceProviderRoot());

    setResizable (true, true);
    setResizeLimits (640, 420, 1920, 1200);
    setSize (900, 600);

    startTimerHz (30);   // spectrum frame rate
}

GamifiedEQAudioProcessorEditor::~GamifiedEQAudioProcessorEditor()
{
    stopTimer();
}

void GamifiedEQAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff070612));   // bg; the WebView covers it once loaded
}

void GamifiedEQAudioProcessorEditor::resized()
{
    if (webView != nullptr)
        webView->setBounds (getLocalBounds());
}

//==============================================================================
// C++ -> JS: window + FFT the latest audio off the audio thread, log-bin onto
// the shared display grid, and push the frame. Mirrors web rebinLinearToLog().

void GamifiedEQAudioProcessorEditor::timerCallback()
{
    if (webView == nullptr)
        return;

    processor.copyLatestAnalysisSamples (fftTime.data(), kFftSize);

    window.multiplyWithWindowingTable (fftTime.data(), (size_t) kFftSize);
    std::fill (fftWork.begin(), fftWork.end(), 0.0f);
    std::memcpy (fftWork.data(), fftTime.data(), sizeof (float) * (size_t) kFftSize);
    fft.performFrequencyOnlyForwardTransform (fftWork.data());   // |X[k]| in [0 .. N/2]

    const double sr        = processor.getCurrentSampleRate();
    const double hzPerBin  = sr / (double) kFftSize;
    const int    halfBins  = kFftSize / 2;
    const double logMin    = std::log2 ((double) kDisplayFMin);
    const double logMax    = std::log2 ((double) kDisplayFMax);
    const float  magScale  = 2.0f / (float) kFftSize;            // ~ full-scale normalisation

    for (int i = 0; i < kDisplayBins; ++i)
    {
        const double t0 = (double) i / (double) kDisplayBins;
        const double t1 = (double) (i + 1) / (double) kDisplayBins;
        const double f0 = std::exp2 (logMin + t0 * (logMax - logMin));
        const double f1 = std::exp2 (logMin + t1 * (logMax - logMin));

        int lo = (int) std::floor (f0 / hzPerBin);
        int hi = (int) std::ceil  (f1 / hzPerBin);
        lo = juce::jlimit (0, halfBins - 1, lo);
        hi = juce::jlimit (lo + 1, halfBins, hi);

        double sum = 0.0;
        for (int b = lo; b < hi; ++b)
            sum += fftWork[(size_t) b];
        const float mag = (float) (sum / (double) (hi - lo)) * magScale;

        displayDb[(size_t) i] = mag > 1.0e-6f
            ? juce::jmax (kDbFloor, juce::Decibels::gainToDecibels (mag))
            : kDbFloor;
    }

    juce::Array<juce::var> arr;
    arr.ensureStorageAllocated (kDisplayBins);
    for (float db : displayDb)
        arr.add (db);

    auto* obj = new juce::DynamicObject();
    obj->setProperty ("db", juce::var (std::move (arr)));
    webView->emitEventIfBrowserIsVisible (kSpectrumEvent, juce::var (obj));
}

//==============================================================================
// JS -> C++: one event channel, dispatched by cmd. The UI draws the target and
// computes (Q, gain); the DSP just executes the filter (app.md control contract).

void GamifiedEQAudioProcessorEditor::handleControlEvent (const juce::var& payload)
{
    const juce::String cmd = payload.getProperty ("cmd", {}).toString();

    if (cmd == "setBoost")
    {
        processor.setBoostParameters ((double) payload.getProperty ("targetHz", 1000.0),
                                      (float)  (double) payload.getProperty ("q", 0.5),
                                      (float)  (double) payload.getProperty ("gainDb", 18.0));
    }
    else if (cmd == "setBoostActive")
    {
        processor.setBoostActive ((bool) payload.getProperty ("on", true));
    }
    else if (cmd == "setSource")
    {
        processor.setPinkNoiseActive (payload.getProperty ("kind", "insert").toString() == "pink");
    }
    else if (cmd == "setPinkTrim")
    {
        processor.setPinkNoiseTrimDb ((float) (double) payload.getProperty ("db", -18.0));
    }
    else if (cmd == "saveProfile")
    {
        profileStore.saveProfileJson (payload.getProperty ("json", {}).toString());
    }
}

//==============================================================================
// Resource provider: serve the bundled web UI from BinaryData.
//
// juce_add_binary_data flattens the tree to basenames, so we match the request's
// last path segment against BinaryData::originalFilenames (basenames are unique
// across web/). ES module imports resolve to absolute paths; stripping to the
// basename serves the right file regardless of the flattening.

std::optional<juce::WebBrowserComponent::Resource>
GamifiedEQAudioProcessorEditor::provideResource (const juce::String& path) const
{
    juce::String name = path.fromLastOccurrenceOf ("/", false, false);
    if (name.isEmpty())              // root request -> the entry document
        name = "index.html";
    name = name.upToFirstOccurrenceOf ("?", false, false);   // drop any query

    for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
    {
        if (juce::String (BinaryData::originalFilenames[i]) == name)
        {
            int size = 0;
            if (const char* data = BinaryData::getNamedResource (BinaryData::namedResourceList[i], size))
            {
                std::vector<std::byte> bytes ((size_t) size);
                std::memcpy (bytes.data(), data, (size_t) size);
                return juce::WebBrowserComponent::Resource {
                    std::move (bytes),
                    juce::String (mimeForExtension (name.fromLastOccurrenceOf (".", false, false))) };
            }
        }
    }
    return std::nullopt;
}

const char* GamifiedEQAudioProcessorEditor::mimeForExtension (const juce::String& ext)
{
    const auto e = ext.toLowerCase();
    if (e == "html") return "text/html";
    if (e == "css")  return "text/css";
    if (e == "mjs" || e == "js") return "text/javascript";   // ES modules need a JS mime
    if (e == "json") return "application/json";
    if (e == "svg")  return "image/svg+xml";
    if (e == "woff2") return "font/woff2";
    if (e == "ttf")  return "font/ttf";
    return "application/octet-stream";
}
