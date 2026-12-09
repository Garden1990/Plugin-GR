#include "RioIrCatalogManager.h"

namespace rioaudio::ir
{
RioIrCatalogManager::RioIrCatalogManager()
{
    loadPersistedFolderPath();
    rebuildCombinedList();
}

void RioIrCatalogManager::registerFactoryIr(const juce::String& name,
                                             const juce::String& uniqueId,
                                             const void* data,
                                             size_t numBytes)
{
    if (data == nullptr || numBytes == 0)
        return;

    IrEntry item;
    item.displayName = "[Serie] " + name;
    item.uniqueId = uniqueId;
    item.origin = IrOrigin::FactoryEmbedded;
    item.embeddedData = data;
    item.embeddedDataSize = numBytes;

    factoryEntries.push_back(std::move(item));
    rebuildCombinedList();
}

void RioIrCatalogManager::setUserFolder(const juce::File& folder, bool recursive)
{
    currentFolder = folder;
    savePersistedFolderPath(folder);
    rescanUserFolder(recursive);
}

void RioIrCatalogManager::rescanUserFolder(bool recursive)
{
    rebuildCombinedList();

    if (!currentFolder.exists() || !currentFolder.isDirectory())
        return;

    juce::Array<juce::File> wavFiles;
    currentFolder.findChildFiles(wavFiles, juce::File::findFiles, recursive, "*.wav;*.WAV");
    wavFiles.sort();

    for (const auto& f : wavFiles)
    {
        IrEntry item;
        const juce::String rel = f.getRelativePathFrom(currentFolder).replaceCharacter('\\', '/');
        item.displayName = rel.isNotEmpty() ? rel : f.getFileNameWithoutExtension();
        item.uniqueId = "user:" + f.getFullPathName();
        item.origin = IrOrigin::UserFolder;
        item.fileOnDisk = f;
        entries.push_back(std::move(item));
    }
}

const IrEntry* RioIrCatalogManager::findById(const juce::String& uniqueId) const noexcept
{
    for (const auto& e : entries)
    {
        if (e.uniqueId == uniqueId)
            return &e;
    }
    return nullptr;
}

bool RioIrCatalogManager::loadAudioBuffer(const IrEntry& entry,
                                          juce::AudioFormatManager& formatManager,
                                          juce::AudioBuffer<float>& destBuffer,
                                          double& outSampleRate)
{
    std::unique_ptr<juce::AudioFormatReader> reader;

    if (entry.origin == IrOrigin::FactoryEmbedded)
    {
        if (entry.embeddedData == nullptr || entry.embeddedDataSize == 0)
            return false;
        auto memStream = std::make_unique<juce::MemoryInputStream>(entry.embeddedData, entry.embeddedDataSize, false);
        reader.reset(formatManager.createReaderFor(std::move(memStream)));
    }
    else
    {
        if (!entry.fileOnDisk.existsAsFile())
            return false;
        reader.reset(formatManager.createReaderFor(entry.fileOnDisk));
    }

    if (reader == nullptr)
        return false;

    const int numChannels = juce::jmax(1, (int) reader->numChannels);
    const int numSamples = (int) reader->lengthInSamples;
    if (numSamples <= 0)
        return false;

    outSampleRate = reader->sampleRate;
    destBuffer.setSize(numChannels, numSamples);
    reader->read(&destBuffer, 0, numSamples, 0, true, true);
    return true;
}

void RioIrCatalogManager::rebuildCombinedList()
{
    entries.clear();
    entries.insert(entries.end(), factoryEntries.begin(), factoryEntries.end());
}

void RioIrCatalogManager::loadPersistedFolderPath()
{
    juce::PropertiesFile::Options opts;
    opts.applicationName = "RioAudioGuitarSuite";
    opts.filenameSuffix = "settings";
    opts.osxLibrarySubFolder = "Application Support";

    juce::PropertiesFile props(opts);
    const juce::String savedPath = props.getValue("irCustomFolder", "");
    if (savedPath.isNotEmpty())
        currentFolder = juce::File(savedPath);
}

void RioIrCatalogManager::savePersistedFolderPath(const juce::File& folder)
{
    juce::PropertiesFile::Options opts;
    opts.applicationName = "RioAudioGuitarSuite";
    opts.filenameSuffix = "settings";
    opts.osxLibrarySubFolder = "Application Support";

    juce::PropertiesFile props(opts);
    props.setValue("irCustomFolder", folder.getFullPathName());
    props.saveIfNeeded();
}
} // namespace rioaudio::ir
