cmake_minimum_required(VERSION 3.22)
project(VelvetAmp VERSION 2.1.0)

# AU only exists on macOS
if (NOT DEFINED VELVET_FORMATS)
    if (APPLE)
        set(VELVET_FORMATS VST3 AU Standalone)
    else()
        set(VELVET_FORMATS VST3 Standalone)
    endif()
endif()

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

# Eigen (MPL-2.0, header only) for the Neural Amp Modeler core
if (NOT EIGEN_DIR)
    FetchContent_Declare(
        eigen
        GIT_REPOSITORY https://gitlab.com/libeigen/eigen.git
        GIT_TAG        3.4.0
        GIT_SHALLOW    TRUE
        SOURCE_SUBDIR  do-not-add-eigen-targets
    )
    FetchContent_MakeAvailable(eigen)
    set(EIGEN_DIR ${eigen_SOURCE_DIR})
endif()

juce_add_plugin(VelvetAmp
    COMPANY_NAME              "Velvet"
    PLUGIN_MANUFACTURER_CODE  Vlvt
    PLUGIN_CODE               Vam1
    FORMATS                   ${VELVET_FORMATS}
    PRODUCT_NAME              "Velvet Amp"
    PLUGIN_NAME               "Velvet AmpRig"
    BUNDLE_ID                 com.velvetaudio.velvetamp
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "Velvet ses girişini (gitar, mikrofon) işlemek için kullanır."
    IS_SYNTH                  FALSE
    NEEDS_MIDI_INPUT          FALSE
    NEEDS_MIDI_OUTPUT         FALSE
    IS_MIDI_EFFECT            FALSE
    VST3_CATEGORIES           Fx Distortion
    COPY_PLUGIN_AFTER_BUILD   FALSE
)

file(GLOB NAM_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/ThirdParty/NAM/*.cpp ${CMAKE_CURRENT_SOURCE_DIR}/ThirdParty/NAM/*/*.cpp)

target_sources(VelvetAmp PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    ${NAM_SOURCES}
)

target_include_directories(VelvetAmp PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/ThirdParty
    ${CMAKE_CURRENT_SOURCE_DIR}/ThirdParty/nlohmann
    ${EIGEN_DIR}
)

target_compile_definitions(VelvetAmp PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    NAM_SAMPLE_FLOAT
    NOMINMAX
    JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1
)

# our own standalone app (guitar input un-muted on first launch, audio settings opened)
target_sources(VelvetAmp_Standalone PRIVATE Source/StandaloneApp.cpp)

# ASIO (Windows): put the Steinberg ASIO SDK in VelvetPlugins/ThirdParty/asiosdk (or pass -DASIO_SDK_DIR=...)
if (WIN32 AND NOT ASIO_SDK_DIR AND EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/../ThirdParty/asiosdk/common/asio.h)
    set(ASIO_SDK_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../ThirdParty/asiosdk)
endif()
if (WIN32 AND ASIO_SDK_DIR)
    target_compile_definitions(VelvetAmp PUBLIC JUCE_ASIO=1)
    target_include_directories(VelvetAmp PRIVATE ${ASIO_SDK_DIR}/common)
    message(STATUS "Velvet Amp: ASIO enabled (${ASIO_SDK_DIR})")
endif()

# The neural network runs ~4x faster with AVX2 (any Intel since 2013 / AMD Ryzen).
# It is set for the whole target, not just the NAM sources: Eigen types must have the same
# alignment in every translation unit.
if (MSVC)
    target_compile_options(VelvetAmp PRIVATE /utf-8 /bigobj /arch:AVX2)
else()
    if (APPLE)
        # universal binary: AVX2/FMA only for the Intel slice (Apple Silicon uses NEON)
        target_compile_options(VelvetAmp PRIVATE "SHELL:-Xarch_x86_64 -mavx2" "SHELL:-Xarch_x86_64 -mfma")
    else()
        target_compile_options(VelvetAmp PRIVATE -mavx2 -mfma)
    endif()
endif()

target_link_libraries(VelvetAmp
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
