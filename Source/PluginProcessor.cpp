#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

BassChorusAudioProcessor::BassChorusAudioProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, juce::Identifier ("BassChorusParameters"), createParameterLayout())
{
}

void BassChorusAudioProcessor::prepareToPlay (const double sampleRate, const int samplesPerBlock)
{
    const auto channels = juce::jlimit (1, 2, getTotalNumInputChannels());
    const juce::dsp::ProcessSpec spec { sampleRate, static_cast<juce::uint32> (samplesPerBlock), static_cast<juce::uint32> (channels) };

    for (auto& bandBuffer : bandBuffers)
        bandBuffer.setSize (channels, samplesPerBlock, false, true, true);

    splitter.prepare (spec);
    lowBand.prepare (spec);
    midBand.prepare (spec);
    highBand.prepare (spec);

    inputGain.reset (sampleRate, 0.02);
    inputGain.setCurrentAndTargetValue (1.0f);

    masterGain.reset (sampleRate, 0.03);
    masterGain.setCurrentAndTargetValue (1.0f);

    outputTrimGain.reset (sampleRate, 0.02);
    outputTrimGain.setCurrentAndTargetValue (1.0f);

    meterReleaseCoeff = std::exp (-1.0f / (0.28f * static_cast<float> (sampleRate)));
    inputMeterState = 0.0f;
    outputMeterState = 0.0f;
    inputMeterDb.store (-100.0f);
    outputMeterDb.store (-100.0f);
}

void BassChorusAudioProcessor::releaseResources()
{
}

bool BassChorusAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();

    if (in != out)
        return false;

    return in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

void BassChorusAudioProcessor::updateParameters()
{
    const auto getParam = [this] (const char* id) -> float
    {
        return parameters.getRawParameterValue (id)->load();
    };

    inputGain.setTargetValue (juce::Decibels::decibelsToGain (getParam ("inputTrim")));
    const auto lowXO = getParam ("lowXO");
    const auto highXO = getParam ("highXO");
    splitter.setCrossovers (lowXO, highXO);

    basschorus::dsp::BandDynamicsParams lowParams;
    lowParams.thresholdDb = getParam ("lowCompThreshold");
    lowParams.ratio = getParam ("lowCompRatio");
    lowParams.attackMs = getParam ("lowCompAttack");
    lowParams.releaseMs = getParam ("lowCompRelease");
    lowBand.setDynamics (lowParams);

    basschorus::dsp::BandDynamicsParams midParams;
    midParams.thresholdDb = getParam ("midCompThreshold");
    midParams.ratio = getParam ("midCompRatio");
    midParams.attackMs = getParam ("midCompAttack");
    midParams.releaseMs = getParam ("midCompRelease");
    midBand.setDynamics (midParams);

    basschorus::dsp::BandDynamicsParams highParams;
    highParams.thresholdDb = getParam ("highCompThreshold");
    highParams.ratio = getParam ("highCompRatio");
    highParams.attackMs = getParam ("highCompAttack");
    highParams.releaseMs = getParam ("highCompRelease");
    highBand.setDynamics (highParams);

    lowBand.setSubLevel (getParam ("subLevel"));
    midBand.setSaturationAmount (getParam ("saturation"));

    const auto chorusRate = getParam ("chorusRate");
    const auto chorusDepth = getParam ("chorusDepth");
    const auto chorusMix = getParam ("chorusMix");

    midBand.setChorus (chorusRate, chorusDepth, chorusMix);
    highBand.setChorus (chorusRate, chorusDepth, chorusMix);

    lowBand.setGainDb (getParam ("lowGain"));
    midBand.setGainDb (getParam ("midGain"));
    highBand.setGainDb (getParam ("highGain"));

    masterGain.setTargetValue (juce::Decibels::decibelsToGain (getParam ("masterGain")));
    outputTrimGain.setTargetValue (juce::Decibels::decibelsToGain (getParam ("outputTrim")));
}

void BassChorusAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages);
    juce::ScopedNoDenormals noDenormals;

    const auto totalNumInputChannels = getTotalNumInputChannels();
    const auto totalNumOutputChannels = getTotalNumOutputChannels();

    for (auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear (i, 0, buffer.getNumSamples());

    updateParameters();

    float inputPeak = 0.0f;
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const auto inGain = inputGain.getNextValue();
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            auto* data = buffer.getWritePointer (channel);
            data[sample] *= inGain;
            inputPeak = juce::jmax (inputPeak, std::abs (data[sample]));
        }
    }

    for (auto& bandBuffer : bandBuffers)
        bandBuffer.makeCopyOf (buffer, true);

    splitter.process (buffer, bandBuffers[0], bandBuffers[1], bandBuffers[2]);

    lowBand.process (bandBuffers[0]);
    midBand.process (bandBuffers[1]);
    highBand.process (bandBuffers[2]);

    float outputPeak = 0.0f;
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const auto postGain = masterGain.getNextValue() * outputTrimGain.getNextValue();
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            auto* output = buffer.getWritePointer (channel);
            const auto* low = bandBuffers[0].getReadPointer (channel);
            const auto* mid = bandBuffers[1].getReadPointer (channel);
            const auto* high = bandBuffers[2].getReadPointer (channel);

            const auto y = (low[sample] + mid[sample] + high[sample]) * postGain;
            output[sample] = y;
            outputPeak = juce::jmax (outputPeak, std::abs (y));
        }
    }

    const auto blockDecay = std::pow (meterReleaseCoeff, static_cast<float> (buffer.getNumSamples()));
    inputMeterState = juce::jmax (inputPeak, inputMeterState * blockDecay);
    outputMeterState = juce::jmax (outputPeak, outputMeterState * blockDecay);

    inputMeterDb.store (juce::Decibels::gainToDecibels (juce::jmax (inputMeterState, 1.0e-5f), -100.0f));
    outputMeterDb.store (juce::Decibels::gainToDecibels (juce::jmax (outputMeterState, 1.0e-5f), -100.0f));
}

juce::AudioProcessorEditor* BassChorusAudioProcessor::createEditor()
{
    return new BassChorusAudioProcessorEditor (*this);
}

void BassChorusAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (const auto state = parameters.copyState(); state.isValid())
    {
        if (auto xml = state.createXml())
            copyXmlToBinary (*xml, destData);
    }
}

void BassChorusAudioProcessor::setStateInformation (const void* data, const int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

BassChorusAudioProcessor::APVTS::ParameterLayout BassChorusAudioProcessor::createParameterLayout()
{
    using Range = juce::NormalisableRange<float>;

    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    params.reserve (25);

    params.push_back (std::make_unique<juce::AudioParameterFloat> ("inputTrim", "Input Trim", Range (-18.0f, 18.0f, 0.1f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("lowXO", "Low Crossover", Range (90.0f, 260.0f, 1.0f), 180.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("highXO", "High Crossover", Range (450.0f, 1200.0f, 1.0f), 700.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> ("lowCompThreshold", "Low Comp Threshold", Range (-36.0f, -12.0f, 0.1f), -24.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("lowCompRatio", "Low Comp Ratio", Range (2.0f, 10.0f, 0.05f), 4.5f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("lowCompAttack", "Low Comp Attack", Range (2.0f, 40.0f, 0.1f), 12.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("lowCompRelease", "Low Comp Release", Range (40.0f, 250.0f, 1.0f), 130.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> ("midCompThreshold", "Mid Comp Threshold", Range (-30.0f, -8.0f, 0.1f), -18.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("midCompRatio", "Mid Comp Ratio", Range (1.5f, 6.0f, 0.05f), 3.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("midCompAttack", "Mid Comp Attack", Range (4.0f, 60.0f, 0.1f), 18.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("midCompRelease", "Mid Comp Release", Range (40.0f, 280.0f, 1.0f), 140.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> ("highCompThreshold", "High Comp Threshold", Range (-24.0f, -6.0f, 0.1f), -14.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("highCompRatio", "High Comp Ratio", Range (1.2f, 4.0f, 0.05f), 2.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("highCompAttack", "High Comp Attack", Range (2.0f, 50.0f, 0.1f), 12.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("highCompRelease", "High Comp Release", Range (30.0f, 220.0f, 1.0f), 110.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> ("subLevel", "Sub Octave", Range (0.0f, 0.5f, 0.001f), 0.18f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("saturation", "Mid Saturation", Range (0.0f, 0.45f, 0.001f), 0.16f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> ("chorusRate", "Chorus Rate", Range (0.1f, 3.0f, 0.01f), 0.8f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("chorusDepth", "Chorus Depth", Range (0.2f, 8.0f, 0.01f), 3.2f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("chorusMix", "Chorus Mix", Range (0.0f, 0.6f, 0.001f), 0.28f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> ("lowGain", "Low Gain", Range (-12.0f, 6.0f, 0.1f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("midGain", "Mid Gain", Range (-12.0f, 6.0f, 0.1f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("highGain", "High Gain", Range (-12.0f, 6.0f, 0.1f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("masterGain", "Master Gain", Range (-6.0f, 6.0f, 0.1f), 0.0f));
    params.push_back (std::make_unique<juce::AudioParameterFloat> ("outputTrim", "Output Trim", Range (-18.0f, 6.0f, 0.1f), 0.0f));

    return { params.begin(), params.end() };
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new BassChorusAudioProcessor();
}
