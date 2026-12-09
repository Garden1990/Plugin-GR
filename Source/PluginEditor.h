#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "UI/CustomLookAndFeel.h"

class GardenAmpSuiteEditor : public juce::AudioProcessorEditor
{
public:
    explicit GardenAmpSuiteEditor(GardenAmpSuiteProcessor&);
    ~GardenAmpSuiteEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void setActiveTab(int index);
    void refreshIRDropdowns();
    void openAudioSettingsIfStandalone();

    GardenAmpSuiteProcessor& processor;
    SuiteLookAndFeel lnf;
    int activeTab = 2;

    juce::TextButton tabButtons[5];
    juce::Slider inputSlider, outputSlider;
    juce::Label inputLabel, outputLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> inputAtt, outputAtt;

    juce::TextButton chooseFolderBtn { "Carpeta IRs..." };
    juce::TextButton rescanBtn       { "Actualizar" };
    juce::Label folderPathLabel;

    juce::ToggleButton irAOnBtn { "IR A" };
    juce::ComboBox irACombo;
    juce::Slider irALevelSlider, irAPanSlider;
    juce::ToggleButton irAPhaseBtn { "Fase Ø" };

    juce::ToggleButton irBOnBtn { "IR B" };
    juce::ComboBox irBCombo;
    juce::Slider irBLevelSlider, irBPanSlider;
    juce::ToggleButton irBPhaseBtn { "Fase Ø" };

    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> irAOnAtt, irAPhaseAtt, irBOnAtt, irBPhaseAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> irALevelAtt, irAPanAtt, irBLevelAtt, irBPanAtt;
    std::unique_ptr<juce::FileChooser> folderChooser;

    juce::TextButton audioSettingsBtn { "Audio / ASIO Settings" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GardenAmpSuiteEditor)
};
