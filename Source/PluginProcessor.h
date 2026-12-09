#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Parameters/ParameterLayout.h"
#include "DSP/PreEffectsEngine.h"
#include "DSP/DualIRLoader.h"
#include "DSP/AmpEngine.h"

class RioaudioProcessor : public juce::AudioProcessor
{
public:
    RioaudioProcessor();
    ~RioaudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Default"; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    void setIRFolder(const juce::File& folder);
    juce::File getIRFolder() const { return irFolder; }
    juce::Array<juce::File> getAvailableIRFiles() const { return availableIRFiles; }
    void rescanIRFolder();

    void loadIRSlotA(const juce::File& file);
    void loadIRSlotB(const juce::File& file);
    juce::String getCurrentIRNameA() const;
    juce::String getCurrentIRNameB() const;
    DualIRLoader::IRSlotInfo getIRSlotInfoA() const { return irLoader.getSlotInfoA(); }
    DualIRLoader::IRSlotInfo getIRSlotInfoB() const { return irLoader.getSlotInfoB(); }

    juce::AudioProcessorValueTreeState apvts;

private:
    PreEffectsEngine preFxEngine;
    AmpEngine ampEngine;
    DualIRLoader irLoader;
    juce::File irFolder;
    juce::Array<juce::File> availableIRFiles;
    std::unique_ptr<juce::PropertiesFile> appProperties;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RioaudioProcessor)
};
