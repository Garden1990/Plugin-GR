#include "PluginEditor.h"
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

RioaudioEditor::RioaudioEditor(RioaudioProcessor& p)
    : AudioProcessorEditor(&p),
      processor(p),
      preFxView(p.apvts, [this](const juce::String& desc) { setHoverDescription(desc); }),
      ampView(p.apvts, [this](const juce::String& desc) { setHoverDescription(desc); }),
      cabIrView(p.apvts, [this](const juce::String& desc) { setHoverDescription(desc); }),
      graphicEqView(p.apvts, [this](const juce::String& desc) { setHoverDescription(desc); }),
      postFxView(p.apvts, [this](const juce::String& desc) { setHoverDescription(desc); }),
      tunerOverlay(
          [this] { return processor.getDetectedPitchHz(); },
          [this] { return processor.getInputLevel(); },
          [this] { tunerOverlay.setVisible(false); tunerBtn.setToggleState(false, juce::dontSendNotification); })
{
    setLookAndFeel(&lnf);

    boundsConstrainer.setFixedAspectRatio((double)baseWidth / (double)baseHeight);
    boundsConstrainer.setMinimumSize(825, 510);
    boundsConstrainer.setMaximumSize(2200, 1360);
    setConstrainer(&boundsConstrainer);
    setResizable(true, true);
    setSize(baseWidth, baseHeight);

    resizerCorner = std::make_unique<juce::ResizableCornerComponent>(this, &boundsConstrainer);
    addAndMakeVisible(resizerCorner.get());

    // Fila superior: 5 pestanas de modulos + Oversampling
    const char* tabNames[5] = { "PRE FX", "AMPS", "CAB / IR", "EQ 9-BAND", "POST FX" };
    for (int i = 0; i < 5; ++i)
    {
        tabButtons[i].setButtonText(tabNames[i]);
        tabButtons[i].setClickingTogglesState(false);
        tabButtons[i].onClick = [this, i] { setActiveTab(i); };
        addAndMakeVisible(tabButtons[i]);
    }

    osLabel.setText("OS", juce::dontSendNotification);
    osLabel.setJustificationType(juce::Justification::centredRight);
    osLabel.setColour(juce::Label::textColourId, juce::Colour(0xffcbd5e1));
    addAndMakeVisible(osLabel);

    osCombo.addItemList({ "2x", "4x", "8x" }, 1);
    osCombo.setScrollWheelEnabled(true);
    addAndMakeVisible(osCombo);
    osAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(processor.apvts, ParamIDs::oversampleMode, osCombo);

    // Barra superior estilo Neural DSP (INPUT | GATE | INPUT MODE | PRESET BAR | DOUBLER | OUTPUT)
    auto setupHeaderTitle = [this](juce::Label& l, const juce::String& txt, juce::Justification just = juce::Justification::centred)
    {
        l.setText(txt, juce::dontSendNotification);
        l.setJustificationType(just);
        l.setColour(juce::Label::textColourId, juce::Colour(0xffe2e8f0));
        addAndMakeVisible(l);
    };

    setupHeaderTitle(inputHeaderLabel,     "INPUT");
    setupHeaderTitle(gateHeaderLabel,      "GATE", juce::Justification::centredRight);
    setupHeaderTitle(inputModeHeaderLabel, "INPUT MODE");
    setupHeaderTitle(doublerHeaderLabel,   "DOUBLER", juce::Justification::centredRight);
    setupHeaderTitle(outputHeaderLabel,    "OUTPUT");

    auto setupHeaderKnob = [this](juce::Slider& s, const juce::String& suffix, juce::Colour accent)
    {
        s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 58, 14);
        s.setTextValueSuffix(suffix);
        s.setScrollWheelEnabled(true);
        s.setColour(juce::Slider::rotarySliderFillColourId, accent);
        s.setColour(juce::Slider::thumbColourId, juce::Colour(0xff232732));
        s.setColour(juce::Slider::textBoxTextColourId, juce::Colour(0xffe2e8f0));
        addAndMakeVisible(s);
    };

    setupHeaderKnob(inputSlider,         " dB", juce::Colour(0xff38bdf8));
    setupHeaderKnob(gateThreshSlider,    " dB", juce::Colour(0xff38bdf8));
    setupHeaderKnob(doublerSpreadSlider, " ms", juce::Colour(0xffa855f7));
    setupHeaderKnob(outputSlider,        " dB", juce::Colour(0xff38bdf8));

    addAndMakeVisible(gateToggle);
    addAndMakeVisible(doublerToggle);

    inputAtt         = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.apvts, ParamIDs::inputGain, inputSlider);
    gateThreshAtt    = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.apvts, ParamIDs::gateThreshold, gateThreshSlider);
    gateOnAtt        = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.apvts, ParamIDs::gateEnabled, gateToggle);
    doublerSpreadAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.apvts, ParamIDs::doublerSpread, doublerSpreadSlider);
    doublerOnAtt     = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.apvts, ParamIDs::doublerEnabled, doublerToggle);
    outputAtt        = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.apvts, ParamIDs::outputGain, outputSlider);

    // Input Mode compacto (toggle STEREO / MONO)
    auto syncInputModeUI = [this](bool isStereo)
    {
        inputModeBtn.setButtonText(isStereo ? "STEREO" : "MONO");
        inputModeBtn.setToggleState(isStereo, juce::dontSendNotification);
    };
    inputModeBtn.setClickingTogglesState(false);
    inputModeBtn.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff1e293b));
    inputModeBtn.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xff0284c7));
    inputModeBtn.setColour(juce::TextButton::textColourOffId, juce::Colour(0xffe2e8f0));
    inputModeBtn.setColour(juce::TextButton::textColourOnId, juce::Colours::white);
    inputModeBtn.onClick = [this, syncInputModeUI]
    {
        const bool currentStereo = processor.apvts.getRawParameterValue(ParamIDs::inputStereo)->load() > 0.5f;
        const bool nextStereo = !currentStereo;
        if (auto* p = processor.apvts.getParameter(ParamIDs::inputStereo))
            p->setValueNotifyingHost(nextStereo ? 1.0f : 0.0f);
        syncInputModeUI(nextStereo);
        repaint();
    };
    addAndMakeVisible(inputModeBtn);
    syncInputModeUI(processor.apvts.getRawParameterValue(ParamIDs::inputStereo)->load() > 0.5f);

    // Barra central de Presets en una sola fila limpia: [<-] [->] [Dropdown] [SAVE] [...]
    auto styleMiniActionBtn = [this](juce::TextButton& b, bool primary = false)
    {
        b.setColour(juce::TextButton::buttonColourId, primary ? juce::Colour(0xff1e293b) : juce::Colour(0xff141926));
        b.setColour(juce::TextButton::textColourOffId, juce::Colour(0xffe2e8f0));
        addAndMakeVisible(b);
    };
    styleMiniActionBtn(prevPresetBtn);
    styleMiniActionBtn(nextPresetBtn);
    styleMiniActionBtn(savePresetBtn, true);
    styleMiniActionBtn(presetMenuBtn);

    presetCombo.setScrollWheelEnabled(true);
    addAndMakeVisible(presetCombo);

    presetCombo.onChange = [this, syncInputModeUI]
    {
        int id = presetCombo.getSelectedId();
        if (id >= 2 && (id - 2) < presetFiles.size())
        {
            processor.loadPresetFromFile(presetFiles.getReference(id - 2));
            syncInputModeUI(processor.apvts.getRawParameterValue(ParamIDs::inputStereo)->load() > 0.5f);
            refreshCabIRView();
        }
    };

    prevPresetBtn.onClick = [this]
    {
        int count = presetCombo.getNumItems();
        if (count <= 1) return;
        int next = presetCombo.getSelectedItemIndex() - 1;
        if (next < 1) next = count - 1;
        presetCombo.setSelectedItemIndex(next, juce::sendNotificationSync);
    };

    nextPresetBtn.onClick = [this]
    {
        int count = presetCombo.getNumItems();
        if (count <= 1) return;
        int next = presetCombo.getSelectedItemIndex() + 1;
        if (next >= count) next = 1;
        presetCombo.setSelectedItemIndex(next, juce::sendNotificationSync);
    };

    savePresetBtn.onClick = [this] { overwriteCurrentPreset(); };
    presetMenuBtn.onClick = [this]
    {
        juce::PopupMenu menu;
        menu.addItem(1, "Guardar como (.rio)...");
        menu.addItem(2, "Eliminar preset actual", presetCombo.getSelectedId() >= 2);
        menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&presetMenuBtn),
            [this](int result)
            {
                if (result == 1)
                    savePresetDialog();
                else if (result == 2)
                    deleteCurrentPreset();
            });
    };
    refreshPresetsCombo();

    // Modulos centrales
    addAndMakeVisible(preFxView);
    addAndMakeVisible(ampView);
    addAndMakeVisible(cabIrView);
    addAndMakeVisible(graphicEqView);
    graphicEqView.onAutoMatchRequested = [this]
    {
        processor.applyAutoMatchEq();
        setHoverDescription("AUTO-MATCH aplicado: curva equilibrada de guitarra calculada sobre tu señal.");
    };
    addAndMakeVisible(postFxView);

    cabIrView.onChooseFolder = [this]
    {
        folderChooser = std::make_unique<juce::FileChooser>("Selecciona tu carpeta de IRs (.wav)", processor.getIRFolder());
        folderChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
            [this](const juce::FileChooser& fc)
            {
                auto dir = fc.getResult();
                if (dir.isDirectory())
                {
                    processor.setIRFolder(dir);
                    refreshCabIRView();
                }
            });
    };

    cabIrView.onRescanFolder = [this]
    {
        processor.rescanIRFolder();
        refreshCabIRView();
    };

    cabIrView.onIRFileChosen = [this](int slotIndex, const juce::File& file)
    {
        if (slotIndex == 0)
        {
            processor.loadIRSlotA(file);
            cabIrView.updateSlotInfo(0, processor.getIRSlotInfoA(), processor.getCurrentIRNameA());
        }
        else if (slotIndex == 1)
        {
            processor.loadIRSlotB(file);
            cabIrView.updateSlotInfo(1, processor.getIRSlotInfoB(), processor.getCurrentIRNameB());
        }
    };

    tunerBtn.setClickingTogglesState(true);
    tunerBtn.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xff22c55e));
    tunerBtn.setColour(juce::TextButton::textColourOnId, juce::Colour(0xff0f172a));
    tunerBtn.onClick = [this]
    {
        bool show = tunerBtn.getToggleState();
        tunerOverlay.setVisible(show);
        if (show)
            tunerOverlay.toFront(true);
    };
    addAndMakeVisible(tunerBtn);

    addAndMakeVisible(audioSettingsBtn);
    audioSettingsBtn.onClick = [this] { openAudioSettingsIfStandalone(); };

    limiterBtn.setClickingTogglesState(true);
    limiterBtn.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xff0284c7));
    limiterBtn.setColour(juce::TextButton::textColourOnId, juce::Colours::white);
    addAndMakeVisible(limiterBtn);
    limiterOnAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.apvts, ParamIDs::limiterEnabled, limiterBtn);

    helpDescriptionLabel.setJustificationType(juce::Justification::centredLeft);
    helpDescriptionLabel.setColour(juce::Label::textColourId, juce::Colours::white);
    addAndMakeVisible(helpDescriptionLabel);
    setHoverDescription({});

    addChildComponent(tunerOverlay);

    installGlobalHoverHelp();
    refreshCabIRView();
    setActiveTab(1);
    startTimerHz(25);
}

RioaudioEditor::~RioaudioEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void RioaudioEditor::timerCallback()
{
    float inL = processor.getInputLevel();
    float outL = processor.getOutputLevel();
    if (std::abs(inL - meterIn) > 0.005f || std::abs(outL - meterOut) > 0.005f)
    {
        meterIn = inL;
        meterOut = outL;
        const float scale = (float)getWidth() / (float)baseWidth;
        repaint(0, 0, getWidth(), juce::roundToInt(132.0f * scale));
    }

    const bool st = processor.apvts.getRawParameterValue(ParamIDs::inputStereo)->load() > 0.5f;
    if (inputModeBtn.getToggleState() != st)
    {
        inputModeBtn.setToggleState(st, juce::dontSendNotification);
        inputModeBtn.setButtonText(st ? "STEREO" : "MONO");
    }
}

void RioaudioEditor::setHoverDescription(const juce::String& text)
{
    if (text.isEmpty())
        helpDescriptionLabel.setText("RIOAUDIO  |  Pasa el cursor sobre cualquier control o boton para ver su funcion.", juce::dontSendNotification);
    else
        helpDescriptionLabel.setText(text, juce::dontSendNotification);
}

void RioaudioEditor::installGlobalHoverHelp()
{
    auto addHelp = [this](juce::Component& c, const juce::String& desc)
    {
        auto b = std::make_unique<HoverHelpBinder>([this](const juce::String& s) { setHoverDescription(s); }, desc);
        c.addMouseListener(b.get(), true);
        helpBinders.push_back(std::move(b));
    };

    addHelp(tabButtons[0], "PRE FX: Puerta de ruido y pedales previos (haz clic en el footswitch de cada pedal para activarlo).");
    addHelp(tabButtons[1], "AMPS: Selecciona y ajusta los 9 amplificadores con su estetica y controles dedicados.");
    addHelp(tabButtons[2], "CAB / IR: Cargador dual de impulsos con buscador, curva de frecuencia, HPF/LPF y alineacion.");
    addHelp(tabButtons[3], "EQ 9-BAND: Ecualizador grafico de 9 bandas con filtros HPF/LPF y curva visual en tiempo real.");
    addHelp(tabButtons[4], "POST FX: Pedales posteriores de Delay (Tape/Digital/Ping-Pong), Reverb de estudio y Chorus estereo.");

    addHelp(inputSlider,         "INPUT: Ajusta la ganancia de entrada antes de entrar al procesamiento de Rioaudio.");
    addHelp(gateThreshSlider,    "GATE THRESH: Umbral en dB de la puerta de ruido inteligente global.");
    addHelp(gateToggle,          "GATE ON/OFF: Activa o desactiva rapidamente la puerta de ruido desde la barra superior.");
    addHelp(inputModeBtn,        "INPUT MODE: Alterna entre STEREO (canales L/R independientes) y MONO (canal 1 duplicado a ambos lados).");
    addHelp(prevPresetBtn,       "Preset anterior: Carga el preset anterior de la lista.");
    addHelp(nextPresetBtn,       "Preset siguiente: Carga el siguiente preset de la lista.");
    addHelp(savePresetBtn,       "SAVE: Sobrescribe el preset actual con los cambios realizados.");
    addHelp(presetMenuBtn,       "Mas opciones de preset: Guardar como (.rio) o eliminar el preset actual.");
    addHelp(presetCombo,         "Presets: Selecciona tus sonidos guardados en Documentos/Rioaudio_Presets.");
    addHelp(doublerToggle,       "DOUBLER ON/OFF: Activa el duplicador estereo para ensanchar guitarras ritmicas.");
    addHelp(doublerSpreadSlider, "DOUBLER SPREAD: Ajusta el micro-retardo estereo (1 a 25 ms) entre canal izquierdo y derecho.");
    addHelp(outputSlider,        "OUTPUT: Ajusta el nivel general de salida de Rioaudio.");
    addHelp(osCombo,             "OVERSAMPLING: Elige 2x para baja latencia en directo o 4x / 8x para maxima definicion.");
    addHelp(tunerBtn,            "TUNER: Abre o cierra el afinador cromatico en tiempo real.");
    addHelp(audioSettingsBtn,    "Audio Settings: Abre la configuracion de dispositivo de audio y tamaño de buffer en modo Standalone.");
    addHelp(limiterBtn,          "LIMITER: Limitador transparente de seguridad (-0.3 dBFS) en la salida para evitar saturacion digital.");
}

void RioaudioEditor::refreshPresetsCombo()
{
    presetFiles = processor.getAvailablePresets();
    presetCombo.clear(juce::dontSendNotification);
    presetCombo.addItem(processor.getCurrentPresetName(), 1);

    auto baseDir = processor.getPresetsFolder();
    int id = 2;
    int selectedId = 1;
    for (const auto& f : presetFiles)
    {
        juce::String rel = f.getRelativePathFrom(baseDir);
        juce::String label = rel.replaceCharacter('\\', '/');
        if (label.endsWithIgnoreCase(".rio"))
            label = label.dropLastCharacters(4);

        auto cleanName = f.getFileNameWithoutExtension();
        presetCombo.addItem(label, id);
        if (label == processor.getCurrentPresetName() || cleanName == processor.getCurrentPresetName())
            selectedId = id;
        ++id;
    }
    presetCombo.setSelectedId(selectedId, juce::dontSendNotification);
}

void RioaudioEditor::overwriteCurrentPreset()
{
    int id = presetCombo.getSelectedId();
    if (id >= 2 && (id - 2) < presetFiles.size())
    {
        processor.savePresetToFile(presetFiles.getReference(id - 2));
        setHoverDescription("Preset guardado: " + processor.getCurrentPresetName());
    }
    else
    {
        savePresetDialog();
    }
}

void RioaudioEditor::deleteCurrentPreset()
{
    int id = presetCombo.getSelectedId();
    if (id >= 2 && (id - 2) < presetFiles.size())
    {
        processor.deletePresetFile(presetFiles.getReference(id - 2));
        refreshPresetsCombo();
        setHoverDescription("Preset eliminado.");
    }
}

void RioaudioEditor::savePresetDialog()
{
    presetChooser = std::make_unique<juce::FileChooser>(
        "Guardar Preset de Rioaudio (.rio)",
        processor.getPresetsFolder().getChildFile("Rock").getChildFile("MiPreset.rio"),
        "*.rio");

    presetChooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
        [this](const juce::FileChooser& fc)
        {
            auto file = fc.getResult();
            if (file != juce::File())
            {
                auto target = file.withFileExtension(".rio");
                target.getParentDirectory().createDirectory();
                processor.savePresetToFile(target);
                refreshPresetsCombo();
            }
        });
}

void RioaudioEditor::setActiveTab(int index)
{
    activeTab = index;
    for (int i = 0; i < 5; ++i)
        tabButtons[i].setToggleState(i == activeTab, juce::dontSendNotification);

    preFxView.setVisible(activeTab == 0);
    ampView.setVisible(activeTab == 1);
    cabIrView.setVisible(activeTab == 2);
    graphicEqView.setVisible(activeTab == 3);
    postFxView.setVisible(activeTab == 4);

    repaint();
}

void RioaudioEditor::refreshCabIRView()
{
    cabIrView.updateFromProcessor(
        processor.getIRFolder(),
        processor.getAvailableIRFiles(),
        processor.getCurrentIRNameA(),
        processor.getCurrentIRNameB(),
        processor.getIRSlotInfoA(),
        processor.getIRSlotInfoB()
    );
}

void RioaudioEditor::openAudioSettingsIfStandalone()
{
    if (auto* holder = juce::StandalonePluginHolder::getInstance())
        holder->showAudioSettingsDialog();
    else
        juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::InfoIcon,
            "Ajustes de Audio",
            "En modo VST3, la tarjeta de sonido y el Sample Rate los gestiona tu DAW.");
}

void RioaudioEditor::paint(juce::Graphics& g)
{
    const float scale = (float)getWidth() / (float)baseWidth;
    SuiteLookAndFeel::drawPluginBackground(g, getLocalBounds());

    // Cabecera de 2 niveles estilo Neural DSP (126px base)
    const int row1H = juce::roundToInt(40.0f * scale);
    const int topH  = juce::roundToInt(126.0f * scale);

    // Franja superior de pestanas
    g.setColour(juce::Colour(0xff090c14).withAlpha(0.88f));
    g.fillRect(0, 0, getWidth(), row1H);
    g.setColour(juce::Colours::white.withAlpha(0.12f));
    g.fillRect(0, row1H - 1, getWidth(), 1);

    // Franja principal de controles globales (INPUT | GATE | INPUT MODE | PRESETS | DOUBLER | OUTPUT)
    g.setColour(juce::Colour(0xff10141f).withAlpha(0.84f));
    g.fillRect(0, row1H, getWidth(), topH - row1H);
    g.setColour(juce::Colours::white.withAlpha(0.20f));
    g.fillRect(0, topH - 1, getWidth(), 1);

    // Logo RIOAUDIO en fila 1
    g.setColour(juce::Colours::white);
    g.setFont(juce::FontOptions(17.0f * scale, juce::Font::bold));
    g.drawText("RIOAUDIO", juce::roundToInt(18.0f * scale), juce::roundToInt(7.0f * scale),
               juce::roundToInt(130.0f * scale), juce::roundToInt(26.0f * scale), juce::Justification::left);

    // Separadores verticales sutiles entre bloques estilo Neural DSP
    auto drawSep = [&](float x)
    {
        g.setColour(juce::Colours::white.withAlpha(0.14f));
        g.fillRect(x, (float)row1H + 10.0f * scale, 1.0f, (float)(topH - row1H) - 20.0f * scale);
    };
    drawSep(118.0f * scale);
    drawSep(236.0f * scale);
    drawSep(348.0f * scale);
    drawSep((float)getWidth() - 236.0f * scale);
    drawSep((float)getWidth() - 118.0f * scale);

    // Medidores de nivel estilo compresor junto a INPUT y OUTPUT
    auto drawCompressorMeter = [&](float x, float y, float w, float h, float level)
    {
        g.setColour(juce::Colour(0xff070a12));
        g.fillRoundedRectangle(x, y, w, h, 3.0f * scale);
        g.setColour(juce::Colours::white.withAlpha(0.18f));
        g.drawRoundedRectangle(x, y, w, h, 3.0f * scale, 1.0f);

        float db = juce::Decibels::gainToDecibels(juce::jmax(level, 1e-5f), -60.0f);
        float norm = juce::jlimit(0.0f, 1.0f, (db + 48.0f) / 48.0f);

        const int numSegs = 14;
        const float pad = 2.0f * scale;
        const float gap = 1.5f * scale;
        const float innerH = h - pad * 2.0f;
        const float segH = (innerH - gap * (numSegs - 1)) / (float)numSegs;
        const float segW = w - pad * 2.0f;

        for (int i = 0; i < numSegs; ++i)
        {
            float frac = (float)(i + 1) / (float)numSegs;
            bool lit = norm >= (frac - (0.5f / (float)numSegs));

            juce::Colour segCol = (i >= 12) ? juce::Colour(0xffef4444)
                                : (i >= 9)  ? juce::Colour(0xfff59e0b)
                                            : juce::Colour(0xff22c55e);

            float sy = y + h - pad - (i + 1) * segH - i * gap;
            g.setColour(lit ? segCol : segCol.darker(2.8f).withAlpha(0.45f));
            g.fillRoundedRectangle(x + pad, sy, segW, segH, 1.2f * scale);
        }
    };

    const float meterY = (float)row1H + 9.0f * scale;
    const float meterH = (float)(topH - row1H) - 18.0f * scale;
    drawCompressorMeter(14.0f * scale, meterY, 9.0f * scale, meterH, meterIn);
    drawCompressorMeter((float)getWidth() - 23.0f * scale, meterY, 9.0f * scale, meterH, meterOut);

    // Barra inferior
    const int bottomH = juce::roundToInt(42.0f * scale);
    auto bottomRect = juce::Rectangle<int>(0, getHeight() - bottomH, getWidth(), bottomH);
    g.setColour(juce::Colour(0xff0b0e17).withAlpha(0.88f));
    g.fillRect(bottomRect);
    g.setColour(juce::Colours::white.withAlpha(0.22f));
    g.fillRect(0, getHeight() - bottomH, getWidth(), 1);


}

void RioaudioEditor::resized()
{
    const float s = (float)getWidth() / (float)baseWidth;
    auto S = [s](float v) { return juce::roundToInt(v * s); };

    const int row1H = S(40.0f);
    const int topH  = S(126.0f);
    const int bottomH = S(42.0f);

    // FILA 1: 5 Pestanas centradas + OS a la derecha
    int tabW = S(114.0f);
    int startX = (getWidth() - tabW * 5) / 2;
    for (int i = 0; i < 5; ++i)
        tabButtons[i].setBounds(startX + i * tabW + S(3.0f), S(6.0f), tabW - S(6.0f), S(28.0f));

    osLabel.setFont(juce::FontOptions(juce::jlimit(9.0f, 14.0f, 10.5f * s), juce::Font::bold));
    osLabel.setBounds(getWidth() - S(156.0f), S(7.0f), S(28.0f), S(26.0f));
    osCombo.setBounds(getWidth() - S(124.0f), S(7.0f), S(100.0f), S(26.0f));

    // FILA 2: Barra global estilo Neural DSP
    const float hdrFont = juce::jlimit(8.5f, 14.0f, 10.2f * s);
    const int tbW = S(56.0f);
    const int tbH = S(14.0f);
    const int yHdr = row1H + S(6.0f);
    const int yKnob = row1H + S(22.0f);
    const int knobH = S(56.0f);

    // 1. INPUT (x: 28 .. 114)
    inputHeaderLabel.setFont(juce::FontOptions(hdrFont, juce::Font::bold));
    inputHeaderLabel.setBounds(S(28.0f), yHdr, S(86.0f), S(15.0f));
    inputSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, tbW, tbH);
    inputSlider.setBounds(S(28.0f), yKnob, S(86.0f), knobH);

    // 2. GATE + Pill Switch (x: 122 .. 232)
    gateHeaderLabel.setFont(juce::FontOptions(hdrFont, juce::Font::bold));
    gateHeaderLabel.setBounds(S(126.0f), yHdr, S(54.0f), S(15.0f));
    gateToggle.setBounds(S(186.0f), yHdr + S(1.0f), S(30.0f), S(13.0f));
    gateThreshSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, tbW, tbH);
    gateThreshSlider.setBounds(S(134.0f), yKnob, S(86.0f), knobH);

    // 3. INPUT MODE compacto (x: 242 .. 344)
    inputModeHeaderLabel.setFont(juce::FontOptions(hdrFont, juce::Font::bold));
    inputModeHeaderLabel.setBounds(S(242.0f), yHdr, S(100.0f), S(15.0f));
    inputModeBtn.setBounds(S(250.0f), row1H + S(33.0f), S(84.0f), S(28.0f));

    // 4. PRESET BAR CENTRAL en una sola fila (x: 362 .. width - 250)
    const int presetLeft = S(362.0f);
    const int presetRight = getWidth() - S(250.0f);
    const int presetW = presetRight - presetLeft;
    const int barY = row1H + S(31.0f);
    const int barH = S(32.0f);
    const int navW = S(30.0f);
    const int saveW = S(58.0f);
    const int menuW = S(30.0f);
    const int gap = S(5.0f);

    prevPresetBtn.setBounds(presetLeft, barY, navW, barH);
    nextPresetBtn.setBounds(presetLeft + navW + gap, barY, navW, barH);
    presetMenuBtn.setBounds(presetRight - menuW, barY, menuW, barH);
    savePresetBtn.setBounds(presetRight - menuW - gap - saveW, barY, saveW, barH);

    const int comboX = presetLeft + (navW + gap) * 2;
    const int comboW = juce::jmax(S(120.0f), (presetRight - menuW - gap - saveW - gap) - comboX);
    presetCombo.setBounds(comboX, barY, comboW, barH);

    // 5. DOUBLER + Pill Switch (x: width - 232 .. width - 122)
    const int dblX = getWidth() - S(232.0f);
    doublerHeaderLabel.setFont(juce::FontOptions(hdrFont, juce::Font::bold));
    doublerHeaderLabel.setBounds(dblX + S(2.0f), yHdr, S(68.0f), S(15.0f));
    doublerToggle.setBounds(dblX + S(74.0f), yHdr + S(1.0f), S(30.0f), S(13.0f));
    doublerSpreadSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, tbW, tbH);
    doublerSpreadSlider.setBounds(dblX + S(12.0f), yKnob, S(86.0f), knobH);

    // 6. OUTPUT (x: width - 114 .. width - 28)
    const int outX = getWidth() - S(114.0f);
    outputHeaderLabel.setFont(juce::FontOptions(hdrFont, juce::Font::bold));
    outputHeaderLabel.setBounds(outX, yHdr, S(86.0f), S(15.0f));
    outputSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, tbW, tbH);
    outputSlider.setBounds(outX, yKnob, S(86.0f), knobH);

    // Area central de modulos
    auto centerArea = juce::Rectangle<int>(0, topH + S(2.0f), getWidth(), getHeight() - topH - bottomH - S(4.0f));
    preFxView.setBounds(centerArea);
    ampView.setBounds(centerArea);
    cabIrView.setBounds(centerArea);
    graphicEqView.setBounds(centerArea);
    postFxView.setBounds(centerArea);

    // Barra inferior: TUNER + Audio Settings + Ayuda contextual
    int botY = getHeight() - bottomH + S(6.0f);
    int botH = bottomH - S(12.0f);
    tunerBtn.setBounds(S(14.0f), botY, S(82.0f), botH);
    audioSettingsBtn.setBounds(S(102.0f), botY, S(128.0f), botH);
    limiterBtn.setBounds(S(236.0f), botY, S(78.0f), botH);
    helpDescriptionLabel.setFont(juce::FontOptions(juce::jlimit(11.5f, 20.0f, 14.0f * s), juce::Font::bold));
    helpDescriptionLabel.setBounds(S(326.0f), botY, getWidth() - S(360.0f), botH);

    tunerOverlay.setBounds(getLocalBounds());

    if (resizerCorner != nullptr)
        resizerCorner->setBounds(getWidth() - S(22.0f), getHeight() - S(22.0f), S(22.0f), S(22.0f));
}
