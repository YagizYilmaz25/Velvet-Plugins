# Velvet Hale (Velvet Layer) developer tools: offline engine tests and an editor snapshot tool.
# Built only from the plugin's CMakeLists with -DVELVETLAYER_BUILD_TESTS=ON (never in CI / release builds).
juce_add_console_app(velvetlayer_engine_tests PRODUCT_NAME "velvetlayer_engine_tests")
target_sources(velvetlayer_engine_tests PRIVATE EngineTests.cpp)
target_compile_definitions(velvetlayer_engine_tests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(velvetlayer_engine_tests PRIVATE juce::juce_audio_basics juce::juce_dsp juce::juce_recommended_config_flags)

juce_add_console_app(velvetlayer_snapshot PRODUCT_NAME "velvetlayer_snapshot")
target_sources(velvetlayer_snapshot PRIVATE
    Snapshot.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../Source/PluginProcessor.cpp
    ${CMAKE_CURRENT_LIST_DIR}/../Source/PluginEditor.cpp)
target_compile_definitions(velvetlayer_snapshot PRIVATE
    JucePlugin_Name="Velvet Hale" JucePlugin_VersionString="${PROJECT_VERSION}"
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(velvetlayer_snapshot PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
