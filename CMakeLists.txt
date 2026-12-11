cmake_minimum_required(VERSION 3.22)

project(GritStrip VERSION 0.2.0)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")

# JUCE: use a local checkout if present, otherwise fetch 8.0.10 from GitHub.
set(JUCE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/../Slice Lab/external/JUCE" CACHE PATH "Path to a JUCE checkout")
if(EXISTS "${JUCE_PATH}/CMakeLists.txt")
    add_subdirectory("${JUCE_PATH}" "${CMAKE_BINARY_DIR}/JUCE")
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.10 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# KobDSP: shared header-only DSP (the HPF/LPF and the HQ oversampler). Uses -DKOBDSP_DIR=...,
# else a KobDSP checkout next to this one (../KobDSP), else fetches it from GitHub.
set(KOBDSP_DIR "" CACHE PATH "Local KobDSP checkout (optional)")
if(NOT KOBDSP_DIR AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../KobDSP/CMakeLists.txt")
    set(KOBDSP_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../KobDSP")
endif()
if(KOBDSP_DIR)
    add_subdirectory(${KOBDSP_DIR} KobDSP)
else()
    include(FetchContent)
    FetchContent_Declare(KobDSP GIT_REPOSITORY https://github.com/kevinoneill571-ux/KobDSP.git GIT_TAG main GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(KobDSP)
endif()

option(GRITSTRIP_COPY_AFTER_BUILD "Copy the plug-in into ~/Library/Audio/Plug-Ins after building" ON)

juce_add_plugin(GritStrip
    COMPANY_NAME "GritAudio"
    BUNDLE_ID "com.gritaudio.gritstrip"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD ${GRITSTRIP_COPY_AFTER_BUILD}
    PLUGIN_MANUFACTURER_CODE Grta
    PLUGIN_CODE Grs1
    AU_MAIN_TYPE kAudioUnitType_Effect
    FORMATS AU VST3 Standalone
    PRODUCT_NAME "GritStrip")

set(GRITSTRIP_SOURCES
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_sources(GritStrip PRIVATE ${GRITSTRIP_SOURCES})

target_compile_definitions(GritStrip PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(GritStrip
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        kobdsp::kobdsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Headless DSP tests
juce_add_console_app(GritStripTests PRODUCT_NAME "GritStripTests")
target_sources(GritStripTests PRIVATE ${GRITSTRIP_SOURCES} Tests/DspTests.cpp)
target_compile_definitions(GritStripTests PRIVATE
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="GritStrip" JucePlugin_VersionString="0.2.0")
target_link_libraries(GritStripTests
    PRIVATE juce::juce_audio_utils juce::juce_dsp kobdsp::kobdsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
