cmake_minimum_required(VERSION 3.22)
project(TokenWiseChordMap VERSION 1.0.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE 9.0.4 resolution: explicit JUCE_DIR -> local repo JUCE -> box JUCE -> FetchContent
set(JUCE_DIR "" CACHE PATH "Path to local JUCE source directory")
if (JUCE_DIR AND EXISTS "${JUCE_DIR}/CMakeLists.txt")
    message(STATUS "Using JUCE from JUCE_DIR: ${JUCE_DIR}")
    add_subdirectory("${JUCE_DIR}" "${CMAKE_BINARY_DIR}/juce_build")
elseif (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    message(STATUS "Using bundled JUCE in ${CMAKE_CURRENT_SOURCE_DIR}/JUCE")
    add_subdirectory(JUCE)
elseif (EXISTS "/workspace/serpent_render/JUCE/CMakeLists.txt")
    message(STATUS "Using box JUCE at /workspace/serpent_render/JUCE")
    add_subdirectory("/workspace/serpent_render/JUCE" "${CMAKE_BINARY_DIR}/juce_build")
else()
    message(STATUS "Fetching JUCE 9.0.4 via FetchContent")
    include(FetchContent)
    FetchContent_Declare(
        JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 9.0.4
        GIT_SHALLOW ON
    )
    FetchContent_MakeAvailable(JUCE)
endif()

set(CHORDMAP_FORMATS VST3 Standalone)
if (APPLE)
    list(APPEND CHORDMAP_FORMATS AU)
endif()

juce_add_plugin(TokenWiseChordMap
    COMPANY_NAME "TokenWise"
    BUNDLE_ID com.tokenwise.chordmap
    PLUGIN_MANUFACTURER_CODE Tkwz
    PLUGIN_CODE Twcm
    FORMATS ${CHORDMAP_FORMATS}
    PRODUCT_NAME "TokenWise ChordMap"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    VST3_CATEGORIES Instrument Synth
    COPY_PLUGIN_AFTER_BUILD FALSE
)

juce_add_binary_data(ChordMapData
    SOURCES
        Resources/Inter-Black.otf
        Resources/Inter-Bold.otf
        Resources/Inter-Medium.otf
        Resources/SpaceMono-Bold.ttf
)

set(CHORDMAP_CORE_SOURCES
    Source/MusicTheory.cpp
    Source/ProjectModel.cpp
    Source/MidiExporter.cpp
    Source/AudioEngine.cpp
)

set(CHORDMAP_PLUGIN_SOURCES
    ${CHORDMAP_CORE_SOURCES}
    Source/PluginProcessor.cpp
    Source/PianoRollComponent.cpp
    Source/ChordBubblePalette.cpp
    Source/PluginEditor.cpp
)

target_sources(TokenWiseChordMap PRIVATE ${CHORDMAP_PLUGIN_SOURCES})

target_compile_definitions(TokenWiseChordMap
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
)

target_link_libraries(TokenWiseChordMap
    PRIVATE
        ChordMapData
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

# Fast pure-C++17 unit tests (no JUCE dependency)
add_executable(ChordMapUnitTests
    Tests/UnitTests.cpp
    Source/MusicTheory.cpp
    Source/ProjectModel.cpp
    Source/MidiExporter.cpp
    Source/AudioEngine.cpp
)
target_include_directories(ChordMapUnitTests PRIVATE Source)
target_compile_features(ChordMapUnitTests PRIVATE cxx_std_17)

# Offline QA & high-res UI screenshot renderer
option(CHORDMAP_BUILD_QA "Build offline QA and screenshot renderer" OFF)
if (CHORDMAP_BUILD_QA)
    juce_add_console_app(ChordMapQA PRODUCT_NAME "ChordMapQA")
    target_sources(ChordMapQA PRIVATE Tests/ChordMapQA.cpp ${CHORDMAP_PLUGIN_SOURCES})
    target_include_directories(ChordMapQA PRIVATE Source)
    target_compile_definitions(ChordMapQA PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        JucePlugin_Name="TokenWise ChordMap"
    )
    target_link_libraries(ChordMapQA PRIVATE
        ChordMapData
        juce::juce_audio_utils
        juce::juce_recommended_config_flags
    )
endif()
