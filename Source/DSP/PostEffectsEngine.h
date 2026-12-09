#pragma once
#include <juce_dsp/juce_dsp.h>
#include <cmath>

class PostEffectsEngine
{
public:
    struct Params
    {
        bool doublerOn = false;
        float doublerSpreadMs = 6.0f; // 1.0 a 25.0 ms
    };

    void prepare(const juce::dsp::ProcessSpec& spec)
    {
        sampleRate = spec.sampleRate > 0.0 ? spec.sampleRate : 44100.0;
        doublerDelay.prepare(spec);
        doublerDelay.setMaximumDelayInSamples((int)(sampleRate * 0.05) + 64);
        doublerToneFilter.prepare(spec);
        doublerToneFilter.setType(juce::dsp::StateVariableTPTFilterType::lowpass);
        doublerToneFilter.setCutoffFrequency(9500.0f);
        reset();
    }

    void reset()
    {
        doublerDelay.reset();
        doublerToneFilter.reset();
        lfoPhase = 0.0f;
    }

    void process(juce::AudioBuffer<float>& buffer, const Params& p)
    {
        if (!p.doublerOn || buffer.getNumChannels() < 2)
            return;

        const int numSamples = buffer.getNumSamples();
        if (numSamples == 0)
            return;

        float* left  = buffer.getWritePointer(0);
        float* right = buffer.getWritePointer(1);

        const float baseDelaySamples = (float)(juce::jlimit(1.0f, 25.0f, p.doublerSpreadMs) * 0.001 * sampleRate);
        const float modDepthSamples  = (float)(0.00045 * sampleRate); // sutil modulacion analogica de 0.45 ms
        const float lfoInc = (float)(2.0 * juce::MathConstants<double>::pi * 0.55 / sampleRate);

        for (int i = 0; i < numSamples; ++i)
        {
            const float monoSrc = 0.5f * (left[i] + right[i]);
            doublerDelay.pushSample(0, monoSrc);

            const float mod = std::sin(lfoPhase) * modDepthSamples;
            lfoPhase += lfoInc;
            if (lfoPhase > juce::MathConstants<float>::twoPi)
                lfoPhase -= juce::MathConstants<float>::twoPi;

            const float dSamples = juce::jmax(1.0f, baseDelaySamples + mod);
            float doubled = doublerDelay.popSample(0, dSamples, true);
            doubled = doublerToneFilter.processSample(0, doubled);

            // Canal izquierdo directo, canal derecho con micro-retardo y leve variacion timbrica
            left[i]  = monoSrc * 0.92f;
            right[i] = doubled * 0.92f;
        }
    }

private:
    double sampleRate = 44100.0;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Lagrange3rd> doublerDelay { 4096 };
    juce::dsp::StateVariableTPTFilter<float> doublerToneFilter;
    float lfoPhase = 0.0f;
};
