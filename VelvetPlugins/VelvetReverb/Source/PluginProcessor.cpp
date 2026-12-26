#include "PluginProcessor.h"
#include "PluginEditor.h"

// Choice lists: 1.x items keep their order, new items are appended
const juce::StringArray VelvetReverbAudioProcessor::modeNames  { "Room", "Chamber", "Hall", "Plate",
                                                                 "Vintage Plate", "Cathedral", "Shimmer", "Ambience", "Gated" };
const juce::StringArray VelvetReverbAudioProcessor::colorNames { "Modern", "1970s", "1980s", "Lo-Fi" };
const juce::StringArray VelvetReverbAudioProcessor::syncNames  { "Free", "1/64", "1/32", "1/16", "1/8", "1/4",
                                                                 "1/8 D", "1/16 D", "1/8 T", "1/16 T" };
const juce::StringArray VelvetReverbAudioProcessor::modStyleNames  { "Random", "Chorus" };
const juce::StringArray VelvetReverbAudioProcessor::shimPitchNames { "+1 Oct", "+5th", "+1 Oct +5th", "-1 Oct" };

namespace
{
    constexpr int kStateVersion = 2;

    enum Cat { catInit, catVocal, catDrums, catInstr, catRetro, catAmbient, catMix };

    struct Preset { const char* name; Cat cat; std::vector<std::pair<const char*, float>> values; };

    // Values not listed fall back to the parameter's default. Indices 0-11 are the 1.x presets (same
    // index, same settings); "output" values level-match every preset (tests: +-1 dB on a mixed program).
    const std::vector<Preset>& factoryPresets()
    {
        static const std::vector<Preset> p = {
            { "Init", catInit, {} },
            { "Vocal Plate", catVocal,      { { "mode", 3 }, { "decay", 1.8f }, { "size", 50 }, { "predelay", 40 }, { "diffusion", 85 }, { "earlylate", 90 },
                                              { "moddepth", 35 }, { "bassmult", 0.9f }, { "hidamp", 9000 }, { "lowcut", 200 }, { "highcut", 11000 }, { "mix", 25 }, { "duck", 30 } } },
            { "Drum Room", catDrums,        { { "mode", 0 }, { "decay", 0.9f }, { "size", 35 }, { "predelay", 5 }, { "diffusion", 70 }, { "earlylate", 40 },
                                              { "moddepth", 20 }, { "bassmult", 1.0f }, { "hidamp", 7000 }, { "lowcut", 150 }, { "highcut", 9000 }, { "mix", 20 } } },
            { "Tight Ambience", catDrums,   { { "mode", 0 }, { "decay", 0.5f }, { "size", 25 }, { "predelay", 0 }, { "earlylate", 30 }, { "moddepth", 15 },
                                              { "lowcut", 200 }, { "highcut", 10000 }, { "mix", 15 } } },
            { "Big Hall", catAmbient,       { { "mode", 2 }, { "decay", 3.5f }, { "size", 85 }, { "predelay", 25 }, { "diffusion", 80 }, { "earlylate", 70 },
                                              { "moddepth", 40 }, { "bassmult", 1.3f }, { "hidamp", 6000 }, { "lowcut", 100 }, { "highcut", 10000 }, { "mix", 30 } } },
            { "Cathedral", catAmbient,      { { "mode", 2 }, { "decay", 8.0f }, { "size", 100 }, { "predelay", 60 }, { "diffusion", 90 }, { "earlylate", 85 },
                                              { "moddepth", 50 }, { "bassmult", 1.4f }, { "hidamp", 4500 }, { "lowcut", 80 }, { "highcut", 8000 }, { "mix", 35 } } },
            { "70s Chamber", catRetro,      { { "mode", 1 }, { "color", 1 }, { "decay", 1.6f }, { "size", 55 }, { "predelay", 15 }, { "moddepth", 25 },
                                              { "hidamp", 5000 }, { "lowcut", 120 }, { "highcut", 7000 }, { "mix", 25 } } },
            { "80s Snare Plate", catDrums,  { { "mode", 3 }, { "color", 2 }, { "decay", 2.2f }, { "size", 60 }, { "predelay", 10 }, { "moddepth", 60 },
                                              { "hidamp", 12000 }, { "lowcut", 250 }, { "highcut", 14000 }, { "mix", 30 } } },
            { "Ducked Vocal Hall", catVocal,{ { "mode", 2 }, { "decay", 2.8f }, { "size", 70 }, { "pdsync", 3 }, { "earlylate", 75 }, { "moddepth", 40 },
                                              { "duck", 60 }, { "duckrel", 350 }, { "lowcut", 200 }, { "highcut", 10000 }, { "mix", 30 } } },
            { "Ambient Wash", catAmbient,   { { "mode", 2 }, { "decay", 12.0f }, { "size", 100 }, { "predelay", 80 }, { "diffusion", 100 }, { "earlylate", 100 },
                                              { "moddepth", 80 }, { "modrate", 0.4f }, { "bassmult", 1.2f }, { "hidamp", 5000 }, { "lowcut", 150 }, { "highcut", 9000 }, { "mix", 45 } } },
            { "Infinite Pad", catAmbient,   { { "mode", 2 }, { "decay", 20.0f }, { "size", 100 }, { "predelay", 30 }, { "diffusion", 100 }, { "earlylate", 100 },
                                              { "moddepth", 70 }, { "hidamp", 6000 }, { "lowcut", 120 }, { "mix", 50 } } },
            { "Lo-Fi Room", catRetro,       { { "mode", 0 }, { "color", 3 }, { "decay", 1.2f }, { "size", 40 }, { "predelay", 10 }, { "mix", 30 } } },

            // ---- 2.0 ----
            // Vocals
            { "Pop Vocal Plate", catVocal,   { { "mode", 4 }, { "decay", 1.6f }, { "size", 55 }, { "predelay", 35 }, { "diffusion", 80 }, { "earlylate", 95 },
                                              { "moddepth", 30 }, { "bassmult", 0.8f }, { "highmult", 0.45f }, { "hidamp", 8000 }, { "lowcut", 250 }, { "highcut", 12000 },
                                              { "eqmid", -2.0f }, { "eqmidf", 450 }, { "duck", 25 }, { "mix", 22 } } },
            { "Airy Vocal Plate", catVocal,  { { "mode", 4 }, { "decay", 2.2f }, { "size", 60 }, { "predelay", 50 }, { "diffusion", 85 }, { "earlylate", 95 },
                                              { "moddepth", 35 }, { "bassmult", 0.7f }, { "highmult", 0.6f }, { "hidamp", 10000 }, { "lowcut", 320 }, { "highcut", 16000 },
                                              { "eqhigh", 3.0f }, { "duck", 35 }, { "mix", 22 } } },
            { "R&B Vocal Hall", catVocal,    { { "mode", 2 }, { "decay", 2.4f }, { "size", 70 }, { "pdsync", 4 }, { "diffusion", 80 }, { "earlylate", 80 },
                                              { "moddepth", 45 }, { "bassmult", 0.9f }, { "highmult", 0.3f }, { "lowcut", 220 }, { "highcut", 9500 }, { "duck", 50 },
                                              { "duckrel", 400 }, { "mix", 25 } } },
            { "Ballad Vocal Hall", catVocal, { { "mode", 2 }, { "decay", 3.2f }, { "size", 80 }, { "predelay", 45 }, { "diffusion", 85 }, { "earlylate", 80 },
                                              { "moddepth", 40 }, { "bassmult", 1.0f }, { "highmult", 0.3f }, { "lowcut", 180 }, { "highcut", 10000 }, { "eqhigh", -2.0f },
                                              { "duck", 30 }, { "mix", 28 } } },
            { "Trap Vocal Room", catVocal,   { { "mode", 0 }, { "decay", 0.8f }, { "size", 30 }, { "predelay", 20 }, { "diffusion", 75 }, { "earlylate", 60 },
                                              { "moddepth", 20 }, { "bassmult", 0.8f }, { "lowcut", 300 }, { "highcut", 9000 }, { "duck", 40 }, { "duckrel", 200 }, { "mix", 18 } } },
            { "Rap Vocal Ambience", catVocal,{ { "mode", 7 }, { "decay", 0.5f }, { "size", 30 }, { "predelay", 0 }, { "diffusion", 70 }, { "earlylate", 40 },
                                              { "moddepth", 10 }, { "lowcut", 300 }, { "highcut", 10000 }, { "mix", 15 } } },

            // Drums
            { "Gated Snare 80s", catDrums,   { { "mode", 8 }, { "color", 2 }, { "decay", 0.35f }, { "size", 50 }, { "predelay", 0 }, { "diffusion", 90 },
                                              { "earlylate", 75 }, { "moddepth", 20 }, { "lowcut", 200 }, { "highcut", 11000 }, { "eqlow", -3.0f }, { "mix", 35 } } },
            { "Gated Tom Wall", catDrums,    { { "mode", 8 }, { "decay", 0.55f }, { "size", 70 }, { "predelay", 5 }, { "diffusion", 90 }, { "earlylate", 70 },
                                              { "lowcut", 90 }, { "highcut", 9000 }, { "mix", 30 } } },
            { "Studio Drum Ambience", catDrums, { { "mode", 7 }, { "decay", 0.6f }, { "size", 45 }, { "predelay", 2 }, { "earlylate", 35 }, { "moddepth", 15 },
                                              { "lowcut", 150 }, { "highcut", 11000 }, { "mix", 20 } } },
            { "Rock Drum Room", catDrums,    { { "mode", 0 }, { "decay", 1.1f }, { "size", 55 }, { "predelay", 4 }, { "diffusion", 70 }, { "earlylate", 45 },
                                              { "moddepth", 20 }, { "bassmult", 1.1f }, { "lowcut", 120 }, { "highcut", 10000 }, { "mix", 22 } } },
            { "Snare Plate Bright", catDrums,{ { "mode", 4 }, { "decay", 1.4f }, { "size", 50 }, { "predelay", 10 }, { "diffusion", 90 }, { "earlylate", 95 },
                                              { "moddepth", 25 }, { "bassmult", 0.8f }, { "highmult", 0.55f }, { "hidamp", 9000 }, { "lowcut", 300 }, { "highcut", 14000 },
                                              { "eqhigh", 2.0f }, { "mix", 25 } } },
            { "Trap Snare Hall", catDrums,   { { "mode", 2 }, { "decay", 1.8f }, { "size", 60 }, { "pdsync", 2 }, { "diffusion", 85 }, { "earlylate", 75 },
                                              { "moddepth", 30 }, { "lowcut", 350 }, { "highcut", 10000 }, { "mix", 20 } } },

            // Instruments
            { "Piano Concert Hall", catInstr,{ { "mode", 2 }, { "decay", 2.6f }, { "size", 80 }, { "predelay", 20 }, { "diffusion", 70 }, { "earlylate", 65 },
                                              { "moddepth", 12 }, { "modrate", 0.4f }, { "bassmult", 1.15f }, { "highmult", 0.3f }, { "lowcut", 90 }, { "highcut", 11000 }, { "mix", 25 } } },
            { "Acoustic Guitar Room", catInstr, { { "mode", 1 }, { "decay", 1.2f }, { "size", 45 }, { "predelay", 10 }, { "diffusion", 70 }, { "earlylate", 55 },
                                              { "moddepth", 20 }, { "lowcut", 150 }, { "highcut", 11000 }, { "mix", 20 } } },
            { "Strings Scoring Stage", catInstr, { { "mode", 2 }, { "decay", 2.2f }, { "size", 75 }, { "predelay", 18 }, { "diffusion", 80 }, { "earlylate", 60 },
                                              { "attack", 10 }, { "moddepth", 30 }, { "bassmult", 1.1f }, { "highmult", 0.3f }, { "lowcut", 80 }, { "highcut", 10000 }, { "mix", 28 } } },
            { "Clean Guitar Plate", catInstr,{ { "mode", 3 }, { "decay", 1.8f }, { "size", 50 }, { "predelay", 15 }, { "diffusion", 80 }, { "earlylate", 90 },
                                              { "moddepth", 35 }, { "lowcut", 180 }, { "highcut", 9000 }, { "mix", 22 } } },

            // Retro / Lo-Fi
            { "Synthwave Hall", catRetro,    { { "mode", 2 }, { "color", 2 }, { "modstyle", 1 }, { "decay", 4.0f }, { "size", 85 }, { "pdsync", 4 },
                                              { "diffusion", 85 }, { "earlylate", 80 }, { "moddepth", 60 }, { "modrate", 0.5f }, { "lowcut", 150 }, { "highcut", 12000 }, { "mix", 35 } } },
            { "80s Digital Plate", catRetro, { { "mode", 3 }, { "color", 2 }, { "modstyle", 1 }, { "decay", 2.5f }, { "size", 60 }, { "predelay", 20 },
                                              { "moddepth", 55 }, { "lowcut", 220 }, { "highcut", 13000 }, { "mix", 30 } } },
            { "70s Studio Chamber", catRetro,{ { "mode", 1 }, { "color", 1 }, { "decay", 1.4f }, { "size", 50 }, { "predelay", 12 }, { "diffusion", 70 },
                                              { "moddepth", 20 }, { "lowcut", 120 }, { "highcut", 8000 }, { "mix", 25 } } },
            { "Lo-Fi Dusty Hall", catRetro,  { { "mode", 2 }, { "color", 3 }, { "decay", 2.5f }, { "size", 70 }, { "predelay", 20 }, { "moddepth", 60 },
                                              { "modrate", 0.8f }, { "lowcut", 200 }, { "mix", 30 } } },
            { "Lo-Fi Bedroom Plate", catRetro, { { "mode", 4 }, { "color", 3 }, { "decay", 1.6f }, { "size", 45 }, { "predelay", 15 }, { "moddepth", 50 },
                                              { "lowcut", 250 }, { "mix", 28 } } },

            // Cinematic / ambient
            { "Cinematic Hall", catAmbient,  { { "mode", 5 }, { "decay", 6.5f }, { "size", 90 }, { "predelay", 40 }, { "diffusion", 90 }, { "earlylate", 80 },
                                              { "attack", 30 }, { "moddepth", 45 }, { "bassmult", 1.2f }, { "highmult", 0.35f }, { "lowcut", 120 }, { "highcut", 10000 }, { "mix", 35 } } },
            { "Cathedral Bloom", catAmbient, { { "mode", 5 }, { "decay", 9.0f }, { "size", 100 }, { "predelay", 60 }, { "diffusion", 95 }, { "earlylate", 85 },
                                              { "moddepth", 50 }, { "bassmult", 1.3f }, { "highmult", 0.3f }, { "lowcut", 100 }, { "highcut", 9000 }, { "mix", 40 } } },
            { "Ambient Shimmer", catAmbient, { { "mode", 6 }, { "shimmer", 55 }, { "shimpitch", 0 }, { "decay", 6.0f }, { "size", 90 }, { "predelay", 50 },
                                              { "diffusion", 95 }, { "earlylate", 95 }, { "moddepth", 50 }, { "lowcut", 200 }, { "highcut", 12000 }, { "mix", 40 } } },
            { "Heavenly Fifths", catAmbient, { { "mode", 6 }, { "shimmer", 45 }, { "shimpitch", 1 }, { "decay", 5.0f }, { "size", 85 }, { "predelay", 40 },
                                              { "diffusion", 95 }, { "earlylate", 95 }, { "moddepth", 45 }, { "lowcut", 220 }, { "highcut", 11000 }, { "mix", 38 } } },
            { "Dark Octave Down", catAmbient,{ { "mode", 6 }, { "shimmer", 40 }, { "shimpitch", 3 }, { "decay", 5.0f }, { "size", 90 }, { "predelay", 30 },
                                              { "diffusion", 95 }, { "earlylate", 95 }, { "moddepth", 40 }, { "lowcut", 60 }, { "highcut", 8000 }, { "mix", 35 } } },
            { "Shimmer Pad Cloud", catAmbient, { { "mode", 6 }, { "shimmer", 70 }, { "shimpitch", 2 }, { "decay", 9.0f }, { "size", 100 }, { "predelay", 60 },
                                              { "diffusion", 100 }, { "earlylate", 100 }, { "moddepth", 55 }, { "attack", 40 }, { "lowcut", 250 }, { "highcut", 13000 }, { "mix", 50 } } },
            { "Endless Drone", catAmbient,   { { "mode", 2 }, { "modstyle", 1 }, { "decay", 20.0f }, { "size", 100 }, { "predelay", 40 }, { "diffusion", 100 },
                                              { "earlylate", 100 }, { "moddepth", 70 }, { "modrate", 0.3f }, { "highmult", 0.3f }, { "lowcut", 120 }, { "highcut", 9000 }, { "mix", 55 } } },
            { "Swelling Pad Hall", catAmbient, { { "mode", 2 }, { "attack", 70 }, { "decay", 5.0f }, { "size", 90 }, { "predelay", 20 }, { "diffusion", 90 },
                                              { "earlylate", 95 }, { "moddepth", 50 }, { "lowcut", 150 }, { "highcut", 10000 }, { "mix", 40 } } },
            { "Slow Bloom Swell", catAmbient,{ { "mode", 5 }, { "attack", 100 }, { "decay", 3.5f }, { "size", 80 }, { "predelay", 0 }, { "diffusion", 90 },
                                              { "earlylate", 100 }, { "moddepth", 40 }, { "lowcut", 150 }, { "highcut", 10000 }, { "mix", 40 } } },

            // Mix / utility
            { "Mix Glue Ambience", catMix,   { { "mode", 7 }, { "decay", 0.4f }, { "size", 30 }, { "predelay", 0 }, { "earlylate", 40 }, { "moddepth", 10 },
                                              { "lowcut", 250 }, { "highcut", 8000 }, { "mix", 10 } } },
            { "Wide Stereo Room", catMix,    { { "mode", 1 }, { "decay", 1.0f }, { "size", 50 }, { "predelay", 8 }, { "earlylate", 50 }, { "moddepth", 25 },
                                              { "lowcut", 200 }, { "highcut", 10000 }, { "width", 100 }, { "mix", 15 } } },
            { "Mono Narrow Plate", catMix,   { { "mode", 3 }, { "decay", 1.5f }, { "size", 45 }, { "predelay", 25 }, { "cross", 100 }, { "width", 20 },
                                              { "lowcut", 250 }, { "highcut", 9000 }, { "mix", 20 } } },
            { "Big Arena", catMix,           { { "mode", 2 }, { "decay", 3.0f }, { "size", 95 }, { "predelay", 30 }, { "diffusion", 85 }, { "earlylate", 70 },
                                              { "moddepth", 35 }, { "bassmult", 1.1f }, { "lowcut", 120 }, { "highcut", 9000 }, { "mix", 25 } } },
            { "Small Club", catMix,          { { "mode", 0 }, { "decay", 0.8f }, { "size", 40 }, { "predelay", 6 }, { "earlylate", 50 }, { "moddepth", 20 },
                                              { "lowcut", 150 }, { "highcut", 9000 }, { "mix", 18 } } },
        };
        return p;
    }

    juce::String catName (Cat c)
    {
        switch (c)
        {
            case catVocal:   return juce::String::fromUTF8 ("VOKAL");
            case catDrums:   return juce::String::fromUTF8 ("DAVUL");
            case catInstr:   return juce::String::fromUTF8 ("ENSTRÜMAN");
            case catRetro:   return juce::String::fromUTF8 ("RETRO / LO-FI");
            case catAmbient: return juce::String::fromUTF8 ("SİNEMATİK / AMBİYANS");
            case catMix:     return juce::String::fromUTF8 ("MİX / YARDIMCI");
            case catInit:    break;
        }
        return "INIT";
    }

    // value text
    juce::String hzText (float v) { return v >= 1000.0f ? juce::String (v / 1000.0f, v >= 10000.0f ? 1 : 2) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz"; }
    juce::String msText (float v) { return (v < 10.0f ? juce::String (v, 1) : juce::String (juce::roundToInt (v))) + " ms"; }
    juce::String secText (float v) { return juce::String (v, v < 10.0f ? 2 : 1) + " s"; }
    juce::String pctText (float v) { return juce::String (juce::roundToInt (v)) + " %"; }
    juce::String dbText (float v) { return (v > 0.04f ? "+" : "") + juce::String (v, 1) + " dB"; }
    juce::String multText (float v) { return juce::String (v, 2) + " x"; }

    float parseNumber (const juce::String& t)
    {
        const auto s = t.trim().toLowerCase();
        float v = s.getFloatValue();
        if (s.containsChar ('k') && ! s.contains ("ms")) v *= 1000.0f;
        return v;
    }
}

juce::StringArray VelvetReverbAudioProcessor::presetNames()
{
    juce::StringArray names;
    for (const auto& p : factoryPresets()) names.add (p.name);
    return names;
}

juce::String VelvetReverbAudioProcessor::presetCategory (int index)
{
    const auto& p = factoryPresets();
    return juce::isPositiveAndBelow (index, (int) p.size()) ? catName (p[(size_t) index].cat) : juce::String();
}

int VelvetReverbAudioProcessor::getNumPrograms() { return (int) factoryPresets().size(); }

const juce::String VelvetReverbAudioProcessor::getProgramName (int index)
{
    const auto& p = factoryPresets();
    return juce::isPositiveAndBelow (index, (int) p.size()) ? juce::String (p[(size_t) index].name) : juce::String();
}

void VelvetReverbAudioProcessor::applyPreset (int index)
{
    const auto& presets = factoryPresets();
    if (! juce::isPositiveAndBelow (index, (int) presets.size()))
        return;

    for (auto* param : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (param))
        {
            if (rp->getParameterID() == "freeze")
                continue;                                  // a preset never freezes or unfreezes the tail
            float value = rp->convertFrom0to1 (rp->getDefaultValue());
            for (const auto& [id, v] : presets[(size_t) index].values)
                if (rp->getParameterID() == id) value = v;
            rp->beginChangeGesture();
            rp->setValueNotifyingHost (rp->convertTo0to1 (value));
            rp->endChangeGesture();
        }

    userPresetName.clear();
    currentPreset.store (index);
    apvts.state.setProperty ("preset", index, nullptr);
}

juce::File VelvetReverbAudioProcessor::userPresetFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Velvet Kubbe").getChildFile ("Presets");
}

bool VelvetReverbAudioProcessor::saveUserPreset (const juce::File& file)
{
    auto state = apvts.copyState();
    state.setProperty ("kubbeVersion", kStateVersion, nullptr);
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    if (xml == nullptr) return false;
    file.getParentDirectory().createDirectory();
    if (! xml->writeTo (file)) return false;
    userPresetName = file.getFileNameWithoutExtension();
    return true;
}

bool VelvetReverbAudioProcessor::loadUserPreset (const juce::File& file)
{
    auto xml = juce::XmlDocument::parse (file);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return false;

    const auto tree = juce::ValueTree::fromXml (*xml);
    for (auto* param : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (param))
        {
            if (rp->getParameterID() == "freeze") continue;
            float value = rp->convertFrom0to1 (rp->getDefaultValue());
            const auto child = tree.getChildWithProperty ("id", rp->getParameterID());
            if (child.isValid() && child.hasProperty ("value"))
                value = (float) child.getProperty ("value");
            rp->beginChangeGesture();
            rp->setValueNotifyingHost (rp->convertTo0to1 (value));
            rp->endChangeGesture();
        }
    userPresetName = file.getFileNameWithoutExtension();
    return true;
}

VelvetReverbAudioProcessor::VelvetReverbAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createLayout())
{
    for (auto* param : getParameters())
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (param))
            raw[p->getParameterID()] = apvts.getRawParameterValue (p->getParameterID());
}

juce::AudioProcessorValueTreeState::ParameterLayout VelvetReverbAudioProcessor::createLayout()
{
    using Range = juce::NormalisableRange<float>;
    using Attr  = juce::AudioParameterFloatAttributes;
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    auto skewed = [] (float lo, float hi, float interval, float centre)
    {
        Range r (lo, hi, interval);
        r.setSkewForCentre (centre);
        return r;
    };

    auto attr = [] (juce::String (*fn) (float), const char* label)
    {
        return Attr().withLabel (label)
                     .withStringFromValueFunction ([fn] (float v, int) { return fn (v); })
                     .withValueFromStringFunction ([] (const juce::String& t) { return parseNumber (t); });
    };

    auto addFloat = [&params] (const char* id, const char* name, Range range, float def, Attr a)
    {
        params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name, range, def, a));
    };

    // ---- 1.x parameters (IDs, ranges and order unchanged) ----
    params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "mode", 1 },  "Mode",  modeNames, 2));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "color", 1 }, "Color", colorNames, 0));

    addFloat ("decay",     "Decay",      skewed (0.2f, 20.0f, 0.01f, 2.5f),         2.5f,    attr (secText, "s"));
    addFloat ("size",      "Size",       Range (0.0f, 100.0f, 0.1f),                60.0f,   attr (pctText, "%"));
    addFloat ("predelay",  "Pre-Delay",  Range (0.0f, 250.0f, 0.1f),                15.0f,   attr (msText, "ms"));
    addFloat ("diffusion", "Diffusion",  Range (0.0f, 100.0f, 0.1f),                75.0f,   attr (pctText, "%"));
    addFloat ("earlylate", "Early/Late", Range (0.0f, 100.0f, 0.1f),                70.0f,   attr (pctText, "%"));
    addFloat ("moddepth",  "Mod Depth",  Range (0.0f, 100.0f, 0.1f),                40.0f,   attr (pctText, "%"));
    addFloat ("modrate",   "Mod Rate",   skewed (0.05f, 5.0f, 0.01f, 0.8f),         0.6f,
              attr ([] (float v) { return juce::String (v, 2) + " Hz"; }, "Hz"));
    addFloat ("bassmult",  "Bass Mult",  skewed (0.25f, 2.5f, 0.01f, 1.0f),         1.2f,    attr (multText, "x"));
    addFloat ("hidamp",    "High Damp",  skewed (1000.0f, 18000.0f, 1.0f, 6000.0f), 7000.0f, attr (hzText, "Hz"));
    addFloat ("bassx",     "Bass X",     skewed (50.0f, 1000.0f, 1.0f, 250.0f),     250.0f,  attr (hzText, "Hz"));
    addFloat ("duck",      "Ducking",    Range (0.0f, 100.0f, 0.1f),                0.0f,    attr (pctText, "%"));
    addFloat ("duckrel",   "Duck Release", skewed (50.0f, 1500.0f, 1.0f, 300.0f),   300.0f,  attr (msText, "ms"));
    addFloat ("lowcut",    "Low Cut",    skewed (20.0f, 1000.0f, 1.0f, 150.0f),     100.0f,  attr (hzText, "Hz"));
    addFloat ("highcut",   "High Cut",   skewed (1000.0f, 20000.0f, 1.0f, 5000.0f), 12000.0f, attr (hzText, "Hz"));
    addFloat ("width",     "Width",      Range (0.0f, 100.0f, 0.1f),                100.0f,  attr (pctText, "%"));
    addFloat ("mix",       "Mix",        Range (0.0f, 100.0f, 0.1f),                30.0f,   attr (pctText, "%"));

    params.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "freeze", 1 }, "Freeze", false));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "pdsync", 1 }, "Pre-Delay Sync", syncNames, 0));

    // ---- 2.0 parameters (appended; defaults keep the 1.x sound) ----
    addFloat ("highmult",  "High Mult",  skewed (0.05f, 1.5f, 0.01f, 0.4f),         0.25f,   attr (multText, "x"));
    addFloat ("attack",    "Attack",     Range (0.0f, 100.0f, 0.1f),                0.0f,    attr (pctText, "%"));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "modstyle", 1 }, "Mod Style", modStyleNames, 0));
    addFloat ("shimmer",   "Shimmer",    Range (0.0f, 100.0f, 0.1f),                50.0f,   attr (pctText, "%"));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "shimpitch", 1 }, "Shimmer Pitch", shimPitchNames, 0));
    addFloat ("eqlow",     "Low Shelf",  Range (-12.0f, 12.0f, 0.1f),               0.0f,    attr (dbText, "dB"));
    addFloat ("eqmid",     "Mid Gain",   Range (-12.0f, 12.0f, 0.1f),               0.0f,    attr (dbText, "dB"));
    addFloat ("eqmidf",    "Mid Freq",   skewed (200.0f, 8000.0f, 1.0f, 1200.0f),   1500.0f, attr (hzText, "Hz"));
    addFloat ("eqhigh",    "High Shelf", Range (-12.0f, 12.0f, 0.1f),               0.0f,    attr (dbText, "dB"));
    addFloat ("cross",     "Input Cross", Range (0.0f, 100.0f, 0.1f),               0.0f,    attr (pctText, "%"));
    addFloat ("output",    "Output",     Range (-24.0f, 12.0f, 0.1f),               0.0f,    attr (dbText, "dB"));

    return { params.begin(), params.end() };
}

float VelvetReverbAudioProcessor::get (const char* id) const
{
    auto it = raw.find (id);
    jassert (it != raw.end());
    return it != raw.end() ? it->second->load() : 0.0f;
}

float VelvetReverbAudioProcessor::getDefault (const char* id) const
{
    if (auto* p = apvts.getParameter (id))
        return p->convertFrom0to1 (p->getDefaultValue());
    return 0.0f;
}

kubbe::Params VelvetReverbAudioProcessor::readParams() const
{
    kubbe::Params p;
    p.mode       = (int) get ("mode");
    p.color      = (int) get ("color");
    p.decaySec   = get ("decay");
    p.size       = get ("size") / 100.0f;

    // Pre-delay: free (ms) or a note value at the host tempo (dotted = 1.5x, triplet = 2/3)
    static const float syncNotes[10] = { 0.0f, 1.0f / 64.0f, 1.0f / 32.0f, 1.0f / 16.0f, 1.0f / 8.0f, 1.0f / 4.0f,
                                         1.5f / 8.0f, 1.5f / 16.0f, 1.0f / 12.0f, 1.0f / 24.0f };
    const int sync = juce::jlimit (0, 9, (int) get ("pdsync"));
    p.predelayMs = sync == 0 ? get ("predelay")
                             : juce::jmin (500.0f, (float) (4.0 * syncNotes[sync] * 60000.0 / juce::jmax (20.0, (double) hostBpm.load())));

    p.diffusion  = get ("diffusion") / 100.0f;
    p.earlyLate  = get ("earlylate") / 100.0f;
    p.modDepth   = get ("moddepth") / 100.0f;
    p.modRate    = get ("modrate");
    p.bassMult   = get ("bassmult");
    p.hiDampHz   = get ("hidamp");
    p.bassXHz    = get ("bassx");
    p.duck       = get ("duck") / 100.0f;
    p.duckRelMs  = get ("duckrel");
    p.lowCutHz   = get ("lowcut");
    p.highCutHz  = get ("highcut");
    p.width      = get ("width") / 100.0f;
    p.freeze     = get ("freeze") > 0.5f;

    p.highMult   = get ("highmult");
    p.attack     = get ("attack") / 100.0f;
    p.modStyle   = (int) get ("modstyle");
    p.shimmer    = get ("shimmer") / 100.0f;
    p.shimPitch  = (int) get ("shimpitch");
    p.eqLowDb    = get ("eqlow");
    p.eqMidDb    = get ("eqmid");
    p.eqMidHz    = get ("eqmidf");
    p.eqHighDb   = get ("eqhigh");
    p.cross      = get ("cross") / 100.0f;
    p.outputDb   = get ("output");
    return p;
}

double VelvetReverbAudioProcessor::getTailLengthSeconds() const
{
    if (get ("freeze") > 0.5f) return 60.0;
    const float t = get ("decay") * juce::jmax (1.0f, get ("bassmult"), get ("highmult"));
    return (double) juce::jmin (60.0f, 0.5f + 0.4f + 1.2f * t);
}

bool VelvetReverbAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    const auto& in  = layouts.getMainInputChannelSet();

    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo())
        return false;

    // mono -> mono, mono -> stereo, stereo -> stereo
    return in.size() <= out.size();
}

void VelvetReverbAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate);
    engine.setParams (readParams());

    wetBuffer.setSize (2, juce::jmax (512, samplesPerBlock), false, true, false);

    mixSmoothed.reset (sampleRate, 0.05);
    mixSmoothed.setCurrentAndTargetValue (get ("mix") / 100.0f);
    bypassSmoothed.reset (sampleRate, 0.03);
    bypassSmoothed.setCurrentAndTargetValue (0.0f);
    setLatencySamples (0);
}

void VelvetReverbAudioProcessor::reset()
{
    engine.reset();
    mixSmoothed.setCurrentAndTargetValue (get ("mix") / 100.0f);
}

void VelvetReverbAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    render (buffer, false);
}

void VelvetReverbAudioProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    render (buffer, true);
}

void VelvetReverbAudioProcessor::render (juce::AudioBuffer<float>& buffer, bool bypassed)
{
    juce::ScopedNoDenormals noDenormals;

    const int numIn      = getTotalNumInputChannels();
    const int numOut     = getTotalNumOutputChannels();
    const int numSamples = buffer.getNumSamples();

    for (int ch = numIn; ch < numOut; ++ch)
        buffer.clear (ch, 0, numSamples);

    const int outCh = juce::jmin (buffer.getNumChannels(), numOut, 2);
    if (outCh <= 0 || numIn <= 0 || numSamples == 0)
        return;

    if (auto* ph = getPlayHead())
        if (const auto pos = ph->getPosition())
            if (const auto bpm = pos->getBpm())
                hostBpm.store ((float) *bpm);

    engine.setParams (readParams());

    mixSmoothed.setTargetValue (get ("mix") / 100.0f);
    bypassSmoothed.setTargetValue (bypassed ? 1.0f : 0.0f);

    float* outL = buffer.getWritePointer (0);
    float* outR = outCh > 1 ? buffer.getWritePointer (1) : nullptr;
    const bool stereoIn = numIn > 1 && buffer.getNumChannels() > 1;
    float peak = 0.0f;

    const int chunk = wetBuffer.getNumSamples();
    for (int start = 0; start < numSamples; start += chunk)
    {
        const int n = juce::jmin (chunk, numSamples - start);
        const float* inL = buffer.getReadPointer (0, start);
        const float* inR = stereoIn ? buffer.getReadPointer (1, start) : inL;
        float* wL = wetBuffer.getWritePointer (0);
        float* wR = wetBuffer.getWritePointer (1);
        engine.process (inL, inR, wL, wR, n);

        for (int i = 0; i < n; ++i)
        {
            // equal-power dry/wet; host bypass ramps the wet part out (and back in) over 30 ms
            const float m   = mixSmoothed.getNextValue();
            const float byp = bypassSmoothed.getNextValue();
            const float dryGain = std::cos (m * juce::MathConstants<float>::halfPi) * (1.0f - byp) + byp;
            const float wetGain = std::sin (m * juce::MathConstants<float>::halfPi) * (1.0f - byp);
            peak = juce::jmax (peak, std::abs (wL[i]), std::abs (wR[i]));

            const int k = start + i;
            if (outR != nullptr)
            {
                const float dl = outL[k], dr = stereoIn ? outR[k] : outL[k];
                outL[k] = dl * dryGain + wL[i] * wetGain;
                outR[k] = dr * dryGain + wR[i] * wetGain;
            }
            else
                outL[k] = outL[k] * dryGain + 0.5f * (wL[i] + wR[i]) * wetGain;
        }
    }

    wetLevel.store (peak);
}

juce::AudioProcessorEditor* VelvetReverbAudioProcessor::createEditor()
{
    return new VelvetReverbAudioProcessorEditor (*this);
}

void VelvetReverbAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("kubbeVersion", kStateVersion, nullptr);
    state.setProperty ("preset", currentPreset.load(), nullptr);
    if (editorScale > 0.0f) state.setProperty ("uiScale", editorScale, nullptr);
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void VelvetReverbAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
    {
        // 1.x states have no 2.0 parameters: they take their defaults, which keep the 1.x sound
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
        currentPreset.store (juce::jlimit (0, getNumPrograms() - 1, (int) apvts.state.getProperty ("preset", 0)));
        editorScale = (float) apvts.state.getProperty ("uiScale", editorScale);
        userPresetName.clear();
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VelvetReverbAudioProcessor();
}
