#include "RioPedalsModernLayout.h"
#include "RioAmpContrastHelper.h"

namespace rioaudio::ui
{
ModernPedalCard::ModernPedalCard(const PedalCardConfig& config)
    : cfg(config)
{
    if (cfg.hasHorizonModeSelector)
    {
        horizonModeCombo.addItem("Bright", 1);
        horizonModeCombo.addItem("Attack", 2);
        horizonModeCombo.addItem("Tight", 3);
        horizonModeCombo.addItem("Heavy", 4);
        horizonModeCombo.setSelectedId(2, juce::dontSendNotification);
        addAndMakeVisible(horizonModeCombo);
    }

    bypassToggle.setClickingTogglesState(true);
    bypassToggle.setToggleState(true, juce::dontSendNotification);
    addAndMakeVisible(bypassToggle);
}

void ModernPedalCard::setKnobs(const std::vector<juce::Slider*>& sliders, const juce::StringArray& labels)
{
    knobs = sliders;
    knobLabels = labels;
    for (auto* s : knobs)
    {
        if (s != nullptr)
            addAndMakeVisible(*s);
    }
    resized();
}

void ModernPedalCard::paint(juce::Graphics& g)
{
    auto card = getLocalBounds().toFloat().reduced(4.0f);
    juce::ColourGradient bodyGrad(cfg.bodyTopColour, card.getCentreX(), card.getY(),
                                  cfg.bodyBottomColour, card.getCentreX(), card.getBottom(), false);
    g.setGradientFill(bodyGrad);
    g.fillRoundedRectangle(card, 14.0f);

    g.setColour(juce::Colour(0x2effffff));
    g.drawRoundedRectangle(card, 14.0f, 1.2f);

    g.setColour(cfg.accentColour);
    g.fillRoundedRectangle(card.getX() + 14.0f, card.getY() + 1.0f, card.getWidth() - 28.0f, 4.0f, 2.0f);

    const juce::Colour titleCol = getContrastingTextColour(cfg.bodyTopColour);
    const juce::Colour subCol   = getContrastingMutedTextColour(cfg.bodyTopColour);

    g.setColour(titleCol);
    g.setFont(juce::Font(17.5f, juce::Font::bold));
    g.drawFittedText(cfg.modernTitle, (int) card.getX() + 10, (int) card.getY() + 12,
                     (int) card.getWidth() - 20, 24, juce::Justification::centred, 1);

    g.setColour(subCol);
    g.setFont(juce::Font(10.5f, juce::Font::plain));
    g.drawFittedText(cfg.subtitle, (int) card.getX() + 10, (int) card.getY() + 34,
                     (int) card.getWidth() - 20, 16, juce::Justification::centred, 1);

    const int n = (int) knobs.size();
    if (n > 0)
    {
        g.setColour(titleCol.withAlpha(0.92f));
        g.setFont(juce::Font(10.5f, juce::Font::bold));
        for (int i = 0; i < n; ++i)
        {
            if (knobs[(size_t) i] == nullptr)
                continue;
            auto sb = knobs[(size_t) i]->getBounds();
            const juce::String lbl = (i < knobLabels.size()) ? knobLabels[i] : knobs[(size_t) i]->getName();
            g.drawFittedText(lbl, sb.getX() - 4, sb.getBottom() + 2, sb.getWidth() + 8, 15,
                             juce::Justification::centred, 1);
        }
    }
}

void ModernPedalCard::resized()
{
    auto area = getLocalBounds().reduced(12, 10);
    area.removeFromTop(44);

    auto footer = area.removeFromBottom(30);
    bypassToggle.setBounds(footer.withSizeKeepingCentre(74, 26));

    if (cfg.hasHorizonModeSelector)
    {
        auto modeRow = area.removeFromBottom(28);
        horizonModeCombo.setBounds(modeRow.reduced(8, 2));
        area.removeFromBottom(6);
    }

    const int n = (int) knobs.size();
    if (n <= 0)
        return;

    const int cols = (n <= 2) ? n : 2;
    const int rows = (n + cols - 1) / cols;
    const int gapX = 8;
    const int gapY = 8;
    const int cellW = juce::jmax(44, (area.getWidth() - gapX * (cols - 1)) / cols);
    const int cellH = juce::jmax(56, (area.getHeight() - gapY * (rows - 1)) / rows);

    for (int i = 0; i < n; ++i)
    {
        if (knobs[(size_t) i] == nullptr)
            continue;
        const int r = i / cols;
        const int c = i % cols;
        const int itemsInThisRow = (r == rows - 1) ? (n - r * cols) : cols;
        const int rowTotalW = itemsInThisRow * cellW + (itemsInThisRow - 1) * gapX;
        const int rowStartX = area.getX() + (area.getWidth() - rowTotalW) / 2;

        const int kx = rowStartX + c * (cellW + gapX);
        const int ky = area.getY() + r * (cellH + gapY);
        knobs[(size_t) i]->setBounds(kx, ky, cellW, cellH - 16);
    }
}
} // namespace rioaudio::ui
