cmake_minimum_required(VERSION 3.22)
project(Monarch VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")  # no VC++ redistributable needed

option(MONARCH_TOOLS "Build the headless self-test and the offline renderer" OFF)

# Use a local JUCE checkout if JUCE_DIR is given, otherwise download the pinned version.
if(DEFINED JUCE_DIR)
    add_subdirectory(${JUCE_DIR} juce EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(juce
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(juce)
endif()

if(APPLE)
    set(MONARCH_FORMATS VST3 AU Standalone)
else()
    set(MONARCH_FORMATS VST3 Standalone)
endif()

juce_add_plugin(Monarch
    COMPANY_NAME "Monarch Audio"
    PLUGIN_MANUFACTURER_CODE Mnar
    PLUGIN_CODE Mnrc
    FORMATS ${MONARCH_FORMATS}
    PRODUCT_NAME "Monarch"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Fx Mastering Dynamics
    AU_MAIN_TYPE kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(MonarchAssets SOURCES
    Resources/fonts/Orbitron-700.ttf
    Resources/fonts/Orbitron-900.ttf
    Resources/fonts/Rajdhani-600.ttf
    Resources/fonts/ShareTechMono.ttf)
set_target_properties(MonarchAssets PROPERTIES POSITION_INDEPENDENT_CODE ON)

target_sources(Monarch PRIVATE
    Source/Dsp.h
    Source/Presets.h
    Source/Look.h
    Source/Look.cpp
    Source/PluginProcessor.h
    Source/PluginProcessor.cpp
    Source/PluginEditor.h
    Source/PluginEditor.cpp)

target_compile_definitions(Monarch PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(Monarch
    PRIVATE
        MonarchAssets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags)

# ---- Specter: the synth with preloaded instruments. Shares the look and DSP helpers with Monarch.
juce_add_plugin(Specter
    COMPANY_NAME "Monarch Audio"
    PLUGIN_MANUFACTURER_CODE Mnar
    PLUGIN_CODE Spct
    FORMATS ${MONARCH_FORMATS}
    PRODUCT_NAME "Specter"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(Specter PRIVATE
    Specter/SpecterPresets.h
    Specter/SpecterProcessor.h
    Specter/SpecterProcessor.cpp
    Specter/SpecterEditor.h
    Specter/SpecterEditor.cpp
    Source/Look.h
    Source/Look.cpp)
target_include_directories(Specter PUBLIC Source Specter)
target_compile_definitions(Specter PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(Specter
    PRIVATE
        MonarchAssets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags)

if(MONARCH_TOOLS)
    juce_add_console_app(MonarchTests PRODUCT_NAME "MonarchTests")
    target_sources(MonarchTests PRIVATE tools/MonarchTests.cpp)
    target_include_directories(MonarchTests PRIVATE Source tools)
    target_link_libraries(MonarchTests PRIVATE Monarch juce::juce_audio_utils juce::juce_dsp)

    juce_add_console_app(SpecterTests PRODUCT_NAME "SpecterTests")
    target_sources(SpecterTests PRIVATE tools/SpecterTests.cpp)
    target_include_directories(SpecterTests PRIVATE tools)
    target_link_libraries(SpecterTests PRIVATE Specter MonarchAssets juce::juce_audio_utils juce::juce_dsp)

    juce_add_console_app(SpecterDemo PRODUCT_NAME "SpecterDemo")
    target_sources(SpecterDemo PRIVATE tools/SpecterDemo.cpp)
    target_link_libraries(SpecterDemo PRIVATE Specter MonarchAssets juce::juce_audio_utils juce::juce_dsp)

    juce_add_console_app(MonarchSelfTest PRODUCT_NAME "MonarchSelfTest")
    target_sources(MonarchSelfTest PRIVATE tools/SelfTest.cpp)
    target_include_directories(MonarchSelfTest PRIVATE Source)
    target_link_libraries(MonarchSelfTest PRIVATE Monarch juce::juce_audio_utils juce::juce_dsp)

    juce_add_console_app(MonarchRender PRODUCT_NAME "MonarchRender")
    target_sources(MonarchRender PRIVATE tools/Render.cpp)
    target_include_directories(MonarchRender PRIVATE Source)
    target_link_libraries(MonarchRender PRIVATE Monarch juce::juce_audio_utils juce::juce_dsp)
endif()
