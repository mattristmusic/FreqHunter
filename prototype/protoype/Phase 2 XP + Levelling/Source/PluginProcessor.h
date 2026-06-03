#pragma once

#include <JuceHeader.h>
#include <juce_dsp/juce_dsp.h>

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
    
    // Update the boost filter coefficients.
    void updateBoostFilter (double targetFrequency);

    double targetFrequency = 1000.0;
    bool boostActive = true;
    
    // The boost gain (in dB) for the current difficulty.
    float boostGainForDifficulty = 12.0f;

    // Dynamic Q factor based on player level.
    // At level 1, Q = 0.5, and at level 20, Q = 5.0.
    float currentQFactor = 0.5f;

    // Define our Processor Chain:
    using BoostFilterType = juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, 
                                                             juce::dsp::IIR::Coefficients<float>>;
    using ProcessorChainType = juce::dsp::ProcessorChain<BoostFilterType, juce::dsp::Limiter<float>>;
    ProcessorChainType processorChain;

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GamifiedEQAudioProcessor)
};
