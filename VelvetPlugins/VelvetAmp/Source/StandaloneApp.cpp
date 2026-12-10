// Velvet Amp – standalone application (Windows .exe).
// Same as JUCE's default standalone app, except that guitar input is NOT muted on first launch:
// JUCE mutes inputs by default to avoid laptop-mic feedback, but an amp app is useless without input.
// Only compiled into the Standalone target (JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1).

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_plugin_client/detail/juce_CreatePluginFilter.h>
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

namespace juce
{
class VelvetAmpStandaloneApp final : public JUCEApplication
{
public:
    VelvetAmpStandaloneApp()
    {
        PropertiesFile::Options options;
        options.applicationName     = CharPointer_UTF8 (JucePlugin_Name);
        options.filenameSuffix      = ".settings";
        options.osxLibrarySubFolder = "Application Support";
       #if JUCE_LINUX || JUCE_BSD
        options.folderName          = "~/.config";
       #else
        options.folderName          = "";
       #endif
        appProperties.setStorageParameters (options);
    }

    const String getApplicationName() override              { return CharPointer_UTF8 (JucePlugin_Name); }
    const String getApplicationVersion() override           { return JucePlugin_VersionString; }
    bool moreThanOneInstanceAllowed() override              { return false; }
    void anotherInstanceStarted (const String&) override    {}

    void initialise (const String&) override
    {
        auto* settings = appProperties.getUserSettings();
        const bool firstRun = ! settings->containsKey ("shouldMuteInput");
        if (firstRun) settings->setValue ("shouldMuteInput", false);   // guitar input on from the start

        auto holder = std::make_unique<StandalonePluginHolder> (settings, false, String{}, nullptr, Array<StandalonePluginHolder::PluginInOuts>(), false);
        if (firstRun) holder->getMuteInputValue().setValue (false);

        if (Desktop::getInstance().getDisplays().displays.isEmpty()) { pluginHolder = std::move (holder); return; }
        mainWindow = std::make_unique<StandaloneFilterWindow> (getApplicationName(),
                                                               LookAndFeel::getDefaultLookAndFeel().findColour (ResizableWindow::backgroundColourId),
                                                               std::move (holder));
        mainWindow->setVisible (true);
        if (firstRun) mainWindow->pluginHolder->showAudioSettingsDialog();   // pick the audio interface (ASIO) right away
    }

    void shutdown() override { pluginHolder = nullptr; mainWindow = nullptr; appProperties.saveIfNeeded(); }

    void systemRequestedQuit() override
    {
        if (pluginHolder != nullptr) pluginHolder->savePluginState();
        if (mainWindow != nullptr) mainWindow->pluginHolder->savePluginState();
        if (ModalComponentManager::getInstance()->cancelAllModalComponents())
            Timer::callAfterDelay (100, [] { if (auto app = JUCEApplicationBase::getInstance()) app->systemRequestedQuit(); });
        else
            quit();
    }

private:
    ApplicationProperties appProperties;
    std::unique_ptr<StandaloneFilterWindow> mainWindow;
    std::unique_ptr<StandalonePluginHolder> pluginHolder;
};
} // namespace juce

juce::JUCEApplicationBase* juce_CreateApplication() { return new juce::VelvetAmpStandaloneApp(); }
