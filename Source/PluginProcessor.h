#pragma once

#include <JuceHeader.h>
#include "DSP/BandProcessors.h"

class BassChorusAudioProcessor final : public juce::AudioProcessor
{
public:
    BassChorusAudioProcessor();
    ~BassChorusAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    using APVTS = juce::AudioProcessorValueTreeState;
    APVTS& getValueTreeState() noexcept { return parameters; }
    float getInputMeterDb() const noexcept { return inputMeterDb.load(); }
    float getOutputMeterDb() const noexcept { return outputMeterDb.load(); }

    static APVTS::ParameterLayout createParameterLayout();

private:
    void updateParameters();

    APVTS parameters;

    std::array<juce::AudioBuffer<float>, 3> bandBuffers;

    basschorus::dsp::BandSplitter splitter;
    basschorus::dsp::LowBandProcessor lowBand;
    basschorus::dsp::MidBandProcessor midBand;
    basschorus::dsp::HighBandProcessor highBand;

    juce::LinearSmoothedValue<float> inputGain;
    juce::LinearSmoothedValue<float> masterGain;
    juce::LinearSmoothedValue<float> outputTrimGain;

    std::atomic<float> inputMeterDb { -100.0f };
    std::atomic<float> outputMeterDb { -100.0f };
    float inputMeterState { 0.0f };
    float outputMeterState { 0.0f };
    float meterReleaseCoeff { 0.9995f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BassChorusAudioProcessor)
};
