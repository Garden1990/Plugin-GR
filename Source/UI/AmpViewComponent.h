#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "../Parameters/ParameterIDs.h"

class AmpViewComponent : public juce::Component,
                         private juce::AudioProcessorValueTreeState::Listener
{
public:
    explicit AmpViewComponent(juce::AudioProcessorValueTreeState& state)
        : apvts(state)
    {
        apvts.addParameterListener(ParamIDs::ampModel, this);
        apvts.addParameterListener(ParamIDs::ampBypass, this);

        // Selector de los 9 amplis + flechas prev/next
        addAndMakeVisible(prevAmpBtn);
        addAndMakeVisible(nextAmpBtn);
        addAndMakeVisible(ampSelector);
        addAndMakeVisible(bypassBtn);

        const juce::StringArray models {
            "1. Fender Twin Reverb",
            "2. Vox AC30 Top Boost",
            "3. Mesa/Boogie Lone Star",
            "4. Friedman BE-100",
            "5. Soldano SLO-100",
            "6. Diezel VH4",
            "7. Peavey 5150",
            "8. PRS Archon",
            "9. Ampeg SVT Bass"
        };
        ampSelector.addItemList(models, 1);

        ampModelAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamIDs::ampModel, ampSelector);
        bypassAtt   = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, ParamIDs::ampBypass, bypassBtn);

        prevAmpBtn.onClick = [this]
        {
            int cur = ampSelector.getSelectedItemIndex();
            int next = (cur <= 0) ? 8 : cur - 1;
            ampSelector.setSelectedItemIndex(next, juce::sendNotification);
        };

        nextAmpBtn.onClick = [this]
        {
            int cur = ampSelector.getSelectedItemIndex();
            int next = (cur >= 8) ? 0 : cur + 1;
            ampSelector.setSelectedItemIndex(next, juce::sendNotification);
        };

        auto setupKnob = [this](juce::Slider& s, juce::Label& l, const juce::String& name)
        {
            s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 54, 16);
            addAndMakeVisible(s);

            l.setText(name, juce::dontSendNotification);
            l.setJustificationType(juce::Justification::centred);
            l.setFont(juce::FontOptions(12.0f, juce::Font::bold));
            addAndMakeVisible(l);
        };

        setupKnob(gainSlider,     gainLabel,     "GAIN");
        setupKnob(bassSlider,     bassLabel,     "BASS");
        setupKnob(midSlider,      midLabel,      "MID");
        setupKnob(trebleSlider,   trebleLabel,   "TREBLE");
        setupKnob(presenceSlider, presenceLabel, "PRESENCE");
        setupKnob(depthSlider,    depthLabel,    "DEPTH");
        setupKnob(masterSlider,   masterLabel,   "MASTER");

        gainAtt     = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::ampGain, gainSlider);
        bassAtt     = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::ampBass, bassSlider);
        midAtt      = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::ampMid, midSlider);
        trebleAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::ampTreble, trebleSlider);
        presenceAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::ampPresence, presenceSlider);
        depthAtt    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::ampDepth, depthSlider);
        masterAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::ampMaster, masterSlider);

        addAndMakeVisible(switch1Btn);
        addAndMakeVisible(switch2Btn);
        switch1Att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, ParamIDs::ampSwitch1, switch1Btn);
        switch2Att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, ParamIDs::ampSwitch2, switch2Btn);

        refreshAmpStyle();
    }

    ~AmpViewComponent() override
    {
        apvts.removeParameterListener(ParamIDs::ampModel, this);
        apvts.removeParameterListener(ParamIDs::ampBypass, this);
    }

    void paint(juce::Graphics& g) override
    {
        const int model = (int)apvts.getRawParameterValue(ParamIDs::ampModel)->load();
        const bool bypassed = apvts.getRawParameterValue(ParamIDs::ampBypass)->load() > 0.5f;
        const AmpTheme t = getThemeForModel(model);

        auto headBounds = getLocalBounds().reduced(40, 12).withTrimmedTop(48).withTrimmedBottom(12);

        // Chasis exterior (tolex / metal)
        g.setColour(t.chassisBg);
        g.fillRoundedRectangle(headBounds.toFloat(), 14.0f);
        g.setColour(t.pipingColor);
        g.drawRoundedRectangle(headBounds.toFloat().reduced(2.0f), 13.0f, 2.5f);

        // Rejilla superior decorativa del cabezal
        auto grillArea = headBounds.reduced(18, 16).removeFromTop(125);
        g.setColour(t.grillBg);
        g.fillRoundedRectangle(grillArea.toFloat(), 8.0f);

        // Patron de rejilla caracteristico
        g.setColour(t.grillPattern.withAlpha(0.35f));
        if (model == 1) // Vox rombos
        {
            for (int x = grillArea.getX(); x < grillArea.getRight(); x += 18)
            {
                g.drawLine((float)x, (float)grillArea.getY(), (float)(x + 30), (float)grillArea.getBottom(), 1.0f);
                g.drawLine((float)(x + 30), (float)grillArea.getY(), (float)x, (float)grillArea.getBottom(), 1.0f);
            }
        }
        else if (model == 4 || model == 6) // Soldano / 5150 rejilla metalica perforada / franjas
        {
            for (int y = grillArea.getY() + 8; y < grillArea.getBottom(); y += 12)
                g.drawLine((float)grillArea.getX() + 8, (float)y, (float)grillArea.getRight() - 8, (float)y, 2.0f);
        }
        else // Trama clasica
        {
            for (int x = grillArea.getX() + 6; x < grillArea.getRight(); x += 8)
                g.drawLine((float)x, (float)grillArea.getY(), (float)x, (float)grillArea.getBottom(), 1.0f);
        }

        // Placa central con nombre del modelo (sin marcas registradas exactas, estilo boutique)
        auto badge = grillArea.withSizeKeepingCentre(290, 44);
        g.setColour(t.faceplateBg.withAlpha(0.92f));
        g.fillRoundedRectangle(badge.toFloat(), 6.0f);
        g.setColour(t.pipingColor);
        g.drawRoundedRectangle(badge.toFloat(), 6.0f, 1.5f);

        g.setColour(t.textColor);
        g.setFont(juce::FontOptions(19.0f, juce::Font::bold));
        g.drawText(t.displayTitle, badge, juce::Justification::centred);

        // Panel frontal de controles (Faceplate)
        auto panelArea = headBounds.reduced(18, 16).withTrimmedTop(138);
        g.setColour(t.faceplateBg);
        g.fillRoundedRectangle(panelArea.toFloat(), 8.0f);
        g.setColour(t.pipingColor.withAlpha(0.6f));
        g.drawRoundedRectangle(panelArea.toFloat(), 8.0f, 1.5f);

        // Piloto LED encendido/bypass
        auto ledBounds = juce::Rectangle<float>((float)panelArea.getRight() - 42.0f, (float)panelArea.getY() + 18.0f, 16.0f, 16.0f);
        g.setColour(bypassed ? juce::Colour(0xff333333) : t.ledColor);
        g.fillEllipse(ledBounds);
        if (!bypassed)
        {
            g.setColour(t.ledColor.withAlpha(0.35f));
            g.fillEllipse(ledBounds.expanded(5.0f));
        }
    }

    void resized() override
    {
        auto topBar = getLocalBounds().reduced(40, 8).removeFromTop(34);
        prevAmpBtn.setBounds(topBar.removeFromLeft(36));
        topBar.removeFromLeft(6);
        ampSelector.setBounds(topBar.removeFromLeft(260));
        topBar.removeFromLeft(6);
        nextAmpBtn.setBounds(topBar.removeFromLeft(36));

        bypassBtn.setBounds(topBar.removeFromRight(130));

        auto headBounds = getLocalBounds().reduced(40, 12).withTrimmedTop(48).withTrimmedBottom(12);
        auto panelArea = headBounds.reduced(18, 16).withTrimmedTop(138);

        // Fila de switches arriba a la izquierda del faceplate
        auto swRow = panelArea.reduced(24, 14).removeFromTop(28);
        switch1Btn.setBounds(swRow.removeFromLeft(125));
        swRow.removeFromLeft(12);
        switch2Btn.setBounds(swRow.removeFromLeft(125));

        // 7 Knobs distribuidos en el panel frontal
        auto knobsArea = panelArea.reduced(24, 16).withTrimmedTop(44);
        juce::Slider* sliders[7] = {
            &gainSlider, &bassSlider, &midSlider, &trebleSlider, &presenceSlider, &depthSlider, &masterSlider
        };
        juce::Label* labels[7] = {
            &gainLabel, &bassLabel, &midLabel, &trebleLabel, &presenceLabel, &depthLabel, &masterLabel
        };

        int slotW = knobsArea.getWidth() / 7;
        for (int i = 0; i < 7; ++i)
        {
            auto col = knobsArea.removeFromLeft(slotW).reduced(4, 0);
            labels[i]->setBounds(col.removeFromTop(20));
            sliders[i]->setBounds(col.withSizeKeepingCentre(82, 86));
        }
    }

private:
    struct AmpTheme
    {
        juce::String displayTitle;
        juce::Colour chassisBg;
        juce::Colour grillBg;
        juce::Colour grillPattern;
        juce::Colour faceplateBg;
        juce::Colour pipingColor;
        juce::Colour textColor;
        juce::Colour accentColor;
        juce::Colour ledColor;
        juce::String sw1Name;
        juce::String sw2Name;
        juce::String presName;
    };

    static AmpTheme getThemeForModel(int model)
    {
        switch (model)
        {
            case 0: // Fender Twin
                return { "TWIN REVERB '65", juce::Colour(0xff191a1d), juce::Colour(0xff2a2d34), juce::Colour(0xff9aa5b4),
                         juce::Colour(0xff141619), juce::Colour(0xffc0c8d4), juce::Colours::white,
                         juce::Colour(0xff38bdf8), juce::Colour(0xff3b82f6), "BRIGHT", "FAT", "PRESENCE" };
            case 1: // Vox AC30
                return { "AC30 TOP BOOST", juce::Colour(0xff231b18), juce::Colour(0xff3b2820), juce::Colour(0xffd4a359),
                         juce::Colour(0xff5c1d24), juce::Colour(0xffd4af37), juce::Colour(0xfffef3c7),
                         juce::Colour(0xfff59e0b), juce::Colour(0xffef4444), "BRILLIANT", "HOT BOOST", "TOP CUT" };
            case 2: // Mesa Lone Star
                return { "LONE STAR BOUTIQUE", juce::Colour(0xff2b241d), juce::Colour(0xff3d3126), juce::Colour(0xffb89b72),
                         juce::Colour(0xff1f1c18), juce::Colour(0xffd6b98c), juce::Colour(0xfffaf3e8),
                         juce::Colour(0xffeab308), juce::Colour(0xff22c55e), "BRIGHT", "THICK DRIVE", "PRESENCE" };
            case 3: // Friedman BE-100
                return { "BE-100 BRITISH", juce::Colour(0xff161618), juce::Colour(0xff222225), juce::Colour(0xff6b7280),
                         juce::Colour(0xff1c1917), juce::Colour(0xffd4af37), juce::Colour(0xfffef08a),
                         juce::Colour(0xfff59e0b), juce::Colour(0xffef4444), "TIGHT", "HBE SAT", "PRESENCE" };
            case 4: // Soldano SLO-100
                return { "SLO-100 LEAD", juce::Colour(0xff262930), juce::Colour(0xff373b44), juce::Colour(0xffcbd5e1),
                         juce::Colour(0xff1e2229), juce::Colour(0xffe2e8f0), juce::Colours::white,
                         juce::Colour(0xff60a5fa), juce::Colour(0xffa855f7), "BRIGHT", "OVERDRIVE+", "PRESENCE" };
            case 5: // Diezel VH4
                return { "VH4 GERMAN", juce::Colour(0xff181a1f), juce::Colour(0xff23262e), juce::Colour(0xff475569),
                         juce::Colour(0xff94a3b8), juce::Colour(0xffcbd5e1), juce::Colour(0xff0f172a),
                         juce::Colour(0xff2563eb), juce::Colour(0xff38bdf8), "TIGHT", "CH4 BOOST", "PRESENCE" };
            case 6: // Peavey 5150
                return { "5150 HIGH GAIN", juce::Colour(0xff141416), juce::Colour(0xff1e1e22), juce::Colour(0xff52525b),
                         juce::Colour(0xff18181b), juce::Colour(0xffef4444), juce::Colours::white,
                         juce::Colour(0xffef4444), juce::Colour(0xffef4444), "TIGHT", "LEAD+", "PRESENCE" };
            case 7: // PRS Archon
                return { "ARCHON MODERN", juce::Colour(0xff13161c), juce::Colour(0xff1c222d), juce::Colour(0xff3b82f6),
                         juce::Colour(0xff171c26), juce::Colour(0xff60a5fa), juce::Colour(0xffe0f2fe),
                         juce::Colour(0xff3b82f6), juce::Colour(0xff38bdf8), "BRIGHT", "GAIN BOOST", "PRESENCE" };
            case 8: // Ampeg SVT Bass
            default:
                return { "SVT CLASSIC BASS", juce::Colour(0xff17181b), juce::Colour(0xff25272c), juce::Colour(0xff94a3b8),
                         juce::Colour(0xffcbd5e1), juce::Colour(0xff64748b), juce::Colour(0xff0f172a),
                         juce::Colour(0xff0284c7), juce::Colour(0xffef4444), "ULTRA HI", "ULTRA LO", "PRESENCE" };
        }
    }

    void parameterChanged(const juce::String&, float) override
    {
        juce::MessageManager::callAsync([this] { refreshAmpStyle(); });
    }

    void refreshAmpStyle()
    {
        const int model = (int)apvts.getRawParameterValue(ParamIDs::ampModel)->load();
        const AmpTheme t = getThemeForModel(model);

        switch1Btn.setButtonText(t.sw1Name);
        switch2Btn.setButtonText(t.sw2Name);
        presenceLabel.setText(t.presName, juce::dontSendNotification);

        juce::Slider* sliders[7] = {
            &gainSlider, &bassSlider, &midSlider, &trebleSlider, &presenceSlider, &depthSlider, &masterSlider
        };
        juce::Label* labels[7] = {
            &gainLabel, &bassLabel, &midLabel, &trebleLabel, &presenceLabel, &depthLabel, &masterLabel
        };

        for (int i = 0; i < 7; ++i)
        {
            sliders[i]->setColour(juce::Slider::rotarySliderFillColourId, t.accentColor);
            labels[i]->setColour(juce::Label::textColourId, t.textColor);
        }

        repaint();
    }

    juce::AudioProcessorValueTreeState& apvts;

    juce::TextButton prevAmpBtn { "<" };
    juce::TextButton nextAmpBtn { ">" };
    juce::ComboBox ampSelector;
    juce::ToggleButton bypassBtn { "AMP BYPASS" };

    juce::Slider gainSlider, bassSlider, midSlider, trebleSlider, presenceSlider, depthSlider, masterSlider;
    juce::Label gainLabel, bassLabel, midLabel, trebleLabel, presenceLabel, depthLabel, masterLabel;
    juce::ToggleButton switch1Btn { "BRIGHT" }, switch2Btn { "BOOST" };

    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> ampModelAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAtt, switch1Att, switch2Att;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> gainAtt, bassAtt, midAtt, trebleAtt, presenceAtt, depthAtt, masterAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AmpViewComponent)
};
