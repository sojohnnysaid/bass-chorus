cmake_minimum_required(VERSION 3.22)

project(BassChorus VERSION 0.1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(DEFINED ENV{JUCE_SOURCE_DIR} AND EXISTS "$ENV{JUCE_SOURCE_DIR}/CMakeLists.txt")
    message(STATUS "Using JUCE from JUCE_SOURCE_DIR=$ENV{JUCE_SOURCE_DIR}")
    add_subdirectory("$ENV{JUCE_SOURCE_DIR}" JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(
        juce
        URL https://github.com/juce-framework/JUCE/archive/refs/tags/8.0.3.tar.gz
    )
    FetchContent_MakeAvailable(juce)
endif()

juce_add_binary_data(BassChorusAssets
    SOURCES
        Assets/PunkFont.ttf
)

juce_add_plugin(BassChorus
    COMPANY_NAME "Sogos Audio"
    BUNDLE_ID "com.sogosaudio.triviumripper"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD TRUE
    PLUGIN_MANUFACTURER_CODE SgAu
    PLUGIN_CODE TvRp
    FORMATS AU
    PRODUCT_NAME "Trivium Ripper"
)

juce_generate_juce_header(BassChorus)

target_sources(BassChorus
    PRIVATE
        Source/PluginProcessor.cpp
        Source/PluginProcessor.h
        Source/PluginEditor.cpp
        Source/PluginEditor.h
        Source/DSP/BandProcessors.h
)

target_compile_definitions(BassChorus
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
)

target_link_libraries(BassChorus
    PRIVATE
        BassChorusAssets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
