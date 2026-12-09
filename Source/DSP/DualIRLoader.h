#pragma once
#include <juce_dsp/juce_dsp.h>

class DualIRLoader
{
public:
    void prepare(const juce::dsp::ProcessSpec& spec)
    {
        sampleRate = spec.sampleRate;
        convA.prepare(spec);
        convB.prepare(spec);

        const int safeBlockSize = juce::jmax(512, (int)spec.maximumBlockSize * 2);
        bufA.setSize((int)spec.numChannels, safeBlockSize);
        bufB.setSize((int)spec.numChannels, safeBlockSize);
    }

    void reset()
    {
        convA.reset();
        convB.reset();
    }

    void loadIR_A(const juce::File& file)
    {
        if (file.existsAsFile())
        {
            currentFileA = file;
            convA.loadImpulseResponse(file,
                juce::dsp::Convolution::Stereo::yes,
                juce::dsp::Convolution::Trim::yes,
                0,
                juce::dsp::Convolution::Normalise::yes);
            loadedA = true;
        }
    }

    void loadIR_B(const juce::File& file)
    {
        if (file.existsAsFile())
        {
            currentFileB = file;
            convB.loadImpulseResponse(file,
                juce::dsp::Convolution::Stereo::yes,
                juce::dsp::Convolution::Trim::yes,
                0,
                juce::dsp::Convolution::Normalise::yes);
            loadedB = true;
        }
    }

    void process(juce::AudioBuffer<float>& buffer,
                 bool onA, float gainDbA, float panA, bool invertA,
                 bool onB, float gainDbB, float panB, bool invertB)
    {
        const int numChannels = buffer.getNumChannels();
        const int numSamples = buffer.getNumSamples();

        if ((!onA || !loadedA) && (!onB || !loadedB))
            return;

        if (bufA.getNumSamples() < numSamples || bufA.getNumChannels() < numChannels)
        {
            bufA.setSize(numChannels, numSamples, false, false, true);
            bufB.setSize(numChannels, numSamples, false, false, true);
        }

        for (int ch = 0; ch < numChannels; ++ch)
        {
            bufA.copyFrom(ch, 0, buffer, ch, 0, numSamples);
            bufB.copyFrom(ch, 0, buffer, ch, 0, numSamples);
        }
        buffer.clear();

        if (onA && loadedA)
        {
            juce::dsp::AudioBlock<float> blockA(bufA.getArrayOfWritePointers(), (size_t)numChannels, (size_t)numSamples);
            convA.process(juce::dsp::ProcessContextReplacing<float>(blockA));
            applySlotMix(bufA, buffer, gainDbA, panA, invertA, numChannels, numSamples);
        }

        if (onB && loadedB)
        {
            juce::dsp::AudioBlock<float> blockB(bufB.getArrayOfWritePointers(), (size_t)numChannels, (size_t)numSamples);
            convB.process(juce::dsp::ProcessContextReplacing<float>(blockB));
            applySlotMix(bufB, buffer, gainDbB, panB, invertB, numChannels, numSamples);
        }
    }

    juce::File getCurrentFileA() const { return currentFileA; }
    juce::File getCurrentFileB() const { return currentFileB; }
    bool isLoadedA() const { return loadedA; }
    bool isLoadedB() const { return loadedB; }

private:
    void applySlotMix(const juce::AudioBuffer<float>& src, juce::AudioBuffer<float>& dst,
                      float gainDb, float pan, bool invertPhase,
                      int numChannels, int numSamples)
    {
        const float linGain = juce::Decibels::decibelsToGain(gainDb) * (invertPhase ? -1.0f : 1.0f);
        const float leftGain  = linGain * std::cos((pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f);
        const float rightGain = linGain * std::sin((pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f);

        if (numChannels == 1)
        {
            dst.addFrom(0, 0, src, 0, 0, numSamples, linGain);
        }
        else if (numChannels >= 2)
        {
            dst.addFrom(0, 0, src, 0, 0, numSamples, leftGain);
            dst.addFrom(1, 0, src, 1, 0, numSamples, rightGain);
        }
    }

    double sampleRate = 44100.0;
    juce::dsp::Convolution convA;
    juce::dsp::Convolution convB;
    juce::AudioBuffer<float> bufA, bufB;
    juce::File currentFileA, currentFileB;
    bool loadedA = false;
    bool loadedB = false;
};
