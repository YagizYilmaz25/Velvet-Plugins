cmake_minimum_required(VERSION 3.22)
project(VelvetVox VERSION 1.4.0)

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

# The chain reuses the DSP engines of Velvet EQ, Velvet Reverb and Velvet Delay (included from their folders).
juce_add_plugin(VelvetVox
    COMPANY_NAME              "Velvet"
    PLUGIN_MANUFACTURER_CODE  Vlvt
    PLUGIN_CODE               Vvox
    FORMATS                   ${VELVET_FORMATS}
    PRODUCT_NAME              "Velvet Vox"
    PLUGIN_NAME               "Velvet VocalChain"
    BUNDLE_ID                 com.velvetaudio.velvetvox
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "Velvet ses girişini (vokal mikrofonu) işlemek için kullanır."
    IS_SYNTH                  FALSE
    NEEDS_MIDI_INPUT          FALSE
    NEEDS_MIDI_OUTPUT         FALSE
    IS_MIDI_EFFECT            FALSE
    VST3_CATEGORIES           Fx Dynamics EQ
    COPY_PLUGIN_AFTER_BUILD   FALSE
)

target_sources(VelvetVox PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
)

target_compile_definitions(VelvetVox PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(VelvetVox
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
