#pragma once
#include <juce_dsp/juce_dsp.h>
#include <cmath>

class AmpEngine
{
public:
    enum Model
    {
        FenderTwin = 0,
        VoxAC30,
        MesaLoneStar,
        FriedmanBE100,
        SoldanoSLO100,
        DiezelVH4,
        Peavey5150,
        PRSArchon,
        AmpegSVT,
        NumModels
    };

    struct Params
    {
        bool bypass = false;
        int model = FriedmanBE100;
        float gain = 5.5f;      // 0..10
        float bass = 5.0f;      // 0..10
        float mid = 5.0f;       // 0..10
        float treble = 5.5f;    // 0..10
        float presence = 5.0f;  // 0..10
        float depth = 5.0f;     // 0..10
        float master = 5.5f;    // 0..10
        bool switch1 = false;   // Bright / Cut / Tight / Ultra Hi
        bool switch2 = false;   // Fat / Sat / C45 / Boost / Ultra Lo
    };

    void prepare(const juce::dsp::ProcessSpec& spec)
    {
        baseSampleRate = spec.sampleRate;
        numChannels = juce::jmax(1, (int)spec.numChannels);

        // 2x Oversampling para evitar aliasing en etapas no lineales con latencia minima
        oversampler = std::make_unique<juce::dsp::Oversampling<float>>(
            (size_t)numChannels, 1,
            juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true);
        oversampler->initProcessing((size_t)juce::jmax(64, (int)spec.maximumBlockSize));
        oversampledRate = baseSampleRate * 2.0;

        for (int ch = 0; ch < 2; ++ch)
        {
            preHPF[ch].reset();
            interHPF1[ch].reset();
            interHPF2[ch].reset();
            preEmphasis[ch].reset();
            lowShelf[ch].reset();
            midPeak[ch].reset();
            highShelf[ch].reset();
            presenceFilter[ch].reset();
            depthFilter[ch].reset();
            dcBlocker[ch].reset();
            cabLPF[ch].reset();
        }

        gainSmoothed.reset(baseSampleRate, 0.015);
        masterSmoothed.reset(baseSampleRate, 0.015);
        lastModel = -1;
    }

    void reset()
    {
        if (oversampler != nullptr)
            oversampler->reset();
    }

    void process(juce::AudioBuffer<float>& buffer, const Params& p)
    {
        if (p.bypass)
            return;

        const int chCount = juce::jmin(2, buffer.getNumChannels());
        const int numSamples = buffer.getNumSamples();
        if (chCount == 0 || numSamples == 0)
            return;

        updateVoicingAndEQ(p);

        gainSmoothed.setTargetValue(p.gain / 10.0f);
        masterSmoothed.setTargetValue(p.master / 10.0f);

        juce::dsp::AudioBlock<float> inputBlock(buffer);
        auto osBlock = oversampler->processSamplesUp(inputBlock);
        const size_t osSamples = osBlock.getNumSamples();

        const Voicing v = getVoicingForModel(p.model, p.switch1, p.switch2);

        for (int ch = 0; ch < chCount; ++ch)
        {
            float* data = osBlock.getChannelPointer((size_t)ch);

            for (size_t i = 0; i < osSamples; ++i)
            {
                // Avanzamos suavizado cada 2 muestras OS
                if ((i & 1) == 0)
                {
                    currentGainNorm = gainSmoothed.getNextValue();
                    currentMasterNorm = masterSmoothed.getNextValue();
                }

                float x = data[i];

                // 1. Entrada y realce previo caracteristico del circuito
                x = preHPF[ch].processSample(x);
                x = preEmphasis[ch].processSample(x);

                // 2. Primera etapa de triodo (calidez y compresion inicial)
                const float g1 = v.stage1Drive * (0.35f + 1.65f * std::pow(currentGainNorm, 1.35f));
                x = asymmetricTubeStage(x * g1, v.asym1);
                x = interHPF1[ch].processSample(x);

                // 3. Segunda etapa de triodo (definicion armonica)
                const float g2 = v.stage2Drive * (0.30f + 1.85f * currentGainNorm);
                x = asymmetricTubeStage(x * g2, v.asym2);

                // 4. Tercera etapa para amplis High-Gain (SLO, VH4, 5150, Archon, BE-100)
                if (v.numStages >= 3)
                {
                    x = interHPF2[ch].processSample(x);
                    const float g3 = v.stage3Drive * (0.25f + 1.75f * currentGainNorm);
                    x = asymmetricTubeStage(x * g3, v.asym3);
                }

                // 5. Tone Stack (Bass, Mid, Treble)
                x = lowShelf[ch].processSample(x);
                x = midPeak[ch].processSample(x);
                x = highShelf[ch].processSample(x);

                // 6. Etapa de potencia (Master + Presence + Depth + Sag)
                const float pwrDrive = v.powerDrive * (0.4f + 1.4f * currentMasterNorm);
                x = powerAmpSaturation(x * pwrDrive, v.powerComp);
                x = depthFilter[ch].processSample(x);
                x = presenceFilter[ch].processSample(x);

                // 7. Limpieza DC y suavizado ultrasonico suave
                x = dcBlocker[ch].processSample(x);
                x = cabLPF[ch].processSample(x);

                data[i] = x * v.outputTrim * (0.35f + 0.95f * currentMasterNorm);
            }
        }

        oversampler->processSamplesDown(inputBlock);
    }

private:
    struct Voicing
    {
        float preHpfHz = 65.0f;
        float preShelfHz = 1200.0f;
        float preShelfDb = 2.0f;

        int numStages = 2;
        float stage1Drive = 2.0f;
        float stage2Drive = 2.0f;
        float stage3Drive = 1.8f;
        float asym1 = 0.12f;
        float asym2 = -0.15f;
        float asym3 = 0.18f;

        float interHpf1Hz = 90.0f;
        float interHpf2Hz = 120.0f;

        float bassHz = 110.0f;
        float midHz = 650.0f;
        float midQ = 0.9f;
        float trebleHz = 2800.0f;
        float midScoopBaseDb = 0.0f;

        float powerDrive = 1.4f;
        float powerComp = 0.25f;
        float outputTrim = 0.55f;
    };

    static Voicing getVoicingForModel(int model, bool sw1, bool sw2)
    {
        Voicing v;
        switch (model)
        {
            case FenderTwin: // Limpio cristalino americano, techo alto, graves profundos
                v.preHpfHz = 42.0f;
                v.preShelfHz = 3200.0f;
                v.preShelfDb = sw1 ? 4.5f : 1.0f; // Switch 1 = Bright
                v.numStages = 2;
                v.stage1Drive = 1.35f;
                v.stage2Drive = sw2 ? 1.85f : 1.25f; // Switch 2 = Fat
                v.asym1 = 0.06f; v.asym2 = -0.06f;
                v.interHpf1Hz = 50.0f;
                v.bassHz = 95.0f; v.midHz = 520.0f; v.midQ = 0.8f; v.trebleHz = 3400.0f;
                v.midScoopBaseDb = -3.0f;
                v.powerDrive = 1.15f; v.powerComp = 0.15f; v.outputTrim = 0.72f;
                break;

            case VoxAC30: // Chime britanico EL84, medios ricos, control Top Cut
                v.preHpfHz = 65.0f;
                v.preShelfHz = 2200.0f;
                v.preShelfDb = 3.5f;
                v.numStages = 2;
                v.stage1Drive = 1.85f;
                v.stage2Drive = sw2 ? 2.65f : 2.05f; // Switch 2 = Hot/Boost
                v.asym1 = 0.14f; v.asym2 = -0.10f;
                v.interHpf1Hz = 85.0f;
                v.bassHz = 115.0f; v.midHz = 950.0f; v.midQ = 1.0f; v.trebleHz = 3100.0f;
                v.midScoopBaseDb = 1.5f;
                v.powerDrive = 1.55f; v.powerComp = 0.35f; v.outputTrim = 0.60f;
                break;

            case MesaLoneStar: // Crunch boutique cremoso (Cory Wong / Incubus)
                v.preHpfHz = 55.0f;
                v.preShelfHz = 1800.0f;
                v.preShelfDb = sw1 ? 3.5f : 1.5f; // Switch 1 = Bright
                v.numStages = 3;
                v.stage1Drive = 1.9f;
                v.stage2Drive = 2.1f;
                v.stage3Drive = sw2 ? 2.4f : 1.55f; // Switch 2 = Thick/Drive
                v.asym1 = 0.12f; v.asym2 = -0.14f; v.asym3 = 0.10f;
                v.interHpf1Hz = 75.0f; v.interHpf2Hz = 95.0f;
                v.bassHz = 105.0f; v.midHz = 720.0f; v.midQ = 0.85f; v.trebleHz = 2700.0f;
                v.midScoopBaseDb = 0.5f;
                v.powerDrive = 1.45f; v.powerComp = 0.30f; v.outputTrim = 0.56f;
                break;

            case FriedmanBE100: // Hot-rodded British Plexi/JCM800 con punch y cuerpo
                v.preHpfHz = sw1 ? 115.0f : 78.0f; // Switch 1 = Tight
                v.preShelfHz = 1500.0f;
                v.preShelfDb = 3.2f;
                v.numStages = 3;
                v.stage1Drive = 2.5f;
                v.stage2Drive = 2.9f;
                v.stage3Drive = sw2 ? 3.2f : 2.35f; // Switch 2 = HBE / Sat
                v.asym1 = 0.16f; v.asym2 = -0.18f; v.asym3 = 0.14f;
                v.interHpf1Hz = 105.0f; v.interHpf2Hz = 130.0f;
                v.bassHz = 110.0f; v.midHz = 780.0f; v.midQ = 0.95f; v.trebleHz = 2600.0f;
                v.midScoopBaseDb = 1.2f;
                v.powerDrive = 1.65f; v.powerComp = 0.32f; v.outputTrim = 0.48f;
                break;

            case SoldanoSLO100: // Lead liquido, armonicos ricos, ataque definido
                v.preHpfHz = sw1 ? 120.0f : 85.0f; // Switch 1 = Bright/Tight
                v.preShelfHz = 1650.0f;
                v.preShelfDb = 3.8f;
                v.numStages = 3;
                v.stage1Drive = 2.8f;
                v.stage2Drive = 3.3f;
                v.stage3Drive = sw2 ? 3.6f : 2.85f; // Switch 2 = Overdrive+
                v.asym1 = 0.18f; v.asym2 = -0.22f; v.asym3 = 0.20f;
                v.interHpf1Hz = 120.0f; v.interHpf2Hz = 150.0f;
                v.bassHz = 100.0f; v.midHz = 820.0f; v.midQ = 0.9f; v.trebleHz = 2900.0f;
                v.midScoopBaseDb = 0.8f;
                v.powerDrive = 1.60f; v.powerComp = 0.28f; v.outputTrim = 0.45f;
                break;

            case DiezelVH4: // Precision alemana, graves ultra-apretados, medios agresivos
                v.preHpfHz = sw1 ? 135.0f : 95.0f; // Switch 1 = Deep/Tight
                v.preShelfHz = 1400.0f;
                v.preShelfDb = 3.5f;
                v.numStages = 3;
                v.stage1Drive = 3.0f;
                v.stage2Drive = 3.6f;
                v.stage3Drive = sw2 ? 4.0f : 3.2f; // Switch 2 = Ch4 Boost
                v.asym1 = 0.14f; v.asym2 = -0.16f; v.asym3 = 0.15f;
                v.interHpf1Hz = 135.0f; v.interHpf2Hz = 165.0f;
                v.bassHz = 95.0f; v.midHz = 680.0f; v.midQ = 1.05f; v.trebleHz = 2750.0f;
                v.midScoopBaseDb = -0.5f;
                v.powerDrive = 1.70f; v.powerComp = 0.22f; v.outputTrim = 0.43f;
                break;

            case Peavey5150: // Crudo, agresivo, mordida de medios-agudos
                v.preHpfHz = sw1 ? 130.0f : 90.0f; // Switch 1 = Tight
                v.preShelfHz = 1750.0f;
                v.preShelfDb = 4.2f;
                v.numStages = 3;
                v.stage1Drive = 3.2f;
                v.stage2Drive = 3.8f;
                v.stage3Drive = sw2 ? 4.2f : 3.4f; // Switch 2 = Lead Boost
                v.asym1 = 0.22f; v.asym2 = -0.24f; v.asym3 = 0.20f;
                v.interHpf1Hz = 130.0f; v.interHpf2Hz = 170.0f;
                v.bassHz = 105.0f; v.midHz = 740.0f; v.midQ = 1.0f; v.trebleHz = 3000.0f;
                v.midScoopBaseDb = -1.0f;
                v.powerDrive = 1.75f; v.powerComp = 0.25f; v.outputTrim = 0.42f;
                break;

            case PRSArchon: // Moderno, articulado para djent y afinaciones graves
                v.preHpfHz = sw1 ? 145.0f : 105.0f; // Switch 1 = Bright/Tight
                v.preShelfHz = 1900.0f;
                v.preShelfDb = 4.0f;
                v.numStages = 3;
                v.stage1Drive = 2.9f;
                v.stage2Drive = 3.5f;
                v.stage3Drive = sw2 ? 3.9f : 3.1f; // Switch 2 = Gain Boost
                v.asym1 = 0.15f; v.asym2 = -0.17f; v.asym3 = 0.16f;
                v.interHpf1Hz = 140.0f; v.interHpf2Hz = 180.0f;
                v.bassHz = 95.0f; v.midHz = 840.0f; v.midQ = 0.95f; v.trebleHz = 3100.0f;
                v.midScoopBaseDb = 0.4f;
                v.powerDrive = 1.65f; v.powerComp = 0.22f; v.outputTrim = 0.44f;
                break;

            case AmpegSVT: // Bajo clasico 6550, subgraves intactos, Ultra Hi / Ultra Lo
            default:
                v.preHpfHz = 24.0f;
                v.preShelfHz = 2600.0f;
                v.preShelfDb = sw1 ? 5.5f : 0.5f; // Switch 1 = Ultra Hi
                v.numStages = 2;
                v.stage1Drive = 1.65f;
                v.stage2Drive = 1.95f;
                v.asym1 = 0.10f; v.asym2 = -0.12f;
                v.interHpf1Hz = 28.0f;
                v.bassHz = 55.0f; v.midHz = 450.0f; v.midQ = 0.9f; v.trebleHz = 2400.0f;
                v.midScoopBaseDb = sw2 ? -4.5f : 0.0f; // Switch 2 = Ultra Lo (realce sub + ligero scoop medio)
                v.powerDrive = 1.55f; v.powerComp = 0.32f; v.outputTrim = 0.65f;
                break;
        }
        return v;
    }

    static inline float asymmetricTubeStage(float x, float asym)
    {
        const float shifted = x + asym;
        const float shaped = std::tanh(shifted) - std::tanh(asym);
        return shaped;
    }

    static inline float powerAmpSaturation(float x, float compAmount)
    {
        // Saturacion suave tipo pentodo/tetrodo push-pull
        const float k = 1.0f + compAmount * 1.5f;
        return std::tanh(x * k) / std::tanh(k);
    }

    void updateVoicingAndEQ(const Params& p)
    {
        const Voicing v = getVoicingForModel(p.model, p.switch1, p.switch2);

        auto preHpfCoeffs   = juce::dsp::IIR::Coefficients<float>::makeHighPass(oversampledRate, v.preHpfHz, 0.707f);
        auto inter1Coeffs   = juce::dsp::IIR::Coefficients<float>::makeHighPass(oversampledRate, v.interHpf1Hz, 0.707f);
        auto inter2Coeffs   = juce::dsp::IIR::Coefficients<float>::makeHighPass(oversampledRate, v.interHpf2Hz, 0.707f);
        auto preEmphCoeffs  = juce::dsp::IIR::Coefficients<float>::makeHighShelf(oversampledRate, v.preShelfHz, 0.707f,
                                juce::Decibels::decibelsToGain(v.preShelfDb));

        float bassDb   = (p.bass - 5.0f) * 2.4f + ((p.model == AmpegSVT && p.switch2) ? 4.5f : 0.0f);
        float midDb    = (p.mid - 5.0f) * 2.2f + v.midScoopBaseDb;
        float trebleDb = (p.treble - 5.0f) * 2.4f;

        // En Vox AC30, Presence actua como Top Cut (recorte musical de agudos)
        float presDb   = (p.model == VoxAC30)
                         ? -(p.presence - 5.0f) * 2.0f
                         : (p.presence - 5.0f) * 2.2f;
        float depthDb  = (p.depth - 5.0f) * 2.2f;

        auto bassCoeffs  = juce::dsp::IIR::Coefficients<float>::makeLowShelf(oversampledRate, v.bassHz, 0.75f,
                                juce::Decibels::decibelsToGain(bassDb));
        auto midCoeffs   = juce::dsp::IIR::Coefficients<float>::makePeakFilter(oversampledRate, v.midHz, v.midQ,
                                juce::Decibels::decibelsToGain(midDb));
        auto trebCoeffs  = juce::dsp::IIR::Coefficients<float>::makeHighShelf(oversampledRate, v.trebleHz, 0.75f,
                                juce::Decibels::decibelsToGain(trebleDb));
        auto presCoeffs  = juce::dsp::IIR::Coefficients<float>::makeHighShelf(oversampledRate, 4200.0f, 0.707f,
                                juce::Decibels::decibelsToGain(presDb));
        auto depthCoeffs = juce::dsp::IIR::Coefficients<float>::makeLowShelf(oversampledRate, (p.model == AmpegSVT) ? 65.0f : 95.0f, 0.75f,
                                juce::Decibels::decibelsToGain(depthDb));
        auto dcCoeffs    = juce::dsp::IIR::Coefficients<float>::makeHighPass(oversampledRate, 15.0f, 0.707f);
        auto lpfCoeffs   = juce::dsp::IIR::Coefficients<float>::makeLowPass(oversampledRate, 11500.0f, 0.707f);

        for (int ch = 0; ch < 2; ++ch)
        {
            *preHPF[ch].coefficients         = *preHpfCoeffs;
            *interHPF1[ch].coefficients      = *inter1Coeffs;
            *interHPF2[ch].coefficients      = *inter2Coeffs;
            *preEmphasis[ch].coefficients    = *preEmphCoeffs;
            *lowShelf[ch].coefficients       = *bassCoeffs;
            *midPeak[ch].coefficients        = *midCoeffs;
            *highShelf[ch].coefficients      = *trebCoeffs;
            *presenceFilter[ch].coefficients = *presCoeffs;
            *depthFilter[ch].coefficients    = *depthCoeffs;
            *dcBlocker[ch].coefficients      = *dcCoeffs;
            *cabLPF[ch].coefficients         = *lpfCoeffs;
        }
    }

    double baseSampleRate = 44100.0;
    double oversampledRate = 88200.0;
    int numChannels = 2;
    int lastModel = -1;

    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;

    juce::dsp::IIR::Filter<float> preHPF[2], interHPF1[2], interHPF2[2], preEmphasis[2];
    juce::dsp::IIR::Filter<float> lowShelf[2], midPeak[2], highShelf[2];
    juce::dsp::IIR::Filter<float> presenceFilter[2], depthFilter[2];
    juce::dsp::IIR::Filter<float> dcBlocker[2], cabLPF[2];

    juce::SmoothedValue<float> gainSmoothed, masterSmoothed;
    float currentGainNorm = 0.55f;
    float currentMasterNorm = 0.55f;
};
