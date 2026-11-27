cmake_minimum_required(VERSION 3.22)

# macOS 11 (Big Sur) on Intel is the minimum; build universal (x86_64 + arm64) on CI.
# No -march flags anywhere: the DSP is scalar C++ and runs on any x86-64 (no AVX2 needed).
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
if(APPLE AND NOT CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "x86_64;arm64" CACHE STRING "macOS architectures")
endif()
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")  # static CRT: no VC++ redist needed
endif()
project(RmMax VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---- Core engine (no JUCE dependency, unit-testable) ----
add_library(rmmax_engine STATIC
    Source/engine/Engine.cpp
    Source/engine/Tempo.cpp
    Source/engine/SceneFx.cpp
    Source/engine/IsolateFx.cpp
    Source/engine/XPad.cpp
    Source/engine/ReleaseFx.cpp
    Source/engine/Presets.cpp)
target_include_directories(rmmax_engine PUBLIC Source/engine)
set_target_properties(rmmax_engine PROPERTIES POSITION_INDEPENDENT_CODE ON)

option(RMMAX_BUILD_TESTS "Build engine tests" ON)
if(RMMAX_BUILD_TESTS)
    add_executable(rmmax_tests tests/EngineTests.cpp)
    target_link_libraries(rmmax_tests PRIVATE rmmax_engine)
    enable_testing()
    add_test(NAME engine COMMAND rmmax_tests)
endif()

option(RMMAX_BUILD_PLUGIN "Build the JUCE plugin" ON)
if(NOT RMMAX_BUILD_PLUGIN)
    return()
endif()

# ---- JUCE ----
set(JUCE_DIR "" CACHE PATH "Path to a local JUCE checkout (optional)")
if(JUCE_DIR)
    add_subdirectory(${JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(BRAND_NAME "YourBrand")
set(PRODUCT_NAME "RM Max")

set(RMMAX_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND RMMAX_FORMATS AU)
endif()

juce_add_plugin(RmMax
    COMPANY_NAME "${BRAND_NAME}"
    PLUGIN_MANUFACTURER_CODE Ybrd
    PLUGIN_CODE Rmmx
    FORMATS ${RMMAX_FORMATS}
    PRODUCT_NAME "${PRODUCT_NAME}"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Delay Reverb
    AU_MAIN_TYPE kAudioUnitType_MusicEffect)

set(RMMAX_PLUGIN_SOURCES
    Source/plugin/PluginProcessor.cpp
    Source/plugin/PluginEditor.cpp
    Source/plugin/Themes.cpp)

target_sources(RmMax PRIVATE ${RMMAX_PLUGIN_SOURCES})

target_compile_definitions(RmMax PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(RmMax
    PRIVATE
        rmmax_engine
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---- optional: UI screenshots (run under xvfb-run on a headless Linux box) ----
option(RMMAX_BUILD_SNAPSHOTS "Build the UI screenshot tool" OFF)
if(RMMAX_BUILD_SNAPSHOTS)
    juce_add_console_app(rmmax_snapshots PRODUCT_NAME "RM Max Snapshots")
    target_sources(rmmax_snapshots PRIVATE tools/Snapshots.cpp ${RMMAX_PLUGIN_SOURCES})
    target_compile_definitions(rmmax_snapshots PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="RM Max"
        JUCE_STANDALONE_APPLICATION=1)
    target_link_libraries(rmmax_snapshots PRIVATE rmmax_engine juce::juce_audio_utils juce::juce_recommended_config_flags)
endif()
