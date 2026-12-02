cmake_minimum_required(VERSION 3.22)
project(Obelisk VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

option(OBELISK_BUILD_TESTS "Build the DSP test/measurement harness" OFF)
option(OBELISK_BUILD_RENDERER "Build obelisk_render, the command-line WAV renderer (no JUCE needed)" ON)
option(OBELISK_RENDER_ONLY "ONLY build obelisk_render: skips JUCE entirely (fast, no downloads)" OFF)
option(OBELISK_STANDALONE_ONLY "Build only the real-time Standalone application (skip VST3/AU)" OFF)
set(OBELISK_JUCE_DIR "" CACHE PATH "Path to an existing JUCE checkout (leave empty to download JUCE 8 automatically)")
set(OBELISK_ASIO_SDK_DIR "" CACHE PATH "Windows only: Steinberg ASIO SDK folder; enables low-latency ASIO in the Standalone")

# --------------------------------------------------------------------------- command-line renderer (no JUCE)
if(OBELISK_BUILD_RENDERER OR OBELISK_RENDER_ONLY)
    add_executable(obelisk_render Tools/obelisk_render.cpp)
    target_include_directories(obelisk_render PRIVATE Source Source/DSP)
    if(MSVC)
        target_compile_options(obelisk_render PRIVATE /fp:precise /O2)
    else()
        target_compile_options(obelisk_render PRIVATE -O2 -fno-fast-math)
    endif()
endif()
if(OBELISK_RENDER_ONLY)
    return()
endif()

enable_language(C)

# --------------------------------------------------------------------------- DSP tests (no JUCE needed)
if(OBELISK_BUILD_TESTS)
    add_executable(obelisk_dsp_test Tests/dsp_test.cpp)
    target_include_directories(obelisk_dsp_test PRIVATE Source/DSP)
    if(NOT MSVC)
        target_compile_options(obelisk_dsp_test PRIVATE -O2)
    endif()
endif()

# --------------------------------------------------------------------------- JUCE
if(OBELISK_JUCE_DIR)
    add_subdirectory(${OBELISK_JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.6
        GIT_SHALLOW    ON)
    FetchContent_MakeAvailable(JUCE)
endif()

# --------------------------------------------------------------------------- plugin
if(OBELISK_STANDALONE_ONLY)
    set(OBELISK_FORMATS Standalone)
else()
    set(OBELISK_FORMATS VST3 Standalone)
    if(APPLE)
        list(APPEND OBELISK_FORMATS AU)
    endif()
endif()

juce_add_plugin(Obelisk
    COMPANY_NAME                "Obelisk Audio"
    BUNDLE_ID                   com.obeliskaudio.obelisk
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            TRUE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     TRUE
    PLUGIN_MANUFACTURER_CODE    Obsk
    PLUGIN_CODE                 Obl1
    FORMATS                     ${OBELISK_FORMATS}
    PRODUCT_NAME                "Obelisk"
    VST3_CATEGORIES             Fx Distortion
    AU_MAIN_TYPE                kAudioUnitType_Effect)

target_sources(Obelisk PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h
    Source/ObeliskLookAndFeel.h
    Source/Parameters.h
    Source/Presets.h
    Source/DSP/ObeliskDsp.h)

target_include_directories(Obelisk PRIVATE Source)

# The DSP relies on IEEE semantics (NaN guard, ADAA): never build it with fast-math.
if(MSVC)
    target_compile_options(Obelisk PRIVATE /fp:precise)
else()
    target_compile_options(Obelisk PRIVATE -fno-fast-math)
endif()

target_compile_definitions(Obelisk PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

# Optional ASIO (Windows). The SDK is licensed separately by Steinberg - check its terms before you distribute a build.
if(WIN32 AND OBELISK_ASIO_SDK_DIR)
    target_compile_definitions(Obelisk PUBLIC JUCE_ASIO=1)
    target_include_directories(Obelisk PRIVATE ${OBELISK_ASIO_SDK_DIR}/common)
endif()

target_link_libraries(Obelisk
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
