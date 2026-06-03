#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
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
    return 1;   // no programs needed
}

int GamifiedEQAudioProcessor::getCurrentProgram()
{
    return 0;
}

void GamifiedEQAudioProcessor::setCurrentProgram (int index)
{
}

const juce::String GamifiedEQAudioProcessor::getProgramName (int index)
{
    return {};
}

void GamifiedEQAudioProcessor::changeProgramName (int index, const juce::String& newName)
{
}

void GamifiedEQAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    // Save your parameters here if needed.
}

void GamifiedEQAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    // Load your parameters here if needed.
}

void GamifiedEQAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = samplesPerBlock;
    spec.numChannels = getTotalNumOutputChannels();

    processorChain.prepare(spec);
    
    // Initialize the boost filter with the current target frequency.
    updateBoostFilter(targetFrequency);

    processorChain.get<1>().setThreshold(0.0f);  // 0 dB threshold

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
    // Only allow stereo
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
   #if ! JucePlugin_IsSynth
    if (layouts.getMainInputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
   #endif
    return true;
#endif
}
#endif

void GamifiedEQAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    auto totalNumInputChannels  = getTotalNumInputChannels();
    auto totalNumOutputChannels = getTotalNumOutputChannels();

    // Clear unused output channels.
    for (auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear(i, 0, buffer.getNumSamples());

    juce::dsp::AudioBlock<float> block(buffer);
    juce::dsp::ProcessContextReplacing<float> context(block);
    
    if (boostActive)
    {
        processorChain.process(context);
    }
    // If boost is not active, the audio is passed through unprocessed.
}

void GamifiedEQAudioProcessor::updateBoostFilter (double targetFrequency)
{
    const float sampleRate = static_cast<float>(getSampleRate());
    const float Q = 1.0f; // Adjust Q-factor as needed

    // Create new coefficients for a peak filter
    auto newCoeffs = juce::dsp::IIR::Coefficients<float>::makePeakFilter(
        sampleRate, targetFrequency, Q, juce::Decibels::decibelsToGain(boostGainForDifficulty)
    );
    // Update the state of the duplicator (first node of our chain)
    *processorChain.get<0>().state = *newCoeffs;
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
