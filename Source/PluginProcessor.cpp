#include "PluginProcessor.h"
#include "PluginEditor.h"

GardenAmpSuiteProcessor::GardenAmpSuiteProcessor()
    : AudioProcessor(BusesProperties()
                     .withInput("Input", juce::AudioChannelSet::stereo(), true)
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMETERS", createParameterLayout())
{
    juce::PropertiesFile::Options opts;
    opts.applicationName = "GardenAmpSuite";
    opts.filenameSuffix = ".settings";
    opts.osxLibrarySubFolder = "Application Support";
    appProperties = std::make_unique<juce::PropertiesFile>(opts);

    auto savedFolder = appProperties->getValue("irFolder");
    if (savedFolder.isNotEmpty() && juce::File(savedFolder).isDirectory())
    {
        irFolder = juce::File(savedFolder);
    }
    else
    {
        irFolder = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                       .getChildFile("GardenAmpSuite_IRs");
        irFolder.createDirectory();
    }

    rescanIRFolder();
}

void GardenAmpSuiteProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = (juce::uint32)samplesPerBlock;
    spec.numChannels = (juce::uint32)getTotalNumOutputChannels();

    irLoader.prepare(spec);
}

void GardenAmpSuiteProcessor::releaseResources()
{
    irLoader.reset();
}

bool GardenAmpSuiteProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
        && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    if (layouts.getMainInputChannelSet() != juce::AudioChannelSet::mono()
        && layouts.getMainInputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    return true;
}

void GardenAmpSuiteProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const float inGainDb = apvts.getRawParameterValue(ParamIDs::inputGain)->load();
    buffer.applyGain(juce::Decibels::decibelsToGain(inGainDb));

    const bool onA   = apvts.getRawParameterValue(ParamIDs::irAEnabled)->load() > 0.5f;
    const float lvlA = apvts.getRawParameterValue(ParamIDs::irALevel)->load();
    const float panA = apvts.getRawParameterValue(ParamIDs::irAPan)->load();
    const bool invA  = apvts.getRawParameterValue(ParamIDs::irAPhase)->load() > 0.5f;

    const bool onB   = apvts.getRawParameterValue(ParamIDs::irBEnabled)->load() > 0.5f;
    const float lvlB = apvts.getRawParameterValue(ParamIDs::irBLevel)->load();
    const float panB = apvts.getRawParameterValue(ParamIDs::irBPan)->load();
    const bool invB  = apvts.getRawParameterValue(ParamIDs::irBPhase)->load() > 0.5f;

    irLoader.process(buffer, onA, lvlA, panA, invA, onB, lvlB, panB, invB);

    const float outGainDb = apvts.getRawParameterValue(ParamIDs::outputGain)->load();
    buffer.applyGain(juce::Decibels::decibelsToGain(outGainDb));
}

void GardenAmpSuiteProcessor::setIRFolder(const juce::File& folder)
{
    if (folder.isDirectory())
    {
        irFolder = folder;
        appProperties->setValue("irFolder", irFolder.getFullPathName());
        appProperties->saveIfNeeded();
        rescanIRFolder();
    }
}

void GardenAmpSuiteProcessor::rescanIRFolder()
{
    availableIRFiles.clear();
    if (irFolder.isDirectory())
    {
        availableIRFiles = irFolder.findChildFiles(juce::File::findFiles, true, "*.wav");
        availableIRFiles.sort();
    }
}

void GardenAmpSuiteProcessor::loadIRSlotA(const juce::File& file) { irLoader.loadIR_A(file); }
void GardenAmpSuiteProcessor::loadIRSlotB(const juce::File& file) { irLoader.loadIR_B(file); }

juce::String GardenAmpSuiteProcessor::getCurrentIRNameA() const
{
    return irLoader.isLoadedA() ? irLoader.getCurrentFileA().getFileNameWithoutExtension() : "Sin IR (A)";
}

juce::String GardenAmpSuiteProcessor::getCurrentIRNameB() const
{
    return irLoader.isLoadedB() ? irLoader.getCurrentFileB().getFileNameWithoutExtension() : "Sin IR (B)";
}

void GardenAmpSuiteProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty("irPathA", irLoader.getCurrentFileA().getFullPathName(), nullptr);
    state.setProperty("irPathB", irLoader.getCurrentFileB().getFullPathName(), nullptr);
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void GardenAmpSuiteProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
    if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType()))
    {
        auto tree = juce::ValueTree::fromXml(*xmlState);
        apvts.replaceState(tree);

        juce::File fileA(tree.getProperty("irPathA").toString());
        juce::File fileB(tree.getProperty("irPathB").toString());
        if (fileA.existsAsFile()) loadIRSlotA(fileA);
        if (fileB.existsAsFile()) loadIRSlotB(fileB);
    }
}

juce::AudioProcessorEditor* GardenAmpSuiteProcessor::createEditor()
{
    return new GardenAmpSuiteEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new GardenAmpSuiteProcessor();
}
