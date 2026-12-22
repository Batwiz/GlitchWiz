cmake_minimum_required(VERSION 3.22)

project(GlitchWiz VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/utf-8 /permissive- /EHsc)
    add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN _CRT_SECURE_NO_WARNINGS)
endif()

# Use local shallow clone if available; otherwise fetch JUCE 9.0.7 automatically
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/extern/JUCE/CMakeLists.txt")
    add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/extern/JUCE" JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(
        JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 9.0.7
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(JUCE)
endif()

# Core pure C++20 GlitchWiz library (independent of GUI/audio host so tests run natively!)
set(GLITCHWIZ_CORE_SOURCES
    Source/Audio/SliceDetector.cpp
    Source/Midi/MidiProcessor.cpp
    Source/Sequencer/SequencerEngine.cpp
    Source/DSP/DspEffects.cpp
    Source/DSP/DspEngine.cpp
    Source/DNA/GlitchDna.cpp
    Source/DNA/DnaEvolutionEngine.cpp
    Source/DNA/DnaEngine.cpp
    Source/DNA/DnaBrowser.cpp
    Source/Random/RandomEngine.cpp
    Source/AI/AiGlitchEngine.cpp
    Source/Presets/PresetManager.cpp
)

add_library(GlitchWizCore STATIC ${GLITCHWIZ_CORE_SOURCES})
target_include_directories(GlitchWizCore PUBLIC Source)
target_compile_features(GlitchWizCore PUBLIC cxx_std_20)
set_target_properties(GlitchWizCore PROPERTIES POSITION_INDEPENDENT_CODE ON)

# JUCE Plugin Target (VST3 + AU on macOS + Standalone)
if(APPLE)
    set(GLITCHWIZ_FORMATS VST3 AU Standalone)
else()
    set(GLITCHWIZ_FORMATS VST3 Standalone)
endif()

juce_add_plugin(GlitchWiz
    COMPANY_NAME "GlitchWiz Audio"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Gwaz
    PLUGIN_CODE Glwz
    FORMATS ${GLITCHWIZ_FORMATS}
    PRODUCT_NAME "GlitchWiz"
    BUNDLE_ID "com.glitchwizaudio.glitchwiz"
    VST3_CATEGORIES "Instrument" "Sampler" "Fx"
)

target_sources(GlitchWiz PRIVATE
    Source/Core/ParameterLayout.cpp
    Source/Audio/GlitchVoice.cpp
    Source/Audio/AudioEngine.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/GUI/LookAndFeel.cpp
    Source/GUI/WaveformRenderer.cpp
    Source/GUI/SequencerView.cpp
    Source/GUI/DnaView.cpp
    Source/GUI/FxRackView.cpp
    Source/GUI/MacrosBar.cpp
)

target_include_directories(GlitchWiz PRIVATE Source)
target_compile_definitions(GlitchWiz PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_USE_FLAC=1
)

option(GLITCHWIZ_ENABLE_LTO "Enable link-time optimization (slower link)" OFF)
if(GLITCHWIZ_ENABLE_LTO)
    target_link_libraries(GlitchWiz PUBLIC juce::juce_recommended_lto_flags)
endif()

target_link_libraries(GlitchWiz
    PRIVATE
        GlitchWizCore
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_audio_formats
        juce::juce_gui_basics
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)

# Standalone C++20 verification test suite
enable_testing()
add_executable(GlitchWizTests Tests/GlitchWizTests.cpp Source/Audio/GlitchVoice.cpp)
target_include_directories(GlitchWizTests PRIVATE Source)
target_link_libraries(GlitchWizTests PRIVATE GlitchWizCore)
add_test(NAME GlitchWizTests COMMAND GlitchWizTests)
