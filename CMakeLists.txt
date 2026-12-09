cmake_minimum_required(VERSION 3.22)

project(GardenAmpSuite VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_subdirectory(JUCE)

juce_add_plugin(GardenAmpSuite
    COMPANY_NAME "GardenAudio"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Grdn
    PLUGIN_CODE Gamp
    FORMATS VST3 Standalone
    PRODUCT_NAME "Garden Amp Suite"
)

target_sources(GardenAmpSuite
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginProcessor.h
        Source/PluginEditor.cpp
        Source/PluginEditor.h
        Source/Parameters/ParameterIDs.h
        Source/Parameters/ParameterLayout.h
        Source/DSP/DualIRLoader.h
        Source/UI/CustomLookAndFeel.h
)

target_compile_definitions(GardenAmpSuite
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_CLOUD_STORAGE=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
)

target_link_libraries(GardenAmpSuite
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
