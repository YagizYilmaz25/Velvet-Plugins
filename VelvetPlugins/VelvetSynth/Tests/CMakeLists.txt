# Velvet Yakamoz (Velvet Synth) engine tests: pure C++17, no JUCE.
# Standalone:  cmake -S . -B build && cmake --build build && ./build/velvetsynth_engine_tests
cmake_minimum_required(VERSION 3.22)
if (NOT DEFINED PROJECT_NAME)
    project(VelvetSynthEngineTests CXX)
endif()
add_executable(velvetsynth_engine_tests EngineTests.cpp)
target_include_directories(velvetsynth_engine_tests PRIVATE ${CMAKE_CURRENT_LIST_DIR}/../Source)
target_compile_features(velvetsynth_engine_tests PRIVATE cxx_std_17)
if (NOT MSVC)
    target_compile_options(velvetsynth_engine_tests PRIVATE -O2)
endif()

# Processor-level tool: editor snapshots, preset level table, old-state check, MIDI / arp checks.
# Needs JUCE: only when built from the plugin's CMakeLists with VELVETSYNTH_BUILD_TESTS=ON.
if (COMMAND juce_add_console_app)
    juce_add_console_app(velvetsynth_tool PRODUCT_NAME "velvetsynth_tool")
    target_sources(velvetsynth_tool PRIVATE
        Snapshot.cpp
        ${CMAKE_CURRENT_LIST_DIR}/../Source/PluginProcessor.cpp
        ${CMAKE_CURRENT_LIST_DIR}/../Source/PluginEditor.cpp)
    target_compile_definitions(velvetsynth_tool PRIVATE
        JucePlugin_Name="Velvet Yakamoz" JucePlugin_VersionString="${PROJECT_VERSION}"
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
    if (MSVC)
        target_compile_options(velvetsynth_tool PRIVATE /utf-8)
    endif()
    target_link_libraries(velvetsynth_tool PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
endif()
