cmake_minimum_required(VERSION 3.24)

project(Slagalica VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Static MSVC runtime: the plugin does not need the Visual C++ redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# Use a local JUCE checkout with -DSLAGALICA_JUCE_DIR=path, otherwise download it.
set(SLAGALICA_JUCE_DIR "" CACHE PATH "Path to a local JUCE checkout (optional)")

if(SLAGALICA_JUCE_DIR)
    add_subdirectory(${SLAGALICA_JUCE_DIR} JUCE EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.9
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# Signalsmith Stretch (MIT): phase-vocoder time stretching for melodic samples.
include(FetchContent)
FetchContent_Declare(signalsmith-stretch
    GIT_REPOSITORY https://github.com/Signalsmith-Audio/signalsmith-stretch.git
    GIT_TAG 1.4.0
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(signalsmith-stretch)

juce_add_plugin(Slagalica
    COMPANY_NAME "VoyagerSquare"
    BUNDLE_ID com.voyagersquare.slagalica
    PLUGIN_MANUFACTURER_CODE Vygr
    PLUGIN_CODE Slgc
    FORMATS VST3 Standalone
    PRODUCT_NAME "Slagalica"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Sampler)

target_sources(Slagalica PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Slicer.cpp
    Source/Pattern.cpp
    Source/SamplerEngine.cpp
    Source/TimeStretch.cpp
    Source/KeyDetect.cpp
    Source/UI/SlagalicaLookAndFeel.cpp
    Source/UI/WaveformView.cpp
    Source/UI/SliceEditor.cpp
    Source/UI/PianoRoll.cpp
    Source/UI/DragMidiButton.cpp)

target_include_directories(Slagalica PRIVATE Source)

target_compile_definitions(Slagalica PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_USE_MP3AUDIOFORMAT=1)

target_link_libraries(Slagalica
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        signalsmith-stretch
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Optional test program (not needed to build the plugin):
#   cmake -B build -DSLAGALICA_BUILD_TESTS=ON && cmake --build build --target SlagalicaTests
option(SLAGALICA_BUILD_TESTS "Build the Slagalica test program" OFF)

if(SLAGALICA_BUILD_TESTS)
    juce_add_console_app(SlagalicaTests PRODUCT_NAME "SlagalicaTests")

    target_sources(SlagalicaTests PRIVATE
        tests/SlagalicaTests.cpp
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/Slicer.cpp
        Source/Pattern.cpp
        Source/SamplerEngine.cpp
        Source/TimeStretch.cpp
        Source/KeyDetect.cpp
        Source/UI/SlagalicaLookAndFeel.cpp
        Source/UI/WaveformView.cpp
        Source/UI/SliceEditor.cpp
        Source/UI/PianoRoll.cpp
        Source/UI/DragMidiButton.cpp)

    target_include_directories(SlagalicaTests PRIVATE Source)

    target_compile_definitions(SlagalicaTests PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_USE_MP3AUDIOFORMAT=1
        JUCE_STANDALONE_APPLICATION=1
        JUCE_MODAL_LOOPS_PERMITTED=1)

    target_link_libraries(SlagalicaTests PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        signalsmith-stretch
        juce::juce_recommended_config_flags)
endif()
