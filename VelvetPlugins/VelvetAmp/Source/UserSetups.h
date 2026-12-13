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
};

} // namespace va
