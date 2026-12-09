#include "PluginProcessor.h"
#include "PluginEditor.h"

RioaudioProcessor::RioaudioProcessor()
    : AudioProcessor(BusesProperties()
                     .withInput("Input", juce::AudioChannelSet::stereo(), true)
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMETERS", createParameterLayout())
{
    juce::PropertiesFile::Options opts;
    opts.applicationName = "Rioaudio";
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
                       .getChildFile("Rioaudio_IRs");
        irFolder.createDirectory();
    }

    rescanIRFolder();
}

void RioaudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = (juce::uint32)juce::jmax(64, samplesPerBlock);
    spec.numChannels = (juce::uint32)getTotalNumOutputChannels();

    preFxEngine.prepare(spec);
    ampEngine.prepare(spec);
    irLoader.prepare(spec);
}

void RioaudioProcessor::releaseResources()
{
    preFxEngine.reset();
    ampEngine.reset();
    irLoader.reset();
}

bool RioaudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
        && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    if (layouts.getMainInputChannelSet() != juce::AudioChannelSet::mono()
        && layouts.getMainInputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    return true;
}

void RioaudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const float inGainDb = apvts.getRawParameterValue(ParamIDs::inputGain)->load();
    buffer.applyGain(juce::Decibels::decibelsToGain(inGainDb));

    PreEffectsEngine::Params preParams;
    preParams.gateOn        = apvts.getRawParameterValue(ParamIDs::gateEnabled)->load() > 0.5f;
    preParams.gateThreshDb  = apvts.getRawParameterValue(ParamIDs::gateThreshold)->load();
    preParams.gateReleaseMs = apvts.getRawParameterValue(ParamIDs::gateRelease)->load();

    preParams.compOn        = apvts.getRawParameterValue(ParamIDs::compEnabled)->load() > 0.5f;
    preParams.compAmount    = apvts.getRawParameterValue(ParamIDs::compAmount)->load();
    preParams.compLevel     = apvts.getRawParameterValue(ParamIDs::compLevel)->load();
    preParams.compSnappy    = apvts.getRawParameterValue(ParamIDs::compSnappy)->load() > 0.5f;

    preParams.tsOn          = apvts.getRawParameterValue(ParamIDs::tsEnabled)->load() > 0.5f;
    preParams.tsDrive       = apvts.getRawParameterValue(ParamIDs::tsDrive)->load();
    preParams.tsTone        = apvts.getRawParameterValue(ParamIDs::tsTone)->load();
    preParams.tsLevel       = apvts.getRawParameterValue(ParamIDs::tsLevel)->load();

    preParams.precOn        = apvts.getRawParameterValue(ParamIDs::precEnabled)->load() > 0.5f;
    preParams.precDrive     = apvts.getRawParameterValue(ParamIDs::precDrive)->load();
    preParams.precBright    = apvts.getRawParameterValue(ParamIDs::precBright)->load();
    preParams.precVolume    = apvts.getRawParameterValue(ParamIDs::precVolume)->load();
    preParams.precAttack    = (int)apvts.getRawParameterValue(ParamIDs::precAttack)->load();

    preParams.klonOn        = apvts.getRawParameterValue(ParamIDs::klonEnabled)->load() > 0.5f;
    preParams.klonGain      = apvts.getRawParameterValue(ParamIDs::klonGain)->load();
    preParams.klonTreble    = apvts.getRawParameterValue(ParamIDs::klonTreble)->load();
    preParams.klonOutput    = apvts.getRawParameterValue(ParamIDs::klonOutput)->load();

    preFxEngine.process(buffer, preParams);

    const int osChoice = (int)apvts.getRawParameterValue(ParamIDs::oversampleMode)->load();
    const int osOrder  = juce::jlimit(1, 3, osChoice + 1);

    AmpEngine::Params ampParams;
    ampParams.bypass          = apvts.getRawParameterValue(ParamIDs::ampBypass)->load() > 0.5f;
    ampParams.oversampleOrder = osOrder;
    ampParams.model           = (int)apvts.getRawParameterValue(ParamIDs::ampModel)->load();
    ampParams.gain            = apvts.getRawParameterValue(ParamIDs::ampGain)->load();
    ampParams.bass            = apvts.getRawParameterValue(ParamIDs::ampBass)->load();
    ampParams.mid             = apvts.getRawParameterValue(ParamIDs::ampMid)->load();
    ampParams.treble          = apvts.getRawParameterValue(ParamIDs::ampTreble)->load();
    ampParams.presence        = apvts.getRawParameterValue(ParamIDs::ampPresence)->load();
    ampParams.depth           = apvts.getRawParameterValue(ParamIDs::ampDepth)->load();
    ampParams.master          = apvts.getRawParameterValue(ParamIDs::ampMaster)->load();
    ampParams.switch1         = apvts.getRawParameterValue(ParamIDs::ampSwitch1)->load() > 0.5f;
    ampParams.switch2         = apvts.getRawParameterValue(ParamIDs::ampSwitch2)->load() > 0.5f;
    ampParams.extra1          = apvts.getRawParameterValue(ParamIDs::ampExtra1)->load();
    ampParams.extra2          = apvts.getRawParameterValue(ParamIDs::ampExtra2)->load();

    ampEngine.process(buffer, ampParams);

    DualIRLoader::SlotParams irParamsA;
    irParamsA.enabled     = apvts.getRawParameterValue(ParamIDs::irAEnabled)->load() > 0.5f;
    irParamsA.solo        = apvts.getRawParameterValue(ParamIDs::irASolo)->load() > 0.5f;
    irParamsA.gainDb      = apvts.getRawParameterValue(ParamIDs::irALevel)->load();
    irParamsA.pan         = apvts.getRawParameterValue(ParamIDs::irAPan)->load();
    irParamsA.hpfHz       = apvts.getRawParameterValue(ParamIDs::irAHpf)->load();
    irParamsA.lpfHz       = apvts.getRawParameterValue(ParamIDs::irALpf)->load();
    irParamsA.alignMs     = apvts.getRawParameterValue(ParamIDs::irAAlignMs)->load();
    irParamsA.invertPhase = apvts.getRawParameterValue(ParamIDs::irAPhase)->load() > 0.5f;

    DualIRLoader::SlotParams irParamsB;
    irParamsB.enabled     = apvts.getRawParameterValue(ParamIDs::irBEnabled)->load() > 0.5f;
    irParamsB.solo        = apvts.getRawParameterValue(ParamIDs::irBSolo)->load() > 0.5f;
    irParamsB.gainDb      = apvts.getRawParameterValue(ParamIDs::irBLevel)->load();
    irParamsB.pan         = apvts.getRawParameterValue(ParamIDs::irBPan)->load();
    irParamsB.hpfHz       = apvts.getRawParameterValue(ParamIDs::irBHpf)->load();
    irParamsB.lpfHz       = apvts.getRawParameterValue(ParamIDs::irBLpf)->load();
    irParamsB.alignMs     = apvts.getRawParameterValue(ParamIDs::irBAlignMs)->load();
    irParamsB.invertPhase = apvts.getRawParameterValue(ParamIDs::irBPhase)->load() > 0.5f;

    irLoader.process(buffer, irParamsA, irParamsB);

    const float outGainDb = apvts.getRawParameterValue(ParamIDs::outputGain)->load();
    buffer.applyGain(juce::Decibels::decibelsToGain(outGainDb));
}

void RioaudioProcessor::setIRFolder(const juce::File& folder)
{
    if (folder.isDirectory())
    {
        irFolder = folder;
        appProperties->setValue("irFolder", irFolder.getFullPathName());
        appProperties->saveIfNeeded();
        rescanIRFolder();
    }
}

void RioaudioProcessor::rescanIRFolder()
{
    availableIRFiles.clear();
    if (irFolder.isDirectory())
    {
        availableIRFiles = irFolder.findChildFiles(juce::File::findFiles, true, "*.wav");
        availableIRFiles.sort();
    }
}

void RioaudioProcessor::loadIRSlotA(const juce::File& file) { irLoader.loadIR_A(file); }
void RioaudioProcessor::loadIRSlotB(const juce::File& file) { irLoader.loadIR_B(file); }

juce::String RioaudioProcessor::getCurrentIRNameA() const
{
    return irLoader.isLoadedA() ? irLoader.getCurrentFileA().getFileNameWithoutExtension() : "Sin IR (A)";
}

juce::String RioaudioProcessor::getCurrentIRNameB() const
{
    return irLoader.isLoadedB() ? irLoader.getCurrentFileB().getFileNameWithoutExtension() : "Sin IR (B)";
}

void RioaudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty("irPathA", irLoader.getCurrentFileA().getFullPathName(), nullptr);
    state.setProperty("irPathB", irLoader.getCurrentFileB().getFullPathName(), nullptr);
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void RioaudioProcessor::setStateInformation(const void* data, int sizeInBytes)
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

juce::AudioProcessorEditor* RioaudioProcessor::createEditor()
{
    return new RioaudioEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new RioaudioProcessor();
}
