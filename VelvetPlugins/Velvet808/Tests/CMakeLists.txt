# Velvet Magma engine tests: pure C++17, no JUCE.
# Standalone:  cmake -S . -B build && cmake --build build && ./build/velvet808_engine_tests
cmake_minimum_required(VERSION 3.22)
if (NOT DEFINED PROJECT_NAME)
    project(Velvet808EngineTests CXX)
endif()
add_executable(velvet808_engine_tests EngineTests.cpp)
target_include_directories(velvet808_engine_tests PRIVATE ${CMAKE_CURRENT_LIST_DIR}/../Source)
target_compile_features(velvet808_engine_tests PRIVATE cxx_std_17)

# Editor snapshot tool (needs JUCE: only when built from the plugin's CMakeLists with VELVET808_BUILD_TESTS=ON)
if (COMMAND juce_add_console_app)
    juce_add_console_app(velvet808_snapshot PRODUCT_NAME "velvet808_snapshot")
    target_sources(velvet808_snapshot PRIVATE
        Snapshot.cpp
        ${CMAKE_CURRENT_LIST_DIR}/../Source/PluginProcessor.cpp
        ${CMAKE_CURRENT_LIST_DIR}/../Source/PluginEditor.cpp)
    target_compile_definitions(velvet808_snapshot PRIVATE
        JucePlugin_Name="Velvet Magma" JucePlugin_VersionString="${PROJECT_VERSION}"
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(velvet808_snapshot PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
endif()
