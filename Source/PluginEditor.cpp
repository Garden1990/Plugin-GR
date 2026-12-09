#include "PluginEditor.h"
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

RioaudioEditor::RioaudioEditor(RioaudioProcessor& p)
    : AudioProcessorEditor(&p),
      processor(p),
      preFxView(p.apvts, [this](const juce::String& desc) { setHoverDescription(desc); }),
      ampView(p.apvts, [this](const juce::String& desc) { setHoverDescription(desc); }),
      cabIrView(p.apvts, [this](const juce::String& desc) { setHoverDescription(desc); })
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
    inputLabel.setColour(juce::Label::textColourId, juce::Colours::white);
    outputLabel.setText("OUTPUT", juce::dontSendNotification);
    outputLabel.setJustificationType(juce::Justification::centred);
    outputLabel.setColour(juce::Label::textColourId, juce::Colours::white);
    addAndMakeVisible(inputLabel);
    addAndMakeVisible(outputLabel);

    inputAtt  = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.apvts, ParamIDs::inputGain, inputSlider);
    outputAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.apvts, ParamIDs::outputGain, outputSlider);

    osLabel.setText("OVERSAMPLING", juce::dontSendNotification);
    osLabel.setJustificationType(juce::Justification::centredRight);
    osLabel.setColour(juce::Label::textColourId, juce::Colours::white);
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

    addAndMakeVisible(audioSettingsBtn);
    audioSettingsBtn.onClick = [this] { openAudioSettingsIfStandalone(); };

    helpDescriptionLabel.setJustificationType(juce::Justification::centredLeft);
    helpDescriptionLabel.setColour(juce::Label::textColourId, juce::Colours::white);
    addAndMakeVisible(helpDescriptionLabel);
    setHoverDescription({});

    installGlobalHoverHelp();
    refreshCabIRView();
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

    addHelp(tabButtons[0], "1. PRE FX: Puerta de ruido y pedales previos (haz clic en el footswitch de cada pedal para activarlo).");
    addHelp(tabButtons[1], "2. AMPS: Selecciona y ajusta los 9 amplificadores con su estetica y controles dedicados.");
    addHelp(tabButtons[2], "3. CAB / IR: Cargador dual de impulsos con buscador, curva de frecuencia, HPF/LPF y alineacion.");
    addHelp(tabButtons[3], "4. EQ 9-BAND: Ecualizador grafico de 9 bandas con filtros pasa-altos y pasa-bajos.");
    addHelp(tabButtons[4], "5. POST FX: Efectos posteriores (Chorus, Delay, Reverb y Doubler estereo).");

    addHelp(inputSlider, "INPUT: Ajusta la ganancia de entrada antes de entrar al procesamiento de Rioaudio.");
    addHelp(outputSlider, "OUTPUT: Ajusta el nivel general de salida de Rioaudio.");
    addHelp(osCombo, "OVERSAMPLING: Elige 2x para baja latencia en directo o 4x / 8x para maxima definicion.");
    addHelp(audioSettingsBtn, "Audio Settings: Abre la configuracion de dispositivo de audio y tamaño de buffer en modo Standalone.");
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

    const int topH = juce::roundToInt(128.0f * scale);
    g.setColour(juce::Colour(0xff121622).withAlpha(0.58f));
    g.fillRect(0, 0, getWidth(), topH);
    g.setColour(juce::Colours::white.withAlpha(0.22f));
    g.fillRect(0, topH - 1, getWidth(), 1);

    g.setColour(juce::Colours::white);
    g.setFont(juce::FontOptions(19.0f * scale, juce::Font::bold));
    g.drawText("RIOAUDIO", juce::roundToInt(20.0f * scale), juce::roundToInt(10.0f * scale),
               juce::roundToInt(140.0f * scale), juce::roundToInt(28.0f * scale), juce::Justification::left);

    const int bottomH = juce::roundToInt(46.0f * scale);
    auto bottomRect = juce::Rectangle<int>(0, getHeight() - bottomH, getWidth(), bottomH);
    g.setColour(juce::Colour(0xff101522).withAlpha(0.84f));
    g.fillRect(bottomRect);
    g.setColour(juce::Colours::white.withAlpha(0.32f));
    g.fillRect(0, getHeight() - bottomH, getWidth(), 2);

    if (activeTab > 2)
    {
        auto box = getLocalBounds().reduced(juce::roundToInt(120.0f * scale), juce::roundToInt(220.0f * scale)).toFloat();
        g.setColour(juce::Colour(0xff121622).withAlpha(0.76f));
        g.fillRoundedRectangle(box, 12.0f * scale);
        g.setColour(juce::Colours::white.withAlpha(0.28f));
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
    osLabel.setBounds(getWidth() - S(245.0f), S(12.0f), S(100.0f), S(26.0f));
    osCombo.setBounds(getWidth() - S(140.0f), S(12.0f), S(115.0f), S(26.0f));

    auto centerArea = juce::Rectangle<int>(0, topH + S(2.0f), getWidth(), getHeight() - topH - bottomH - S(4.0f));
    preFxView.setBounds(centerArea);
    ampView.setBounds(centerArea);
    cabIrView.setBounds(centerArea);

    int botY = getHeight() - bottomH + S(8.0f);
    int botH = bottomH - S(16.0f);
    audioSettingsBtn.setBounds(S(14.0f), botY, S(148.0f), botH);
    helpDescriptionLabel.setFont(juce::FontOptions(juce::jlimit(12.0f, 22.0f, 15.5f * s), juce::Font::bold));
    helpDescriptionLabel.setBounds(S(174.0f), botY, getWidth() - S(212.0f), botH);

    if (resizerCorner != nullptr)
        resizerCorner->setBounds(getWidth() - S(22.0f), getHeight() - S(22.0f), S(22.0f), S(22.0f));
}
