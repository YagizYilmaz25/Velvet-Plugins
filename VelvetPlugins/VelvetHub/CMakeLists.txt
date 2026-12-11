cmake_minimum_required(VERSION 3.22)
project(VelvetHub VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.4
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(JUCE)

juce_add_gui_app(VelvetHub
    PRODUCT_NAME  "Velvet Hub"
    BUNDLE_ID     com.velvetaudio.velvethub
    COMPANY_NAME  "Velvet Audio"
    VERSION       1.0.0)

target_sources(VelvetHub PRIVATE Source/Main.cpp)

target_compile_definitions(VelvetHub PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:VelvetHub,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:VelvetHub,JUCE_VERSION>"
    NOMINMAX)

if (MSVC)
    target_compile_options(VelvetHub PRIVATE /utf-8)
endif()

target_link_libraries(VelvetHub PRIVATE
    juce::juce_gui_extra
    juce::juce_cryptography
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)
