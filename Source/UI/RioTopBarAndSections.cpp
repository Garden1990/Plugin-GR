#include "RioTopBarAndSections.h"

namespace rioaudio::ui
{
SectionNavButton::SectionNavButton(PluginSection sec, const juce::String& labelText)
    : juce::Button(labelText), section(sec)
{
    setTooltip("Clic: abrir seccion | Doble clic: activar / bypass");
}

void SectionNavButton::setActiveTab(bool active)
{
    activeTab = active;
    repaint();
}

void SectionNavButton::setSectionBypassed(bool bypassed)
{
    sectionBypassed = bypassed;
    repaint();
}

void SectionNavButton::clicked()
{
    if (onSelectTab)
        onSelectTab(section);
}

void SectionNavButton::mouseDoubleClick(const juce::MouseEvent& e)
{
    juce::ignoreUnused(e);
    sectionBypassed = !sectionBypassed;
    repaint();
    if (onToggleBypass)
        onToggleBypass(section, sectionBypassed);
}

void SectionNavButton::paintButton(juce::Graphics& g, bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown)
{
    auto bounds = getLocalBounds().toFloat().reduced(1.0f);
    juce::Colour fill = juce::Colour(0xff141c2b);

    if (activeTab)
        fill = juce::Colour(0xff1d8fe1);
    else if (shouldDrawButtonAsDown || shouldDrawButtonAsHighlighted)
        fill = juce::Colour(0xff202c42);

    if (sectionBypassed)
        fill = fill.withMultipliedAlpha(0.45f);

    g.setColour(fill);
    g.fillRoundedRectangle(bounds, 7.0f);

    g.setColour(activeTab ? juce::Colour(0x88ffffff) : juce::Colour(0x28ffffff));
    g.drawRoundedRectangle(bounds, 7.0f, 1.0f);

    const float ledR = 4.0f;
    const float ledX = bounds.getRight() - 10.0f;
    const float ledY = bounds.getCentreY();
    g.setColour(sectionBypassed ? juce::Colour(0xffff5c5c) : juce::Colour(0xff38d996));
    g.fillEllipse(ledX - ledR, ledY - ledR, ledR * 2.0f, ledR * 2.0f);

    auto textArea = bounds.withTrimmedRight(18.0f).withTrimmedLeft(8.0f);
    g.setColour(sectionBypassed ? juce::Colour(0xaaedf2f7) : juce::Colour(0xfff8fafc));
    g.setFont(juce::Font(12.5f, juce::Font::bold));
    g.drawFittedText(getButtonText(), textArea.toNearestInt(), juce::Justification::centred, 1);

    if (sectionBypassed)
    {
        g.setColour(juce::Colour(0x99ff7b7b));
        g.drawLine(textArea.getX() + 6.0f, bounds.getCentreY(), textArea.getRight() - 6.0f, bounds.getCentreY(), 1.5f);
    }
}

RioTopSectionBar::RioTopSectionBar()
{
    const std::array<std::pair<PluginSection, juce::String>, 5> items {{
        { PluginSection::PreFx,   "PRE FX" },
        { PluginSection::Amps,    "AMPS" },
        { PluginSection::CabIr,   "CAB / IR" },
        { PluginSection::Eq9Band, "EQ 9-BAND" },
        { PluginSection::PostFx,  "POST FX" }
    }};

    for (size_t i = 0; i < items.size(); ++i)
    {
        auto btn = std::make_unique<SectionNavButton>(items[i].first, items[i].second);
        btn->onSelectTab = [this](PluginSection s)
        {
            setCurrentSection(s);
            if (onSectionSelected)
                onSectionSelected(s);
        };
        btn->onToggleBypass = [this](PluginSection s, bool byp)
        {
            if (onSectionBypassToggled)
                onSectionBypassToggled(s, byp);
        };
        addAndMakeVisible(*btn);
        buttons[i] = std::move(btn);
    }
}

void RioTopSectionBar::setCurrentSection(PluginSection sec)
{
    for (size_t i = 0; i < buttons.size(); ++i)
        buttons[i]->setActiveTab((PluginSection) i == sec);
}

void RioTopSectionBar::setSectionBypassed(PluginSection sec, bool bypassed)
{
    buttons[(size_t) sec]->setSectionBypassed(bypassed);
}

void RioTopSectionBar::resized()
{
    auto area = getLocalBounds().reduced(4, 2);
    const int count = (int) buttons.size();
    const int gap = 8;
    const int btnW = (area.getWidth() - gap * (count - 1)) / count;

    for (int i = 0; i < count; ++i)
    {
        buttons[(size_t) i]->setBounds(area.removeFromLeft(btnW));
        if (i < count - 1)
            area.removeFromLeft(gap);
    }
}
} // namespace rioaudio::ui
