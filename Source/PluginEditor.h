#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "UI/CustomLookAndFeel.h"
#include "UI/PreFxViewComponent.h"
#include "UI/AmpViewComponent.h"

class RioaudioEditor : public juce::AudioProcessorEditor
{
public:
    explicit RioaudioEditor(RioaudioProcessor&);
    ~RioaudioEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void setActiveTab(int index);
    void refreshIRDropdowns();
    void openAudioSettingsIfStandalone();
    void installGlobalHoverHelp();
    void setHoverDescription(const juce::String& text);

    RioaudioProcessor& processor;
    SuiteLookAndFeel lnf;
    int activeTab = 1;

    static constexpr int baseWidth  = 1060;
    static constexpr int baseHeight = 660;

    juce::TextButton tabButtons[5];
    juce::Slider inputSlider, outputSlider;
    juce::Label inputLabel, outputLabel;
    juce::Label osLabel;
    juce::ComboBox osCombo;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> inputAtt, outputAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> osAtt;

    PreFxViewComponent preFxView;
    AmpViewComponent ampView;

    // Vista 3: Cargador Doble de IRs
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

    juce::TextButton audioSettingsBtn { "Audio Settings" };
    juce::Label helpDescriptionLabel;
    std::unique_ptr<juce::ResizableCornerComponent> resizerCorner;
    juce::ComponentBoundsConstrainer boundsConstrainer;

    std::vector<std::unique_ptr<HoverHelpBinder>> helpBinders;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RioaudioEditor)
};
