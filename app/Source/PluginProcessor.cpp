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
                       ),
#else
     :
#endif
      apvts (*this, nullptr, "Parameters", createParameterLayout())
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

juce::AudioProcessorValueTreeState::ParameterLayout GamifiedEQAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    // The host bypass toggle. Handled manually in processBlock.
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID ("bypass", 1), "Bypass", false));

    // True = Pink Noise, False = Host Insert.
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID ("sourceSelect", 1), "Source: Pink Noise", false));

    // Pre-analysis trim for the host insert (db). Doesn't affect pink noise.
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID ("inputTrim", 1), "Input Trim",
        juce::NormalisableRange<float> (-36.0f, 12.0f, 0.1f), 0.0f, " dB"));

    // Trim for the built-in pink noise generator. Default matches decision 7.
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID ("noiseTrim", 1), "Pink Noise Trim",
        juce::NormalisableRange<float> (-36.0f, 0.0f, 0.1f), -19.0f, " dB"));

    // Auto-gain active state (persisted UI toggle).
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID ("autoGainEnabled", 1), "Auto Gain", true));

    return { params.begin(), params.end() };
}

juce::AudioProcessorParameter* GamifiedEQAudioProcessor::getBypassParameter() const
{
    return apvts.getParameter ("bypass");
}

void GamifiedEQAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void GamifiedEQAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState (getXmlFromBinary (data, sizeInBytes));
    if (xmlState != nullptr)
        if (xmlState->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xmlState));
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

    const int numOut = getTotalNumOutputChannels();
    dryBuffer.setSize (numOut, samplesPerBlock);
    pinkBuffer.setSize (numOut, samplesPerBlock);

    // Pre-size the per-channel pink generator state (message thread — allocation
    // is fine here, never on the audio thread). Seed each channel distinctly so
    // L/R noise is decorrelated.
    pinkChannels.assign ((size_t) juce::jmax (1, numOut), PinkChannel{});
    for (size_t ch = 0; ch < pinkChannels.size(); ++ch)
        pinkChannels[ch].rngState = 0x9E3779B9u * (std::uint32_t) (ch + 1) + 0x12345678u;

    // Spectrum analyzer ring: power-of-two, comfortably larger than one FFT
    // window so the editor can always read a contiguous recent slice. Cleared on
    // (re)prepare; the audio thread only writes from here on.
    analysisRing.assign (1 << 14, 0.0f);   // 16384 samples
    analysisWritePos.store (0, std::memory_order_relaxed);

    // Snap the smoothers to the pending parameter set (no ramp across a prepare —
    // dsp.md: reset audio state on suspend/resume, retain game state).
    freqSmoothed.reset (sampleRate, 0.02);
    qSmoothed.reset (sampleRate, 0.02);
    gainDbSmoothed.reset (sampleRate, 0.02);
    wetMixSmoothed.reset (sampleRate, 0.015);
    sourceMixSmoothed.reset (sampleRate, 0.015);

    freqSmoothed.setCurrentAndTargetValue (pendingFreqHz.load());
    qSmoothed.setCurrentAndTargetValue (pendingQ.load());
    gainDbSmoothed.setCurrentAndTargetValue (pendingGainDb.load());
    wetMixSmoothed.setCurrentAndTargetValue (targetBoostActive.load() ? 1.0f : 0.0f);
    sourceMixSmoothed.setCurrentAndTargetValue (targetPinkActive.load() ? 1.0f : 0.0f);

    // Carrier-output duck smoother (SFX ducking, decision 5). Fast attack
    // (~30 ms) so the duck drops promptly; moderate release (~60 ms) to
    // recover smoothly after the SFX.
    duckGainSmoothed.reset (sampleRate, 0.04);
    duckGainSmoothed.setCurrentAndTargetValue (duckGainTarget.load());

    // Pink-only highpass (decision 6 footnote): fixed 60 Hz 2nd-order biquad.
    // Coefficients computed once here (corner is constant, no per-round rebuild).
    // NEVER applied to the host insert — only the pink generator output.
    pinkHighpass.prepare (spec);
    pinkHighpass.reset();
    *pinkHighpass.state = *juce::dsp::IIR::Coefficients<float>::makeHighPass (
        sampleRate, 60.0f, 0.707f);

    inputTrimGain.prepare (spec);
    inputTrimGain.setRampDurationSeconds (0.02);

    inputPeakFollower.prepare (spec);
    inputPeakFollower.setLevelCalculationType (juce::dsp::BallisticsFilterLevelCalculationType::peak);
    inputPeakFollower.setAttackTime (10.0f);
    inputPeakFollower.setReleaseTime (100.0f);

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

    // RT-safe APVTS sync: read host parameters into internal state
    targetBoostActive.store (*apvts.getRawParameterValue ("bypass") == 0.0f);
    targetPinkActive.store (*apvts.getRawParameterValue ("sourceSelect") != 0.0f);
    inputTrimGain.setGainDecibels (*apvts.getRawParameterValue ("inputTrim"));
    pinkTrimGain.store (juce::Decibels::decibelsToGain (apvts.getRawParameterValue ("noiseTrim")->load()));

    // Pick up a pending parameter set at the block boundary (lock-free hand-off
    // from the message thread) and ramp toward it.
    if (paramsDirty.exchange (false, std::memory_order_acquire))
    {
        freqSmoothed.setTargetValue (pendingFreqHz.load());
        qSmoothed.setTargetValue (pendingQ.load());
        gainDbSmoothed.setTargetValue (pendingGainDb.load());
    }
    wetMixSmoothed.setTargetValue (targetBoostActive.load() ? 1.0f : 0.0f);
    sourceMixSmoothed.setTargetValue (targetPinkActive.load() ? 1.0f : 0.0f);

    if (freqSmoothed.isSmoothing() || qSmoothed.isSmoothing() || gainDbSmoothed.isSmoothing())
    {
        freqSmoothed.skip (numSamples);
        qSmoothed.skip (numSamples);
        gainDbSmoothed.skip (numSamples);
        applyCurrentCoefficients();
    }

    const int numChannels = juce::jmin (buffer.getNumChannels(), dryBuffer.getNumChannels());

    // Apply input trim to the host insert BEFORE peak metering and analysis
    {
        juce::dsp::AudioBlock<float> block (buffer);
        auto ctx = juce::dsp::ProcessContextReplacing<float> (block);
        inputTrimGain.process (ctx);
    }

    // Input peak meter (measures host insert only). Max absolute sample per block
    // passed through the ballistics filter.
    float maxAbs = 0.0f;
    for (int ch = 0; ch < numChannels; ++ch)
        maxAbs = juce::jmax (maxAbs, buffer.getMagnitude (ch, 0, numSamples));
    
    inputPeakDb.store (juce::Decibels::gainToDecibels (inputPeakFollower.processSample (0, maxAbs), -100.0f));

    // Source select (dsp.md -> audio source, LOCKED): replace the host carrier
    // with pink noise by an equal-power crossfade. The generator runs every block
    // (cheap, and stays warm so a switch never restarts/clicks); when fully on the
    // host side it's generated then crossfaded out at unity-host. After this,
    // `buffer` holds the *active carrier*, pre-filter — so the dry capture below
    // makes Bypass A/B compare clean-vs-boosted of whichever source is live.
    {
        const float trim = pinkTrimGain.load();
        const int pinkCh = juce::jmin (numChannels, pinkBuffer.getNumChannels());
        for (int ch = 0; ch < pinkCh; ++ch)
        {
            auto& state = pinkChannels[(size_t) ch];
            float* dst = pinkBuffer.getWritePointer (ch);
            for (int i = 0; i < numSamples; ++i)
                dst[i] = nextPinkSample (state) * trim;
        }

        // Apply the pink-only highpass to the pink buffer (decision 6 footnote:
        // tame sub-bass rumble on the generated pink bed; NEVER the host insert).
        {
            juce::dsp::AudioBlock<float> pinkBlock (pinkBuffer);
            auto pinkCtx = juce::dsp::ProcessContextReplacing<float> (pinkBlock);
            pinkHighpass.process (pinkCtx);
        }

        if (sourceMixSmoothed.isSmoothing())
        {
            for (int i = 0; i < numSamples; ++i)
            {
                const float mix     = sourceMixSmoothed.getNextValue();   // 0 host .. 1 pink
                const float hostGain = std::cos (mix * juce::MathConstants<float>::halfPi);
                const float pinkGain = std::sin (mix * juce::MathConstants<float>::halfPi);
                for (int ch = 0; ch < pinkCh; ++ch)
                {
                    float* host = buffer.getWritePointer (ch);
                    host[i] = host[i] * hostGain + pinkBuffer.getReadPointer (ch)[i] * pinkGain;
                }
            }
        }
        else
        {
            const float mix = sourceMixSmoothed.getCurrentValue();
            if (mix > 0.0f)   // pink fully (or partly) active, steady state
            {
                const float hostGain = std::cos (mix * juce::MathConstants<float>::halfPi);
                const float pinkGain = std::sin (mix * juce::MathConstants<float>::halfPi);
                for (int ch = 0; ch < pinkCh; ++ch)
                {
                    float* host = buffer.getWritePointer (ch);
                    const float* pink = pinkBuffer.getReadPointer (ch);
                    for (int i = 0; i < numSamples; ++i)
                        host[i] = host[i] * hostGain + pink[i] * pinkGain;
                }
            }
        }
    }

    // Always run the chain and mix wet/dry, so the boost on/off A/B is a click-free
    // ramp (dsp.md -> smoothing & transitions) and the filter state stays warm.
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

    // Feed the spectrum analyzer with the pre-peaking carrier (no boost visible
    // on the scope — the core "heard but never seen" rule). RT-safe: writes into
    // the preallocated ring and publishes the index; no FFT here.
    pushAnalysis (dryBuffer, numChannels, numSamples);

    // Carrier-output duck (SFX ducking, decision 5). Applied AFTER the
    // analysis capture so the scope trace doesn't dip during SFX. The duck
    // is a brief gain dip triggered by fhControl:{cmd:"duck"} — the active
    // carrier (pink or insert) ducks during gameplay.
    duckGainSmoothed.setTargetValue (duckGainTarget.load());
    if (duckGainSmoothed.isSmoothing())
    {
        for (int i = 0; i < numSamples; ++i)
        {
            const float g = duckGainSmoothed.getNextValue();
            for (int ch = 0; ch < numChannels; ++ch)
                buffer.getWritePointer (ch)[i] *= g;
        }
    }
    else
    {
        const float g = duckGainSmoothed.getCurrentValue();
        if (g < 1.0f)
            buffer.applyGain (0, numSamples, g);
    }

    if (masterMute.load())
        buffer.clear();
}

void GamifiedEQAudioProcessor::pushAnalysis (const juce::AudioBuffer<float>& buffer,
                                             int numChannels, int numSamples) noexcept
{
    const int ringSize = (int) analysisRing.size();
    if (ringSize == 0 || numChannels <= 0)
        return;

    int pos = analysisWritePos.load (std::memory_order_relaxed);
    const float chanScale = 1.0f / (float) numChannels;

    for (int i = 0; i < numSamples; ++i)
    {
        float mono = 0.0f;
        for (int ch = 0; ch < numChannels; ++ch)
            mono += buffer.getReadPointer (ch)[i];

        analysisRing[(size_t) pos] = mono * chanScale;
        if (++pos >= ringSize)
            pos = 0;
    }

    analysisWritePos.store (pos, std::memory_order_release);   // publish to the editor
}

void GamifiedEQAudioProcessor::copyLatestAnalysisSamples (float* dest, int numSamples) const noexcept
{
    const int ringSize = (int) analysisRing.size();
    if (ringSize == 0 || numSamples <= 0)
        return;

    const int count = juce::jmin (numSamples, ringSize);
    int pos = analysisWritePos.load (std::memory_order_acquire);   // one past newest

    // Copy the `count` most recent samples in chronological order. A concurrent
    // write may overwrite the oldest few — invisible on a scope, and never UB
    // (fixed buffer, bounded indices).
    int start = pos - count;
    while (start < 0)
        start += ringSize;

    for (int i = 0; i < count; ++i)
    {
        dest[i] = analysisRing[(size_t) start];
        if (++start >= ringSize)
            start = 0;
    }
    for (int i = count; i < numSamples; ++i)
        dest[i] = 0.0f;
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

void GamifiedEQAudioProcessor::setPinkNoiseActive (bool shouldBeActive)
{
    targetPinkActive.store (shouldBeActive);
}

void GamifiedEQAudioProcessor::setPinkNoiseTrimDb (float trimDb)
{
    pinkTrimGain.store (juce::Decibels::decibelsToGain (trimDb));
}

void GamifiedEQAudioProcessor::setDuckGain (float linearGain)
{
    duckGainTarget.store (juce::jlimit (0.0f, 1.0f, linearGain));
}

float GamifiedEQAudioProcessor::nextPinkSample (PinkChannel& c)
{
    // White source: a per-channel xorshift32 mapped to [-1, 1]. Deterministic and
    // allocation-free — fine for noise, and avoids touching the shared system RNG
    // on the audio thread.
    c.rngState ^= c.rngState << 13;
    c.rngState ^= c.rngState >> 17;
    c.rngState ^= c.rngState << 5;
    const float white = (float) c.rngState * (2.0f / 4294967295.0f) - 1.0f;

    // Paul Kellet's refined pink filter (filtered white -> ~ -3 dB/oct, i.e. equal
    // energy per octave — matches octave-based scoring, dsp.md -> "why pink").
    c.b0 = 0.99886f * c.b0 + white * 0.0555179f;
    c.b1 = 0.99332f * c.b1 + white * 0.0750759f;
    c.b2 = 0.96900f * c.b2 + white * 0.1538520f;
    c.b3 = 0.86650f * c.b3 + white * 0.3104856f;
    c.b4 = 0.55000f * c.b4 + white * 0.5329522f;
    c.b5 = -0.7616f * c.b5 - white * 0.0168980f;
    const float pink = (c.b0 + c.b1 + c.b2 + c.b3 + c.b4 + c.b5 + c.b6 + white * 0.5362f) * 0.11f;
    c.b6 = white * 0.115926f;
    return pink;   // ~ unity-ish peak; the trim/equal-power gains scale it down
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
