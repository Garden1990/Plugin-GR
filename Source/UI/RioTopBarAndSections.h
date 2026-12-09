#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <functional>

namespace rioaudio::ui
{
enum class PluginSection
{
    PreFx = 0,
    Amps,
    CabIr,
    Eq9Band,
    PostFx,
    NumSections
};

class SectionNavButton : public juce::Button
{
public:
    SectionNavButton(PluginSection sec, const juce::String& labelText);

    void setActiveTab(bool active);
    void setSectionBypassed(bool bypassed);
    bool isSectionBypassed() const noexcept { return sectionBypassed; }

    std::function<void(PluginSection)> onSelectTab;
    std::function<void(PluginSection, bool newBypassedState)> onToggleBypass;

    void clicked() override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;
    void paintButton(juce::Graphics& g, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;

private:
    PluginSection section;
    bool activeTab = false;
    bool sectionBypassed = false;
};

class RioTopSectionBar : public juce::Component
{
public:
    RioTopSectionBar();

    void setCurrentSection(PluginSection sec);
    void setSectionBypassed(PluginSection sec, bool bypassed);

    std::function<void(PluginSection)> onSectionSelected;
    std::function<void(PluginSection, bool bypassed)> onSectionBypassToggled;

    void resized() override;

private:
    std::array<std::unique_ptr<SectionNavButton>, (size_t) PluginSection::NumSections> buttons;
};
} // namespace rioaudio::ui
