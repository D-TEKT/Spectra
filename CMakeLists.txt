cmake_minimum_required(VERSION 3.22)
project(Spectra VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Use a local JUCE folder with -DSPECTRA_JUCE_DIR=/path/to/JUCE, otherwise download it.
set(SPECTRA_JUCE_DIR "" CACHE PATH "Local JUCE checkout (optional)")
if(SPECTRA_JUCE_DIR)
    add_subdirectory(${SPECTRA_JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.15
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(Spectra
    COMPANY_NAME "Spectra"
    BUNDLE_ID "com.spectra.meter"
    PLUGIN_MANUFACTURER_CODE Spct
    PLUGIN_CODE Spc1
    FORMATS VST3
    PRODUCT_NAME "Spectra"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Analyzer)

target_sources(Spectra PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(Spectra PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(Spectra
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Loudness accuracy test (plain C++, no JUCE)
add_executable(SpectraTests tests/test_loudness.cpp)
