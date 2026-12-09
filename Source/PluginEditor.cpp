#include "PluginEditor.h"
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

RioaudioEditor::RioaudioEditor(RioaudioProcessor& p)
    : AudioProcessorEditor(&p), processor(p), ampView(p.apvts)
{
    setLookAndFeel(&lnf);
    setSize(1040, 640);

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
        s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 64, 18);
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

    // Vista de los 9 amplificadores
    addAndMakeVisible(ampView);

    // Vista de IRs
    addAndMakeVisible(chooseFolderBtn);
    addAndMakeVisible(rescanBtn);
    addAndMakeVisible(folderPathLabel);
    folderPathLabel.setColour(juce::Label::textColourId, juce::Colours::grey);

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
    setupRotary(irALevelSlider);
    setupRotary(irAPanSlider);
    addAndMakeVisible(irAPhaseBtn);

    addAndMakeVisible(irBOnBtn);
    addAndMakeVisible(irBCombo);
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

    refreshIRDropdowns();
    setActiveTab(1);
}

RioaudioEditor::~RioaudioEditor()
{
    setLookAndFeel(nullptr);
}

void RioaudioEditor::setActiveTab(int index)
{
    activeTab = index;
    for (int i = 0; i < 5; ++i)
        tabButtons[i].setToggleState(i == activeTab, juce::dontSendNotification);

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
    g.fillAll(juce::Colour(0xff121316));

    // Barra superior
    g.setColour(juce::Colour(0xff1a1c21));
    g.fillRect(0, 0, getWidth(), 130);

    // Logo Rioaudio arriba a la izquierda sobre Input
    g.setColour(juce::Colours::white);
    g.setFont(juce::FontOptions(17.0f, juce::Font::bold));
    g.drawText("RIOAUDIO", 22, 10, 120, 26, juce::Justification::left);

    // Barra inferior
    g.fillRect(0, getHeight() - 40, getWidth(), 40);

    if (activeTab != 1 && activeTab != 2)
    {
        g.setColour(juce::Colours::lightgrey);
        g.setFont(18.0f);
        g.drawFittedText("Modulo en construccion - Siguiente fase: Pre FX, EQ 9-Band y Post FX",
                         getLocalBounds().reduced(40, 160), juce::Justification::centred, 1);
    }
    else if (activeTab == 2)
    {
        g.setColour(juce::Colour(0xff1e2026));
        g.fillRoundedRectangle(60.0f, 200.0f, 420.0f, 360.0f, 10.0f);
        g.fillRoundedRectangle(560.0f, 200.0f, 420.0f, 360.0f, 10.0f);

        g.setColour(juce::Colours::grey);
        g.setFont(12.0f);
        g.drawText("LEVEL (dB)", 110, 445, 90, 20, juce::Justification::centred);
        g.drawText("PAN", 260, 445, 90, 20, juce::Justification::centred);
        g.drawText("LEVEL (dB)", 610, 445, 90, 20, juce::Justification::centred);
        g.drawText("PAN", 760, 445, 90, 20, juce::Justification::centred);
    }
}

void RioaudioEditor::resized()
{
    int tabW = 130;
    int startX = (getWidth() - tabW * 5) / 2;
    for (int i = 0; i < 5; ++i)
        tabButtons[i].setBounds(startX + i * tabW + 4, 10, tabW - 8, 30);

    inputLabel.setBounds(25, 42, 75, 18);
    inputSlider.setBounds(25, 60, 75, 65);

    outputLabel.setBounds(getWidth() - 100, 42, 75, 18);
    outputSlider.setBounds(getWidth() - 100, 60, 75, 65);

    // Vista de los 9 amplis
    ampView.setBounds(0, 134, getWidth(), getHeight() - 178);

    // Vista de IRs
    chooseFolderBtn.setBounds(60, 150, 120, 30);
    rescanBtn.setBounds(190, 150, 95, 30);
    folderPathLabel.setBounds(300, 150, 680, 30);

    irAOnBtn.setBounds(80, 215, 90, 28);
    irACombo.setBounds(80, 255, 380, 32);
    irALevelSlider.setBounds(110, 355, 90, 90);
    irAPanSlider.setBounds(260, 355, 90, 90);
    irAPhaseBtn.setBounds(220, 495, 100, 30);

    irBOnBtn.setBounds(580, 215, 90, 28);
    irBCombo.setBounds(580, 255, 380, 32);
    irBLevelSlider.setBounds(610, 355, 90, 90);
    irBPanSlider.setBounds(760, 355, 90, 90);
    irBPhaseBtn.setBounds(720, 495, 100, 30);

    audioSettingsBtn.setBounds(15, getHeight() - 34, 170, 28);
}
