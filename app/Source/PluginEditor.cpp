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
    : AudioProcessorEditor (&p), processorRef (p)
{
    fftTime.assign ((size_t) kFftSize, 0.0f);
    fftWork.assign ((size_t) kFftSize * 2, 0.0f);
    displayDb.assign ((size_t) kDisplayBins, kDbFloor);

    using Options = juce::WebBrowserComponent::Options;

    // WebView2 (Windows): point the user-data folder at a writable per-user
    // location so DAWs installed under Program Files don't make the default
    // non-writable and fail to initialise the WebView.
    const auto webView2DataDir =
        juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
            .getChildFile ("FreqHunter")
            .getChildFile ("WebView2");

    webView = std::make_unique<juce::WebBrowserComponent> (
        Options{}
            .withNativeIntegrationEnabled()
            .withWinWebView2Options (Options::WinWebView2{}.withUserDataFolder (webView2DataDir))
            .withResourceProvider ([this] (const auto& url) { return provideResource (url); })
            // Startup data the UI reads from window.__JUCE__.initialisationData.
            .withInitialisationData ("sampleRate", processorRef.getCurrentSampleRate())
            .withInitialisationData ("fftSize",    kFftSize)
            .withInitialisationData ("profile",    profileStore.loadProfileJson())
            .withInitialisationData ("params", [this]() {
                auto* paramsObj = new juce::DynamicObject();
                paramsObj->setProperty ("inputTrim", processorRef.apvts.getRawParameterValue("inputTrim")->load());
                paramsObj->setProperty ("noiseTrim", processorRef.apvts.getRawParameterValue("noiseTrim")->load());
                paramsObj->setProperty ("sourceSelect", processorRef.apvts.getRawParameterValue("sourceSelect")->load() != 0.0f ? "pink" : "insert");
                paramsObj->setProperty ("autoGain", processorRef.apvts.getRawParameterValue("autoGainEnabled")->load() != 0.0f);
                paramsObj->setProperty ("boostActive", processorRef.apvts.getRawParameterValue("bypass")->load() == 0.0f);
                paramsObj->setProperty ("mute", processorRef.isMasterMuted());
                return juce::var (paramsObj);
            }())
            // JS -> C++ control (one channel, dispatched by cmd in handleControlEvent).
            .withEventListener (kControlEvent,
                                [this] (const juce::var& v) { handleControlEvent (v); }));

    addAndMakeVisible (*webView);
    webView->goToURL (webView->getResourceProviderRoot());

    setResizable (true, true);
    setResizeLimits (640, 420, 1920, 1200);
    setSize (1200, 800);

    startTimerHz (20);   // spectrum frame rate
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

    processorRef.copyLatestAnalysisSamples (fftTime.data(), kFftSize);

    window.multiplyWithWindowingTable (fftTime.data(), (size_t) kFftSize);
    std::fill (fftWork.begin(), fftWork.end(), 0.0f);
    std::memcpy (fftWork.data(), fftTime.data(), sizeof (float) * (size_t) kFftSize);
    fft.performFrequencyOnlyForwardTransform (fftWork.data());   // |X[k]| in [0 .. N/2]

    const int    halfBins  = kFftSize / 2;
    const float  magScale  = 2.0f / (float) kFftSize;            // ~ full-scale normalisation

    juce::Array<juce::var> arr;
    arr.ensureStorageAllocated (halfBins);

    for (int i = 0; i < halfBins; ++i)
    {
        const float mag = fftWork[(size_t) i] * magScale;
        const float db = mag > 1.0e-6f ? juce::jmax (kDbFloor, juce::Decibels::gainToDecibels (mag)) : kDbFloor;
        arr.add (db);
    }

    auto* obj = new juce::DynamicObject();
    obj->setProperty ("db", juce::var (std::move (arr)));
    obj->setProperty ("sampleRate", processorRef.getCurrentSampleRate());
    obj->setProperty ("peakDb", processorRef.inputPeakDb.load());
    webView->emitEventIfBrowserIsVisible (kSpectrumEvent, juce::var (obj));

    // Parameter reconciliation: push fhParams if APVTS state drifted
    const float inputTrim = processorRef.apvts.getRawParameterValue ("inputTrim")->load();
    const float noiseTrim = processorRef.apvts.getRawParameterValue ("noiseTrim")->load();
    const bool  sourcePink = processorRef.apvts.getRawParameterValue ("sourceSelect")->load() != 0.0f;
    const bool  autoGain = processorRef.apvts.getRawParameterValue ("autoGainEnabled")->load() != 0.0f;
    const bool  boostActive = processorRef.apvts.getRawParameterValue ("bypass")->load() == 0.0f;
    const bool  muted = processorRef.isMasterMuted();

    const bool inputTrimChanged = std::abs (inputTrim - lastInputTrim) > 1e-4f;
    const bool noiseTrimChanged = std::abs (noiseTrim - lastNoiseTrim) > 1e-4f;

    if (inputTrimChanged || noiseTrimChanged || sourcePink != lastSourcePink || autoGain != lastAutoGain || boostActive != lastBoostActive || muted != lastMuted)
    {
        lastInputTrim = inputTrim;
        lastNoiseTrim = noiseTrim;
        lastSourcePink = sourcePink;
        lastAutoGain = autoGain;
        lastBoostActive = boostActive;
        lastMuted = muted;

        auto* p = new juce::DynamicObject();
        p->setProperty ("inputTrim", inputTrim);
        p->setProperty ("noiseTrim", noiseTrim);
        p->setProperty ("sourceSelect", sourcePink ? "pink" : "insert");
        p->setProperty ("autoGain", autoGain);
        p->setProperty ("boostActive", boostActive);
        p->setProperty ("mute", muted);
        webView->emitEventIfBrowserIsVisible ("fhParams", juce::var (p));
    }
}

//==============================================================================
// JS -> C++: one event channel, dispatched by cmd. The UI draws the target and
// computes (Q, gain); the DSP just executes the filter (app.md control contract).

void GamifiedEQAudioProcessorEditor::handleControlEvent (const juce::var& payload)
{
    const juce::String cmd = payload.getProperty ("cmd", {}).toString();

    if (cmd == "setBoost")
    {
        processorRef.setBoostParameters ((double) payload.getProperty ("targetHz", 1000.0),
                                      (float)  (double) payload.getProperty ("q", 0.5),
                                      (float)  (double) payload.getProperty ("gainDb", 18.0));
    }
    else if (cmd == "setBoostActive")
    {
        // Parameter automation sets bypassing (active = false bypass).
        if (auto* param = processorRef.apvts.getParameter ("bypass"))
            param->setValueNotifyingHost (param->convertTo0to1 ((bool) payload.getProperty ("active", true) ? 0.0f : 1.0f));
    }
    else if (cmd == "setSource")
    {
        if (auto* param = processorRef.apvts.getParameter ("sourceSelect"))
            param->setValueNotifyingHost (param->convertTo0to1 (payload.getProperty ("kind", "insert").toString() == "pink" ? 1.0f : 0.0f));
    }
    else if (cmd == "setPinkTrim")
    {
        if (auto* param = processorRef.apvts.getParameter ("noiseTrim"))
            param->setValueNotifyingHost (param->convertTo0to1 ((float) (double) payload.getProperty ("db", -19.0)));
    }
    else if (cmd == "setInputTrim")
    {
        if (auto* param = processorRef.apvts.getParameter ("inputTrim"))
            param->setValueNotifyingHost (param->convertTo0to1 ((float) (double) payload.getProperty ("db", 0.0)));
    }
    else if (cmd == "setAutoGain")
    {
        if (auto* param = processorRef.apvts.getParameter ("autoGainEnabled"))
            param->setValueNotifyingHost (param->convertTo0to1 ((bool) payload.getProperty ("on", true) ? 1.0f : 0.0f));
    }
    else if (cmd == "setMute")
    {
        processorRef.setMasterMute ((bool) payload.getProperty ("on", false));
    }
    else if (cmd == "saveProfile")
    {
        profileStore.saveProfileJson (payload.getProperty ("json", {}).toString());
    }
    else if (cmd == "duck")
    {
        // SFX ducking (decision 5): briefly dip the carrier output so arcade
        // SFX (played from the WebView's SFX-only AudioContext) read clearly
        // over the program material. The duck is applied AFTER the analysis
        // capture so the scope trace doesn't dip.
        const int durMs = (int) (double) payload.getProperty ("durMs", 300.0);
        processorRef.setDuckGain (0.2f);
        juce::Timer::callAfterDelay (durMs, [this] { processorRef.setDuckGain (1.0f); });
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
