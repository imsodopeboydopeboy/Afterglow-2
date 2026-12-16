cmake_minimum_required(VERSION 3.22)

# Windows: link the C++ runtime statically so nobody needs to install the VC++ redistributable.
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

project(Afterglow VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---------------------------------------------------------------------------
# JUCE: downloaded automatically unless you point AFTERGLOW_JUCE_DIR at a local copy.
# ---------------------------------------------------------------------------
set(AFTERGLOW_JUCE_DIR "" CACHE PATH "Optional path to an existing JUCE checkout")

if(AFTERGLOW_JUCE_DIR)
    add_subdirectory("${AFTERGLOW_JUCE_DIR}" juce EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(juce
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.15
        GIT_SHALLOW    ON)
    FetchContent_MakeAvailable(juce)
endif()

# ---------------------------------------------------------------------------
# The plugin
# ---------------------------------------------------------------------------
set(AFTERGLOW_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND AFTERGLOW_FORMATS AU)
endif()

juce_add_plugin(Afterglow
    COMPANY_NAME                "Afterglow Audio"
    PLUGIN_MANUFACTURER_CODE    Agls
    PLUGIN_CODE                 Agam
    FORMATS                     ${AFTERGLOW_FORMATS}
    PRODUCT_NAME                "Afterglow"
    DESCRIPTION                 "Ambient guitar amps, cabs, swell, delay and shimmer reverb"
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    VST3_CATEGORIES             Fx Distortion Reverb
    AU_MAIN_TYPE                kAudioUnitType_Effect)

target_sources(Afterglow PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(Afterglow PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

# Linux machines without ALSA headers can still build the VST3 (the standalone app just has no audio device).
if(UNIX AND NOT APPLE)
    find_package(ALSA QUIET)
    if(NOT ALSA_FOUND)
        target_compile_definitions(Afterglow PUBLIC JUCE_ALSA=0 JUCE_JACK=0)
    endif()
endif()

target_link_libraries(Afterglow
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------------------
# Optional: offline test host (loads the built VST3, renders demo audio, checks for NaNs/clipping)
# ---------------------------------------------------------------------------
option(AFTERGLOW_BUILD_TEST_HOST "Build the offline test host in tools/" OFF)
if(AFTERGLOW_BUILD_TEST_HOST)
    juce_add_console_app(AfterglowTestHost PRODUCT_NAME "AfterglowTestHost")
    target_sources(AfterglowTestHost PRIVATE tools/TestHost.cpp)
    target_compile_definitions(AfterglowTestHost PRIVATE
        JUCE_PLUGINHOST_VST3=1
        JUCE_USE_CURL=0
        JUCE_WEB_BROWSER=0
        JUCE_ALSA=0
        JUCE_JACK=0
        JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(AfterglowTestHost PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_recommended_config_flags)
endif()
