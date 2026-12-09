#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "../Parameters/ParameterIDs.h"
#include "CustomLookAndFeel.h"

class AmpViewComponent : public juce::Component,
                         private juce::AudioProcessorValueTreeState::Listener
{
public:
    explicit AmpViewComponent(juce::AudioProcessorValueTreeState& state,
                            std::function<void(const juce::String&)> onHover = nullptr)
        : apvts(state), hoverCallback(std::move(onHover))
    {
        apvts.addParameterListener(ParamIDs::ampModel, this);
        apvts.addParameterListener(ParamIDs::ampBypass, this);

        addAndMakeVisible(prevAmpBtn);
        addAndMakeVisible(nextAmpBtn);
        addAndMakeVisible(ampSelector);
        addAndMakeVisible(bypassBtn);
        addAndMakeVisible(flatResetBtn);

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
            selectAmpWithFlatControls(next);
        };

        nextAmpBtn.onClick = [this]
        {
            int cur = ampSelector.getSelectedItemIndex();
            int next = (cur >= 8) ? 0 : cur + 1;
            selectAmpWithFlatControls(next);
        };

        ampSelector.onChange = [this]
        {
            int idx = ampSelector.getSelectedItemIndex();
            if (idx >= 0 && idx < 9)
                applyFlatControlsForModel(idx);
            refreshAmpStyle();
        };

        flatResetBtn.onClick = [this]
        {
            applyFlatControlsForModel(ampSelector.getSelectedItemIndex());
        };

        auto setupKnob = [this](juce::Slider& s, juce::Label& l, const juce::String& name)
        {
            s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 52, 16);
            s.setScrollWheelEnabled(true);
            addAndMakeVisible(s);

            l.setText(name, juce::dontSendNotification);
            l.setJustificationType(juce::Justification::centred);
            l.setFont(juce::FontOptions(11.5f, juce::Font::bold));
            addAndMakeVisible(l);
        };

        setupKnob(gainSlider,     gainLabel,     "GAIN");
        setupKnob(bassSlider,     bassLabel,     "BASS");
        setupKnob(midSlider,      midLabel,      "MID");
        setupKnob(trebleSlider,   trebleLabel,   "TREBLE");
        setupKnob(presenceSlider, presenceLabel, "PRESENCE");
        setupKnob(depthSlider,    depthLabel,    "DEPTH");
        setupKnob(masterSlider,   masterLabel,   "MASTER");
        setupKnob(extra1Slider,   extra1Label,   "VOICING");
        setupKnob(extra2Slider,   extra2Label,   "DYNAMICS");

        gainAtt     = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::ampGain, gainSlider);
        bassAtt     = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::ampBass, bassSlider);
        midAtt      = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::ampMid, midSlider);
        trebleAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::ampTreble, trebleSlider);
        presenceAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::ampPresence, presenceSlider);
        depthAtt    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::ampDepth, depthSlider);
        masterAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::ampMaster, masterSlider);
        extra1Att   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::ampExtra1, extra1Slider);
        extra2Att   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, ParamIDs::ampExtra2, extra2Slider);

        addAndMakeVisible(switch1Btn);
        addAndMakeVisible(switch2Btn);
        switch1Att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, ParamIDs::ampSwitch1, switch1Btn);
        switch2Att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, ParamIDs::ampSwitch2, switch2Btn);

        installHoverHelp();
        refreshAmpStyle();
    }

    ~AmpViewComponent() override
    {
        apvts.removeParameterListener(ParamIDs::ampModel, this);
        apvts.removeParameterListener(ParamIDs::ampBypass, this);
    }

    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& wheel) override
    {
        if (std::abs(wheel.deltaY) < 0.001f)
            return;

        int cur = ampSelector.getSelectedItemIndex();
        int delta = (wheel.deltaY > 0.0f) ? -1 : 1;
        int next = (cur + delta + 9) % 9;
        selectAmpWithFlatControls(next);
    }

    void paint(juce::Graphics& g) override
    {
        const int model = juce::jlimit(0, 8, (int)apvts.getRawParameterValue(ParamIDs::ampModel)->load());
        const bool bypassed = apvts.getRawParameterValue(ParamIDs::ampBypass)->load() > 0.5f;
        const AmpTheme t = getThemeForModel(model);

        auto headBounds = getLocalBounds().reduced(36, 10).withTrimmedTop(46).withTrimmedBottom(8).toFloat();

        // Chasis exterior con textura de tolex / metal
        drawTolexOrMetal(g, headBounds, t, model);

        // Ribete perimetral (piping) moderno y limpio
        g.setColour(t.pipingColor.withAlpha(0.85f));
        g.drawRoundedRectangle(headBounds.reduced(1.5f), 14.0f, 2.2f);

        // Rejilla superior del cabezal
        auto grillArea = headBounds.reduced(18.0f, 14.0f).removeFromTop(112.0f);
        drawGrille(g, grillArea, t, model);

        // Placa central estilo boutique moderno
        auto badge = grillArea.withSizeKeepingCentre(310.0f, 42.0f);
        g.setColour(juce::Colours::black.withAlpha(0.45f));
        g.fillRoundedRectangle(badge.translated(0.0f, 2.5f), 7.0f);

        g.setColour(t.faceplateBg.withAlpha(0.95f));
        g.fillRoundedRectangle(badge, 7.0f);
        g.setColour(t.pipingColor);
        g.drawRoundedRectangle(badge, 7.0f, 1.5f);

        g.setColour(t.textColor);
        g.setFont(juce::FontOptions(18.0f, juce::Font::bold));
        g.drawText(t.displayTitle, badge.toNearestInt(), juce::Justification::centred);

        // Panel frontal de controles (Faceplate) con textura sutil
        auto panelArea = headBounds.reduced(18.0f, 14.0f).withTrimmedTop(124.0f);
        drawFaceplate(g, panelArea, t, model);

        // Piloto LED encendido / bypass
        auto ledBounds = juce::Rectangle<float>(panelArea.getRight() - 42.0f, panelArea.getY() + 16.0f, 15.0f, 15.0f);
        g.setColour(bypassed ? juce::Colour(0xff2c3038) : t.ledColor);
        g.fillEllipse(ledBounds);
        if (!bypassed)
        {
            g.setColour(t.ledColor.withAlpha(0.32f));
            g.fillEllipse(ledBounds.expanded(5.0f));
        }
    }

    void resized() override
    {
        auto topBar = getLocalBounds().reduced(36, 6).removeFromTop(34);
        prevAmpBtn.setBounds(topBar.removeFromLeft(36));
        topBar.removeFromLeft(6);
        ampSelector.setBounds(topBar.removeFromLeft(255));
        topBar.removeFromLeft(6);
        nextAmpBtn.setBounds(topBar.removeFromLeft(36));

        topBar.removeFromRight(8);
        flatResetBtn.setBounds(topBar.removeFromRight(125));
        topBar.removeFromRight(8);
        bypassBtn.setBounds(topBar.removeFromRight(130));

        auto headBounds = getLocalBounds().reduced(36, 10).withTrimmedTop(46).withTrimmedBottom(8);
        auto panelArea = headBounds.reduced(18, 14).withTrimmedTop(124);

        // Fila de switches arriba a la izquierda del faceplate
        auto swRow = panelArea.reduced(22, 12).removeFromTop(28);
        switch1Btn.setBounds(swRow.removeFromLeft(122));
        swRow.removeFromLeft(10);
        switch2Btn.setBounds(swRow.removeFromLeft(122));

        // 9 Knobs distribuidos en una fila limpia (7 principales + 2 extra por ampli)
        auto knobsArea = panelArea.reduced(18, 12).withTrimmedTop(40);
        juce::Slider* sliders[9] = {
            &gainSlider, &bassSlider, &midSlider, &trebleSlider,
            &presenceSlider, &depthSlider, &extra1Slider, &extra2Slider, &masterSlider
        };
        juce::Label* labels[9] = {
            &gainLabel, &bassLabel, &midLabel, &trebleLabel,
            &presenceLabel, &depthLabel, &extra1Label, &extra2Label, &masterLabel
        };

        int slotW = knobsArea.getWidth() / 9;
        for (int i = 0; i < 9; ++i)
        {
            auto col = knobsArea.removeFromLeft(slotW).reduced(2, 0);
            labels[i]->setBounds(col.removeFromTop(18));
            sliders[i]->setBounds(col.withSizeKeepingCentre(74, 82));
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
        juce::String extra1Name;
        juce::String extra2Name;
        juce::String sw1Help;
        juce::String sw2Help;
        juce::String presHelp;
        juce::String extra1Help;
        juce::String extra2Help;
    };

    static AmpTheme getThemeForModel(int model)
    {
        switch (model)
        {
            case 0: // Fender Twin Reverb
                return { "TWIN REVERB '65", juce::Colour(0xff14161a), juce::Colour(0xff2b303a), juce::Colour(0xffa8b3c4),
                         juce::Colour(0xff111317), juce::Colour(0xffcbd5e1), juce::Colours::white,
                         juce::Colour(0xff38bdf8), juce::Colour(0xff3b82f6),
                         "BRIGHT", "FAT", "PRESENCE", "BRILLIANCE", "HEADROOM",
                         "Realza el brillo cristalino en agudos limpios.",
                         "Engrosa graves y medios-bajos para acordes con cuerpo.",
                         "Ajusta el brillo de la etapa de potencia.",
                         "Ajuste fino de aire y ataque agudo del previo.",
                         "Ajuste de respuesta dinamica y techo limpio del cabezal." };
            case 1: // Vox AC30 Top Boost
                return { "AC30 TOP BOOST", juce::Colour(0xff221814), juce::Colour(0xff3a241b), juce::Colour(0xffd9a44b),
                         juce::Colour(0xff5b1a22), juce::Colour(0xffe2b955), juce::Colour(0xfffef3c7),
                         juce::Colour(0xfffbbf24), juce::Colour(0xffef4444),
                         "TOP BOOST", "HOT BOOST", "TOP CUT", "CHIME", "CLASS-A SAG",
                         "Activa el canal Top Boost con agudos definidos y medios vivos.",
                         "Aumenta la ganancia y el empuje del previo en el canal.",
                         "Recorta agudos extremos de forma suave y musical en la salida.",
                         "Realce de campanilleo caracteristico en medios-agudos.",
                         "Regula la compresion elastica de la etapa de potencia." };
            case 2: // Mesa/Boogie Lone Star
                return { "LONE STAR BOUTIQUE", juce::Colour(0xff262019), juce::Colour(0xff3d3124), juce::Colour(0xffc9ab7e),
                         juce::Colour(0xff1c1915), juce::Colour(0xffdec296), juce::Colour(0xfffaf3e8),
                         juce::Colour(0xffeab308), juce::Colour(0xff22c55e),
                         "BRIGHT", "DRIVE", "PRESENCE", "WARMTH", "SUSTAIN",
                         "Añade ataque y claridad en las frecuencias altas.",
                         "Activa mayor saturacion cremosa para solos y crunch denso.",
                         "Define el filo y la presencia final de potencia.",
                         "Aporta calidez en graves medios sin perder definicion.",
                         "Controla la compresion y el sustain en notas largas." };
            case 3: // Friedman BE-100
                return { "BE-100 BRITISH", juce::Colour(0xff121316), juce::Colour(0xff202227), juce::Colour(0xff717a8a),
                         juce::Colour(0xff181716), juce::Colour(0xffd4af37), juce::Colour(0xfffef08a),
                         juce::Colour(0xfff59e0b), juce::Colour(0xffef4444),
                         "TIGHT", "HBE", "PRESENCE", "FAT", "THUMP",
                         "Aprieta los graves antes de saturar para riffs mas rapidos.",
                         "Activa el modo HBE con mas ganancia y saturacion armónica.",
                         "Ajusta el brillo de presencia de la etapa de potencia.",
                         "Engrosa la senal de entrada para mayor peso.",
                         "Controla el golpe grave de la etapa de potencia." };
            case 4: // Soldano SLO-100
                return { "SLO-100 LEAD", juce::Colour(0xff21242b), juce::Colour(0xff333842), juce::Colour(0xffcbd5e1),
                         juce::Colour(0xff181b21), juce::Colour(0xffe2e8f0), juce::Colours::white,
                         juce::Colour(0xff60a5fa), juce::Colour(0xffa855f7),
                         "BRIGHT", "OVERDRIVE+", "PRESENCE", "LIQUID", "PUNCH",
                         "Abre los agudos del canal de ganancia para mayor ataque.",
                         "Eleva la saturacion y el empuje armónico del canal lead.",
                         "Afila o suaviza el rango alto en la etapa de potencia.",
                         "Suaviza el grano para un tono solista fluido y cantarin.",
                         "Refuerza el impacto transitorio en ataques de pua." };
            case 5: // Diezel VH4
                return { "VH4 GERMAN", juce::Colour(0xff14161b), juce::Colour(0xff22262f), juce::Colour(0xff64748b),
                         juce::Colour(0xff9aa5b4), juce::Colour(0xffe2e8f0), juce::Colour(0xff0b1120),
                         juce::Colour(0xff3b82f6), juce::Colour(0xff38bdf8),
                         "TIGHT", "CH4 BOOST", "PRESENCE", "FOCUS", "LOW END",
                         "Controla y aprieta el grave para mantener precision en riffs.",
                         "Añade extra de ganancia y mordida en el canal de alta saturacion.",
                         "Ajusta la claridad y definicion de agudos de potencia.",
                         "Enfoca los medios para destacar en la mezcla.",
                         "Ajusta la profundidad y firmeza de los graves." };
            case 6: // Peavey 5150
                return { "5150 HIGH GAIN", juce::Colour(0xff101114), juce::Colour(0xff1b1d22), juce::Colour(0xff64748b),
                         juce::Colour(0xff15161a), juce::Colour(0xffef4444), juce::Colours::white,
                         juce::Colour(0xffef4444), juce::Colour(0xffef4444),
                         "TIGHT", "LEAD+", "PRESENCE", "BITE", "CRUNCH",
                         "Recorta exceso de graves previos para palm mutes mas firmes.",
                         "Aumenta la ganancia y saturacion agresiva del canal principal.",
                         "Controla el brillo metalico y la presencia de potencia.",
                         "Aumenta la mordida en medios-agudos.",
                         "Ajusta el grano y la agresividad general de la distorsion." };
            case 7: // PRS Archon
                return { "ARCHON MODERN", juce::Colour(0xff101318), juce::Colour(0xff1a202b), juce::Colour(0xff475569),
                         juce::Colour(0xff141923), juce::Colour(0xff60a5fa), juce::Colour(0xffe0f2fe),
                         juce::Colour(0xff38bdf8), juce::Colour(0xff38bdf8),
                         "BRIGHT", "GAIN BOOST", "PRESENCE", "CLARITY", "SUB TIGHT",
                         "Aumenta la definicion aguda para afinaciones graves y djent.",
                         "Activa un extra de ganancia manteniendo separacion de notas.",
                         "Ajusta el brillo final de la etapa de potencia.",
                         "Mantiene cada cuerda clara incluso con mucha ganancia.",
                         "Controla el apriete de subgraves en afinaciones bajas." };
            case 8: // Ampeg SVT Bass
            default:
                return { "SVT CLASSIC BASS", juce::Colour(0xff141518), juce::Colour(0xff23262d), juce::Colour(0xff94a3b8),
                         juce::Colour(0xffcbd5e1), juce::Colour(0xff94a3b8), juce::Colour(0xff0f172a),
                         juce::Colour(0xff0284c7), juce::Colour(0xffef4444),
                         "ULTRA HI", "ULTRA LO", "PRESENCE", "SUB DRIVE", "TUBE SQUEEZE",
                         "Realza agudos y ataque de cuerdas para bajo moderno o slap.",
                         "Realza subgraves y da un ligero recorte medio clasico.",
                         "Define el brillo y ataque de la etapa de potencia.",
                         "Aporta calidez y saturacion suave a los graves del bajo.",
                         "Ajusta la compresion natural de valvulas en el bajo." };
        }
    }

    static void drawTolexOrMetal(juce::Graphics& g, juce::Rectangle<float> bounds, const AmpTheme& t, int model)
    {
        if (model == 4 || model == 5) // Metal cepillado / industrial
        {
            juce::ColourGradient metalGrad(t.chassisBg.brighter(0.18f), bounds.getX(), bounds.getY(),
                                           t.chassisBg.darker(0.25f), bounds.getX(), bounds.getBottom(), false);
            g.setGradientFill(metalGrad);
            g.fillRoundedRectangle(bounds, 14.0f);

            g.setColour(juce::Colours::white.withAlpha(0.035f));
            for (float y = bounds.getY() + 2.0f; y < bounds.getBottom(); y += 3.0f)
                g.drawHorizontalLine((int)y, bounds.getX() + 4.0f, bounds.getRight() - 4.0f);
        }
        else // Tolex con grano fino
        {
            g.setColour(t.chassisBg);
            g.fillRoundedRectangle(bounds, 14.0f);

            juce::Random rng(100 + model * 37);
            const int count = (int)(bounds.getWidth() * bounds.getHeight() * 0.018f);
            for (int i = 0; i < count; ++i)
            {
                float px = bounds.getX() + 4.0f + rng.nextFloat() * (bounds.getWidth() - 8.0f);
                float py = bounds.getY() + 4.0f + rng.nextFloat() * (bounds.getHeight() - 8.0f);
                bool lightSpeck = rng.nextBool();
                g.setColour(lightSpeck ? juce::Colours::white.withAlpha(0.045f) : juce::Colours::black.withAlpha(0.16f));
                g.fillRect(px, py, 2.0f, 1.5f);
            }
        }
    }

    static void drawGrille(juce::Graphics& g, juce::Rectangle<float> area, const AmpTheme& t, int model)
    {
        g.setColour(t.grillBg);
        g.fillRoundedRectangle(area, 8.0f);

        g.saveState();
        juce::Path clip;
        clip.addRoundedRectangle(area, 8.0f);
        g.reduceClipRegion(clip);

        g.setColour(t.grillPattern.withAlpha(0.32f));
        if (model == 1) // Vox diamond grill
        {
            const float step = 18.0f;
            for (float x = area.getX() - area.getHeight(); x < area.getRight() + area.getHeight(); x += step)
            {
                g.drawLine(x, area.getY(), x + area.getHeight(), area.getBottom(), 1.2f);
                g.drawLine(x + area.getHeight(), area.getY(), x, area.getBottom(), 1.2f);
            }
        }
        else if (model == 4 || model == 6) // Soldano / 5150 rejilla de barras horizontales
        {
            for (float y = area.getY() + 6.0f; y < area.getBottom(); y += 9.0f)
            {
                g.setColour(juce::Colours::black.withAlpha(0.45f));
                g.fillRect(area.getX(), y, area.getWidth(), 3.0f);
                g.setColour(t.grillPattern.withAlpha(0.28f));
                g.fillRect(area.getX(), y + 3.0f, area.getWidth(), 1.2f);
            }
        }
        else // Trama cruzada de tela de altavoz
        {
            for (float x = area.getX(); x < area.getRight(); x += 7.0f)
                g.drawLine(x, area.getY(), x, area.getBottom(), 1.0f);
            for (float y = area.getY(); y < area.getBottom(); y += 7.0f)
                g.drawLine(area.getX(), y, area.getRight(), y, 1.0f);
        }

        // Sombra interior superior bajo el borde del chasis
        juce::ColourGradient topShadow(juce::Colours::black.withAlpha(0.45f), area.getX(), area.getY(),
                                      juce::Colours::transparentBlack, area.getX(), area.getY() + 22.0f, false);
        g.setGradientFill(topShadow);
        g.fillRect(area);

        g.restoreState();

        g.setColour(t.pipingColor.withAlpha(0.45f));
        g.drawRoundedRectangle(area, 8.0f, 1.2f);
    }

    static void drawFaceplate(juce::Graphics& g, juce::Rectangle<float> area, const AmpTheme& t, int model)
    {
        g.setColour(t.faceplateBg);
        g.fillRoundedRectangle(area, 8.0f);

        // Brillo metalico sutil en paneles claros (Diezel / Ampeg)
        if (model == 5 || model == 8)
        {
            juce::ColourGradient sheen(juce::Colours::white.withAlpha(0.22f), area.getX(), area.getY(),
                                       juce::Colours::black.withAlpha(0.10f), area.getX(), area.getBottom(), false);
            g.setGradientFill(sheen);
            g.fillRoundedRectangle(area, 8.0f);
        }

        g.setColour(t.pipingColor.withAlpha(0.65f));
        g.drawRoundedRectangle(area, 8.0f, 1.4f);
    }

    void selectAmpWithFlatControls(int index)
    {
        ampSelector.setSelectedItemIndex(index, juce::sendNotification);
    }

    void applyFlatControlsForModel(int)
    {
        auto setParam = [this](const juce::String& id, float val)
        {
            if (auto* p = apvts.getParameter(id))
            {
                float norm = p->convertTo0to1(val);
                p->setValueNotifyingHost(norm);
            }
        };

        // Controles planos / neutros al seleccionar por defecto o pulsar Plano
        setParam(ParamIDs::ampGain,     5.0f);
        setParam(ParamIDs::ampBass,     5.0f);
        setParam(ParamIDs::ampMid,      5.0f);
        setParam(ParamIDs::ampTreble,   5.0f);
        setParam(ParamIDs::ampPresence, 5.0f);
        setParam(ParamIDs::ampDepth,    5.0f);
        setParam(ParamIDs::ampMaster,   5.0f);
        setParam(ParamIDs::ampExtra1,   5.0f);
        setParam(ParamIDs::ampExtra2,   5.0f);
        setParam(ParamIDs::ampSwitch1,  0.0f);
        setParam(ParamIDs::ampSwitch2,  0.0f);
    }

    void installHoverHelp()
    {
        if (!hoverCallback)
            return;

        auto bind = [this](juce::Component& c, const juce::String& text)
        {
            auto binder = std::make_unique<HoverHelpBinder>(hoverCallback, text);
            c.addMouseListener(binder.get(), true);
            hoverBinders.push_back(std::move(binder));
        };

        bind(prevAmpBtn,   "Selecciona el amplificador anterior y deja sus controles planos por defecto.");
        bind(nextAmpBtn,   "Selecciona el siguiente amplificador y deja sus controles planos por defecto.");
        bind(ampSelector,  "Elige entre los 9 amplificadores de guitarra y bajo (tambien con la rueda del raton).");
        bind(flatResetBtn, "Deja todos los controles y switches del amplificador actual en posicion plana (5.0 / apagado).");
        bind(bypassBtn,    "Activa o desactiva la etapa de amplificador manteniendo el resto de la cadena.");

        bind(gainSlider,   "GAIN: Controla la saturacion y ganancia de entrada del amplificador.");
        bind(bassSlider,   "BASS: Ajusta la respuesta de frecuencias graves del amplificador.");
        bind(midSlider,    "MID: Ajusta el cuerpo y presencia de los medios.");
        bind(trebleSlider, "TREBLE: Ajusta el brillo y definicion en frecuencias agudas.");
        bind(masterSlider, "MASTER: Controla el nivel de salida de la etapa de potencia.");
    }

    void updateDynamicHoverBinders(const AmpTheme& t)
    {
        if (!hoverCallback)
            return;

        auto rebind = [this](juce::Component& c, const juce::String& text)
        {
            for (auto& b : hoverBinders)
                c.removeMouseListener(b.get());
            auto binder = std::make_unique<HoverHelpBinder>(hoverCallback, text);
            c.addMouseListener(binder.get(), true);
            hoverBinders.push_back(std::move(binder));
        };

        rebind(switch1Btn,     t.sw1Name + ": " + t.sw1Help);
        rebind(switch2Btn,     t.sw2Name + ": " + t.sw2Help);
        rebind(presenceSlider, t.presName + ": " + t.presHelp);
        rebind(extra1Slider,   t.extra1Name + ": " + t.extra1Help);
        rebind(extra2Slider,   t.extra2Name + ": " + t.extra2Help);
    }

    void parameterChanged(const juce::String&, float) override
    {
        juce::MessageManager::callAsync([this] { refreshAmpStyle(); });
    }

    void refreshAmpStyle()
    {
        const int model = juce::jlimit(0, 8, (int)apvts.getRawParameterValue(ParamIDs::ampModel)->load());
        const AmpTheme t = getThemeForModel(model);

        switch1Btn.setButtonText(t.sw1Name);
        switch2Btn.setButtonText(t.sw2Name);
        presenceLabel.setText(t.presName, juce::dontSendNotification);
        extra1Label.setText(t.extra1Name, juce::dontSendNotification);
        extra2Label.setText(t.extra2Name, juce::dontSendNotification);

        juce::Slider* sliders[9] = {
            &gainSlider, &bassSlider, &midSlider, &trebleSlider,
            &presenceSlider, &depthSlider, &extra1Slider, &extra2Slider, &masterSlider
        };
        juce::Label* labels[9] = {
            &gainLabel, &bassLabel, &midLabel, &trebleLabel,
            &presenceLabel, &depthLabel, &extra1Label, &extra2Label, &masterLabel
        };

        for (int i = 0; i < 9; ++i)
        {
            sliders[i]->setColour(juce::Slider::rotarySliderFillColourId, t.accentColor);
            labels[i]->setColour(juce::Label::textColourId, t.textColor);
        }

        updateDynamicHoverBinders(t);
        repaint();
    }

    juce::AudioProcessorValueTreeState& apvts;
    std::function<void(const juce::String&)> hoverCallback;
    std::vector<std::unique_ptr<HoverHelpBinder>> hoverBinders;

    juce::TextButton prevAmpBtn   { "<" };
    juce::TextButton nextAmpBtn   { ">" };
    juce::ComboBox ampSelector;
    juce::TextButton flatResetBtn { "CONTROLES PLANOS" };
    juce::ToggleButton bypassBtn  { "AMP BYPASS" };

    juce::Slider gainSlider, bassSlider, midSlider, trebleSlider, presenceSlider, depthSlider, extra1Slider, extra2Slider, masterSlider;
    juce::Label gainLabel, bassLabel, midLabel, trebleLabel, presenceLabel, depthLabel, extra1Label, extra2Label, masterLabel;
    juce::ToggleButton switch1Btn { "BRIGHT" }, switch2Btn { "BOOST" };

    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> ampModelAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAtt, switch1Att, switch2Att;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> gainAtt, bassAtt, midAtt, trebleAtt, presenceAtt, depthAtt, extra1Att, extra2Att, masterAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AmpViewComponent)
};
