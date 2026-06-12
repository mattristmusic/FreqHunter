#pragma once

#include <JuceHeader.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>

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

    // Message-thread API: source select (host insert <-> pink noise, replace-style
    // per dsp.md -> audio source) and the pink bed's own trim. The audio thread
    // equal-power-crossfades between the two carriers, so switching is click-free
    // and the boost A/B stays orthogonal (it compares against whichever carrier
    // is active, pre-filter).
    void setSourceSelect (bool pinkNoiseShouldBeActive);
    bool isPinkNoiseActive() const noexcept { return targetPinkActive.load(); }
    void setNoiseTrimDb (float trimDb);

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
    std::atomic<bool>  targetPinkActive  { false };
    std::atomic<float> pendingNoiseTrimDb { -19.0f };   // green-zone default (app.md)

    // Audio-thread smoothing state (dsp.md -> smoothing & transitions, ~20 ms).
    // Frequency ramps multiplicatively so a sweep is even on the log axis.
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> freqSmoothed { 1000.0f };
    juce::SmoothedValue<float> qSmoothed      { 0.5f };
    juce::SmoothedValue<float> gainDbSmoothed { 18.0f };
    juce::SmoothedValue<float> wetMixSmoothed { 1.0f };   // boost on/off ramp

    // Source crossfade (0 = insert, 1 = pink): the mix drives an equal-power
    // (cosine) fade between the uncorrelated carriers (dsp.md -> smoothing).
    juce::SmoothedValue<float> sourceMixSmoothed { 0.0f };
    juce::SmoothedValue<float> noiseTrimGainSmoothed {
        juce::Decibels::decibelsToGain (-19.0f) };

    // Pink-noise generator state (Paul Kellet 3-stage filter over white noise).
    // Audio-thread-only; this is the *carrier* noise, never the game-seed RNG.
    juce::Random noiseRandom;
    float pinkState[3] = { 0.0f, 0.0f, 0.0f };

    juce::AudioBuffer<float> dryBuffer;   // pre-sized in prepareToPlay
    double currentSampleRate = 44100.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GamifiedEQAudioProcessor)
};
