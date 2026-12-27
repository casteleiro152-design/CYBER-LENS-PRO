cmake_minimum_required(VERSION 3.22)

project(CyberLensPro VERSION 1.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.4
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(JUCE)

set(MIXLENS_CORE_SOURCES
    Source/SpectrumAnalyzer.cpp
    Source/DynamicEQ.cpp
    Source/ConflictDetector.cpp
    Source/CommunicationManager.cpp
    Source/TrackNode.cpp
    Source/MasterHub.cpp
    Source/MixLensEngine.cpp
)

juce_add_plugin(CyberLensPro
    COMPANY_NAME "CyberAudio"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE CybA
    PLUGIN_CODE Clp1
    FORMATS VST3 Standalone
    PRODUCT_NAME "CyberLens Pro"
)

target_sources(CyberLensPro
    PRIVATE
        ${MIXLENS_CORE_SOURCES}
        Source/LookAndFeel.cpp
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
)

target_compile_definitions(CyberLensPro
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(CyberLensPro
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

# Automated unit tests executable
add_executable(CyberLensTests
    Tests/MixLensTests.cpp
    ${MIXLENS_CORE_SOURCES}
)

target_link_libraries(CyberLensTests
    PRIVATE
        juce::juce_core
        juce::juce_dsp
        juce::juce_audio_basics
)
