#pragma once

#include <JuceHeader.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <cstdint>
#include <vector>

class GamifiedEQAudioProcessor  : public juce::AudioProcessor
{
public:
    GamifiedEQAudioProcessor();
    ~GamifiedEQAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
   #ifndef JucePlugin_PreferredChannelConfigurations
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
   #endif
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Message-thread API: hand the audio thread a new (target, Q, gain) set.
    // The audio thread picks it up at the next block boundary and smooths toward it
    // (~20 ms), rebuilding coefficients allocation-free per block while ramping.
    void setBoostParameters (double targetFrequencyHz, float qFactor, float gainDb);

    // Message-thread API: boost on/off (the in-game Bypass A/B). The audio thread
    // crossfades the wet mix over ~15 ms instead of hard-toggling the chain.
    void setBoostActive (bool shouldBeActive);
    bool isBoostActive() const noexcept { return targetBoostActive.load(); }

    // Message-thread API: source select (dsp.md -> audio source, LOCKED). Pink
    // noise REPLACES the host signal when active (clean, repeatable training bed,
    // and the forced carrier for v1 ranked play). The audio thread does an
    // equal-power (cosine) crossfade over ~15 ms — uncorrelated carriers, so a
    // linear fade would dip. Orthogonal to the Bypass A/B above: bypass still
    // toggles the boost for whichever source is live.
    void setPinkNoiseActive (bool shouldBeActive);
    bool isPinkNoiseActive() const noexcept { return targetPinkActive.load(); }

    // Message-thread API: the pink source's own level trim (dsp.md -> audio
    // source: "own trim so monitoring stays sane"), in dB.
    void setPinkNoiseTrimDb (float trimDb);

    // Spectrum analyzer feed (visualization parity with the web build's
    // AnalyserNode). The audio thread writes the post-filter mono mix into a
    // preallocated ring with an atomic write index (RT-safe: no alloc, no lock);
    // the editor copies the most recent window off the audio thread and runs the
    // FFT there. `dest` must hold `numSamples` floats (<= ring size).
    void copyLatestAnalysisSamples (float* dest, int numSamples) const noexcept;
    int  getAnalysisRingSize() const noexcept { return (int) analysisRing.size(); }
    double getCurrentSampleRate() const noexcept { return currentSampleRate; }

    // Game-side state (message thread only; the audio thread never reads this —
    // it works from the atomics/smoothers below).
    double targetFrequency = 1000.0;

    // Define our Processor Chain:
    using BoostFilterType = juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>,
                                                             juce::dsp::IIR::Coefficients<float>>;
    using ProcessorChainType = juce::dsp::ProcessorChain<BoostFilterType, juce::dsp::Limiter<float>>;
    ProcessorChainType processorChain;

private:
    // Rebuild the peak-filter coefficients in place from the smoothers' current
    // values. Audio thread; allocation-free (ArrayCoefficients + in-place write).
    void applyCurrentCoefficients();

    // Message -> audio thread hand-off (one complete parameter set + dirty flag).
    std::atomic<float> pendingFreqHz   { 1000.0f };
    std::atomic<float> pendingQ        { 0.5f };
    std::atomic<float> pendingGainDb   { 18.0f };
    std::atomic<bool>  paramsDirty     { false };
    std::atomic<bool>  targetBoostActive { true };

    // Source select (host insert <-> pink noise) + the pink trim. The default
    // trim (~ -18 dB) gives the bed built-in headroom (dsp.md -> input gain
    // staging: pink is "generated with built-in headroom").
    std::atomic<bool>  targetPinkActive { false };
    std::atomic<float> pinkTrimGain     { 0.1259f };   // ~ -18 dB, linear

    // Audio-thread smoothing state (dsp.md -> smoothing & transitions, ~20 ms).
    // Frequency ramps multiplicatively so a sweep is even on the log axis.
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> freqSmoothed { 1000.0f };
    juce::SmoothedValue<float> qSmoothed      { 0.5f };
    juce::SmoothedValue<float> gainDbSmoothed { 18.0f };
    juce::SmoothedValue<float> wetMixSmoothed { 1.0f };   // boost on/off ramp

    // Source crossfade ramp: linear 0..1 (0 = host insert, 1 = pink noise),
    // mapped to sin/cos per sample for an equal-power fade (dsp.md -> smoothing
    // & transitions: uncorrelated carriers -> equal-power, ~10-20 ms).
    juce::SmoothedValue<float> sourceMixSmoothed { 0.0f };

    juce::AudioBuffer<float> dryBuffer;    // pre-sized in prepareToPlay
    juce::AudioBuffer<float> pinkBuffer;   // pre-sized in prepareToPlay

    // Paul Kellet refined pink-noise filter state, one set per channel. Sized on
    // prepareToPlay (message thread); the audio thread only advances it — no
    // allocation, no shared state between channels (RT-safe, dsp.md).
    struct PinkChannel
    {
        float b0 = 0.0f, b1 = 0.0f, b2 = 0.0f, b3 = 0.0f, b4 = 0.0f, b5 = 0.0f, b6 = 0.0f;
        std::uint32_t rngState = 0x12345678u;   // per-channel xorshift (decorrelates L/R)
    };
    std::vector<PinkChannel> pinkChannels;

    // Advance one channel's pink generator by a sample, returning ~[-1, 1].
    static float nextPinkSample (PinkChannel& c);

    // Spectrum analyzer ring (post-filter mono mix). Single-producer (audio
    // thread) / single-consumer (editor timer). Preallocated in prepareToPlay;
    // the audio thread only writes + publishes the index. Power-of-two length.
    void pushAnalysis (const juce::AudioBuffer<float>& buffer, int numChannels, int numSamples) noexcept;
    std::vector<float> analysisRing;
    std::atomic<int>   analysisWritePos { 0 };

    double currentSampleRate = 44100.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GamifiedEQAudioProcessor)
};
