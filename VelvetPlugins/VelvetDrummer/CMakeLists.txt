cmake_minimum_required(VERSION 3.22)
project(VelvetDrummer VERSION 2.0.0)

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

juce_add_gui_app(VelvetDrummer
    PRODUCT_NAME  "Velvet Drummer"
    BUNDLE_ID     com.velvetaudio.velvetdrummer
    COMPANY_NAME  "Velvet Audio"
    VERSION       2.0.0)

target_sources(VelvetDrummer PRIVATE Source/Main.cpp)

target_compile_definitions(VelvetDrummer PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:VelvetDrummer,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:VelvetDrummer,JUCE_VERSION>"
    NOMINMAX
    _USE_MATH_DEFINES)

if (MSVC)
    target_compile_options(VelvetDrummer PRIVATE /utf-8 /bigobj)
endif()

target_link_libraries(VelvetDrummer PRIVATE
    juce::juce_audio_utils
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)
