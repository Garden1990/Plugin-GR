#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "UI/CustomLookAndFeel.h"
#include "UI/PreFxViewComponent.h"
#include "UI/AmpViewComponent.h"
#include "UI/CabIRViewComponent.h"
#include "UI/TunerComponent.h"

class RioaudioEditor : public juce::AudioProcessorEditor,
                       private juce::Timer
{
public:
    explicit RioaudioEditor(RioaudioProcessor&);
    ~RioaudioEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void setActiveTab(int index);
    void refreshCabIRView();
    void refreshPresetsCombo();
    void savePresetDialog();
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

    juce::TextButton prevPresetBtn { "<" };
    juce::TextButton nextPresetBtn { ">" };
    juce::ComboBox presetCombo;
    juce::TextButton savePresetBtn { "Guardar" };
    juce::Array<juce::File> presetFiles;

    juce::Label osLabel;
    juce::ComboBox osCombo;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> inputAtt, outputAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> osAtt;

    PreFxViewComponent preFxView;
    AmpViewComponent ampView;
    CabIRViewComponent cabIrView;
    TunerOverlayComponent tunerOverlay;

    std::unique_ptr<juce::FileChooser> folderChooser;
    std::unique_ptr<juce::FileChooser> presetChooser;

    juce::TextButton tunerBtn { "TUNER" };
    juce::TextButton audioSettingsBtn { "Audio Settings" };
    juce::Label helpDescriptionLabel;
    std::unique_ptr<juce::ResizableCornerComponent> resizerCorner;
    juce::ComponentBoundsConstrainer boundsConstrainer;

    std::vector<std::unique_ptr<HoverHelpBinder>> helpBinders;

    float meterIn = 0.0f;
    float meterOut = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RioaudioEditor)
};
