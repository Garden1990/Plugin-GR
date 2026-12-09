#pragma once

#include <juce_core/juce_core.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <vector>

namespace rioaudio::ir
{
enum class IrOrigin
{
    FactoryEmbedded,
    UserFolder
};

struct IrEntry
{
    juce::String displayName;
    juce::String uniqueId;
    IrOrigin origin = IrOrigin::FactoryEmbedded;
    juce::File fileOnDisk;
    const void* embeddedData = nullptr;
    size_t embeddedDataSize = 0;
};

class RioIrCatalogManager
{
public:
    RioIrCatalogManager();

    void registerFactoryIr(const juce::String& name,
                           const juce::String& uniqueId,
                           const void* data,
                           size_t numBytes);

    void setUserFolder(const juce::File& folder, bool recursive = true);
    juce::File getUserFolder() const noexcept { return currentFolder; }
    void rescanUserFolder(bool recursive = true);

    const std::vector<IrEntry>& getAllEntries() const noexcept { return entries; }
    const IrEntry* findById(const juce::String& uniqueId) const noexcept;

    bool loadAudioBuffer(const IrEntry& entry,
                         juce::AudioFormatManager& formatManager,
                         juce::AudioBuffer<float>& destBuffer,
                         double& outSampleRate);

private:
    juce::File currentFolder;
    std::vector<IrEntry> factoryEntries;
    std::vector<IrEntry> entries;

    void rebuildCombinedList();
    void loadPersistedFolderPath();
    void savePersistedFolderPath(const juce::File& folder);
};
} // namespace rioaudio::ir
