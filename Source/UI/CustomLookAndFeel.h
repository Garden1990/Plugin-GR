#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <cmath>

class SuiteLookAndFeel : public juce::LookAndFeel_V4
{
public:
    std::function<void(const juce::String&)> onHoverDescription;

    SuiteLookAndFeel()
    {
        setColour(juce::ResizableWindow::backgroundColourId, juce::Colour(0xff6d5dfc));
        setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xff38bdf8));
        setColour(juce::Slider::rotarySliderOutlineColourId, juce::Colour(0xff272b33));
        setColour(juce::Slider::thumbColourId, juce::Colours::white);
        setColour(juce::Slider::textBoxTextColourId, juce::Colours::white);
        setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff10141f).withAlpha(0.94f));
        setColour(juce::ComboBox::textColourId, juce::Colours::white);
        setColour(juce::ComboBox::outlineColourId, juce::Colour(0xff7dd3fc).withAlpha(0.45f));
        setColour(juce::TextButton::buttonColourId, juce::Colour(0xff141926).withAlpha(0.92f));
        setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xff0284c7));
        setColour(juce::TextButton::textColourOffId, juce::Colour(0xffe2e8f0));
        setColour(juce::TextButton::textColourOnId, juce::Colours::white);
    }

    static void drawPluginBackground(juce::Graphics& g, juce::Rectangle<int> bounds)
    {
        auto b = bounds.toFloat();

        // Degradado luminoso lila/violeta arriba -> azul lavanda -> azul cielo vivo abajo (estilo v0.4.1)
        juce::Colour topLilac(0xff6f4ef2);
        juce::Colour midVioletBlue(0xff5b7cf7);
        juce::Colour botSkyBlue(0xff38bdf8);

        juce::ColourGradient grad(topLilac, b.getCentreX(), b.getY(),
                                  botSkyBlue, b.getCentreX(), b.getBottom(), false);
        grad.addColour(0.48, midVioletBlue);
        g.setGradientFill(grad);
        g.fillRect(b);

        // Brillo superior sutil de estudio moderno
        juce::ColourGradient topGlow(juce::Colours::white.withAlpha(0.14f), b.getCentreX(), b.getY(),
                                     juce::Colours::transparentBlack, b.getCentreX(), b.getY() + b.getHeight() * 0.36f, false);
        g.setGradientFill(topGlow);
        g.fillRect(b);

        // Trama geometrica sutil sobre el degradado claro
        g.saveState();
        const float cell = juce::jmax(54.0f, b.getWidth() / 13.0f);
        g.setColour(juce::Colours::white.withAlpha(0.085f));
        for (float gx = b.getX(); gx <= b.getRight() + cell; gx += cell)
        {
            for (float gy = b.getY(); gy <= b.getBottom() + cell; gy += cell)
            {
                g.drawEllipse(gx - cell * 0.5f, gy - cell * 0.5f, cell, cell, 0.95f);
                g.drawLine(gx - cell * 0.35f, gy, gx + cell * 0.35f, gy, 0.75f);
                g.drawLine(gx, gy - cell * 0.35f, gx, gy + cell * 0.35f, 0.75f);
            }
        }
        g.restoreState();

        // Suave profundidad lateral sin oscurecer el tono alegre
        juce::ColourGradient vignette(juce::Colours::transparentBlack, b.getCentreX(), b.getCentreY(),
                                      juce::Colour(0xff1e1b4b).withAlpha(0.22f), b.getX(), b.getY(), true);
        g.setGradientFill(vignette);
        g.fillRect(b);
    }

    void drawRotarySlider(juce::Graphics& g, int x, int y, int width, int height,
                          float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                          juce::Slider& slider) override
    {
        auto bounds = juce::Rectangle<int>(x, y, width, height).toFloat().reduced(3.0f);
        auto radius = juce::jmin(bounds.getWidth(), bounds.getHeight()) / 2.0f;
        if (radius < 6.0f)
            return;

        auto toAngle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);
        auto cx = bounds.getCentreX();
        auto cy = bounds.getCentreY();

        const float strokeW = juce::jmax(1.8f, radius * 0.085f);

        g.setColour(juce::Colours::black.withAlpha(0.62f));
        g.fillEllipse(cx - radius + radius * 0.08f, cy - radius + radius * 0.16f, radius * 2.0f, radius * 2.0f);

        juce::Path trackArc;
        trackArc.addCentredArc(cx, cy, radius + strokeW * 0.9f, radius + strokeW * 0.9f, 0.0f,
                             rotaryStartAngle, rotaryEndAngle, true);
        g.setColour(juce::Colours::black.withAlpha(0.42f));
        g.strokePath(trackArc, juce::PathStrokeType(strokeW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        auto accent = slider.findColour(juce::Slider::rotarySliderFillColourId);
        juce::Path valueArc;
        valueArc.addCentredArc(cx, cy, radius + strokeW * 0.9f, radius + strokeW * 0.9f, 0.0f,
                               rotaryStartAngle, toAngle, true);
        g.setColour(accent);
        g.strokePath(valueArc, juce::PathStrokeType(strokeW * 1.15f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        auto knobCol = slider.findColour(juce::Slider::thumbColourId);
        bool isLightKnob = (knobCol.getBrightness() > 0.72f && knobCol != juce::Colours::white);

        juce::Colour topCol = isLightKnob ? knobCol.brighter(0.15f)
                                          : juce::Colour(0xff3f4654).interpolatedWith(accent, 0.10f);
        juce::Colour botCol = isLightKnob ? knobCol.darker(0.28f)
                                          : juce::Colour(0xff121418);

        juce::ColourGradient bodyGrad(topCol, cx, cy - radius, botCol, cx, cy + radius, false);
        g.setGradientFill(bodyGrad);
        g.fillEllipse(cx - radius, cy - radius, radius * 2.0f, radius * 2.0f);

        g.setColour(isLightKnob ? juce::Colours::black.withAlpha(0.18f) : juce::Colours::black.withAlpha(0.45f));
        for (int k = 0; k < 16; ++k)
        {
            float ang = (float)k * juce::MathConstants<float>::twoPi / 16.0f;
            float x1 = cx + std::cos(ang) * (radius * 0.84f);
            float y1 = cy + std::sin(ang) * (radius * 0.84f);
            float x2 = cx + std::cos(ang) * (radius * 0.98f);
            float y2 = cy + std::sin(ang) * (radius * 0.98f);
            g.drawLine(x1, y1, x2, y2, juce::jmax(1.0f, radius * 0.04f));
        }

        g.setColour(juce::Colours::white.withAlpha(isLightKnob ? 0.35f : 0.22f));
        g.drawEllipse(cx - radius + 1.0f, cy - radius + 1.0f, (radius - 1.0f) * 2.0f, (radius - 1.0f) * 2.0f, 1.1f);

        const float capR = radius * 0.62f;
        juce::ColourGradient capGrad(topCol.brighter(0.12f), cx, cy - capR, botCol.brighter(0.08f), cx, cy + capR, false);
        g.setGradientFill(capGrad);
        g.fillEllipse(cx - capR, cy - capR, capR * 2.0f, capR * 2.0f);

        juce::Path p;
        auto pointerLength = radius * 0.66f;
        auto pointerThickness = juce::jmax(2.0f, radius * 0.11f);
        p.addRoundedRectangle(-pointerThickness * 0.5f, -radius + radius * 0.12f, pointerThickness, pointerLength, pointerThickness * 0.4f);
        p.applyTransform(juce::AffineTransform::rotation(toAngle).translated(cx, cy));
        g.setColour(isLightKnob ? juce::Colour(0xff111317) : juce::Colours::white);
        g.fillPath(p);
    }

    static void drawScrew(juce::Graphics& g, float cx, float cy, float r)
    {
        g.setColour(juce::Colours::black.withAlpha(0.55f));
        g.fillEllipse(cx - r + 0.8f, cy - r + 1.0f, r * 2.0f, r * 2.0f);

        juce::ColourGradient grad(juce::Colour(0xffcbd5e1), cx - r * 0.5f, cy - r * 0.5f,
                                  juce::Colour(0xff475569), cx + r * 0.7f, cy + r * 0.7f, false);
        g.setGradientFill(grad);
        g.fillEllipse(cx - r, cy - r, r * 2.0f, r * 2.0f);

        g.setColour(juce::Colour(0xff1e293b));
        g.drawLine(cx - r * 0.55f, cy - r * 0.35f, cx + r * 0.55f, cy + r * 0.35f, juce::jmax(1.0f, r * 0.24f));
    }

    static void drawHardwareLed(juce::Graphics& g, float cx, float cy, float r, bool isOn, juce::Colour onColor)
    {
        g.setColour(juce::Colour(0xff94a3b8));
        g.fillEllipse(cx - r * 1.38f, cy - r * 1.38f, r * 2.76f, r * 2.76f);
        g.setColour(juce::Colour(0xff0f172a));
        g.fillEllipse(cx - r * 1.14f, cy - r * 1.14f, r * 2.28f, r * 2.28f);

        if (isOn)
        {
            // Doble halo luminoso realista cuando esta activo
            g.setColour(onColor.withAlpha(0.24f));
            g.fillEllipse(cx - r * 3.1f, cy - r * 3.1f, r * 6.2f, r * 6.2f);
            g.setColour(onColor.withAlpha(0.48f));
            g.fillEllipse(cx - r * 2.0f, cy - r * 2.0f, r * 4.0f, r * 4.0f);
            g.setColour(onColor.brighter(0.25f));
            g.fillEllipse(cx - r, cy - r, r * 2.0f, r * 2.0f);
            g.setColour(juce::Colours::white.withAlpha(0.92f));
            g.fillEllipse(cx - r * 0.45f, cy - r * 0.55f, r * 0.6f, r * 0.5f);
        }
        else
        {
            g.setColour(onColor.darker(2.6f).withAlpha(0.75f));
            g.fillEllipse(cx - r, cy - r, r * 2.0f, r * 2.0f);
        }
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
