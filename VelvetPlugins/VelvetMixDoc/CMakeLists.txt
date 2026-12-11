cmake_minimum_required(VERSION 3.22)
project(VelvetMixDoc VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.4
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(JUCE)

juce_add_gui_app(VelvetMixDoc
    PRODUCT_NAME  "Velvet Mix Doktoru"
    COMPANY_NAME  "Velvet Audio"
    VERSION       1.0.0)

target_sources(VelvetMixDoc PRIVATE Source/Main.cpp)

target_compile_definitions(VelvetMixDoc PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:VelvetMixDoc,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:VelvetMixDoc,JUCE_VERSION>"
    NOMINMAX
    _USE_MATH_DEFINES)

if (MSVC)
    target_compile_options(VelvetMixDoc PRIVATE /utf-8 /bigobj)
endif()

target_link_libraries(VelvetMixDoc PRIVATE
    juce::juce_audio_utils
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)
