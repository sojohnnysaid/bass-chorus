#pragma once

#include <JuceHeader.h>
#include <array>
#include <cmath>

namespace basschorus::dsp
{
constexpr int kMaxChannels = 2;

struct BandDynamicsParams
{
    float thresholdDb = -18.0f;
    float ratio = 4.0f;
    float attackMs = 8.0f;
    float releaseMs = 90.0f;
};

class Biquad
{
public:
    void prepare (const juce::dsp::ProcessSpec& spec)
    {
        sampleRate = static_cast<float> (spec.sampleRate);
        reset();
    }

    void reset()
    {
        z1.fill (0.0f);
        z2.fill (0.0f);
    }

    void setLowPass (const float cutoffHz, const float q = 0.70710678f)
    {
        const auto omega = juce::MathConstants<float>::twoPi * cutoffHz / sampleRate;
        const auto alpha = std::sin (omega) / (2.0f * q);
        const auto cosOmega = std::cos (omega);

        const float b0n = (1.0f - cosOmega) * 0.5f;
        const float b1n = (1.0f - cosOmega);
        const float b2n = (1.0f - cosOmega) * 0.5f;
        const float a0n = 1.0f + alpha;
        const float a1n = -2.0f * cosOmega;
        const float a2n = 1.0f - alpha;

        setCoefficients (b0n, b1n, b2n, a0n, a1n, a2n);
    }

    void setHighPass (const float cutoffHz, const float q = 0.70710678f)
    {
        const auto omega = juce::MathConstants<float>::twoPi * cutoffHz / sampleRate;
        const auto alpha = std::sin (omega) / (2.0f * q);
        const auto cosOmega = std::cos (omega);

        const float b0n = (1.0f + cosOmega) * 0.5f;
        const float b1n = -(1.0f + cosOmega);
        const float b2n = (1.0f + cosOmega) * 0.5f;
        const float a0n = 1.0f + alpha;
        const float a1n = -2.0f * cosOmega;
        const float a2n = 1.0f - alpha;

        setCoefficients (b0n, b1n, b2n, a0n, a1n, a2n);
    }

    void setBandPass (const float centerHz, const float q = 0.9f)
    {
        const auto omega = juce::MathConstants<float>::twoPi * centerHz / sampleRate;
        const auto alpha = std::sin (omega) / (2.0f * q);
        const auto cosOmega = std::cos (omega);

        const float b0n = alpha;
        const float b1n = 0.0f;
        const float b2n = -alpha;
        const float a0n = 1.0f + alpha;
        const float a1n = -2.0f * cosOmega;
        const float a2n = 1.0f - alpha;

        setCoefficients (b0n, b1n, b2n, a0n, a1n, a2n);
    }

    float processSample (const int channel, const float x)
    {
        const float y = b0 * x + z1[(size_t) channel];
        z1[(size_t) channel] = b1 * x - a1 * y + z2[(size_t) channel];
        z2[(size_t) channel] = b2 * x - a2 * y;
        return y;
    }

private:
    void setCoefficients (const float b0n, const float b1n, const float b2n,
                          const float a0n, const float a1n, const float a2n)
    {
        b0 = b0n / a0n;
        b1 = b1n / a0n;
        b2 = b2n / a0n;
        a1 = a1n / a0n;
        a2 = a2n / a0n;
    }

    float sampleRate { 44100.0f };
    float b0 { 1.0f }, b1 { 0.0f }, b2 { 0.0f }, a1 { 0.0f }, a2 { 0.0f };
    std::array<float, kMaxChannels> z1 {};
    std::array<float, kMaxChannels> z2 {};
};

class LinkwitzRiley4
{
public:
    enum class Type { lowPass, highPass };

    explicit LinkwitzRiley4 (Type filterType) : type (filterType) {}

    void prepare (const juce::dsp::ProcessSpec& spec)
    {
        sampleRate = static_cast<float> (spec.sampleRate);
        stageA.prepare (spec);
        stageB.prepare (spec);
        update();
    }

    void reset()
    {
        stageA.reset();
        stageB.reset();
    }

    void setCutoff (const float newCutoffHz)
    {
        cutoffHz = juce::jlimit (20.0f, 18000.0f, newCutoffHz);
        update();
    }

    float processSample (const int channel, const float x)
    {
        return stageB.processSample (channel, stageA.processSample (channel, x));
    }

private:
    void update()
    {
        if (type == Type::lowPass)
        {
            stageA.setLowPass (cutoffHz);
            stageB.setLowPass (cutoffHz);
        }
        else
        {
            stageA.setHighPass (cutoffHz);
            stageB.setHighPass (cutoffHz);
        }
    }

    Type type;
    float sampleRate { 44100.0f };
    float cutoffHz { 200.0f };
    Biquad stageA;
    Biquad stageB;
};

class Compressor
{
public:
    void prepare (const juce::dsp::ProcessSpec& spec)
    {
        sampleRate = static_cast<float> (spec.sampleRate);
        numChannels = juce::jlimit (1, kMaxChannels, static_cast<int> (spec.numChannels));
        reset();
        updateCoefficients();
    }

    void reset()
    {
        gainEnvelope.fill (1.0f);
    }

    void setParameters (const BandDynamicsParams& newParams)
    {
        params = newParams;
        params.ratio = juce::jmax (1.0f, params.ratio);
        params.attackMs = juce::jmax (0.1f, params.attackMs);
        params.releaseMs = juce::jmax (5.0f, params.releaseMs);
        updateCoefficients();
    }

    float processSample (const int channel, const float x)
    {
        const auto inLevel = juce::jmax (1.0e-8f, std::abs (x));
        const auto inDb = juce::Decibels::gainToDecibels (inLevel);
        const auto overshootDb = inDb - params.thresholdDb;

        float reductionDb = 0.0f;
        if (overshootDb > 0.0f)
            reductionDb = -overshootDb * (1.0f - 1.0f / params.ratio);

        const auto targetGain = juce::Decibels::decibelsToGain (reductionDb);
        const auto coeff = (targetGain < gainEnvelope[(size_t) channel]) ? attackCoeff : releaseCoeff;
        gainEnvelope[(size_t) channel] = coeff * gainEnvelope[(size_t) channel] + (1.0f - coeff) * targetGain;

        return x * gainEnvelope[(size_t) channel];
    }

private:
    void updateCoefficients()
    {
        attackCoeff = std::exp (-1.0f / (0.001f * params.attackMs * sampleRate));
        releaseCoeff = std::exp (-1.0f / (0.001f * params.releaseMs * sampleRate));
    }

    float sampleRate { 44100.0f };
    int numChannels { 2 };
    BandDynamicsParams params {};
    float attackCoeff { 0.9f };
    float releaseCoeff { 0.999f };
    std::array<float, kMaxChannels> gainEnvelope {};
};

class BrickwallLimiter
{
public:
    void setCeilingDb (const float newCeilingDb)
    {
        ceiling = juce::Decibels::decibelsToGain (newCeilingDb);
    }

    float processSample (float x) const
    {
        return juce::jlimit (-ceiling, ceiling, x);
    }

private:
    float ceiling { juce::Decibels::decibelsToGain (-0.5f) };
};

class SubOctaveGenerator
{
public:
    void prepare (const juce::dsp::ProcessSpec& spec)
    {
        sampleRate = static_cast<float> (spec.sampleRate);
        numChannels = juce::jlimit (1, kMaxChannels, static_cast<int> (spec.numChannels));
        reset();
    }

    void reset()
    {
        lastInput.fill (0.0f);
        dividerState.fill (1.0f);
        smoothed.fill (0.0f);
    }

    void setSmoothCutoffHz (const float cutoffHz)
    {
        const auto alpha = std::exp (-juce::MathConstants<float>::twoPi * cutoffHz / sampleRate);
        smoothCoeff = juce::jlimit (0.0f, 0.99999f, alpha);
    }

    float processSample (const int channel, const float x)
    {
        if (lastInput[(size_t) channel] <= 0.0f && x > 0.0f)
            dividerState[(size_t) channel] *= -1.0f;

        lastInput[(size_t) channel] = x;

        const auto raw = dividerState[(size_t) channel] * std::sqrt (juce::jlimit (0.0f, 1.0f, std::abs (x)));
        smoothed[(size_t) channel] = smoothCoeff * smoothed[(size_t) channel] + (1.0f - smoothCoeff) * raw;
        return smoothed[(size_t) channel];
    }

private:
    float sampleRate { 44100.0f };
    int numChannels { 2 };
    float smoothCoeff { 0.98f };
    std::array<float, kMaxChannels> lastInput {};
    std::array<float, kMaxChannels> dividerState {};
    std::array<float, kMaxChannels> smoothed {};
};

class Chorus
{
public:
    void prepare (const juce::dsp::ProcessSpec& spec)
    {
        sampleRate = static_cast<float> (spec.sampleRate);
        numChannels = juce::jlimit (1, kMaxChannels, static_cast<int> (spec.numChannels));

        constexpr float maxDelayMs = 45.0f;
        maxDelaySamples = static_cast<int> (std::ceil (sampleRate * maxDelayMs / 1000.0f));
        delayBuffer.setSize (numChannels, maxDelaySamples + static_cast<int> (spec.maximumBlockSize) + 8, false, true, true);

        reset();
    }

    void reset()
    {
        delayBuffer.clear();
        writePosition = 0;
        phase = 0.0f;
    }

    void setParameters (const float newRateHz, const float newDepthMs, const float newMix)
    {
        rateHz = juce::jlimit (0.05f, 8.0f, newRateHz);
        depthMs = juce::jlimit (0.1f, 25.0f, newDepthMs);
        mix = juce::jlimit (0.0f, 1.0f, newMix);
    }

    void process (juce::AudioBuffer<float>& buffer)
    {
        const auto numSamples = buffer.getNumSamples();

        for (int sample = 0; sample < numSamples; ++sample)
        {
            const auto lfo = 0.5f * (1.0f + std::sin (phase));
            const auto lfoR = 0.5f * (1.0f + std::sin (phase + juce::MathConstants<float>::halfPi));

            for (int channel = 0; channel < numChannels; ++channel)
            {
                auto* input = buffer.getWritePointer (channel);
                auto* delay = delayBuffer.getWritePointer (channel);

                const auto channelLfo = (channel == 0) ? lfo : lfoR;
                const auto modDelayMs = baseDelayMs + depthMs * channelLfo;
                const auto readPos = static_cast<float> (writePosition) - (modDelayMs * sampleRate / 1000.0f);

                float wrappedReadPos = readPos;
                while (wrappedReadPos < 0.0f)
                    wrappedReadPos += static_cast<float> (delayBuffer.getNumSamples());

                const auto indexA = static_cast<int> (wrappedReadPos);
                const auto indexB = (indexA + 1) % delayBuffer.getNumSamples();
                const auto frac = wrappedReadPos - static_cast<float> (indexA);

                const auto delayed = juce::jmap (frac, delay[indexA], delay[indexB]);
                const auto dry = input[sample];

                delay[writePosition] = dry;
                input[sample] = dry * (1.0f - mix) + delayed * mix;
            }

            writePosition = (writePosition + 1) % delayBuffer.getNumSamples();
            phase += juce::MathConstants<float>::twoPi * rateHz / sampleRate;
            if (phase >= juce::MathConstants<float>::twoPi)
                phase -= juce::MathConstants<float>::twoPi;
        }
    }

private:
    juce::AudioBuffer<float> delayBuffer;
    int numChannels { 2 };
    int maxDelaySamples { 0 };
    int writePosition { 0 };

    float sampleRate { 44100.0f };
    float phase { 0.0f };
    float rateHz { 1.2f };
    float depthMs { 8.0f };
    float mix { 0.4f };
    float baseDelayMs { 12.0f };
};

class BandSplitter
{
public:
    void prepare (const juce::dsp::ProcessSpec& spec)
    {
        numChannels = juce::jlimit (1, kMaxChannels, static_cast<int> (spec.numChannels));

        lowSplitLP.prepare (spec);
        lowSplitHP.prepare (spec);
        highSplitLP.prepare (spec);
        highSplitHP.prepare (spec);

        setCrossovers (200.0f, 600.0f);
        reset();
    }

    void reset()
    {
        lowSplitLP.reset();
        lowSplitHP.reset();
        highSplitLP.reset();
        highSplitHP.reset();
    }

    void setCrossovers (const float lowHz, const float highHz)
    {
        lowCutoffHz = juce::jlimit (40.0f, 1000.0f, lowHz);
        highCutoffHz = juce::jlimit (120.0f, 6000.0f, juce::jmax (lowCutoffHz + 40.0f, highHz));

        lowSplitLP.setCutoff (lowCutoffHz);
        lowSplitHP.setCutoff (lowCutoffHz);
        highSplitLP.setCutoff (highCutoffHz);
        highSplitHP.setCutoff (highCutoffHz);
    }

    void process (const juce::AudioBuffer<float>& input,
                  juce::AudioBuffer<float>& low,
                  juce::AudioBuffer<float>& mid,
                  juce::AudioBuffer<float>& high)
    {
        const auto numSamples = input.getNumSamples();

        for (int channel = 0; channel < numChannels; ++channel)
        {
            const auto* src = input.getReadPointer (channel);
            auto* lowOut = low.getWritePointer (channel);
            auto* midOut = mid.getWritePointer (channel);
            auto* highOut = high.getWritePointer (channel);

            for (int sample = 0; sample < numSamples; ++sample)
            {
                const auto x = src[sample];

                const auto lowPart = lowSplitLP.processSample (channel, x);
                const auto remAfterLow = lowSplitHP.processSample (channel, x);

                const auto midPart = highSplitLP.processSample (channel, remAfterLow);
                const auto highPart = highSplitHP.processSample (channel, remAfterLow);

                lowOut[sample] = lowPart;
                midOut[sample] = midPart;
                highOut[sample] = highPart;
            }
        }
    }

private:
    int numChannels { 2 };
    float lowCutoffHz { 200.0f };
    float highCutoffHz { 600.0f };

    LinkwitzRiley4 lowSplitLP { LinkwitzRiley4::Type::lowPass };
    LinkwitzRiley4 lowSplitHP { LinkwitzRiley4::Type::highPass };
    LinkwitzRiley4 highSplitLP { LinkwitzRiley4::Type::lowPass };
    LinkwitzRiley4 highSplitHP { LinkwitzRiley4::Type::highPass };
};

class LowBandProcessor
{
public:
    void prepare (const juce::dsp::ProcessSpec& spec)
    {
        numChannels = juce::jlimit (1, kMaxChannels, static_cast<int> (spec.numChannels));
        compressor.prepare (spec);
        subGenerator.prepare (spec);
        postLowPass.prepare (spec);
        postLowPass.setCutoff (180.0f);
        subGenerator.setSmoothCutoffHz (120.0f);
        limiter.setCeilingDb (-0.5f);
    }

    void reset()
    {
        compressor.reset();
        subGenerator.reset();
        postLowPass.reset();
    }

    void setDynamics (const BandDynamicsParams& params)
    {
        compressor.setParameters (params);
    }

    void setSubLevel (const float newSubLevel)
    {
        subLevel = newSubLevel;
    }

    void setGainDb (const float gainDb)
    {
        gain = juce::Decibels::decibelsToGain (gainDb);
    }

    void process (juce::AudioBuffer<float>& buffer)
    {
        const auto numSamples = buffer.getNumSamples();

        for (int channel = 0; channel < numChannels; ++channel)
        {
            auto* data = buffer.getWritePointer (channel);

            for (int sample = 0; sample < numSamples; ++sample)
            {
                auto x = compressor.processSample (channel, data[sample]);
                const auto sub = subGenerator.processSample (channel, x) * subLevel;
                x += sub;
                x = postLowPass.processSample (channel, x);
                x = limiter.processSample (x);
                data[sample] = x * gain;
            }
        }
    }

private:
    int numChannels { 2 };
    float subLevel { 0.2f };
    float gain { 1.0f };

    Compressor compressor;
    SubOctaveGenerator subGenerator;
    LinkwitzRiley4 postLowPass { LinkwitzRiley4::Type::lowPass };
    BrickwallLimiter limiter;
};

class MidBandProcessor
{
public:
    void prepare (const juce::dsp::ProcessSpec& spec)
    {
        numChannels = juce::jlimit (1, kMaxChannels, static_cast<int> (spec.numChannels));
        compressor.prepare (spec);
        characterBandPass.prepare (spec);
        characterBandPass.setBandPass (350.0f, 0.9f);
        chorus.prepare (spec);
    }

    void reset()
    {
        compressor.reset();
        characterBandPass.reset();
        chorus.reset();
    }

    void setDynamics (const BandDynamicsParams& params)
    {
        compressor.setParameters (params);
    }

    void setSaturationAmount (const float newAmount)
    {
        saturationAmount = juce::jlimit (0.0f, 1.0f, newAmount);
    }

    void setGainDb (const float gainDb)
    {
        gain = juce::Decibels::decibelsToGain (gainDb);
    }

    void setChorus (const float rateHz, const float depthMs, const float mix)
    {
        // Keep mid chorus less intense than highs while following the same global controls.
        chorus.setParameters (rateHz, depthMs * 0.65f, mix * 0.45f);
    }

    void process (juce::AudioBuffer<float>& buffer)
    {
        const auto numSamples = buffer.getNumSamples();

        for (int channel = 0; channel < numChannels; ++channel)
        {
            auto* data = buffer.getWritePointer (channel);

            for (int sample = 0; sample < numSamples; ++sample)
            {
                auto x = compressor.processSample (channel, data[sample]);
                x = 0.65f * x + 0.35f * characterBandPass.processSample (channel, x);

                const auto drive = 1.0f + saturationAmount * 5.0f;
                const auto saturatorNorm = std::tanh (drive);
                x = std::tanh (x * drive) / saturatorNorm;

                data[sample] = x * gain;
            }
        }

        chorus.process (buffer);
    }

private:
    int numChannels { 2 };
    float saturationAmount { 0.2f };
    float gain { 1.0f };

    Compressor compressor;
    Biquad characterBandPass;
    Chorus chorus;
};

class HighBandProcessor
{
public:
    void prepare (const juce::dsp::ProcessSpec& spec)
    {
        numChannels = juce::jlimit (1, kMaxChannels, static_cast<int> (spec.numChannels));
        compressor.prepare (spec);
        chorus.prepare (spec);
    }

    void reset()
    {
        compressor.reset();
        chorus.reset();
    }

    void setDynamics (const BandDynamicsParams& params)
    {
        compressor.setParameters (params);
    }

    void setChorus (const float rateHz, const float depthMs, const float mix)
    {
        chorus.setParameters (rateHz, depthMs, mix);
    }

    void setGainDb (const float gainDb)
    {
        gain = juce::Decibels::decibelsToGain (gainDb);
    }

    void process (juce::AudioBuffer<float>& buffer)
    {
        const auto numSamples = buffer.getNumSamples();

        for (int channel = 0; channel < numChannels; ++channel)
        {
            auto* data = buffer.getWritePointer (channel);
            for (int sample = 0; sample < numSamples; ++sample)
                data[sample] = compressor.processSample (channel, data[sample]);
        }

        chorus.process (buffer);

        for (int channel = 0; channel < numChannels; ++channel)
            buffer.applyGain (channel, 0, numSamples, gain);
    }

private:
    int numChannels { 2 };
    float gain { 1.0f };

    Compressor compressor;
    Chorus chorus;
};
} // namespace basschorus::dsp
