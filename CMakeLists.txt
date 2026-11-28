cmake_minimum_required(VERSION 3.22)
project(ForgeRig VERSION 0.1.0)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com
    GIT_TAG 8.0.6
    GIT_SHALLOW TRUE)

FetchContent_MakeAvailable(JUCE)

juce_add_plugin(ForgeRig
    COMPANY_NAME "Forge Audio"
    BUNDLE_ID com.forgeaudio.forgerig
    PLUGIN_MANUFACTURER_CODE FrgA
    PLUGIN_CODE FgR1
    FORMATS AU VST3
    PRODUCT_NAME "ForgeRig"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    AU_MAIN_TYPE kAudioUnitType_Effect)

target_sources(ForgeRig PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h)

target_compile_features(ForgeRig PRIVATE cxx_std_17)
target_compile_definitions(ForgeRig PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(ForgeRig PRIVATE
    juce::juce_audio_utils
    juce::juce_dsp
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)
