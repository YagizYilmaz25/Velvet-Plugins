cmake_minimum_required(VERSION 3.22)
project(VelvetSynth VERSION 2.1.0)

# AU only exists on macOS
if (NOT DEFINED VELVET_FORMATS)
    if (APPLE)
        set(VELVET_FORMATS VST3 AU Standalone)
    else()
        set(VELVET_FORMATS VST3 Standalone)
    endif()
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.18-security
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(JUCE)

# Velvet Yakamoz (formerly Velvet Synth). PLUGIN_NAME is the name the DAW shows; PRODUCT_NAME (bundle file),
# codes and BUNDLE_ID stay as in 1.x so old projects find the same plugin.
juce_add_plugin(VelvetSynth
    COMPANY_NAME              "Velvet"
    PLUGIN_NAME               "Velvet PolySynth"
    PLUGIN_MANUFACTURER_CODE  Vlvt
    PLUGIN_CODE               Vsy1
    FORMATS                   ${VELVET_FORMATS}
    PRODUCT_NAME              "Velvet Synth"
    BUNDLE_ID                 com.velvetaudio.velvetsynth
    IS_SYNTH                  TRUE
    NEEDS_MIDI_INPUT          TRUE
    NEEDS_MIDI_OUTPUT         FALSE
    IS_MIDI_EFFECT            FALSE
    VST3_CATEGORIES           Instrument Synth
    COPY_PLUGIN_AFTER_BUILD   FALSE
)

target_sources(VelvetSynth PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
)

target_compile_definitions(VelvetSynth PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

if (MSVC)
    target_compile_options(VelvetSynth PRIVATE /utf-8)
endif()

target_link_libraries(VelvetSynth
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

# Offline engine tests (no JUCE) and an editor snapshot tool. Off by default so the normal / CI build is unchanged.
option(VELVETSYNTH_BUILD_TESTS "Build the Velvet Yakamoz engine tests" OFF)
if (VELVETSYNTH_BUILD_TESTS)
    add_subdirectory(Tests)
endif()
