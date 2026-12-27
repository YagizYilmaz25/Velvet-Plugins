cmake_minimum_required(VERSION 3.22)
project(VelvetHub VERSION 2.1.0)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.18-security
    GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(JUCE)

juce_add_gui_app(VelvetHub
    PRODUCT_NAME  "Velvet Hub"
    BUNDLE_ID     com.velvetaudio.velvethub
    COMPANY_NAME  "Velvet Audio"
    ICON_BIG      ${CMAKE_CURRENT_SOURCE_DIR}/Assets/icon.png
    VERSION       2.1.0)

target_sources(VelvetHub PRIVATE Source/Main.cpp)
if (APPLE)
    target_sources(VelvetHub PRIVATE Source/HubChrome.mm)
endif()

# The hub's own files: display type and one real screen per product
file(GLOB HUB_SHOTS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/Assets/shots/*.jpg)
juce_add_binary_data(VelvetHubAssets
    HEADER_NAME HubAssets.h
    NAMESPACE   HubAssets
    SOURCES     ${HUB_SHOTS}
                ${CMAKE_CURRENT_SOURCE_DIR}/../installer/LICENCES.txt
                Assets/fonts/InterDisplay-SemiBold.ttf
                Assets/fonts/InterDisplay-Medium.ttf)
set_target_properties(VelvetHubAssets PROPERTIES POSITION_INDEPENDENT_CODE ON)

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
    VelvetHubAssets
    juce::juce_gui_extra
    juce::juce_cryptography
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)
