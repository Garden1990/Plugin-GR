#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

class SuiteLookAndFeel : public juce::LookAndFeel_V4
{
public:
    SuiteLookAndFeel()
    {
        setColour(juce::ResizableWindow::backgroundColourId, juce::Colour(0xff121316));
        setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xff4da6ff));
        setColour(juce::Slider::rotarySliderOutlineColourId, juce::Colour(0xff2c2f36));
        setColour(juce::Slider::thumbColourId, juce::Colours::white);
        setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff1f2127));
        setColour(juce::ComboBox::textColourId, juce::Colours::white);
        setColour(juce::ComboBox::outlineColourId, juce::Colour(0xff383c47));
        setColour(juce::TextButton::buttonColourId, juce::Colour(0xff23262e));
        setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xff3b82f6));
        setColour(juce::TextButton::textColourOffId, juce::Colours::lightgrey);
        setColour(juce::TextButton::textColourOnId, juce::Colours::white);
    }

    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                          juce::Slider& slider) override
    {
        auto bounds = juce::Rectangle<int>(x, y, width, height).toFloat().reduced(4.0f);
        auto radius = juce::jmin(bounds.getWidth(), bounds.getHeight()) / 2.0f;
        auto toAngle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);
        auto cx = bounds.getCentreX();
        auto cy = bounds.getCentreY();

        auto knobBodyTop = slider.findColour(juce::Slider::thumbColourId).darker(0.65f);
        auto knobBodyBot = slider.findColour(juce::Slider::thumbColourId).darker(0.85f);

        juce::ColourGradient bodyGrad(knobBodyTop, cx, cy - radius,
                                      knobBodyBot, cx, cy + radius, false);
        g.setGradientFill(bodyGrad);
        g.fillEllipse(cx - radius, cy - radius, radius * 2.0f, radius * 2.0f);

        g.setColour(juce::Colour(0xff5a606e));
        g.drawEllipse(cx - radius, cy - radius, radius * 2.0f, radius * 2.0f, 1.5f);

        juce::Path valueArc;
        valueArc.addCentredArc(cx, cy, radius + 2.0f, radius + 2.0f, 0.0f,
                               rotaryStartAngle, toAngle, true);
        g.setColour(slider.findColour(juce::Slider::rotarySliderFillColourId));
        g.strokePath(valueArc, juce::PathStrokeType(2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        juce::Path p;
        auto pointerLength = radius * 0.65f;
        auto pointerThickness = 2.5f;
        p.addRectangle(-pointerThickness * 0.5f, -radius + 3.0f, pointerThickness, pointerLength);
        p.applyTransform(juce::AffineTransform::rotation(toAngle).translated(cx, cy));
        g.setColour(juce::Colours::white);
        g.fillPath(p);
    }
};
