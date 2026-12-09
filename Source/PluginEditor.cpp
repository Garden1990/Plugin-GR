#include "PluginEditor.h"
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

RioaudioEditor::RioaudioEditor(RioaudioProcessor& p)
    : AudioProcessorEditor(&p),
      processor(p),
      preFxView(p.apvts, [this](const juce::String& desc) { setHoverDescription(desc); }),
      ampView(p.apvts, [this](const juce::String& desc) { setHoverDescription(desc); })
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

    const char* tabNames[5] = { "1. PRE FX", "2. AMPS", "3. CAB / IR", "4. EQ 9-BAND", "5. POST FX" };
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
        s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 62, 17);
        s.setScrollWheelEnabled(true);
        addAndMakeVisible(s);
    };

    setupRotary(inputSlider);
    setupRotary(outputSlider);
    inputLabel.setText("INPUT", juce::dontSendNotification);
    inputLabel.setJustificationType(juce::Justification::centred);
    outputLabel.setText("OUTPUT", juce::dontSendNotification);
    outputLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(inputLabel);
    addAndMakeVisible(outputLabel);

    inputAtt  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.apvts, ParamIDs::inputGain, inputSlider);
    outputAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.apvts, ParamIDs::outputGain, outputSlider);

    osLabel.setText("OVERSAMPLING", juce::dontSendNotification);
    osLabel.setJustificationType(juce::Justification::centredRight);
    osLabel.setColour(juce::Label::textColourId, juce::Colour(0xff94a3b8));
    addAndMakeVisible(osLabel);

    osCombo.addItemList({ "2x", "4x", "8x" }, 1);
    osCombo.setScrollWheelEnabled(true);
    addAndMakeVisible(osCombo);
    osAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(processor.apvts, ParamIDs::oversampleMode, osCombo);

    addAndMakeVisible(preFxView);
    addAndMakeVisible(ampView);

    addAndMakeVisible(chooseFolderBtn);
    addAndMakeVisible(rescanBtn);
    addAndMakeVisible(folderPathLabel);
    folderPathLabel.setColour(juce::Label::textColourId, juce::Colour(0xff94a3b8));

    chooseFolderBtn.onClick = [this]
    {
        folderChooser = std::make_unique<juce::FileChooser>("Selecciona tu carpeta de IRs (.wav)", processor.getIRFolder());
        folderChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
            [this](const juce::FileChooser& fc)
            {
                auto dir = fc.getResult();
                if (dir.isDirectory())
                {
                    processor.setIRFolder(dir);
                    refreshIRDropdowns();
                }
            });
    };

    rescanBtn.onClick = [this]
    {
        processor.rescanIRFolder();
        refreshIRDropdowns();
    };

    addAndMakeVisible(irAOnBtn);
    addAndMakeVisible(irACombo);
    irACombo.setScrollWheelEnabled(true);
    setupRotary(irALevelSlider);
    setupRotary(irAPanSlider);
    addAndMakeVisible(irAPhaseBtn);

    addAndMakeVisible(irBOnBtn);
    addAndMakeVisible(irBCombo);
    irBCombo.setScrollWheelEnabled(true);
    setupRotary(irBLevelSlider);
    setupRotary(irBPanSlider);
    addAndMakeVisible(irBPhaseBtn);

    irAOnAtt    = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.apvts, ParamIDs::irAEnabled, irAOnBtn);
    irALevelAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.apvts, ParamIDs::irALevel, irALevelSlider);
    irAPanAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.apvts, ParamIDs::irAPan, irAPanSlider);
    irAPhaseAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.apvts, ParamIDs::irAPhase, irAPhaseBtn);

    irBOnAtt    = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.apvts, ParamIDs::irBEnabled, irBOnBtn);
    irBLevelAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.apvts, ParamIDs::irBLevel, irBLevelSlider);
    irBPanAtt   = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.apvts, ParamIDs::irBPan, irBPanSlider);
    irBPhaseAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.apvts, ParamIDs::irBPhase, irBPhaseBtn);

    irACombo.onChange = [this]
    {
        int idx = irACombo.getSelectedItemIndex();
        auto files = processor.getAvailableIRFiles();
        if (idx >= 0 && idx < files.size())
            processor.loadIRSlotA(files[idx]);
    };

    irBCombo.onChange = [this]
    {
        int idx = irBCombo.getSelectedItemIndex();
        auto files = processor.getAvailableIRFiles();
        if (idx >= 0 && idx < files.size())
            processor.loadIRSlotB(files[idx]);
    };

    addAndMakeVisible(audioSettingsBtn);
    audioSettingsBtn.onClick = [this] { openAudioSettingsIfStandalone(); };

    helpDescriptionLabel.setJustificationType(juce::Justification::centredLeft);
    helpDescriptionLabel.setColour(juce::Label::textColourId, juce::Colours::white);
    addAndMakeVisible(helpDescriptionLabel);
    setHoverDescription({});

    installGlobalHoverHelp();
    refreshIRDropdowns();
    setActiveTab(1);
}

RioaudioEditor::~RioaudioEditor()
{
    setLookAndFeel(nullptr);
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

    addHelp(tabButtons[0], "1. PRE FX: Puerta de ruido y pedales previos (Dyna Comp, Classic TS, Precision Drive y Centaur).");
    addHelp(tabButtons[1], "2. AMPS: Selecciona y ajusta los 9 amplificadores con su estetica y controles dedicados.");
    addHelp(tabButtons[2], "3. CAB / IR: Carga respuestas a impulso duales (IR A e IR B) con nivel, paneo y fase.");
    addHelp(tabButtons[3], "4. EQ 9-BAND: Ecualizador grafico de 9 bandas con filtros pasa-altos y pasa-bajos.");
    addHelp(tabButtons[4], "5. POST FX: Efectos posteriores (Chorus, Delay, Reverb y Doubler estereo).");

    addHelp(inputSlider, "INPUT: Ajusta la ganancia de entrada antes de entrar al procesamiento de Rioaudio.");
    addHelp(outputSlider, "OUTPUT: Ajusta el nivel general de salida de Rioaudio.");
    addHelp(osCombo, "OVERSAMPLING: Elige 2x para baja latencia en directo o 4x / 8x para maxima definicion.");

    addHelp(chooseFolderBtn, "Carpeta IRs: Selecciona la carpeta en tu equipo que contiene tus archivos de respuesta a impulso (.wav).");
    addHelp(rescanBtn, "Actualizar: Vuelve a escanear la carpeta de IRs para detectar nuevos archivos .wav.");
    addHelp(irACombo, "Selector IR A: Elige el archivo de impulso (.wav) para el canal A (tambien con rueda del raton).");
    addHelp(irBCombo, "Selector IR B: Elige el archivo de impulso (.wav) para el canal B (tambien con rueda del raton).");
    addHelp(irAOnBtn, "Activa o desactiva la respuesta a impulso del slot A.");
    addHelp(irBOnBtn, "Activa o desactiva la respuesta a impulso del slot B.");
    addHelp(irALevelSlider, "IR A Level: Ajusta el volumen de la respuesta a impulso A en dB.");
    addHelp(irBLevelSlider, "IR B Level: Ajusta el volumen de la respuesta a impulso B en dB.");
    addHelp(irAPanSlider, "IR A Pan: Situa la respuesta a impulso A en el campo estereo (Izquierda / Derecha).");
    addHelp(irBPanSlider, "IR B Pan: Situa la respuesta a impulso B en el campo estereo (Izquierda / Derecha).");
    addHelp(irAPhaseBtn, "IR A Fase Ø: Invierte la polaridad (180°) de la señal de IR A para evitar cancelaciones.");
    addHelp(irBPhaseBtn, "IR B Fase Ø: Invierte la polaridad (180°) de la señal de IR B para evitar cancelaciones.");
    addHelp(audioSettingsBtn, "Audio Settings: Abre la configuracion de dispositivo de audio y tamaño de buffer en modo Standalone.");
}

void RioaudioEditor::setActiveTab(int index)
{
    activeTab = index;
    for (int i = 0; i < 5; ++i)
        tabButtons[i].setToggleState(i == activeTab, juce::dontSendNotification);

    preFxView.setVisible(activeTab == 0);
    ampView.setVisible(activeTab == 1);

    const bool showIR = (activeTab == 2);
    chooseFolderBtn.setVisible(showIR);
    rescanBtn.setVisible(showIR);
    folderPathLabel.setVisible(showIR);
    irAOnBtn.setVisible(showIR);
    irACombo.setVisible(showIR);
    irALevelSlider.setVisible(showIR);
    irAPanSlider.setVisible(showIR);
    irAPhaseBtn.setVisible(showIR);
    irBOnBtn.setVisible(showIR);
    irBCombo.setVisible(showIR);
    irBLevelSlider.setVisible(showIR);
    irBPanSlider.setVisible(showIR);
    irBPhaseBtn.setVisible(showIR);

    repaint();
}

void RioaudioEditor::refreshIRDropdowns()
{
    folderPathLabel.setText("Carpeta: " + processor.getIRFolder().getFullPathName(), juce::dontSendNotification);

    irACombo.clear(juce::dontSendNotification);
    irBCombo.clear(juce::dontSendNotification);

    auto files = processor.getAvailableIRFiles();
    for (int i = 0; i < files.size(); ++i)
    {
        irACombo.addItem(files[i].getFileNameWithoutExtension(), i + 1);
        irBCombo.addItem(files[i].getFileNameWithoutExtension(), i + 1);
    }

    irACombo.setTextWhenNothingSelected(processor.getCurrentIRNameA());
    irBCombo.setTextWhenNothingSelected(processor.getCurrentIRNameB());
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
    g.fillAll(juce::Colour(0xff101216));

    const int topH = juce::roundToInt(128.0f * scale);
    g.setColour(juce::Colour(0xff181b22));
    g.fillRect(0, 0, getWidth(), topH);
    g.setColour(juce::Colour(0xff2a303d));
    g.fillRect(0, topH - 1, getWidth(), 1);

    g.setColour(juce::Colours::white);
    g.setFont(juce::FontOptions(18.0f * scale, juce::Font::bold));
    g.drawText("RIOAUDIO", juce::roundToInt(20.0f * scale), juce::roundToInt(10.0f * scale),
               juce::roundToInt(130.0f * scale), juce::roundToInt(28.0f * scale), juce::Justification::left);

    const int bottomH = juce::roundToInt(46.0f * scale);
    auto bottomRect = juce::Rectangle<int>(0, getHeight() - bottomH, getWidth(), bottomH);
    g.setColour(juce::Colour(0xff1b212e));
    g.fillRect(bottomRect);
    g.setColour(juce::Colour(0xff38bdf8).withAlpha(0.65f));
    g.fillRect(0, getHeight() - bottomH, getWidth(), 2);

    if (activeTab > 2)
    {
        g.setColour(juce::Colour(0xffe2e8f0));
        g.setFont(juce::FontOptions(18.0f * scale, juce::Font::bold));
        g.drawFittedText("Modulo en construccion - Siguiente fase: EQ 9-Band y Post FX",
                         getLocalBounds().reduced(juce::roundToInt(40.0f * scale), juce::roundToInt(160.0f * scale)),
                         juce::Justification::centred, 1);
    }
    else if (activeTab == 2)
    {
        g.setColour(juce::Colour(0xff1b1f28));
        g.fillRoundedRectangle(60.0f * scale, 198.0f * scale, 440.0f * scale, 370.0f * scale, 10.0f * scale);
        g.fillRoundedRectangle(560.0f * scale, 198.0f * scale, 440.0f * scale, 370.0f * scale, 10.0f * scale);

        g.setColour(juce::Colour(0xff94a3b8));
        g.setFont(juce::FontOptions(12.0f * scale, juce::Font::bold));
        g.drawText("LEVEL (dB)", juce::roundToInt(110.0f * scale), juce::roundToInt(450.0f * scale),
                   juce::roundToInt(90.0f * scale), juce::roundToInt(20.0f * scale), juce::Justification::centred);
        g.drawText("PAN", juce::roundToInt(265.0f * scale), juce::roundToInt(450.0f * scale),
                   juce::roundToInt(90.0f * scale), juce::roundToInt(20.0f * scale), juce::Justification::centred);
        g.drawText("LEVEL (dB)", juce::roundToInt(610.0f * scale), juce::roundToInt(450.0f * scale),
                   juce::roundToInt(90.0f * scale), juce::roundToInt(20.0f * scale), juce::Justification::centred);
        g.drawText("PAN", juce::roundToInt(765.0f * scale), juce::roundToInt(450.0f * scale),
                   juce::roundToInt(90.0f * scale), juce::roundToInt(20.0f * scale), juce::Justification::centred);
    }
}

void RioaudioEditor::resized()
{
    const float s = (float)getWidth() / (float)baseWidth;
    auto S = [s](float v) { return juce::roundToInt(v * s); };

    const int topH = S(128.0f);
    const int bottomH = S(46.0f);

    int tabW = S(124.0f);
    int startX = (getWidth() - tabW * 5) / 2;
    for (int i = 0; i < 5; ++i)
    {
        tabButtons[i].setBounds(startX + i * tabW + S(4.0f), S(10.0f), tabW - S(8.0f), S(30.0f));
    }

    const float ioFont = juce::jlimit(9.5f, 17.0f, 11.5f * s);
    inputLabel.setFont(juce::FontOptions(ioFont, juce::Font::bold));
    outputLabel.setFont(juce::FontOptions(ioFont, juce::Font::bold));

    inputLabel.setBounds(S(24.0f), S(42.0f), S(76.0f), S(18.0f));
    inputSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, S(56.0f), S(16.0f));
    inputSlider.setBounds(S(24.0f), S(60.0f), S(76.0f), S(62.0f));

    outputLabel.setBounds(getWidth() - S(100.0f), S(42.0f), S(76.0f), S(18.0f));
    outputSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, S(56.0f), S(16.0f));
    outputSlider.setBounds(getWidth() - S(100.0f), S(60.0f), S(76.0f), S(62.0f));

    osLabel.setFont(juce::FontOptions(juce::jlimit(9.0f, 15.0f, 10.5f * s), juce::Font::bold));
    osLabel.setBounds(getWidth() - S(235.0f), S(12.0f), S(90.0f), S(26.0f));
    osCombo.setBounds(getWidth() - S(140.0f), S(12.0f), S(115.0f), S(26.0f));

    auto centerArea = juce::Rectangle<int>(0, topH + S(2.0f), getWidth(), getHeight() - topH - bottomH - S(4.0f));
    preFxView.setBounds(centerArea);
    ampView.setBounds(centerArea);

    chooseFolderBtn.setBounds(S(60.0f), topH + S(18.0f), S(125.0f), S(30.0f));
    rescanBtn.setBounds(S(195.0f), topH + S(18.0f), S(95.0f), S(30.0f));
    folderPathLabel.setBounds(S(302.0f), topH + S(18.0f), getWidth() - S(340.0f), S(30.0f));

    irAOnBtn.setBounds(S(82.0f), S(214.0f), S(95.0f), S(28.0f));
    irACombo.setBounds(S(82.0f), S(254.0f), S(395.0f), S(32.0f));
    irALevelSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, S(60.0f), S(17.0f));
    irAPanSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, S(60.0f), S(17.0f));
    irALevelSlider.setBounds(S(110.0f), S(358.0f), S(90.0f), S(88.0f));
    irAPanSlider.setBounds(S(265.0f), S(358.0f), S(90.0f), S(88.0f));
    irAPhaseBtn.setBounds(S(225.0f), S(502.0f), S(105.0f), S(30.0f));

    irBOnBtn.setBounds(S(582.0f), S(214.0f), S(95.0f), S(28.0f));
    irBCombo.setBounds(S(582.0f), S(254.0f), S(395.0f), S(32.0f));
    irBLevelSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, S(60.0f), S(17.0f));
    irBPanSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, S(60.0f), S(17.0f));
    irBLevelSlider.setBounds(S(610.0f), S(358.0f), S(90.0f), S(88.0f));
    irBPanSlider.setBounds(S(765.0f), S(358.0f), S(90.0f), S(88.0f));
    irBPhaseBtn.setBounds(S(725.0f), S(502.0f), S(105.0f), S(30.0f));

    int botY = getHeight() - bottomH + S(8.0f);
    int botH = bottomH - S(16.0f);
    audioSettingsBtn.setBounds(S(14.0f), botY, S(148.0f), botH);
    helpDescriptionLabel.setFont(juce::FontOptions(juce::jlimit(12.0f, 22.0f, 15.5f * s), juce::Font::bold));
    helpDescriptionLabel.setBounds(S(174.0f), botY, getWidth() - S(212.0f), botH);

    if (resizerCorner != nullptr)
        resizerCorner->setBounds(getWidth() - S(22.0f), getHeight() - S(22.0f), S(22.0f), S(22.0f));
}
