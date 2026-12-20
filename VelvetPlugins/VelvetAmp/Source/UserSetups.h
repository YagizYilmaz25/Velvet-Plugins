#pragma once

// Velvet Amp – the user's own setups (saved rigs).
//
// Setups live in Documents/Velvet Amp/Setups as small XML files (*.vasetup), so the standalone app
// and the plugin (FL Studio or any other host) read and write the same place.
//
// Loading also accepts the files the standalone app's own "Options > Save current state..." menu
// writes (JUCE's binary state), and the standalone app's last session can be imported from its
// settings file, so setups made before this existed are not lost.

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_data_structures/juce_data_structures.h>

namespace va
{

struct UserSetups
{
    static constexpr const char* extension = ".vasetup";

    static juce::File dir()
    {
        if (auto* env = std::getenv ("VELVET_AMP_SETUPS")) return juce::File (juce::String (env));
        return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Velvet Amp").getChildFile ("Setups");
    }

    // every saved setup, sorted by name (sub-folders included)
    static juce::Array<juce::File> list()
    {
        juce::Array<juce::File> files;
        const auto d = dir();
        if (d.isDirectory())
            files = d.findChildFiles (juce::File::findFiles, true, juce::String ("*") + extension);
        struct ByName { static int compareElements (const juce::File& a, const juce::File& b)
                        { return a.getFileNameWithoutExtension().compareNatural (b.getFileNameWithoutExtension()); } };
        ByName cmp;
        files.sort (cmp);
        return files;
    }

    static juce::File fileFor (const juce::String& name)
    {
        return dir().getChildFile (juce::File::createLegalFileName (name.trim())).withFileExtension (extension);
    }

    // Reads a setup from a file: our XML text, or the binary state the standalone app's
    // "Save current state..." menu writes. Returns null if it isn't a Velvet Amp state.
    static std::unique_ptr<juce::XmlElement> read (const juce::File& f, const juce::Identifier& stateType)
    {
        juce::MemoryBlock data;
        if (! f.loadFileAsData (data) || data.getSize() == 0) return nullptr;
        return parse (data, stateType);
    }

    static std::unique_ptr<juce::XmlElement> parse (const juce::MemoryBlock& data, const juce::Identifier& stateType)
    {
        std::unique_ptr<juce::XmlElement> xml (juce::AudioProcessor::getXmlFromBinary (data.getData(), (int) data.getSize()));
        if (xml == nullptr)
            xml = juce::parseXML (data.toString());
        if (xml == nullptr || ! xml->hasTagName (stateType.toString())) return nullptr;
        return xml;
    }

    static bool write (const juce::File& f, const juce::XmlElement& state)
    {
        f.getParentDirectory().createDirectory();
        return state.writeTo (f);
    }

    // The settings file of the standalone app (same options as StandaloneApp.cpp uses).
    static juce::PropertiesFile::Options standaloneSettingsOptions()
    {
        juce::PropertiesFile::Options options;
        options.applicationName     = "Velvet Amp";
        options.filenameSuffix      = ".settings";
        options.osxLibrarySubFolder = "Application Support";
       #if JUCE_LINUX || JUCE_BSD
        options.folderName          = "~/.config";
       #else
        options.folderName          = "";
       #endif
        return options;
    }

    // The state the standalone app had when it was last closed (it saves it on quit).
    static std::unique_ptr<juce::XmlElement> readStandaloneLastState (const juce::Identifier& stateType,
                                                                     juce::File settingsFile = {})
    {
        if (settingsFile == juce::File()) settingsFile = standaloneSettingsOptions().getDefaultFile();
        if (! settingsFile.existsAsFile()) return nullptr;
        juce::PropertiesFile props (settingsFile, standaloneSettingsOptions());
        juce::MemoryBlock data;
        if (! data.fromBase64Encoding (props.getValue ("filterState")) || data.getSize() == 0) return nullptr;
        return parse (data, stateType);
    }

    // The file the standalone app's "Options > Save current state..." / "Load a saved state..." menu
    // used last (JUCE keeps it in the same settings file).
    static juce::File standaloneLastStateFile (juce::File settingsFile = {})
    {
        if (settingsFile == juce::File()) settingsFile = standaloneSettingsOptions().getDefaultFile();
        if (! settingsFile.existsAsFile()) return {};
        juce::PropertiesFile props (settingsFile, standaloneSettingsOptions());
        const auto path = props.getValue ("lastStateFile");
        return juce::File::isAbsolutePath (path) ? juce::File (path) : juce::File();
    }

    static juce::File importMarker() { return dir().getChildFile (".imported-old-setups"); }

    // Copies setups made before 1.3.0 into the Setups folder, so MY SETUPS shows them:
    //  - every Velvet Amp state file in the folder the standalone app last saved/loaded a state in
    //    (the files its "Save current state..." menu wrote), named after the file,
    //  - the standalone app's last session, as "Uygulamadaki son ayar".
    // Runs once (a marker file remembers it) unless force is true. Existing setups are never
    // overwritten. Returns how many setups were added.
    static int importOldSetups (const juce::Identifier& stateType, bool force = false, juce::File settingsFile = {})
    {
        if (settingsFile == juce::File()) settingsFile = standaloneSettingsOptions().getDefaultFile();
        if (! settingsFile.existsAsFile()) return 0;            // the app never ran: nothing to import
        if (! force && importMarker().existsAsFile()) return 0;

        int added = 0;
        auto add = [&] (const juce::String& name, const juce::XmlElement& xml)
        {
            if (name.trim().isEmpty()) return;
            auto target = fileFor (name);
            if (target.existsAsFile()) return;
            if (write (target, xml)) ++added;
        };

        const auto last = standaloneLastStateFile (settingsFile);
        auto folder = last.existsAsFile() ? last.getParentDirectory() : last;
        if (folder.isDirectory() && folder != dir())
        {
            for (const auto& f : folder.findChildFiles (juce::File::findFiles, false, "*"))
            {
                if (f.getSize() <= 0 || f.getSize() > 2 * 1024 * 1024) continue;   // states are small
                if (auto xml = read (f, stateType)) add (f.getFileNameWithoutExtension(), *xml);
            }
        }

        if (auto xml = readStandaloneLastState (stateType, settingsFile))
            add ("Uygulamadaki son ayar", *xml);

        dir().createDirectory();
        importMarker().replaceWithText ("imported\n");
        return added;
    }
};

} // namespace va
