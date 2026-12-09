#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

namespace rioaudio::ui
{
struct ModernPalette
{
    juce::Colour canvasBg       { 0xff0d111a };
    juce::Colour surfaceCard    { 0xff151c2b };
    juce::Colour surfaceElevated{ 0xff1d273b };
    juce::Colour borderSubtle   { 0x28ffffff };
    juce::Colour accentPrimary  { 0xff29a3ff };
    juce::Colour accentSecondary{ 0xff9b6bff };
    juce::Colour textPrimary    { 0xfff3f6fc };
    juce::Colour textMuted      { 0xff9aa6bd };
};

class RioModernLookAndFeel : public juce::LookAndFeel_V4
{
public:
    explicit RioModernLookAndFeel(const ModernPalette& palette = {});

    void setStatusCallback(std::function<void(const juce::String&)> cb);

    void drawRotarySlider(juce::Graphics& g,
                          int x, int y, int width, int height,
                          float sliderPosProportional,
                          float rotaryStartAngle,
                          float rotaryEndAngle,
                          juce::Slider& slider) override;

    void drawLinearSlider(juce::Graphics& g,
                          int x, int y, int width, int height,
                          float sliderPos,
                          float minSliderPos,
                          float maxSliderPos,
                          const juce::Slider::SliderStyle style,
                          juce::Slider& slider) override;

    void drawLabel(juce::Graphics& g, juce::Label& label) override;

    static void configureKnobForCleanLook(juce::Slider& slider,
                                          bool alwaysShowValue = false,
                                          const juce::String& unitSuffix = {},
                                          const juce::String& description = {});

private:
    ModernPalette palette;
    std::function<void(const juce::String&)> onStatusMessage;
};
} // namespace rioaudio::ui
