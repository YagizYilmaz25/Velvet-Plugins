#pragma once

// Velvet Amp – capture library: the screened NAM captures of the separate, optional capture pack
// (its own installer; index.json written by the curation tool: category, author, loudness, cab-included
// flag) plus any .nam files the user drops into Documents/Velvet Amp/Captures (listed under "User").
// The pack uses the folder AmpRig 2.1.0 and earlier installed the same files into, so projects keep their ids.

#include <juce_core/juce_core.h>
#include <vector>

namespace va
{

struct CaptureInfo
{
    juce::String id;          // "lib:Amps/file.nam" or "user:<absolute path>"
    juce::String name, author, category;
    juce::File file;
    bool cab = false;
    float outDb = -18.0f;     // measured output level of a hard-picked note
};

class CaptureLibrary
{
public:
    static juce::File dataDir()
    {
        if (auto* env = std::getenv ("VELVET_AMP_DATA")) return juce::File (juce::String (env));
        return juce::File::getSpecialLocation (juce::File::commonApplicationDataDirectory)
                   .getChildFile ("Velvet Audio").getChildFile ("Velvet Amp");
    }
    static juce::File userDir()
    {
        return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Velvet Amp").getChildFile ("Captures");
    }

    void scan()
    {
        items.clear();
        const auto capDir = dataDir().getChildFile ("Captures");
        const auto json = juce::JSON::parse (capDir.getChildFile ("index.json"));
        if (auto* arr = json.getProperty ("captures", {}).getArray())
            for (const auto& v : *arr)
            {
                CaptureInfo c;
                const juce::String rel = v["file"].toString();
                c.id = "lib:" + rel;
                c.file = capDir.getChildFile (rel);
                c.name = v["name"].toString(); c.author = v["author"].toString(); c.category = v["category"].toString();
                c.cab = (bool) v["cab"]; c.outDb = (float) (double) v["outDb"];
                if (c.file.existsAsFile()) items.push_back (c);
            }
        userDir().createDirectory();
        for (const auto& f : userDir().findChildFiles (juce::File::findFiles, true, "*.nam"))
        {
            CaptureInfo c;
            c.id = "user:" + f.getFullPathName();
            c.file = f; c.name = f.getFileNameWithoutExtension(); c.category = "User";
            c.cab = c.name.containsIgnoreCase ("cab") || c.name.containsIgnoreCase ("full rig");
            c.outDb = -18.0f;   // unknown: the slot's level knob can trim it
            items.push_back (c);
        }
    }

    const std::vector<CaptureInfo>& all() const { return items; }
    bool hasPack() const { for (const auto& c : items) if (c.id.startsWith ("lib:")) return true; return false; }

    // readable name of a capture that is not on this computer: "lib:Amps/Tim R 5150.nam" -> "Tim R 5150"
    static juce::String nameFromId (const juce::String& id)
    {
        const auto path = id.fromFirstOccurrenceOf (":", false, false).replaceCharacter ('\\', '/');
        return path.fromLastOccurrenceOf ("/", false, false).upToLastOccurrenceOf (".", false, false).trim();
    }
    static bool isFromPack (const juce::String& id) { return id.startsWith ("lib:"); }

    const CaptureInfo* find (const juce::String& id) const
    {
        for (const auto& c : items) if (c.id == id) return &c;
        // a capture saved by absolute path that is not in the user folder
        if (id.startsWith ("user:")) { tmp = {}; tmp.id = id; tmp.file = juce::File (id.fromFirstOccurrenceOf ("user:", false, false)); tmp.name = tmp.file.getFileNameWithoutExtension(); tmp.category = "User"; return tmp.file.existsAsFile() ? &tmp : nullptr; }
        return nullptr;
    }

    // first capture whose name contains every given word (used by presets)
    juce::String findByName (const juce::String& words, const juce::String& category = {}) const
    {
        auto toks = juce::StringArray::fromTokens (words, " ", "");
        for (const auto& c : items)
        {
            if (category.isNotEmpty() && c.category != category) continue;
            bool ok = true;
            for (const auto& t : toks) if (! c.name.containsIgnoreCase (t)) { ok = false; break; }
            if (ok) return c.id;
        }
        return {};
    }

private:
    std::vector<CaptureInfo> items;
    mutable CaptureInfo tmp;
};

} // namespace va
