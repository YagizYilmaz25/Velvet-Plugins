cmake_minimum_required(VERSION 3.22)
project(VelvetLimit VERSION 2.0.0)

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

# Mastering limiter (true peak) with an EBU R128 / BS.1770 loudness meter.
juce_add_plugin(VelvetLimit
    COMPANY_NAME              "Velvet"
    PLUGIN_MANUFACTURER_CODE  Vlvt
    PLUGIN_CODE               Vlim
    FORMATS                   ${VELVET_FORMATS}
    PRODUCT_NAME              "Velvet Limit"
    PLUGIN_NAME               "Velvet MasterLimiter"
    BUNDLE_ID                 com.velvetaudio.velvetlimit
    MICROPHONE_PERMISSION_ENABLED FALSE
    IS_SYNTH                  FALSE
    NEEDS_MIDI_INPUT          FALSE
    NEEDS_MIDI_OUTPUT         FALSE
    IS_MIDI_EFFECT            FALSE
    VST3_CATEGORIES           Fx Dynamics Mastering
    COPY_PLUGIN_AFTER_BUILD   FALSE
)

target_sources(VelvetLimit PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
)

target_compile_definitions(VelvetLimit PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(VelvetLimit
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
