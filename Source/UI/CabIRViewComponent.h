#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "../Parameters/ParameterIDs.h"
#include "../DSP/DualIRLoader.h"
#include "CustomLookAndFeel.h"

class CabIRViewComponent : public juce::Component,
                           private juce::AudioProcessorValueTreeState::Listener
{
public:
    CabIRViewComponent(juce::AudioProcessorValueTreeState& state,
                       std::function<void(const juce::String&)> onHover = nullptr)
        : apvts(state), hoverCallback(std::move(onHover))
    {
        apvts.addParameterListener(ParamIDs::irAEnabled, this);
        apvts.addParameterListener(ParamIDs::irBEnabled, this);
        apvts.addParameterListener(ParamIDs::irASolo, this);
        apvts.addParameterListener(ParamIDs::irBSolo, this);

        addAndMakeVisible(chooseFolderBtn);
        addAndMakeVisible(rescanBtn);
        addAndMakeVisible(searchBox);
        addAndMakeVisible(folderPathLabel);

        searchBox.setTextToShowWhenEmpty("Buscar IR por nombre, micro o pantalla...", juce::Colour(0xff94a3b8));
        searchBox.setColour(juce::TextEditor::backgroundColourId, juce::Colour(0xff0d121d));
        searchBox.setColour(juce::TextEditor::outlineColourId, juce::Colour(0xff38bdf8).withAlpha(0.45f));
        searchBox.setColour(juce::TextEditor::focusedOutlineColourId, juce::Colour(0xff38bdf8));
        searchBox.setColour(juce::TextEditor::textColourId, juce::Colours::white);
        searchBox.onTextChange = [this] { applySearchFilter(); };

        folderPathLabel.setColour(juce::Label::textColourId, juce::Colour(0xffe2e8f0));
        folderPathLabel.setJustificationType(juce::Justification::centredLeft);

        chooseFolderBtn.onClick = [this] { if (onChooseFolder) onChooseFolder(); };
        rescanBtn.onClick       = [this] { if (onRescanFolder) onRescanFolder(); };

        setupSlot(0);
        setupSlot(1);
        installHoverHelp();
    }

    ~CabIRViewComponent() override
    {
        apvts.removeParameterListener(ParamIDs::irAEnabled, this);
        apvts.removeParameterListener(ParamIDs::irBEnabled, this);
        apvts.removeParameterListener(ParamIDs::irASolo, this);
        apvts.removeParameterListener(ParamIDs::irBSolo, this);
    }

    std::function<void()> onChooseFolder;
    std::function<void()> onRescanFolder;
    std::function<void(int slotIndex, const juce::File& file)> onIRFileChosen;

    void updateFromProcessor(const juce::File& folder,
                             const juce::Array<juce::File>& files,
                             const juce::String& currentNameA,
                             const juce::String& currentNameB,
                             const DualIRLoader::IRSlotInfo& infoA,
                             const DualIRLoader::IRSlotInfo& infoB)
    {
        folderPathLabel.setText("Carpeta: " + folder.getFullPathName(), juce::dontSendNotification);
        allFiles = files;

        slots[0].fallbackName = currentNameA;
        slots[1].fallbackName = currentNameB;
        slots[0].info = infoA;
        slots[1].info = infoB;

        applySearchFilter();
        repaint();
    }

    void updateSlotInfo(int slotIndex, const DualIRLoader::IRSlotInfo& info, const juce::String& name)
    {
        if (slotIndex < 0 || slotIndex > 1)
            return;
        slots[slotIndex].info = info;
        slots[slotIndex].fallbackName = name;
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        const float w = (float)getWidth();
        const float s = w / 1060.0f;

        // Contenedor principal oscuro translúcido para contrastar con el fondo degradado lila-azul
        auto mainFrame = getLocalBounds().reduced(juce::roundToInt(18.0f * s), juce::roundToInt(8.0f * s)).toFloat();
        juce::ColourGradient frameGrad(juce::Colour(0xff0d121d).withAlpha(0.84f), mainFrame.getX(), mainFrame.getY(),
                                       juce::Colour(0xff131b2b).withAlpha(0.90f), mainFrame.getX(), mainFrame.getBottom(), false);
        g.setGradientFill(frameGrad);
        g.fillRoundedRectangle(mainFrame, 14.0f * s);
        g.setColour(juce::Colours::white.withAlpha(0.24f));
        g.drawRoundedRectangle(mainFrame, 14.0f * s, 1.2f * s);

        drawSlotCard(g, 0, s);
        drawSlotCard(g, 1, s);
    }

    void resized() override
    {
        const float s = (float)getWidth() / 1060.0f;
        auto S = [s](float v) { return juce::roundToInt(v * s); };

        auto area = getLocalBounds().reduced(S(32.0f), S(18.0f));

        // Barra superior: Carpeta IRs, Actualizar, Buscador y Ruta
        auto topBar = area.removeFromTop(S(32.0f));
        chooseFolderBtn.setBounds(topBar.removeFromLeft(S(124.0f)));
        topBar.removeFromLeft(S(8.0f));
        rescanBtn.setBounds(topBar.removeFromLeft(S(96.0f)));
        topBar.removeFromLeft(S(12.0f));

        searchBox.setFont(juce::FontOptions(juce::jlimit(10.0f, 16.0f, 12.5f * s)));
        searchBox.setBounds(topBar.removeFromRight(S(250.0f)));
        topBar.removeFromRight(S(12.0f));

        folderPathLabel.setFont(juce::FontOptions(juce::jlimit(10.0f, 16.0f, 12.0f * s)));
        folderPathLabel.setBounds(topBar);

        area.removeFromTop(S(14.0f));

        const int gap = S(20.0f);
        const int cardW = (area.getWidth() - gap) / 2;

        slots[0].cardBounds = area.removeFromLeft(cardW);
        area.removeFromLeft(gap);
        slots[1].cardBounds = area.removeFromLeft(cardW);

        const float lblFont = juce::jlimit(8.5f, 15.0f, 10.5f * s);
        const int tbW = S(54.0f);
        const int tbH = S(15.0f);

        for (int i = 0; i < 2; ++i)
        {
            auto& sl = slots[i];
            auto inner = sl.cardBounds.reduced(S(16.0f), S(14.0f));

            // Fila 1: Checkbox IR A/B + Botón Solo + Navegación < >
            auto hdr = inner.removeFromTop(S(28.0f));
            sl.activeBtn.setBounds(hdr.removeFromLeft(S(82.0f)));
            sl.soloBtn.setBounds(hdr.removeFromLeft(S(32.0f)).reduced(0, S(2.0f)));

            auto nav = hdr.removeFromRight(S(68.0f));
            sl.prevBtn.setBounds(nav.removeFromLeft(S(31.0f)));
            nav.removeFromLeft(S(6.0f));
            sl.nextBtn.setBounds(nav);

            inner.removeFromTop(S(8.0f));

            // Fila 2: Selector de IR
            sl.combo.setBounds(inner.removeFromTop(S(30.0f)));
            inner.removeFromTop(S(10.0f));

            // Fila 3: Visor de respuesta en frecuencia
            sl.visualizerBounds = inner.removeFromTop(S(106.0f));
            inner.removeFromTop(S(12.0f));

            // Fila 4: 5 Knobs (LEVEL, PAN, HPF, LPF, ALIGN)
            auto knobRow = inner.removeFromTop(S(108.0f));
            const int colW = knobRow.getWidth() / 5;

            auto placeKnob = [&](juce::Slider& slider, juce::Label& label)
            {
                auto col = knobRow.removeFromLeft(colW).reduced(S(2.0f), 0);
                slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, tbW, tbH);
                slider.setBounds(col.removeFromTop(S(88.0f)));
                label.setFont(juce::FontOptions(lblFont, juce::Font::bold));
                label.setBounds(col.removeFromTop(S(18.0f)));
            };

            placeKnob(sl.levelSlider, sl.levelLabel);
            placeKnob(sl.panSlider,   sl.panLabel);
            placeKnob(sl.hpfSlider,   sl.hpfLabel);
            placeKnob(sl.lpfSlider,   sl.lpfLabel);
            placeKnob(sl.alignSlider, sl.alignLabel);

            inner.removeFromTop(S(8.0f));

            // Fila 5: Invertir Fase (Ø)
            auto ftr = inner.removeFromTop(S(26.0f));
            sl.phaseBtn.setBounds(ftr.removeFromLeft(S(175.0f)));
        }
    }

private:
    struct SlotUI
    {
        juce::ToggleButton activeBtn;
        juce::TextButton soloBtn { "S" };
        juce::TextButton prevBtn { "<" };
        juce::TextButton nextBtn { ">" };
        juce::ComboBox combo;
        juce::ToggleButton phaseBtn { juce::String::fromUTF8("Invertir Fase (Ø)") };

        juce::Slider levelSlider, panSlider, hpfSlider, lpfSlider, alignSlider;
        juce::Label levelLabel, panLabel, hpfLabel, lpfLabel, alignLabel;

        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> activeAtt, soloAtt, phaseAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> levelAtt, panAtt, hpfAtt, lpfAtt, alignAtt;

        juce::String fallbackName { "Sin IR" };
        DualIRLoader::IRSlotInfo info;
        juce::Rectangle<int> cardBounds;
        juce::Rectangle<int> visualizerBounds;
    };

    void setupSlot(int idx)
    {
        auto& sl = slots[idx];
        const bool isA = (idx == 0);

        sl.activeBtn.setButtonText(isA ? "IR A" : "IR B");
        sl.activeBtn.setColour(juce::ToggleButton::textColourId, juce::Colours::white);
        sl.activeBtn.setColour(juce::ToggleButton::tickColourId, juce::Colour(0xff38bdf8));
        addAndMakeVisible(sl.activeBtn);

        sl.soloBtn.setClickingTogglesState(true);
        sl.soloBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff1e293b));
        sl.soloBtn.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xfff59e0b));
        sl.soloBtn.setColour(juce::TextButton::textColourOffId, juce::Colour(0xffcbd5e1));
        sl.soloBtn.setColour(juce::TextButton::textColourOnId, juce::Colour(0xff0f172a));
        addAndMakeVisible(sl.soloBtn);

        addAndMakeVisible(sl.prevBtn);
        addAndMakeVisible(sl.nextBtn);
        sl.prevBtn.onClick = [this, idx] { stepSelection(idx, -1); };
        sl.nextBtn.onClick = [this, idx] { stepSelection(idx, +1); };

        sl.combo.setScrollWheelEnabled(true);
        sl.combo.onChange = [this, idx]
        {
            const int id = slots[idx].combo.getSelectedId();
            if (id <= 1)
            {
                if (onIRFileChosen)
                    onIRFileChosen(idx, juce::File());
            }
            else if ((id - 2) < filteredFiles.size())
            {
                if (onIRFileChosen)
                    onIRFileChosen(idx, filteredFiles.getReference(id - 2));
            }
        };
        addAndMakeVisible(sl.combo);

        sl.phaseBtn.setColour(juce::ToggleButton::textColourId, juce::Colours::white);
        sl.phaseBtn.setColour(juce::ToggleButton::tickColourId, juce::Colour(0xff38bdf8));
        addAndMakeVisible(sl.phaseBtn);

        auto cfgKnob = [this](juce::Slider& s, juce::Label& l, const juce::String& txt, const juce::String& suffix)
        {
            s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
            s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 54, 15);
            s.setScrollWheelEnabled(true);
            s.setTextValueSuffix(suffix);
            s.setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xff38bdf8));
            s.setColour(juce::Slider::textBoxTextColourId, juce::Colours::white);
            addAndMakeVisible(s);

            l.setText(txt, juce::dontSendNotification);
            l.setJustificationType(juce::Justification::centred);
            l.setColour(juce::Label::textColourId, juce::Colour(0xffe2e8f0));
            addAndMakeVisible(l);
        };

        cfgKnob(sl.levelSlider, sl.levelLabel, "LEVEL", " dB");
        cfgKnob(sl.panSlider,   sl.panLabel,   "PAN",   "");
        cfgKnob(sl.hpfSlider,   sl.hpfLabel,   "HPF",   " Hz");
        cfgKnob(sl.lpfSlider,   sl.lpfLabel,   "LPF",   " Hz");
        cfgKnob(sl.alignSlider, sl.alignLabel, "ALIGN", " ms");

        sl.activeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, isA ? ParamIDs::irAEnabled : ParamIDs::irBEnabled, sl.activeBtn);
        sl.soloAtt   = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, isA ? ParamIDs::irASolo    : ParamIDs::irBSolo,    sl.soloBtn);
        sl.phaseAtt  = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, isA ? ParamIDs::irAPhase   : ParamIDs::irBPhase,   sl.phaseBtn);

        sl.levelAtt  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, isA ? ParamIDs::irALevel   : ParamIDs::irBLevel,   sl.levelSlider);
        sl.panAtt    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, isA ? ParamIDs::irAPan     : ParamIDs::irBPan,     sl.panSlider);
        sl.hpfAtt    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, isA ? ParamIDs::irAHpf     : ParamIDs::irBHpf,     sl.hpfSlider);
        sl.lpfAtt    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, isA ? ParamIDs::irALpf     : ParamIDs::irBLpf,     sl.lpfSlider);
        sl.alignAtt  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, isA ? ParamIDs::irAAlignMs : ParamIDs::irBAlignMs, sl.alignSlider);
    }

    void applySearchFilter()
    {
        const auto q = searchBox.getText().trim().toLowerCase();
        filteredFiles.clear();

        for (const auto& f : allFiles)
        {
            if (q.isEmpty() || f.getFileNameWithoutExtension().toLowerCase().contains(q))
                filteredFiles.add(f);
        }

        rebuildCombo(0);
        rebuildCombo(1);
    }

    void rebuildCombo(int idx)
    {
        auto& sl = slots[idx];
        const auto prevSelection = sl.combo.getSelectedId() > 1 ? sl.combo.getText() : sl.fallbackName;

        sl.combo.clear(juce::dontSendNotification);
        sl.combo.addItem(idx == 0 ? "Sin IR (A)" : "Sin IR (B)", 1);

        int id = 2;
        int matchId = 1;
        for (const auto& f : filteredFiles)
        {
            const auto name = f.getFileNameWithoutExtension();
            sl.combo.addItem(name, id);
            if (name == prevSelection)
                matchId = id;
            ++id;
        }

        sl.combo.setSelectedId(matchId, juce::dontSendNotification);
        sl.combo.setTextWhenNothingSelected(sl.fallbackName);
    }

    void stepSelection(int idx, int delta)
    {
        auto& cb = slots[idx].combo;
        const int count = cb.getNumItems();
        if (count <= 1)
            return;

        int next = cb.getSelectedItemIndex() + delta;
        if (next < 1) next = count - 1;
        if (next >= count) next = 1;

        cb.setSelectedItemIndex(next, juce::sendNotificationSync);
    }

    void drawSlotCard(juce::Graphics& g, int idx, float s)
    {
        const auto& sl = slots[idx];
        const auto box = sl.cardBounds.toFloat();
        const bool isOn = sl.activeBtn.getToggleState();
        const bool isSolo = sl.soloBtn.getToggleState();

        juce::ColourGradient cardGrad(juce::Colour(0xff182133), box.getX(), box.getY(),
                                      juce::Colour(0xff101624), box.getX(), box.getBottom(), false);
        g.setGradientFill(cardGrad);
        g.fillRoundedRectangle(box, 12.0f * s);

        juce::Colour borderCol = isSolo ? juce::Colour(0xfff59e0b)
                                        : (isOn ? juce::Colour(0xff38bdf8).withAlpha(0.75f)
                                                : juce::Colours::white.withAlpha(0.18f));
        g.setColour(borderCol);
        g.drawRoundedRectangle(box, 12.0f * s, (isOn || isSolo) ? 1.6f * s : 1.0f * s);

        if (isOn || isSolo)
        {
            g.setColour(isSolo ? juce::Colour(0xfff59e0b) : juce::Colour(0xff38bdf8));
            g.fillRoundedRectangle(box.getX() + 18.0f * s, box.getY(), box.getWidth() - 36.0f * s, 2.6f * s, 1.2f * s);
        }

        drawFrequencyResponse(g, sl, s);

        // Metadatos técnicos abajo a la derecha
        juce::String meta = "Sin archivo cargado";
        if (sl.info.loaded)
        {
            meta = juce::String(sl.info.fileSampleRate / 1000.0, 1) + " kHz  |  "
                 + juce::String(sl.info.lengthMs, 1) + " ms  |  "
                 + juce::String(sl.info.numChannels) + " ch";
        }

        g.setColour(juce::Colour(0xff94a3b8));
        g.setFont(juce::FontOptions(juce::jlimit(9.5f, 15.0f, 11.5f * s)));
        g.drawText(meta,
                   sl.cardBounds.getX() + juce::roundToInt(16.0f * s),
                   sl.cardBounds.getBottom() - juce::roundToInt(34.0f * s),
                   sl.cardBounds.getWidth() - juce::roundToInt(32.0f * s),
                   juce::roundToInt(20.0f * s),
                   juce::Justification::centredRight);
    }

    void drawFrequencyResponse(juce::Graphics& g, const SlotUI& sl, float s)
    {
        const auto box = sl.visualizerBounds.toFloat();

        g.setColour(juce::Colour(0xff090d16));
        g.fillRoundedRectangle(box, 8.0f * s);
        g.setColour(juce::Colours::white.withAlpha(0.16f));
        g.drawRoundedRectangle(box, 8.0f * s, 1.0f);

        g.setColour(juce::Colours::white.withAlpha(0.06f));
        for (int i = 1; i <= 3; ++i)
        {
            const float y = box.getY() + box.getHeight() * (i / 4.0f);
            g.drawHorizontalLine((int)y, box.getX() + 6.0f, box.getRight() - 6.0f);
        }
        for (int i = 1; i <= 5; ++i)
        {
            const float x = box.getX() + box.getWidth() * (i / 6.0f);
            g.drawVerticalLine((int)x, box.getY() + 6.0f, box.getBottom() - 6.0f);
        }

        if (!sl.info.loaded || sl.info.freqCurve.empty())
        {
            g.setColour(juce::Colour(0xff94a3b8));
            g.setFont(juce::FontOptions(juce::jlimit(10.0f, 16.0f, 12.0f * s)));
            g.drawText("Respuesta en frecuencia del IR", box.toNearestInt(), juce::Justification::centred);
            return;
        }

        juce::Path strokePath;
        juce::Path fillPath;

        const float padX = 10.0f * s;
        const float padY = 10.0f * s;
        const float w = box.getWidth() - padX * 2.0f;
        const float h = box.getHeight() - padY * 2.0f;
        const int n = (int)sl.info.freqCurve.size();

        for (int i = 0; i < n; ++i)
        {
            const float x = box.getX() + padX + (w * i / (float)(n - 1));
            const float y = box.getBottom() - padY - (h * sl.info.freqCurve[i]);

            if (i == 0)
            {
                strokePath.startNewSubPath(x, y);
                fillPath.startNewSubPath(x, box.getBottom() - padY);
                fillPath.lineTo(x, y);
            }
            else
            {
                strokePath.lineTo(x, y);
                fillPath.lineTo(x, y);
            }
        }

        fillPath.lineTo(box.getRight() - padX, box.getBottom() - padY);
        fillPath.closeSubPath();

        const juce::Colour accent = sl.soloBtn.getToggleState() ? juce::Colour(0xfff59e0b) : juce::Colour(0xff38bdf8);
        juce::ColourGradient fillGrad(accent.withAlpha(0.32f), box.getX(), box.getY(),
                                      accent.withAlpha(0.02f), box.getX(), box.getBottom(), false);
        g.setGradientFill(fillGrad);
        g.fillPath(fillPath);

        g.setColour(accent);
        g.strokePath(strokePath, juce::PathStrokeType(2.0f * s));

        // Curva superpuesta de cortes HPF y LPF en tiempo real
        const float hpfHz = (float)sl.hpfSlider.getValue();
        const float lpfHz = (float)sl.lpfSlider.getValue();
        const float minLog = std::log10(20.0f);
        const float maxLog = std::log10(20000.0f);

        juce::Path filterPath;
        const int steps = 80;
        for (int i = 0; i <= steps; ++i)
        {
            const float normX = (float)i / (float)steps;
            const float freq = std::pow(10.0f, minLog + normX * (maxLog - minLog));
            float mag = 1.0f;
            if (hpfHz > 21.0f)
            {
                float r = hpfHz / freq;
                mag *= 1.0f / std::sqrt(1.0f + r * r * r * r);
            }
            if (lpfHz < 19900.0f)
            {
                float r = freq / lpfHz;
                mag *= 1.0f / std::sqrt(1.0f + r * r * r * r);
            }

            const float fx = box.getX() + padX + w * normX;
            const float fy = box.getBottom() - padY - h * (0.12f + 0.78f * mag);
            if (i == 0)
                filterPath.startNewSubPath(fx, fy);
            else
                filterPath.lineTo(fx, fy);
        }

        g.setColour(juce::Colour(0xfffbbf24).withAlpha(0.82f));
        g.strokePath(filterPath, juce::PathStrokeType(1.5f * s));
    }

    void parameterChanged(const juce::String& paramID, float newValue) override
    {
        if (newValue > 0.5f && (paramID == ParamIDs::irASolo || paramID == ParamIDs::irBSolo))
        {
            const juce::String otherId = (paramID == ParamIDs::irASolo) ? ParamIDs::irBSolo : ParamIDs::irASolo;
            if (auto* otherParam = apvts.getParameter(otherId))
                if (otherParam->getValue() > 0.5f)
                    otherParam->setValueNotifyingHost(0.0f);
        }
        juce::MessageManager::callAsync([this] { repaint(); });
    }

    void installHoverHelp()
    {
        if (!hoverCallback)
            return;

        auto bind = [this](juce::Component& c, const juce::String& desc)
        {
            auto b = std::make_unique<HoverHelpBinder>(hoverCallback, desc);
            c.addMouseListener(b.get(), true);
            hoverBinders.push_back(std::move(b));
        };

        bind(chooseFolderBtn, "Carpeta IRs: Elige la carpeta con tus archivos de respuesta a impulso (.wav).");
        bind(rescanBtn,       "Actualizar: Vuelve a escanear la carpeta de IRs para detectar nuevos archivos .wav.");
        bind(searchBox,       "Buscador IR: Filtra al instante tus archivos .wav por nombre, pantalla o microfono.");

        for (int i = 0; i < 2; ++i)
        {
            const juce::String tag = (i == 0) ? "IR A" : "IR B";
            bind(slots[i].activeBtn, tag + ": Activa o desactiva este cargador de impulso.");
            bind(slots[i].soloBtn,   tag + " Solo (S): Escucha unicamente este IR para comparar tonos rapidamente.");
            bind(slots[i].prevBtn,   tag + " Anterior (<): Carga el impulso anterior de la lista filtrada.");
            bind(slots[i].nextBtn,   tag + " Siguiente (>): Carga el siguiente impulso de la lista filtrada.");
            bind(slots[i].combo,     tag + ": Selecciona el archivo .wav de pantalla (compatible con rueda del raton).");
            bind(slots[i].levelSlider, tag + " LEVEL: Ajusta el volumen de salida de este impulso en dB.");
            bind(slots[i].panSlider,   tag + " PAN: Posiciona este impulso en el panorama estereo.");
            bind(slots[i].hpfSlider,   tag + " HPF: Filtro pasa-altos para limpiar subgraves embarrados.");
            bind(slots[i].lpfSlider,   tag + " LPF: Filtro pasa-bajos para domar agudos asperos o fizz.");
            bind(slots[i].alignSlider, tag + " ALIGN: Micro-retardo (0-20 ms) para alinear fase entre ambos micros.");
            bind(slots[i].phaseBtn,    tag + " Invertir Fase (Ø): Invierte la polaridad 180 grados.");
        }
    }

    juce::AudioProcessorValueTreeState& apvts;
    std::function<void(const juce::String&)> hoverCallback;
    std::vector<std::unique_ptr<HoverHelpBinder>> hoverBinders;

    juce::TextButton chooseFolderBtn { "Carpeta IRs..." };
    juce::TextButton rescanBtn       { "Actualizar" };
    juce::TextEditor searchBox;
    juce::Label folderPathLabel;

    juce::Array<juce::File> allFiles;
    juce::Array<juce::File> filteredFiles;

    SlotUI slots[2];

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CabIRViewComponent)
};
