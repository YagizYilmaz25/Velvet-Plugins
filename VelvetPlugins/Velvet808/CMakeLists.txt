cmake_minimum_required(VERSION 3.22)
project(Velvet808 VERSION 2.0.0)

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

# Velvet Magma (formerly Velvet 808): 808 bass instrument (mono, glide, punch, harmonics, oversampled distortion, mix bus).
# PLUGIN_NAME is the name the DAW shows; PRODUCT_NAME (bundle file), codes and BUNDLE_ID stay as in 1.x
# so old projects find the same plugin.
juce_add_plugin(Velvet808
    COMPANY_NAME              "Velvet"
    PLUGIN_NAME               "Velvet 808 Bass"
    PLUGIN_MANUFACTURER_CODE  Vlvt
    PLUGIN_CODE               V808
    FORMATS                   ${VELVET_FORMATS}
    PRODUCT_NAME              "Velvet 808"
    BUNDLE_ID                 com.velvetaudio.velvet808
    IS_SYNTH                  TRUE
    NEEDS_MIDI_INPUT          TRUE
    NEEDS_MIDI_OUTPUT         FALSE
    IS_MIDI_EFFECT            FALSE
    VST3_CATEGORIES           Instrument Synth
    COPY_PLUGIN_AFTER_BUILD   FALSE
)

target_sources(Velvet808 PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
)

if (MSVC)
    target_compile_options(Velvet808 PRIVATE /utf-8)
endif()

target_compile_definitions(Velvet808 PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(Velvet808
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

# Offline engine tests (no JUCE). Off by default so the normal / CI build is unchanged.
option(VELVET808_BUILD_TESTS "Build the Velvet Magma engine tests" OFF)
if (VELVET808_BUILD_TESTS)
    add_subdirectory(Tests)
endif()
