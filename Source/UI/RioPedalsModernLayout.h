#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <vector>

namespace rioaudio::ui
{
struct PedalCardConfig
{
    juce::String modernTitle;
    juce::String subtitle;
    juce::Colour accentColour;
    juce::Colour bodyTopColour;
    juce::Colour bodyBottomColour;
    bool hasHorizonModeSelector = false;
    int knobCount = 2;
};

class ModernPedalCard : public juce::Component
{
public:
    explicit ModernPedalCard(const PedalCardConfig& config);

    void setKnobs(const std::vector<juce::Slider*>& sliders, const juce::StringArray& labels);
    juce::ComboBox& getHorizonModeCombo() noexcept { return horizonModeCombo; }
    juce::ToggleButton& getBypassButton() noexcept { return bypassToggle; }

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    PedalCardConfig cfg;
    std::vector<juce::Slider*> knobs;
    juce::StringArray knobLabels;
    juce::ComboBox horizonModeCombo;
    juce::ToggleButton bypassToggle { "ON" };
};
} // namespace rioaudio::ui
