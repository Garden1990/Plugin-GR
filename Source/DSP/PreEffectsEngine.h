#pragma once
#include <juce_dsp/juce_dsp.h>
#include <cmath>

class PreEffectsEngine
{
public:
    struct Params
    {
        // Noise Gate
        bool gateOn = true;
        float gateThreshDb = -65.0f;
        float gateReleaseMs = 80.0f;

        // 1. Compressor (Dyna-style)
        bool compOn = false;
        float compAmount = 4.0f; // 0..10
        float compLevel = 5.0f;  // 0..10
        bool compSnappy = false; // Fast vs Smooth attack

        // 2. Classic TS (TS808/TS9)
        bool tsOn = false;
        float tsDrive = 1.5f;    // 0..10
        float tsTone = 6.0f;     // 0..10
        float tsLevel = 7.5f;    // 0..10

        // 3. Precision Drive
        bool precOn = false;
        float precDrive = 1.0f;  // 0..10
        float precBright = 5.5f; // 0..10
        float precVolume = 7.5f; // 0..10
        int precAttack = 3;      // 0..5 (6 posiciones de tight/low-cut)

        // 4. Klon Centaur
        bool klonOn = false;
        float klonGain = 2.5f;   // 0..10
        float klonTreble = 5.5f; // 0..10
        float klonOutput = 6.5f; // 0..10
    };

    void prepare(const juce::dsp::ProcessSpec& spec)
    {
        sampleRate = spec.sampleRate;
        numChannels = juce::jlimit(1, 2, (int)spec.numChannels);
        reset();
    }

    void reset()
    {
        gateEnv = 0.0f;
        gateGain = 1.0f;
        compEnv = 0.0f;

        for (int ch = 0; ch < 2; ++ch)
        {
            tsPreHpf[ch].reset();
            tsMidHump[ch].reset();
            tsToneLpf[ch].reset();

            precAttackHpf[ch].reset();
            precBrightShelf[ch].reset();

            klonMidHump[ch].reset();
            klonTrebleShelf[ch].reset();
        }
    }

    void process(juce::AudioBuffer<float>& buffer, const Params& p)
    {
        const int chCount = juce::jmin(2, buffer.getNumChannels());
        const int numSamples = buffer.getNumSamples();
        if (chCount == 0 || numSamples == 0)
            return;

        updateFilters(p);

        // 0. NOISE GATE (Detector estéreo vinculado para evitar desplazamientos de imagen)
        if (p.gateOn)
        {
            const float threshLin = juce::Decibels::decibelsToGain(p.gateThreshDb);
            const float closeThreshLin = threshLin * 0.78f; // Histéresis para evitar chattering
            const float attCoeff = std::exp(-1.0f / (float)(sampleRate * 0.0015)); // 1.5 ms
            const float relCoeff = std::exp(-1.0f / (float)(sampleRate * (juce::jmax(10.0f, p.gateReleaseMs) * 0.001)));
            const float gateOpenSmooth  = 1.0f - std::exp(-1.0f / (float)(sampleRate * 0.002));
            const float gateCloseSmooth = 1.0f - std::exp(-1.0f / (float)(sampleRate * (juce::jmax(10.0f, p.gateReleaseMs) * 0.001)));

            for (int i = 0; i < numSamples; ++i)
            {
                float peak = 0.0f;
                for (int ch = 0; ch < chCount; ++ch)
                    peak = juce::jmax(peak, std::abs(buffer.getSample(ch, i)));

                if (peak > gateEnv)
                    gateEnv = attCoeff * gateEnv + (1.0f - attCoeff) * peak;
                else
                    gateEnv = relCoeff * gateEnv + (1.0f - relCoeff) * peak;

                const float targetG = (gateEnv >= threshLin) ? 1.0f
                                    : (gateEnv < closeThreshLin ? 0.0f : (gateGain > 0.5f ? 1.0f : 0.0f));

                const float coeff = (targetG > gateGain) ? gateOpenSmooth : gateCloseSmooth;
                gateGain += coeff * (targetG - gateGain);

                for (int ch = 0; ch < chCount; ++ch)
                    buffer.setSample(ch, i, buffer.getSample(ch, i) * gateGain);
            }
        }
        else
        {
            gateGain = 1.0f;
        }

        // 1. COMPRESSOR (OTA / Dyna-style)
        if (p.compOn)
        {
            const float amt = p.compAmount / 10.0f;
            const float threshDb = -10.0f - amt * 26.0f; // -10 dB a -36 dB
            const float ratio = 2.5f + amt * 5.5f;       // 2.5:1 a 8:1
            const float attTime = p.compSnappy ? 0.0025 : 0.018;
            const float relTime = 0.140;
            const float attC = std::exp(-1.0f / (float)(sampleRate * attTime));
            const float relC = std::exp(-1.0f / (float)(sampleRate * relTime));
            const float makeup = juce::Decibels::decibelsToGain((p.compLevel - 5.0f) * 3.0f + amt * 6.5f);

            for (int i = 0; i < numSamples; ++i)
            {
                float peak = 0.0f;
                for (int ch = 0; ch < chCount; ++ch)
                    peak = juce::jmax(peak, std::abs(buffer.getSample(ch, i)));

                if (peak > compEnv)
                    compEnv = attC * compEnv + (1.0f - attC) * peak;
                else
                    compEnv = relC * compEnv + (1.0f - relC) * peak;

                const float envDb = juce::Decibels::gainToDecibels(compEnv + 1e-7f);
                float gainRedDb = 0.0f;
                if (envDb > threshDb)
                    gainRedDb = (threshDb - envDb) * (1.0f - 1.0f / ratio);

                const float g = juce::Decibels::decibelsToGain(gainRedDb) * makeup;
                for (int ch = 0; ch < chCount; ++ch)
                    buffer.setSample(ch, i, buffer.getSample(ch, i) * g);
            }
        }

        // 2. CLASSIC TS (Mid-hump 720Hz + Soft asymmetrical diode clipping)
        if (p.tsOn)
        {
            const float drive = 1.2f + std::pow(p.tsDrive / 10.0f, 1.3f) * 14.0f;
            const float outGain = juce::Decibels::decibelsToGain((p.tsLevel - 5.0f) * 3.2f + 2.5f);

            for (int ch = 0; ch < chCount; ++ch)
            {
                float* data = buffer.getWritePointer(ch);
                for (int i = 0; i < numSamples; ++i)
                {
                    float dry = data[i];
                    float x = tsPreHpf[ch].processSample(dry);
                    x = tsMidHump[ch].processSample(x);

                    // Clipping suave con mezcla limpia inherente al circuito TS
                    float clipped = std::tanh((x * drive) + 0.08f) - std::tanh(0.08f);
                    float mixed = 0.78f * clipped + 0.22f * dry;
                    mixed = tsToneLpf[ch].processSample(mixed);
                    data[i] = mixed * outGain;
                }
            }
        }

        // 3. PRECISION DRIVE (Attack tight HPF 6 posiciones + Modern overdrive + Bright)
        if (p.precOn)
        {
            const float drive = 1.1f + std::pow(p.precDrive / 10.0f, 1.35f) * 13.0f;
            const float outGain = juce::Decibels::decibelsToGain((p.precVolume - 5.0f) * 3.4f + 3.0f);

            for (int ch = 0; ch < chCount; ++ch)
            {
                float* data = buffer.getWritePointer(ch);
                for (int i = 0; i < numSamples; ++i)
                {
                    float x = precAttackHpf[ch].processSample(data[i]);
                    float sat = std::tanh(x * drive * 1.15f);
                    sat = precBrightShelf[ch].processSample(sat);
                    data[i] = sat * outGain;
                }
            }
        }

        // 4. KLON CENTAUR (Clean blend paralelo + germanio suave + medios 1kHz + Treble)
        if (p.klonOn)
        {
            const float gNorm = p.klonGain / 10.0f;
            const float cleanWeight = 1.0f - gNorm * 0.65f;
            const float dirtyWeight = 0.25f + gNorm * 0.85f;
            const float drive = 1.5f + gNorm * 11.0f;
            const float outGain = juce::Decibels::decibelsToGain((p.klonOutput - 5.0f) * 3.2f + 2.0f);

            for (int ch = 0; ch < chCount; ++ch)
            {
                float* data = buffer.getWritePointer(ch);
                for (int i = 0; i < numSamples; ++i)
                {
                    float dry = data[i];
                    float boosted = klonMidHump[ch].processSample(dry);
                    float clip = std::tanh((boosted * drive) + 0.12f) - std::tanh(0.12f);
                    float sum = dry * cleanWeight + clip * dirtyWeight;
                    sum = klonTrebleShelf[ch].processSample(sum);
                    data[i] = sum * outGain;
                }
            }
        }
    }

private:
    void updateFilters(const Params& p)
    {
        // TS filters
        const float tsToneHz = 900.0f + (p.tsTone / 10.0f) * 3600.0f;
        auto tsHpf  = juce::dsp::IIR::Coefficients<float>::makeHighPass(sampleRate, 130.0f, 0.707f);
        auto tsMid  = juce::dsp::IIR::Coefficients<float>::makePeakFilter(sampleRate, 720.0f, 1.1f,
                        juce::Decibels::decibelsToGain(5.5f));
        auto tsLpf  = juce::dsp::IIR::Coefficients<float>::makeLowPass(sampleRate, tsToneHz, 0.707f);

        // Precision Drive filters (6 posiciones de Attack: 65 Hz a 260 Hz)
        const float attackFreqs[6] = { 65.0f, 95.0f, 130.0f, 170.0f, 215.0f, 260.0f };
        const int attIdx = juce::jlimit(0, 5, p.precAttack);
        const float brightDb = (p.precBright - 5.0f) * 2.2f;
        auto prHpf = juce::dsp::IIR::Coefficients<float>::makeHighPass(sampleRate, attackFreqs[attIdx], 0.75f);
        auto prShf = juce::dsp::IIR::Coefficients<float>::makeHighShelf(sampleRate, 2400.0f, 0.707f,
                        juce::Decibels::decibelsToGain(brightDb));

        // Klon filters
        const float klonMidDb = 1.5f + (p.klonGain / 10.0f) * 4.5f;
        const float klonTrebDb = (p.klonTreble - 5.0f) * 2.4f;
        auto klMid = juce::dsp::IIR::Coefficients<float>::makePeakFilter(sampleRate, 980.0f, 0.95f,
                        juce::Decibels::decibelsToGain(klonMidDb));
        auto klShf = juce::dsp::IIR::Coefficients<float>::makeHighShelf(sampleRate, 2100.0f, 0.707f,
                        juce::Decibels::decibelsToGain(klonTrebDb));

        for (int ch = 0; ch < 2; ++ch)
        {
            *tsPreHpf[ch].coefficients        = *tsHpf;
            *tsMidHump[ch].coefficients       = *tsMid;
            *tsToneLpf[ch].coefficients       = *tsLpf;
            *precAttackHpf[ch].coefficients   = *prHpf;
            *precBrightShelf[ch].coefficients = *prShf;
            *klonMidHump[ch].coefficients     = *klMid;
            *klonTrebleShelf[ch].coefficients = *klShf;
        }
    }

    double sampleRate = 44100.0;
    int numChannels = 2;

    float gateEnv = 0.0f;
    float gateGain = 1.0f;
    float compEnv = 0.0f;

    juce::dsp::IIR::Filter<float> tsPreHpf[2], tsMidHump[2], tsToneLpf[2];
    juce::dsp::IIR::Filter<float> precAttackHpf[2], precBrightShelf[2];
    juce::dsp::IIR::Filter<float> klonMidHump[2], klonTrebleShelf[2];
};
