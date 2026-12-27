cmake_minimum_required(VERSION 3.22)
project(VelvetUd VERSION 2.0.1)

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

juce_add_plugin(VelvetUd
    COMPANY_NAME              "Velvet"
    PLUGIN_MANUFACTURER_CODE  Vlvt
    PLUGIN_CODE               Vud1
    FORMATS                   ${VELVET_FORMATS}
    PRODUCT_NAME              "Velvet Ud"
    BUNDLE_ID                 com.velvetaudio.velvetud
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "Velvet ses girişini (gitar, mikrofon) işlemek için kullanır."
    IS_SYNTH                  TRUE
    NEEDS_MIDI_INPUT          TRUE
    NEEDS_MIDI_OUTPUT         FALSE
    IS_MIDI_EFFECT            FALSE
    VST3_CATEGORIES           Instrument
    COPY_PLUGIN_AFTER_BUILD   FALSE
)

target_sources(VelvetUd PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    ThirdParty/MTS-ESP/libMTSClient.cpp
)
target_include_directories(VelvetUd PRIVATE ThirdParty/MTS-ESP)
target_link_libraries(VelvetUd PRIVATE ${CMAKE_DL_LIBS})

target_compile_definitions(VelvetUd PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

if (MSVC)
    target_compile_options(VelvetUd PRIVATE /utf-8)
endif()

target_link_libraries(VelvetUd
    PRIVATE
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
