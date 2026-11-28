cmake_minimum_required(VERSION 3.22)

# MBStudio91 OTTO - synth FM a 8 operatori e 48 algoritmi, motore scritto da zero.
project(OTTO VERSION 0.1.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(APPLE)
    if(NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "x86_64;arm64" CACHE STRING "" FORCE)
    endif()
    if(NOT CMAKE_OSX_DEPLOYMENT_TARGET)
        set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "" FORCE)
    endif()
endif()

include(FetchContent)
set(JUCE_DIR "" CACHE PATH "Percorso di una copia locale di JUCE")
if(JUCE_DIR AND EXISTS "${JUCE_DIR}/CMakeLists.txt")
    add_subdirectory("${JUCE_DIR}" JUCE)
else()
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 9.0.5
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# Motore senza JUCE: serve anche allo strumento di prova
add_library(otto_engine STATIC Source/Engine.cpp Source/Algorithms.cpp)
target_include_directories(otto_engine PUBLIC Source)
target_compile_definitions(otto_engine PUBLIC _USE_MATH_DEFINES)

add_executable(otto_render tools/render.cpp)
target_link_libraries(otto_render PRIVATE otto_engine)

set(OTTO_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND OTTO_FORMATS AU)
endif()

juce_add_plugin(OTTO
    COMPANY_NAME "MBStudio91"
    COMPANY_WEBSITE "https://mbstudio91.fun"
    BUNDLE_ID "fun.mbstudio91.otto"
    PRODUCT_NAME "OTTO"
    VERSION ${PROJECT_VERSION}
    PLUGIN_MANUFACTURER_CODE Mbst
    PLUGIN_CODE Mot8
    FORMATS ${OTTO_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    HARDENED_RUNTIME_ENABLED TRUE
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Assets/brand/otto_icon.png")

include(MBStudioUI/MBStudioUI.cmake)
mbstudio_ui_add(OTTO)

set(OTTO_SOURCES Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/AlgorithmChart.cpp Source/Params.cpp)
target_sources(OTTO PRIVATE ${OTTO_SOURCES})

target_compile_definitions(OTTO PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_JACK=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)

target_link_libraries(OTTO
    PRIVATE
        otto_engine
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags)

# Prova del pannello senza DAW (solo per lo sviluppo)
option(OTTO_SNAPSHOT "Compila lo strumento di prova del pannello" OFF)
if(OTTO_SNAPSHOT)
    juce_add_gui_app(OTTOSnapshot PRODUCT_NAME "OTTO Snapshot")
    mbstudio_ui_add(OTTOSnapshot)
    target_sources(OTTOSnapshot PRIVATE tools/snapshot.cpp ${OTTO_SOURCES})
    target_compile_definitions(OTTOSnapshot PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JucePlugin_Name="OTTO" JucePlugin_IsSynth=1 JucePlugin_WantsMidiInput=1 JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0)
    target_link_libraries(OTTOSnapshot PRIVATE otto_engine juce::juce_audio_utils juce::juce_dsp)
endif()
