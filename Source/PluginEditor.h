#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "UI/CustomLookAndFeel.h"
#include "UI/PreFxViewComponent.h"
#include "UI/AmpViewComponent.h"
#include "UI/CabIRViewComponent.h"
#include "UI/GraphicEqViewComponent.h"
#include "UI/PostFxViewComponent.h"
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
    void overwriteCurrentPreset();
    void deleteCurrentPreset();
    void openAudioSettingsIfStandalone();
    void installGlobalHoverHelp();
    void setHoverDescription(const juce::String& text);

    RioaudioProcessor& processor;
    SuiteLookAndFeel lnf;
    int activeTab = 1;

    static constexpr int baseWidth  = 1100;
    static constexpr int baseHeight = 680;

    // Fila 1 de cabecera: Pestanas de modulos + Oversampling
    juce::TextButton tabButtons[5];
    juce::Label osLabel;
    juce::ComboBox osCombo;

    // Fila 2 de cabecera (estilo Neural DSP):
    // [INPUT] | [GATE + pill] | [INPUT MODE Stereo/Mono] | [< > DELETE SAVE SAVE AS + Combo] | [DOUBLER + pill] | [OUTPUT]
    juce::Label inputHeaderLabel, gateHeaderLabel, inputModeHeaderLabel, doublerHeaderLabel, outputHeaderLabel;
    juce::Slider inputSlider, gateThreshSlider, doublerSpreadSlider, outputSlider;
    PillToggleButton gateToggle { juce::Colour(0xff38bdf8) };
    PillToggleButton doublerToggle { juce::Colour(0xffa855f7) };

    juce::TextButton inputModeBtn { "STEREO" };

    juce::TextButton prevPresetBtn   { "<-" };
    juce::TextButton nextPresetBtn   { "->" };
    juce::TextButton savePresetBtn   { "SAVE" };
    juce::TextButton presetMenuBtn   { "..." };
    juce::ComboBox presetCombo;
    juce::Array<juce::File> presetFiles;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> inputAtt, gateThreshAtt, doublerSpreadAtt, outputAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> gateOnAtt, doublerOnAtt, limiterOnAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> osAtt;

    PreFxViewComponent preFxView;
    AmpViewComponent ampView;
    CabIRViewComponent cabIrView;
    GraphicEqViewComponent graphicEqView;
    PostFxViewComponent postFxView;
    TunerOverlayComponent tunerOverlay;

    std::unique_ptr<juce::FileChooser> folderChooser;
    std::unique_ptr<juce::FileChooser> presetChooser;

    juce::TextButton tunerBtn { "TUNER" };
    juce::TextButton audioSettingsBtn { "Audio Settings" };
    juce::TextButton limiterBtn { "LIMITER" };
    juce::Label helpDescriptionLabel;
    std::unique_ptr<juce::ResizableCornerComponent> resizerCorner;
    juce::ComponentBoundsConstrainer boundsConstrainer;

    std::vector<std::unique_ptr<HoverHelpBinder>> helpBinders;

    float meterIn = 0.0f;
    float meterOut = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RioaudioEditor)
};
