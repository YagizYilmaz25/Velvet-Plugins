cmake_minimum_required(VERSION 3.22)
project(VelvetHalfTime VERSION 2.0.0)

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

# PLUGIN_NAME is the name the DAW shows; PRODUCT_NAME (bundle file), codes and BUNDLE_ID stay as in 1.x
juce_add_plugin(VelvetHalfTime
    COMPANY_NAME              "Velvet"
    PLUGIN_NAME               "Velvet SlowMo"
    PLUGIN_MANUFACTURER_CODE  Vlvt
    PLUGIN_CODE               Vht1
    FORMATS                   ${VELVET_FORMATS}
    PRODUCT_NAME              "Velvet HalfTime"
    BUNDLE_ID                 com.velvetaudio.velvethalftime
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "Velvet ses girişini (gitar, mikrofon) işlemek için kullanır."
    IS_SYNTH                  FALSE
    NEEDS_MIDI_INPUT          FALSE
    NEEDS_MIDI_OUTPUT         FALSE
    IS_MIDI_EFFECT            FALSE
    VST3_CATEGORIES           Fx "Pitch Shift"
    COPY_PLUGIN_AFTER_BUILD   FALSE
)

target_sources(VelvetHalfTime PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
)

target_compile_definitions(VelvetHalfTime PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

if (MSVC)
    target_compile_options(VelvetHalfTime PRIVATE /utf-8)
endif()

target_link_libraries(VelvetHalfTime
    PRIVATE
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
