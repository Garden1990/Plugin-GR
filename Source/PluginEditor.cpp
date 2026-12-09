#include "PluginEditor.h"
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

RioaudioEditor::RioaudioEditor(RioaudioProcessor& p)
    : AudioProcessorEditor(&p),
      processor(p),
      preFxView(p.apvts, [this](const juce::String& desc) { setHoverDescription(desc); }),
      ampView(p.apvts, [this](const juce::String& desc) { setHoverDescription(desc); }),
      cabIrView(p.apvts, [this](const juce::String& desc) { setHoverDescription(desc); }),
      tunerOverlay(
          [this] { return processor.getDetectedPitchHz(); },
          [this] { return processor.getInputLevel(); },
          [this] { tunerOverlay.setVisible(false); tunerBtn.setToggleState(false, juce::dontSendNotification); })
{
    setLookAndFeel(&lnf);

    boundsConstrainer.setFixedAspectRatio((double)baseWidth / (double)baseHeight);
    boundsConstrainer.setMinimumSize(795, 495);
    boundsConstrainer.setMaximumSize(2120, 1320);
    setConstrainer(&boundsConstrainer);
    setResizable(true, true);
    setSize(baseWidth, baseHeight);

    resizerCorner = std::make_unique<juce::ResizableCornerComponent>(this, &boundsConstrainer);
    addAndMakeVisible(resizerCorner.get());

    const char* tabNames[5] = { "PRE FX", "AMPS", "CAB / IR", "EQ 9-BAND", "POST FX" };
    for (int i = 0; i < 5; ++i)
    {
        tabButtons[i].setButtonText(tabNames[i]);
        tabButtons[i].setClickingTogglesState(false);
        tabButtons[i].onClick = [this, i] { setActiveTab(i); };
        addAndMakeVisible(tabButtons[i]);
    }

    auto setupRotary = [this](juce::Slider& s)
    {
        s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 52, 14);
        s.setScrollWheelEnabled(true);
        addAndMakeVisible(s);
    };

    setupRotary(inputSlider);
    setupRotary(outputSlider);
    inputLabel.setText("INPUT", juce::dontSendNotification);
    inputLabel.setJustificationType(juce::Justification::centred);
    inputLabel.setColour(juce::Label::textColourId, juce::Colour(0xffcbd5e1));
    outputLabel.setText("OUTPUT", juce::dontSendNotification);
    outputLabel.setJustificationType(juce::Justification::centred);
    outputLabel.setColour(juce::Label::textColourId, juce::Colour(0xffcbd5e1));
    addAndMakeVisible(inputLabel);
    addAndMakeVisible(outputLabel);

    inputAtt  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.apvts, ParamIDs::inputGain, inputSlider);
    outputAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.apvts, ParamIDs::outputGain, outputSlider);

    // Selector de Presets unificado en cabecera
    addAndMakeVisible(prevPresetBtn);
    addAndMakeVisible(presetCombo);
    addAndMakeVisible(nextPresetBtn);
    addAndMakeVisible(savePresetBtn);

    presetCombo.setScrollWheelEnabled(true);
    presetCombo.onChange = [this]
    {
        int id = presetCombo.getSelectedId();
        if (id >= 2 && (id - 2) < presetFiles.size())
        {
            processor.loadPresetFromFile(presetFiles.getReference(id - 2));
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

    savePresetBtn.onClick = [this] { savePresetDialog(); };
    refreshPresetsCombo();

    osLabel.setText("OS", juce::dontSendNotification);
    osLabel.setJustificationType(juce::Justification::centredRight);
    osLabel.setColour(juce::Label::textColourId, juce::Colour(0xffcbd5e1));
    addAndMakeVisible(osLabel);

    osCombo.addItemList({ "2x", "4x", "8x" }, 1);
    osCombo.setScrollWheelEnabled(true);
    addAndMakeVisible(osCombo);
    osAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(processor.apvts, ParamIDs::oversampleMode, osCombo);

    addAndMakeVisible(preFxView);
    addAndMakeVisible(ampView);
    addAndMakeVisible(cabIrView);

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
        repaint(0, 0, getWidth(), juce::roundToInt(96.0f * scale));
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
    addHelp(tabButtons[3], "EQ 9-BAND: Ecualizador grafico de 9 bandas con filtros pasa-altos y pasa-bajos.");
    addHelp(tabButtons[4], "POST FX: Efectos posteriores (Chorus, Delay, Reverb y Doubler estereo).");

    addHelp(prevPresetBtn, "Preset anterior: Carga el preset guardado anterior.");
    addHelp(nextPresetBtn, "Preset siguiente: Carga el siguiente preset guardado.");
    addHelp(presetCombo,   "Presets: Selecciona tus sonidos guardados en Documentos/Rioaudio_Presets.");
    addHelp(savePresetBtn, "Guardar Preset: Guarda toda la configuracion actual de pedales, ampli e IRs.");

    addHelp(inputSlider, "INPUT: Ajusta la ganancia de entrada antes de entrar al procesamiento de Rioaudio.");
    addHelp(outputSlider, "OUTPUT: Ajusta el nivel general de salida de Rioaudio.");
    addHelp(osCombo, "OVERSAMPLING: Elige 2x para baja latencia en directo o 4x / 8x para maxima definicion.");
    addHelp(tunerBtn, "TUNER: Abre o cierra el afinador cromatico en tiempo real.");
    addHelp(audioSettingsBtn, "Audio Settings: Abre la configuracion de dispositivo de audio y tamaño de buffer en modo Standalone.");
}

void RioaudioEditor::refreshPresetsCombo()
{
    presetFiles = processor.getAvailablePresets();
    presetCombo.clear(juce::dontSendNotification);
    presetCombo.addItem(processor.getCurrentPresetName(), 1);

    int id = 2;
    int selectedId = 1;
    for (const auto& f : presetFiles)
    {
        auto name = f.getFileNameWithoutExtension();
        presetCombo.addItem(name, id);
        if (name == processor.getCurrentPresetName())
            selectedId = id;
        ++id;
    }
    presetCombo.setSelectedId(selectedId, juce::dontSendNotification);
}

void RioaudioEditor::savePresetDialog()
{
    presetChooser = std::make_unique<juce::FileChooser>(
        "Guardar Preset de Rioaudio (.rio)",
        processor.getPresetsFolder().getChildFile("MiPreset.rio"),
        "*.rio");

    presetChooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
        [this](const juce::FileChooser& fc)
        {
            auto file = fc.getResult();
            if (file != juce::File())
            {
                auto target = file.withFileExtension(".rio");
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

    // Cabecera compacta unificada (92px base) estilo estudio moderno
    const int topH = juce::roundToInt(92.0f * scale);
    g.setColour(juce::Colour(0xff0b0e17).withAlpha(0.76f));
    g.fillRect(0, 0, getWidth(), topH);
    g.setColour(juce::Colours::white.withAlpha(0.18f));
    g.fillRect(0, topH - 1, getWidth(), 1);

    // Logo RIOAUDIO
    g.setColour(juce::Colours::white);
    g.setFont(juce::FontOptions(17.5f * scale, juce::Font::bold));
    g.drawText("RIOAUDIO", juce::roundToInt(18.0f * scale), juce::roundToInt(10.0f * scale),
               juce::roundToInt(125.0f * scale), juce::roundToInt(26.0f * scale), juce::Justification::left);

    // Medidores de nivel estilo compresor (segmentos LED con escala de dB) junto a INPUT y OUTPUT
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

            juce::Colour segCol = (i >= 12) ? juce::Colour(0xffef4444)   // Rojo clip (> -3 dB)
                                : (i >= 9)  ? juce::Colour(0xfff59e0b)   // Ambar (-12 a -3 dB)
                                            : juce::Colour(0xff22c55e);  // Verde señal optima

            float sy = y + h - pad - (i + 1) * segH - i * gap;
            g.setColour(lit ? segCol : segCol.darker(2.8f).withAlpha(0.45f));
            g.fillRoundedRectangle(x + pad, sy, segW, segH, 1.2f * scale);
        }
    };

    drawCompressorMeter(16.0f * scale, 14.0f * scale, 9.0f * scale, 70.0f * scale, meterIn);
    drawCompressorMeter((float)getWidth() - 25.0f * scale, 14.0f * scale, 9.0f * scale, 70.0f * scale, meterOut);

    // Barra inferior
    const int bottomH = juce::roundToInt(44.0f * scale);
    auto bottomRect = juce::Rectangle<int>(0, getHeight() - bottomH, getWidth(), bottomH);
    g.setColour(juce::Colour(0xff0b0e17).withAlpha(0.86f));
    g.fillRect(bottomRect);
    g.setColour(juce::Colours::white.withAlpha(0.22f));
    g.fillRect(0, getHeight() - bottomH, getWidth(), 1);

    if (activeTab > 2)
    {
        auto box = getLocalBounds().reduced(juce::roundToInt(120.0f * scale), juce::roundToInt(220.0f * scale)).toFloat();
        g.setColour(juce::Colour(0xff10141f).withAlpha(0.84f));
        g.fillRoundedRectangle(box, 12.0f * scale);
        g.setColour(juce::Colours::white.withAlpha(0.24f));
        g.drawRoundedRectangle(box, 12.0f * scale, 1.2f);

        g.setColour(juce::Colours::white);
        g.setFont(juce::FontOptions(18.0f * scale, juce::Font::bold));
        g.drawFittedText("Modulo en construccion - Siguiente fase: EQ 9-Band y Post FX",
                         box.reduced(20.0f * scale).toNearestInt(),
                         juce::Justification::centred, 1);
    }
}

void RioaudioEditor::resized()
{
    const float s = (float)getWidth() / (float)baseWidth;
    auto S = [s](float v) { return juce::roundToInt(v * s); };

    const int topH = S(92.0f);
    const int bottomH = S(44.0f);

    // INPUT a la izquierda (integrado en la cabecera)
    const float ioFont = juce::jlimit(9.0f, 15.0f, 10.2f * s);
    inputLabel.setFont(juce::FontOptions(ioFont, juce::Font::bold));
    outputLabel.setFont(juce::FontOptions(ioFont, juce::Font::bold));

    inputLabel.setBounds(S(30.0f), S(36.0f), S(64.0f), S(14.0f));
    inputSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, S(48.0f), S(14.0f));
    inputSlider.setBounds(S(30.0f), S(49.0f), S(64.0f), S(40.0f));

    // OUTPUT a la derecha
    outputLabel.setBounds(getWidth() - S(94.0f), S(36.0f), S(64.0f), S(14.0f));
    outputSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, S(48.0f), S(14.0f));
    outputSlider.setBounds(getWidth() - S(94.0f), S(49.0f), S(64.0f), S(40.0f));

    // Fila superior de cabecera: 5 pestañas centradas + Oversampling a la derecha
    int tabW = S(112.0f);
    int startX = (getWidth() - tabW * 5) / 2;
    for (int i = 0; i < 5; ++i)
    {
        tabButtons[i].setBounds(startX + i * tabW + S(3.0f), S(8.0f), tabW - S(6.0f), S(28.0f));
    }

    osLabel.setFont(juce::FontOptions(juce::jlimit(9.0f, 14.0f, 10.5f * s), juce::Font::bold));
    osLabel.setBounds(getWidth() - S(162.0f), S(9.0f), S(30.0f), S(26.0f));
    osCombo.setBounds(getWidth() - S(128.0f), S(9.0f), S(102.0f), S(26.0f));

    // Fila inferior de cabecera: Selector de Presets centrado (< [Preset] > Guardar)
    int presetBarW = S(360.0f);
    int presetX = (getWidth() - presetBarW) / 2;
    int presetY = S(48.0f);
    int presetH = S(28.0f);
    prevPresetBtn.setBounds(presetX, presetY, S(30.0f), presetH);
    presetCombo.setBounds(presetX + S(34.0f), presetY, S(214.0f), presetH);
    nextPresetBtn.setBounds(presetX + S(252.0f), presetY, S(30.0f), presetH);
    savePresetBtn.setBounds(presetX + S(288.0f), presetY, S(72.0f), presetH);

    // Area central de modulos
    auto centerArea = juce::Rectangle<int>(0, topH + S(2.0f), getWidth(), getHeight() - topH - bottomH - S(4.0f));
    preFxView.setBounds(centerArea);
    ampView.setBounds(centerArea);
    cabIrView.setBounds(centerArea);

    // Barra inferior: TUNER + Audio Settings + Ayuda contextual
    int botY = getHeight() - bottomH + S(7.0f);
    int botH = bottomH - S(14.0f);
    tunerBtn.setBounds(S(14.0f), botY, S(86.0f), botH);
    audioSettingsBtn.setBounds(S(108.0f), botY, S(136.0f), botH);
    helpDescriptionLabel.setFont(juce::FontOptions(juce::jlimit(11.5f, 20.0f, 14.5f * s), juce::Font::bold));
    helpDescriptionLabel.setBounds(S(256.0f), botY, getWidth() - S(290.0f), botH);

    tunerOverlay.setBounds(getLocalBounds());

    if (resizerCorner != nullptr)
        resizerCorner->setBounds(getWidth() - S(22.0f), getHeight() - S(22.0f), S(22.0f), S(22.0f));
}
