#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

class SuiteLookAndFeel : public juce::LookAndFeel_V4
{
public:
    std::function<void(const juce::String&)> onHoverDescription;

    SuiteLookAndFeel()
    {
        setColour(juce::ResizableWindow::backgroundColourId, juce::Colour(0xff101216));
        setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xff38bdf8));
        setColour(juce::Slider::rotarySliderOutlineColourId, juce::Colour(0xff272b33));
        setColour(juce::Slider::thumbColourId, juce::Colours::white);
        setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff1c1f26));
        setColour(juce::ComboBox::textColourId, juce::Colours::white);
        setColour(juce::ComboBox::outlineColourId, juce::Colour(0xff3b4252));
        setColour(juce::TextButton::buttonColourId, juce::Colour(0xff20242d));
        setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xff2563eb));
        setColour(juce::TextButton::textColourOffId, juce::Colour(0xffe2e8f0));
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

        // Sombra suave bajo el knob
        g.setColour(juce::Colours::black.withAlpha(0.45f));
        g.fillEllipse(cx - radius + 1.5f, cy - radius + 3.0f, radius * 2.0f, radius * 2.0f);

        // Arco de recorrido inactivo
        juce::Path trackArc;
        trackArc.addCentredArc(cx, cy, radius + 2.5f, radius + 2.5f, 0.0f,
                             rotaryStartAngle, rotaryEndAngle, true);
        g.setColour(juce::Colour(0xff2a2f3a));
        g.strokePath(trackArc, juce::PathStrokeType(2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Arco activo iluminado
        juce::Path valueArc;
        valueArc.addCentredArc(cx, cy, radius + 2.5f, radius + 2.5f, 0.0f,
                               rotaryStartAngle, toAngle, true);
        g.setColour(slider.findColour(juce::Slider::rotarySliderFillColourId));
        g.strokePath(valueArc, juce::PathStrokeType(2.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Cuerpo metalico / acabado moderno del knob
        auto accent = slider.findColour(juce::Slider::rotarySliderFillColourId);
        juce::ColourGradient bodyGrad(juce::Colour(0xff3d4352).interpolatedWith(accent, 0.14f), cx, cy - radius,
                                      juce::Colour(0xff15171c), cx, cy + radius, false);
        g.setGradientFill(bodyGrad);
        g.fillEllipse(cx - radius, cy - radius, radius * 2.0f, radius * 2.0f);

        // Bisel superior sutil
        g.setColour(juce::Colours::white.withAlpha(0.18f));
        g.drawEllipse(cx - radius + 1.0f, cy - radius + 1.0f, (radius - 1.0f) * 2.0f, (radius - 1.0f) * 2.0f, 1.2f);

        // Indicador de posicion
        juce::Path p;
        auto pointerLength = radius * 0.62f;
        auto pointerThickness = 2.6f;
        p.addRoundedRectangle(-pointerThickness * 0.5f, -radius + 4.0f, pointerThickness, pointerLength, 1.2f);
        p.applyTransform(juce::AffineTransform::rotation(toAngle).translated(cx, cy));
        g.setColour(juce::Colours::white);
        g.fillPath(p);
    }
};

class HoverHelpBinder : public juce::MouseListener
{
public:
    HoverHelpBinder(std::function<void(const juce::String&)> cb, const juce::String& text)
        : callback(std::move(cb)), description(text) {}

    void mouseEnter(const juce::MouseEvent&) override
    {
        if (callback)
            callback(description);
    }

    void mouseExit(const juce::MouseEvent&) override
    {
        if (callback)
            callback({});
    }

private:
    std::function<void(const juce::String&)> callback;
    juce::String description;
};
