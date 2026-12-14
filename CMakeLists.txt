cmake_minimum_required(VERSION 3.22)

# MUST be set BEFORE project(), otherwise the Mac build comes out arm64-only (universal = Apple Silicon + Intel)
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Universal binary")
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")

project(BreakdownMute VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

# Audio effect: IS_SYNTH FALSE + IS_MIDI_EFFECT FALSE (never both TRUE - Ableton rejects that)
juce_add_plugin(BreakdownMute
    COMPANY_NAME "WOLLER"
    BUNDLE_ID "com.woller.breakdownmute"
    PLUGIN_MANUFACTURER_CODE Wolr
    PLUGIN_CODE Brk1
    FORMATS VST3
    PRODUCT_NAME "Breakdown Mute"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Tools)

juce_generate_juce_header(BreakdownMute)

target_sources(BreakdownMute PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/BreakdownEngine.cpp)

target_compile_definitions(BreakdownMute PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(BreakdownMute
    PRIVATE juce::juce_audio_utils juce::juce_audio_formats
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

# Optional test tool (OFF by default, never part of the Mac build): -DBRK_BUILD_TESTS=ON
option(BRK_BUILD_TESTS "Build the BrkTest tool" OFF)
if(BRK_BUILD_TESTS)
    juce_add_console_app(BrkTest PRODUCT_NAME "BrkTest")
    juce_generate_juce_header(BrkTest)
    target_sources(BrkTest PRIVATE Tools/BrkTest.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/BreakdownEngine.cpp)
    target_include_directories(BrkTest PRIVATE Source)
    target_compile_definitions(BrkTest PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JucePlugin_Name="Breakdown Mute" JucePlugin_VersionString="${PROJECT_VERSION}" BRK_TEST_BUILD=1 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(BrkTest PRIVATE juce::juce_audio_utils juce::juce_audio_formats juce::juce_recommended_config_flags)
endif()
