#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

GamifiedEQAudioProcessor::GamifiedEQAudioProcessor()
#ifndef JucePlugin_PreferredChannelConfigurations
     : AudioProcessor (BusesProperties()
#if ! JucePlugin_IsMidiEffect
  #if ! JucePlugin_IsSynth
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
  #endif
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
#endif
                       )
#endif
{
}

GamifiedEQAudioProcessor::~GamifiedEQAudioProcessor()
{
}

const juce::String GamifiedEQAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool GamifiedEQAudioProcessor::acceptsMidi() const
{
   #if JucePlugin_WantsMidiInput
    return true;
   #else
    return false;
   #endif
}

bool GamifiedEQAudioProcessor::producesMidi() const
{
   #if JucePlugin_ProducesMidiOutput
    return true;
   #else
    return false;
   #endif
}

bool GamifiedEQAudioProcessor::isMidiEffect() const
{
   #if JucePlugin_IsMidiEffect
    return true;
   #else
    return false;
   #endif
}

double GamifiedEQAudioProcessor::getTailLengthSeconds() const
{
    return 0.0;
}

int GamifiedEQAudioProcessor::getNumPrograms()
{
    return 1;
}

int GamifiedEQAudioProcessor::getCurrentProgram()
{
    return 0;
}

void GamifiedEQAudioProcessor::setCurrentProgram (int index)
{
    juce::ignoreUnused (index);
}

const juce::String GamifiedEQAudioProcessor::getProgramName (int index)
{
    juce::ignoreUnused (index);
    return {};
}

void GamifiedEQAudioProcessor::changeProgramName (int index, const juce::String& newName)
{
    juce::ignoreUnused (index, newName);
}

void GamifiedEQAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    // Known gap: progression is global profile state (docs/specs/app.md), not
    // per-instance plugin state. Still unimplemented in the prototype.
    juce::ignoreUnused (destData);
}

void GamifiedEQAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    juce::ignoreUnused (data, sizeInBytes);
}

void GamifiedEQAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;

    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = (juce::uint32) samplesPerBlock;
    spec.numChannels = (juce::uint32) getTotalNumOutputChannels();

    processorChain.prepare (spec);
    processorChain.get<1>().setThreshold (0.0f);

    dryBuffer.setSize (getTotalNumOutputChannels(), samplesPerBlock);

    // Snap the smoothers to the pending parameter set (no ramp across a prepare —
    // dsp.md: reset audio state on suspend/resume, retain game state).
    freqSmoothed.reset (sampleRate, 0.02);
    qSmoothed.reset (sampleRate, 0.02);
    gainDbSmoothed.reset (sampleRate, 0.02);
    wetMixSmoothed.reset (sampleRate, 0.015);
    sourceMixSmoothed.reset (sampleRate, 0.015);
    noiseTrimGainSmoothed.reset (sampleRate, 0.02);

    freqSmoothed.setCurrentAndTargetValue (pendingFreqHz.load());
    qSmoothed.setCurrentAndTargetValue (pendingQ.load());
    gainDbSmoothed.setCurrentAndTargetValue (pendingGainDb.load());
    wetMixSmoothed.setCurrentAndTargetValue (targetBoostActive.load() ? 1.0f : 0.0f);
    sourceMixSmoothed.setCurrentAndTargetValue (targetPinkActive.load() ? 1.0f : 0.0f);
    noiseTrimGainSmoothed.setCurrentAndTargetValue (
        juce::Decibels::decibelsToGain (pendingNoiseTrimDb.load()));

    // Reset audio state, retain game state (dsp.md -> audio I/O edge cases).
    pinkState[0] = pinkState[1] = pinkState[2] = 0.0f;

    applyCurrentCoefficients();
}

void GamifiedEQAudioProcessor::releaseResources()
{
}

#ifndef JucePlugin_PreferredChannelConfigurations
bool GamifiedEQAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
#if JucePlugin_IsMidiEffect
    juce::ignoreUnused (layouts);
    return true;
#else
    // The band is dual-mono (dsp.md -> audio I/O edge cases): accept mono and
    // stereo, input layout matching output.
    const auto& mainOut = layouts.getMainOutputChannelSet();
    if (mainOut != juce::AudioChannelSet::mono()
        && mainOut != juce::AudioChannelSet::stereo())
        return false;
   #if ! JucePlugin_IsSynth
    if (layouts.getMainInputChannelSet() != mainOut)
        return false;
   #endif
    return true;
#endif
}
#endif

void GamifiedEQAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages);
    juce::ScopedNoDenormals noDenormals;
    const auto totalNumInputChannels  = getTotalNumInputChannels();
    const auto totalNumOutputChannels = getTotalNumOutputChannels();
    const int  numSamples             = buffer.getNumSamples();

    for (auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear (i, 0, numSamples);

    // Pick up a pending parameter set at the block boundary (lock-free hand-off
    // from the message thread) and ramp toward it.
    if (paramsDirty.exchange (false, std::memory_order_acquire))
    {
        freqSmoothed.setTargetValue (pendingFreqHz.load());
        qSmoothed.setTargetValue (pendingQ.load());
        gainDbSmoothed.setTargetValue (pendingGainDb.load());
    }
    wetMixSmoothed.setTargetValue (targetBoostActive.load() ? 1.0f : 0.0f);

    if (freqSmoothed.isSmoothing() || qSmoothed.isSmoothing() || gainDbSmoothed.isSmoothing())
    {
        freqSmoothed.skip (numSamples);
        qSmoothed.skip (numSamples);
        gainDbSmoothed.skip (numSamples);
        applyCurrentCoefficients();
    }

    const int numChannels = juce::jmin (buffer.getNumChannels(), dryBuffer.getNumChannels());

    // Build the carrier in place: host insert <-> pink noise, replace-style, on an
    // equal-power (cosine) crossfade so switching the uncorrelated sources is
    // click-free with no amplitude dip (dsp.md -> smoothing & transitions). Pink
    // noise is generated mono and shared across channels (the band is dual-mono).
    sourceMixSmoothed.setTargetValue (targetPinkActive.load() ? 1.0f : 0.0f);
    noiseTrimGainSmoothed.setTargetValue (
        juce::Decibels::decibelsToGain (pendingNoiseTrimDb.load()));

    if (sourceMixSmoothed.getCurrentValue() > 0.0f || sourceMixSmoothed.getTargetValue() > 0.0f)
    {
        auto* const* data = buffer.getArrayOfWritePointers();
        for (int i = 0; i < numSamples; ++i)
        {
            const float mix  = sourceMixSmoothed.getNextValue();
            const float trim = noiseTrimGainSmoothed.getNextValue();
            const float insertGain = std::cos (mix * juce::MathConstants<float>::halfPi);
            const float pinkGain   = std::sin (mix * juce::MathConstants<float>::halfPi);

            const float white = noiseRandom.nextFloat() * 2.0f - 1.0f;
            pinkState[0] = 0.99765f * pinkState[0] + white * 0.0990460f;
            pinkState[1] = 0.96300f * pinkState[1] + white * 0.2965164f;
            pinkState[2] = 0.57000f * pinkState[2] + white * 1.0526913f;
            const float pink = (pinkState[0] + pinkState[1] + pinkState[2]
                                + white * 0.1848f) * 0.11f * trim;

            for (int ch = 0; ch < numChannels; ++ch)
                data[ch][i] = data[ch][i] * insertGain + pink * pinkGain;
        }
    }
    else
    {
        sourceMixSmoothed.skip (numSamples);
        noiseTrimGainSmoothed.skip (numSamples);
    }

    // Always run the chain and mix wet/dry, so the boost on/off A/B is a click-free
    // ramp (dsp.md -> smoothing & transitions) and the filter state stays warm. The
    // dry copy is taken *after* the carrier build, so Bypass A/Bs the unfiltered
    // version of the active source — it never unmutes the host in pink mode.
    for (int ch = 0; ch < numChannels; ++ch)
        dryBuffer.copyFrom (ch, 0, buffer, ch, 0, numSamples);

    juce::dsp::AudioBlock<float> block (buffer);
    juce::dsp::ProcessContextReplacing<float> context (block);
    processorChain.process (context);

    if (wetMixSmoothed.isSmoothing())
    {
        auto* const* wet = buffer.getArrayOfWritePointers();
        const auto* const* dry = dryBuffer.getArrayOfReadPointers();
        for (int i = 0; i < numSamples; ++i)
        {
            const float mix = wetMixSmoothed.getNextValue();
            for (int ch = 0; ch < numChannels; ++ch)
                wet[ch][i] = wet[ch][i] * mix + dry[ch][i] * (1.0f - mix);
        }
    }
    else
    {
        const float mix = wetMixSmoothed.getCurrentValue();
        if (mix < 1.0f)
        {
            for (int ch = 0; ch < numChannels; ++ch)
            {
                buffer.applyGain (ch, 0, numSamples, mix);
                buffer.addFrom (ch, 0, dryBuffer, ch, 0, numSamples, 1.0f - mix);
            }
        }
    }
}

void GamifiedEQAudioProcessor::setBoostParameters (double targetFrequencyHz, float qFactor, float gainDb)
{
    pendingFreqHz.store ((float) targetFrequencyHz);
    pendingQ.store (qFactor);
    pendingGainDb.store (gainDb);
    paramsDirty.store (true, std::memory_order_release);
}

void GamifiedEQAudioProcessor::setBoostActive (bool shouldBeActive)
{
    targetBoostActive.store (shouldBeActive);
}

void GamifiedEQAudioProcessor::setSourceSelect (bool pinkNoiseShouldBeActive)
{
    targetPinkActive.store (pinkNoiseShouldBeActive);
}

void GamifiedEQAudioProcessor::setNoiseTrimDb (float trimDb)
{
    pendingNoiseTrimDb.store (juce::jlimit (-36.0f, 0.0f, trimDb));
}

void GamifiedEQAudioProcessor::applyCurrentCoefficients()
{
    const float freq = juce::jlimit (10.0f, (float) (currentSampleRate * 0.45),
                                     freqSmoothed.getCurrentValue());
    const float q    = juce::jmax (0.05f, qSmoothed.getCurrentValue());
    const float gain = juce::Decibels::decibelsToGain (gainDbSmoothed.getCurrentValue());

    // ArrayCoefficients returns raw { b0, b1, b2, a0, a1, a2 } with no heap use;
    // write them, normalised by a0, straight into the shared coefficient state
    // (the IIR filter stores { b0, b1, b2, a1, a2 } pre-divided by a0).
    const auto raw = juce::dsp::IIR::ArrayCoefficients<float>::makePeakFilter (
        currentSampleRate, freq, q, gain);

    auto& state = *processorChain.get<0>().state;
    jassert (state.coefficients.size() == 5);
    auto* dst = state.getRawCoefficients();
    const float a0Inv = 1.0f / raw[3];
    dst[0] = raw[0] * a0Inv;
    dst[1] = raw[1] * a0Inv;
    dst[2] = raw[2] * a0Inv;
    dst[3] = raw[4] * a0Inv;
    dst[4] = raw[5] * a0Inv;
}

juce::AudioProcessorEditor* GamifiedEQAudioProcessor::createEditor()
{
    return new GamifiedEQAudioProcessorEditor (*this);
}

bool GamifiedEQAudioProcessor::hasEditor() const
{
    return true;
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new GamifiedEQAudioProcessor();
}
