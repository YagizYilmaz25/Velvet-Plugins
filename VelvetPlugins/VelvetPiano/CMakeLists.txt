cmake_minimum_required(VERSION 3.22)
project(VelvetPiano VERSION 2.0.0)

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

juce_add_plugin(VelvetPiano
    COMPANY_NAME              "Velvet"
    PLUGIN_MANUFACTURER_CODE  Vlvt
    PLUGIN_CODE               Vpn1
    FORMATS                   ${VELVET_FORMATS}
    PRODUCT_NAME              "Velvet Piano"
    PLUGIN_NAME               "Velvet Piano"
    BUNDLE_ID                 com.velvetaudio.velvetpiano
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "Velvet ses girişini (gitar, mikrofon) işlemek için kullanır."
    IS_SYNTH                  TRUE
    NEEDS_MIDI_INPUT          TRUE
    NEEDS_MIDI_OUTPUT         FALSE
    IS_MIDI_EFFECT            FALSE
    VST3_CATEGORIES           Instrument Piano
    COPY_PLUGIN_AFTER_BUILD   FALSE
)

target_sources(VelvetPiano PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
)

target_compile_definitions(VelvetPiano PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

if (MSVC)
    target_compile_options(VelvetPiano PRIVATE /utf-8)
endif()

target_link_libraries(VelvetPiano
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
