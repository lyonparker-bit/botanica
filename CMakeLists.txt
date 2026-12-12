cmake_minimum_required(VERSION 3.22)
project(Botanica VERSION 0.2.0)

set(CMAKE_CXX_STANDARD 17)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW ON)
FetchContent_MakeAvailable(JUCE)

# the artwork is embedded in the plugin
juce_add_binary_data(BotanicaAssets SOURCES bg.jpg)

juce_add_plugin(Botanica
    COMPANY_NAME "YourName"
    PLUGIN_MANUFACTURER_CODE Ymnm
    PLUGIN_CODE Botn
    FORMATS VST3 Standalone
    PRODUCT_NAME "Botanica"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(Botanica PRIVATE
    PluginProcessor.cpp
    PluginProcessor.h
    PluginEditor.cpp
    PluginEditor.h
    SpectralEngine.h)

target_compile_definitions(Botanica PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(Botanica
    PRIVATE
        BotanicaAssets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
