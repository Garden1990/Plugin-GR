#include "RioModernLookAndFeel.h"
#include "../DSP/RioExactZeroInitHelper.h"
#include <cmath>

namespace rioaudio::ui
{
RioModernLookAndFeel::RioModernLookAndFeel(const ModernPalette& p)
    : palette(p)
{
    setColour(juce::ResizableWindow::backgroundColourId, palette.canvasBg);
    setColour(juce::Label::textColourId, palette.textPrimary);
    setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    setColour(juce::Label::outlineColourId, juce::Colours::transparentBlack);
    setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour(juce::Slider::textBoxTextColourId, palette.textPrimary);
}

void RioModernLookAndFeel::setStatusCallback(std::function<void(const juce::String&)> cb)
{
    onStatusMessage = std::move(cb);
}

void RioModernLookAndFeel::configureKnobForCleanLook(juce::Slider& slider,
                                                     bool alwaysShowValue,
                                                     const juce::String& unitSuffix,
                                                     const juce::String& description)
{
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    slider.getProperties().set("alwaysShowValue", alwaysShowValue);
    slider.getProperties().set("unitSuffix", unitSuffix);
    slider.getProperties().set("description", description);
}

void RioModernLookAndFeel::drawRotarySlider(juce::Graphics& g,
                                              int x, int y, int width, int height,
                                              float sliderPosProportional,
                                              float rotaryStartAngle,
                                              float rotaryEndAngle,
                                              juce::Slider& slider)
{
    const bool isInteracting = slider.isMouseOverOrDragging();
    const bool alwaysShow = static_cast<bool>(slider.getProperties().getWithDefault("alwaysShowValue", false));
    const bool showValueNow = isInteracting || alwaysShow;

    const int bottomReserve = showValueNow ? 18 : 4;
    const float diameter = juce::jmin((float) width - 8.0f, (float) height - (float) bottomReserve - 4.0f);
    const float radius = juce::jmax(10.0f, diameter * 0.5f);
    const float cx = (float) x + (float) width * 0.5f;
    const float cy = (float) y + radius + 2.0f;

    const float angle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);
    const float thickness = juce::jmax(2.5f, radius * 0.14f);

    juce::Path bgArc;
    bgArc.addCentredArc(cx, cy, radius - thickness * 0.5f, radius - thickness * 0.5f,
                        0.0f, rotaryStartAngle, rotaryEndAngle, true);
    g.setColour(juce::Colour(0x24ffffff));
    g.strokePath(bgArc, juce::PathStrokeType(thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path valArc;
    valArc.addCentredArc(cx, cy, radius - thickness * 0.5f, radius - thickness * 0.5f,
                         0.0f, rotaryStartAngle, angle, true);
    g.setColour(isInteracting ? palette.accentPrimary.brighter(0.25f) : palette.accentPrimary);
    g.strokePath(valArc, juce::PathStrokeType(thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float knobRadius = radius - thickness - 2.0f;
    if (knobRadius > 4.0f)
    {
        juce::ColourGradient grad(palette.surfaceElevated.brighter(0.18f), cx - knobRadius * 0.4f, cy - knobRadius * 0.4f,
                              palette.surfaceCard.darker(0.25f), cx + knobRadius * 0.5f, cy + knobRadius * 0.5f, false);
        g.setGradientFill(grad);
        g.fillEllipse(cx - knobRadius, cy - knobRadius, knobRadius * 2.0f, knobRadius * 2.0f);

        g.setColour(palette.borderSubtle);
        g.drawEllipse(cx - knobRadius, cy - knobRadius, knobRadius * 2.0f, knobRadius * 2.0f, 1.0f);

        juce::Path pointer;
        pointer.addRoundedRectangle(-1.4f, -knobRadius + 3.0f, 2.8f, knobRadius * 0.48f, 1.4f);
        pointer.applyTransform(juce::AffineTransform::rotation(angle).translated(cx, cy));
        g.setColour(palette.textPrimary);
        g.fillPath(pointer);
    }

    if (showValueNow)
    {
        const float cleanVal = rioaudio::dsp::roundToOneDecimalClean((float) slider.getValue());
        const juce::String suffix = slider.getProperties().getWithDefault("unitSuffix", "").toString();
        juce::String text = juce::String(cleanVal, 1);
        if (suffix.isNotEmpty())
            text << " " << suffix;

        g.setColour(palette.textPrimary);
        g.setFont(juce::Font(11.5f, juce::Font::bold));
        g.drawFittedText(text, x, (int) std::round(cy + radius + 1.0f), width, 16, juce::Justification::centred, 1);

        if (isInteracting && onStatusMessage)
        {
            const juce::String desc = slider.getProperties().getWithDefault("description", slider.getName()).toString();
            onStatusMessage(desc + ": " + text);
        }
    }
}

void RioModernLookAndFeel::drawLinearSlider(juce::Graphics& g,
                                             int x, int y, int width, int height,
                                             float sliderPos,
                                             float minSliderPos,
                                             float maxSliderPos,
                                             const juce::Slider::SliderStyle style,
                                             juce::Slider& slider)
{
    juce::ignoreUnused(minSliderPos, maxSliderPos, style);
    const bool isVertical = (height > width);
    const bool isInteracting = slider.isMouseOverOrDragging();

    if (isVertical)
    {
        const float trackW = 4.0f;
        const float trackX = (float) x + ((float) width - trackW) * 0.5f;
        g.setColour(juce::Colour(0x28ffffff));
        g.fillRoundedRectangle(trackX, (float) y + 8.0f, trackW, (float) height - 16.0f, 2.0f);

        const float clampedPos = juce::jlimit((float) y + 8.0f, (float) y + (float) height - 8.0f, sliderPos);
        const float zeroY = (float) y + (float) height * 0.5f;
        const float topFill = juce::jmin(clampedPos, zeroY);
        const float hFill = std::abs(clampedPos - zeroY);

        g.setColour(palette.accentPrimary);
        g.fillRoundedRectangle(trackX, topFill, trackW, juce::jmax(2.0f, hFill), 2.0f);

        const float thumbW = juce::jmin((float) width - 6.0f, 22.0f);
        const float thumbH = 10.0f;
        g.setColour(isInteracting ? palette.textPrimary : palette.surfaceElevated.brighter(0.3f));
        g.fillRoundedRectangle((float) x + ((float) width - thumbW) * 0.5f, clampedPos - thumbH * 0.5f, thumbW, thumbH, 3.0f);

        if (isInteracting && onStatusMessage)
        {
            const float cleanVal = rioaudio::dsp::roundToOneDecimalClean((float) slider.getValue());
            onStatusMessage(slider.getName() + ": " + juce::String(cleanVal, 1) + " dB");
        }
    }
    else
    {
        LookAndFeel_V4::drawLinearSlider(g, x, y, width, height, sliderPos, minSliderPos, maxSliderPos, style, slider);
    }
}

void RioModernLookAndFeel::drawLabel(juce::Graphics& g, juce::Label& label)
{
    g.setColour(label.findColour(juce::Label::textColourId));
    g.setFont(label.getFont());
    g.drawFittedText(label.getText(), label.getLocalBounds(), label.getJustificationType(),
                     label.getMinimumHorizontalScale() < 1.0f ? 2 : 1);
}
} // namespace rioaudio::ui
