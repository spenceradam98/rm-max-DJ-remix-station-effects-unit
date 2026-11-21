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
project(SceneStation VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---- Core engine (no JUCE dependency, unit-testable) ----
add_library(scenestation_engine STATIC
    Source/engine/Engine.cpp
    Source/engine/Tempo.cpp
    Source/engine/SceneFx.cpp
    Source/engine/IsolateFx.cpp
    Source/engine/XPad.cpp
    Source/engine/ReleaseFx.cpp
    Source/engine/Presets.cpp)
target_include_directories(scenestation_engine PUBLIC Source/engine)
set_target_properties(scenestation_engine PROPERTIES POSITION_INDEPENDENT_CODE ON)

option(SCENESTATION_BUILD_TESTS "Build engine tests" ON)
if(SCENESTATION_BUILD_TESTS)
    add_executable(scenestation_tests tests/EngineTests.cpp)
    target_link_libraries(scenestation_tests PRIVATE scenestation_engine)
    enable_testing()
    add_test(NAME engine COMMAND scenestation_tests)
endif()

option(SCENESTATION_BUILD_PLUGIN "Build the JUCE plugin" ON)
if(NOT SCENESTATION_BUILD_PLUGIN)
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
set(PRODUCT_NAME "Scene Station")

set(SCENESTATION_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND SCENESTATION_FORMATS AU)
endif()

juce_add_plugin(SceneStation
    COMPANY_NAME "${BRAND_NAME}"
    PLUGIN_MANUFACTURER_CODE Ybrd
    PLUGIN_CODE Scst
    FORMATS ${SCENESTATION_FORMATS}
    PRODUCT_NAME "${PRODUCT_NAME}"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Delay Reverb
    AU_MAIN_TYPE kAudioUnitType_MusicEffect)

set(SCENESTATION_PLUGIN_SOURCES
    Source/plugin/PluginProcessor.cpp
    Source/plugin/PluginEditor.cpp
    Source/plugin/Themes.cpp)

target_sources(SceneStation PRIVATE ${SCENESTATION_PLUGIN_SOURCES})

target_compile_definitions(SceneStation PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(SceneStation
    PRIVATE
        scenestation_engine
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---- optional: UI screenshots (run under xvfb-run on a headless Linux box) ----
option(SCENESTATION_BUILD_SNAPSHOTS "Build the UI screenshot tool" OFF)
if(SCENESTATION_BUILD_SNAPSHOTS)
    juce_add_console_app(scenestation_snapshots PRODUCT_NAME "Scene Station Snapshots")
    target_sources(scenestation_snapshots PRIVATE tools/Snapshots.cpp ${SCENESTATION_PLUGIN_SOURCES})
    target_compile_definitions(scenestation_snapshots PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="Scene Station"
        JUCE_STANDALONE_APPLICATION=1)
    target_link_libraries(scenestation_snapshots PRIVATE scenestation_engine juce::juce_audio_utils juce::juce_recommended_config_flags)
endif()
