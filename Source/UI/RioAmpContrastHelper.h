#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>

namespace rioaudio::ui
{
inline float computeRelativeLuminance(juce::Colour c) noexcept
{
    auto lin = [](float channel) -> float
    {
        return (channel <= 0.03928f)
            ? (channel / 12.92f)
            : std::pow((channel + 0.055f) / 1.055f, 2.4f);
    };

    const float r = lin(c.getFloatRed());
    const float g = lin(c.getFloatGreen());
    const float b = lin(c.getFloatBlue());
    return 0.2126f * r + 0.7152f * g + 0.0722f * b;
}

inline juce::Colour getContrastingTextColour(juce::Colour panelBackground,
                                             juce::Colour lightText = juce::Colour(0xfff8fafc),
                                             juce::Colour darkText  = juce::Colour(0xff101520)) noexcept
{
    return (computeRelativeLuminance(panelBackground) > 0.34f) ? darkText : lightText;
}

inline juce::Colour getContrastingMutedTextColour(juce::Colour panelBackground) noexcept
{
    const bool isLight = computeRelativeLuminance(panelBackground) > 0.34f;
    return isLight ? juce::Colour(0xb8101520) : juce::Colour(0xc8e2e8f0);
}
} // namespace rioaudio::ui
