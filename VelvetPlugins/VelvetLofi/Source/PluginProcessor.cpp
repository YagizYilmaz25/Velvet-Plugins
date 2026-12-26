#include "PluginProcessor.h"
#include "PluginEditor.h"

// Choice lists: items may only be APPENDED (old projects store the index)
const juce::StringArray VelvetLofiAudioProcessor::crushModeNames { "Sampler", "Raw", "Vintage 12-Bit", "Clean", "Companded" };
const juce::StringArray VelvetLofiAudioProcessor::tapeTypeNames  { "Classic", "Ferric Cassette", "Chrome Cassette",
                                                                   "Studio Reel 15 ips", "Reel 7.5 ips", "Video Tape", "Pocket Recorder" };
const juce::StringArray VelvetLofiAudioProcessor::rpmNames       { "33 rpm", "45 rpm", "78 rpm" };
const juce::StringArray VelvetLofiAudioProcessor::humNames       { "50 Hz", "60 Hz" };
const juce::StringArray VelvetLofiAudioProcessor::spaceTypeNames { "Room", "Spring", "Chamber" };
const juce::StringArray VelvetLofiAudioProcessor::slopeNames     { "12 dB/oct", "24 dB/oct" };

// Parameter IDs: the first 19 are version 1 (never change them); new ones are appended
const char* const VelvetLofiAudioProcessor::paramIds[VelvetLofiAudioProcessor::pCount] = {
    "tape_on", "saturation", "wow", "flutter", "age", "vinyl_on", "crackle", "hiss", "rumble", "follow",
    "crush_on", "crushmode", "bits", "rate", "lowcut", "highcut", "width", "mix", "output",
    "tape_type", "wow_rate", "flutter_rate", "dropouts", "azimuth", "vinyl_rpm", "wear", "warp", "crackle_size",
    "hum", "hum_freq", "duck", "noise_stop", "jitter", "space_on", "space_type", "space_decay", "space_tone",
    "space_mix", "magnitude", "input", "tilt", "cut_slope", "flux"
};

namespace
{
    struct Preset
    {
        const char* name;
        const char* section;   // nullptr = same group as the preset before
        std::vector<std::pair<const char*, float>> values;
    };

    // Values not listed fall back to the parameter's default (see createLayout).
    // Indices 0..15 are the version 1 presets (renamed where needed; their order never changes).
    // "output" values level-match every preset to about the same loudness (see the test notes).
    const std::vector<Preset>& factoryPresets()
    {
        static const std::vector<Preset> p = {
            { "Init", "CLASSIC", {} },
            { "Lofi Hip Hop Keys", nullptr,
                                    { { "saturation", 35 }, { "wow", 35 }, { "flutter", 20 }, { "age", 45 },
                                      { "crackle", 30 }, { "hiss", 18 }, { "rumble", 10 },
                                      { "crush_on", 1 }, { "bits", 12 }, { "rate", 26000 },
                                      { "lowcut", 90 }, { "highcut", 9000 }, { "width", 85 }, { "output", 2.4f } } },
            { "Dusty Vinyl", nullptr,
                                    { { "saturation", 20 }, { "wow", 12 }, { "flutter", 8 }, { "age", 35 },
                                      { "crackle", 60 }, { "hiss", 25 }, { "rumble", 30 },
                                      { "lowcut", 50 }, { "highcut", 11000 }, { "output", 0.5f } } },
            { "Old Cassette", nullptr,
                                    { { "saturation", 45 }, { "wow", 45 }, { "flutter", 40 }, { "age", 60 },
                                      { "vinyl_on", 1 }, { "crackle", 0 }, { "hiss", 40 }, { "rumble", 0 },
                                      { "lowcut", 60 }, { "highcut", 8500 }, { "width", 80 }, { "output", 0.6f } } },
            { "Broken Pocket Player", nullptr,
                                    { { "saturation", 55 }, { "wow", 80 }, { "flutter", 70 }, { "age", 75 },
                                      { "crackle", 0 }, { "hiss", 45 }, { "rumble", 0 },
                                      { "lowcut", 120 }, { "highcut", 6000 }, { "width", 60 }, { "output", 3.5f } } },
            { "Worn Video Tape", nullptr,
                                    { { "saturation", 40 }, { "wow", 60 }, { "flutter", 25 }, { "age", 70 },
                                      { "crackle", 5 }, { "hiss", 35 }, { "rumble", 5 },
                                      { "crush_on", 1 }, { "bits", 14 }, { "rate", 22050 },
                                      { "lowcut", 80 }, { "highcut", 7000 }, { "width", 70 }, { "output", 2.0f } } },
            { "12-Bit Sampler Drums", nullptr,
                                    { { "tape_on", 1 }, { "saturation", 30 }, { "wow", 0 }, { "flutter", 0 }, { "age", 15 },
                                      { "vinyl_on", 0 },
                                      { "crush_on", 1 }, { "crushmode", 0 }, { "bits", 12 }, { "rate", 26040 },
                                      { "lowcut", 30 }, { "highcut", 16000 }, { "output", 0.2f } } },
            { "Gritty Sampler", nullptr,
                                    { { "saturation", 50 }, { "wow", 0 }, { "flutter", 0 }, { "age", 10 },
                                      { "vinyl_on", 0 },
                                      { "crush_on", 1 }, { "crushmode", 1 }, { "bits", 10 }, { "rate", 16000 },
                                      { "lowcut", 40 }, { "highcut", 14000 }, { "output", -0.7f } } },
            { "8-Bit Console", nullptr,
                                    { { "tape_on", 0 }, { "vinyl_on", 0 },
                                      { "crush_on", 1 }, { "crushmode", 1 }, { "bits", 6 }, { "rate", 11025 },
                                      { "lowcut", 60 }, { "highcut", 20000 }, { "output", 0.9f } } },
            { "Chillhop Guitar", nullptr,
                                    { { "saturation", 30 }, { "wow", 28 }, { "flutter", 15 }, { "age", 40 },
                                      { "crackle", 15 }, { "hiss", 12 }, { "rumble", 5 }, { "follow", 60 },
                                      { "lowcut", 100 }, { "highcut", 9500 }, { "output", 2.3f } } },
            { "Lofi Master Bus", nullptr,
                                    { { "saturation", 20 }, { "wow", 10 }, { "flutter", 6 }, { "age", 20 },
                                      { "crackle", 12 }, { "hiss", 8 }, { "rumble", 4 }, { "follow", 30 },
                                      { "lowcut", 30 }, { "highcut", 14000 }, { "output", 0.2f } } },
            { "1940s Radio", nullptr,
                                    { { "saturation", 55 }, { "wow", 15 }, { "flutter", 25 }, { "age", 50 },
                                      { "crackle", 45 }, { "hiss", 40 }, { "rumble", 20 },
                                      { "crush_on", 1 }, { "bits", 11 }, { "rate", 11025 },
                                      { "lowcut", 400 }, { "highcut", 3200 }, { "width", 0 }, { "output", 8.3f } } },
            { "Phone Call", nullptr,
                                    { { "saturation", 60 }, { "wow", 0 }, { "flutter", 0 }, { "age", 20 },
                                      { "vinyl_on", 0 },
                                      { "crush_on", 1 }, { "crushmode", 1 }, { "bits", 8 }, { "rate", 8000 },
                                      { "lowcut", 450 }, { "highcut", 3400 }, { "width", 0 }, { "output", 6.2f } } },
            { "Underwater Wobble", nullptr,
                                    { { "saturation", 25 }, { "wow", 100 }, { "flutter", 50 }, { "age", 85 },
                                      { "crackle", 0 }, { "hiss", 10 }, { "rumble", 15 },
                                      { "lowcut", 40 }, { "highcut", 2500 }, { "width", 120 }, { "output", -0.1f } } },
            { "Nostalgia Fade", nullptr,
                                    { { "saturation", 30 }, { "wow", 50 }, { "flutter", 30 }, { "age", 65 },
                                      { "crackle", 35 }, { "hiss", 25 }, { "rumble", 15 },
                                      { "lowcut", 150 }, { "highcut", 6500 }, { "width", 75 }, { "mix", 80 }, { "output", 6.1f } } },
            { "Subtle Warmth", nullptr,
                                    { { "saturation", 25 }, { "wow", 6 }, { "flutter", 5 }, { "age", 15 },
                                      { "vinyl_on", 0 },
                                      { "lowcut", 20 }, { "highcut", 18000 }, { "output", -0.0f } } },

            //------------------------------------------------------------------ version 2
            { "Late Night Electric Piano", "KEYS & MELODY",
                                    { { "tape_type", 1 }, { "saturation", 35 }, { "wow", 30 }, { "wow_rate", 0.5f }, { "flutter", 18 },
                                      { "age", 45 }, { "crackle", 18 }, { "crackle_size", 40 }, { "hiss", 15 }, { "rumble", 6 },
                                      { "follow", 40 }, { "lowcut", 80 }, { "highcut", 9500 }, { "width", 80 },
                                      { "space_on", 1 }, { "space_type", 0 }, { "space_decay", 0.9f }, { "space_mix", 15 },
                                      { "tilt", -10 }, { "output", 1.8f } } },
            { "Lo-Fi Study Keys", nullptr,
                                    { { "tape_type", 1 }, { "saturation", 30 }, { "wow", 28 }, { "flutter", 15 }, { "age", 50 },
                                      { "crackle", 30 }, { "crackle_size", 45 }, { "hiss", 18 }, { "rumble", 8 }, { "wear", 20 },
                                      { "crush_on", 1 }, { "crushmode", 0 }, { "bits", 12 }, { "rate", 26040 },
                                      { "lowcut", 100 }, { "highcut", 8500 }, { "width", 85 }, { "output", 2.7f } } },
            { "Trap Melody Lofi", nullptr,
                                    { { "tape_type", 2 }, { "saturation", 25 }, { "wow", 35 }, { "wow_rate", 0.7f }, { "flutter", 25 },
                                      { "age", 40 }, { "crackle", 15 }, { "hiss", 10 }, { "rumble", 0 }, { "follow", 50 }, { "duck", 40 },
                                      { "crush_on", 1 }, { "crushmode", 2 }, { "bits", 12 }, { "rate", 32000 },
                                      { "lowcut", 150 }, { "highcut", 10000 }, { "width", 90 }, { "output", 3.8f } } },
            { "Bedroom Pop Tape", nullptr,
                                    { { "tape_type", 1 }, { "saturation", 40 }, { "wow", 20 }, { "flutter", 22 }, { "age", 35 },
                                      { "azimuth", 30 }, { "crackle", 0 }, { "hiss", 14 }, { "rumble", 0 },
                                      { "lowcut", 40 }, { "highcut", 14000 },
                                      { "space_on", 1 }, { "space_type", 0 }, { "space_decay", 0.7f }, { "space_mix", 12 }, { "output", -0.3f } } },
            { "Video Tape Synth Haze", nullptr,
                                    { { "tape_type", 5 }, { "saturation", 45 }, { "wow", 45 }, { "wow_rate", 0.35f }, { "flutter", 30 },
                                      { "age", 55 }, { "azimuth", 40 }, { "dropouts", 10 }, { "crackle", 0 }, { "hiss", 30 }, { "rumble", 0 },
                                      { "lowcut", 60 }, { "highcut", 9000 }, { "width", 110 },
                                      { "space_on", 1 }, { "space_type", 2 }, { "space_decay", 2.2f }, { "space_mix", 20 }, { "output", 1.1f } } },
            { "Chillwave Wash", nullptr,
                                    { { "tape_type", 1 }, { "saturation", 30 }, { "wow", 55 }, { "wow_rate", 0.4f }, { "flutter", 20 },
                                      { "age", 50 }, { "crackle", 10 }, { "hiss", 15 }, { "rumble", 0 },
                                      { "space_on", 1 }, { "space_type", 2 }, { "space_decay", 3.0f }, { "space_tone", 40 }, { "space_mix", 35 },
                                      { "lowcut", 90 }, { "highcut", 8000 }, { "width", 120 }, { "output", 2.3f } } },
            { "Seasick Tape Warble", nullptr,
                                    { { "tape_type", 1 }, { "saturation", 35 }, { "wow", 90 }, { "wow_rate", 1.4f }, { "flutter", 50 },
                                      { "flutter_rate", 9 }, { "age", 55 }, { "azimuth", 50 }, { "dropouts", 15 },
                                      { "crackle", 0 }, { "hiss", 25 }, { "rumble", 0 }, { "lowcut", 60 }, { "highcut", 7500 }, { "output", 0.3f } } },
            { "Haunted Music Box", nullptr,
                                    { { "saturation", 20 }, { "wow", 30 }, { "flutter", 15 }, { "age", 60 },
                                      { "vinyl_rpm", 2 }, { "crackle", 55 }, { "crackle_size", 60 }, { "wear", 70 }, { "warp", 50 },
                                      { "hiss", 30 }, { "rumble", 25 }, { "lowcut", 200 }, { "highcut", 5000 }, { "width", 40 },
                                      { "space_on", 1 }, { "space_type", 2 }, { "space_decay", 2.5f }, { "space_tone", 30 }, { "space_mix", 30 },
                                      { "output", 7.1f } } },

            { "Boom Bap 12-Bit Drums", "DRUMS & SAMPLER",
                                    { { "saturation", 35 }, { "wow", 0 }, { "flutter", 0 }, { "age", 15 }, { "vinyl_on", 0 },
                                      { "crush_on", 1 }, { "crushmode", 2 }, { "bits", 12 }, { "rate", 26040 },
                                      { "lowcut", 30 }, { "highcut", 15000 }, { "output", 0.1f } } },
            { "Dusty Vinyl Drums", nullptr,
                                    { { "saturation", 30 }, { "wow", 5 }, { "flutter", 5 }, { "age", 30 },
                                      { "crackle", 45 }, { "crackle_size", 55 }, { "hiss", 12 }, { "rumble", 15 }, { "wear", 35 },
                                      { "crush_on", 1 }, { "crushmode", 0 }, { "bits", 12 }, { "rate", 32000 },
                                      { "lowcut", 50 }, { "highcut", 11000 }, { "output", 0.6f } } },
            { "Bitcrushed Hi-Hats", nullptr,
                                    { { "tape_on", 0 }, { "vinyl_on", 0 },
                                      { "crush_on", 1 }, { "crushmode", 1 }, { "bits", 8 }, { "rate", 18000 }, { "jitter", 25 },
                                      { "lowcut", 300 }, { "highcut", 20000 }, { "output", 3.4f } } },
            { "Clean Downsample 16 kHz", nullptr,
                                    { { "tape_on", 0 }, { "vinyl_on", 0 },
                                      { "crush_on", 1 }, { "crushmode", 3 }, { "bits", 16 }, { "rate", 16000 },
                                      { "lowcut", 20 }, { "highcut", 20000 }, { "output", 1.5f } } },
            { "Companded 8-Bit Grit", nullptr,
                                    { { "tape_on", 0 }, { "vinyl_on", 0 },
                                      { "crush_on", 1 }, { "crushmode", 4 }, { "bits", 8 }, { "rate", 22050 },
                                      { "lowcut", 40 }, { "highcut", 20000 }, { "output", 1.5f } } },
            { "Crunchy Old Sampler", nullptr,
                                    { { "saturation", 55 }, { "wow", 0 }, { "flutter", 0 }, { "age", 25 }, { "vinyl_on", 0 },
                                      { "crush_on", 1 }, { "crushmode", 2 }, { "bits", 10 }, { "rate", 20000 }, { "jitter", 15 },
                                      { "lowcut", 40 }, { "highcut", 12000 }, { "output", -0.3f } } },

            { "Worn Cassette Vocal", "VOCALS",
                                    { { "tape_type", 1 }, { "saturation", 40 }, { "wow", 20 }, { "flutter", 25 }, { "age", 55 },
                                      { "dropouts", 8 }, { "azimuth", 15 }, { "crackle", 0 }, { "rumble", 0 }, { "hiss", 18 }, { "follow", 60 },
                                      { "lowcut", 120 }, { "highcut", 9000 },
                                      { "space_on", 1 }, { "space_type", 0 }, { "space_decay", 0.8f }, { "space_mix", 12 }, { "output", 3.1f } } },
            { "Answering Machine", nullptr,
                                    { { "tape_type", 6 }, { "saturation", 50 }, { "wow", 25 }, { "flutter", 35 }, { "age", 50 },
                                      { "crackle", 0 }, { "rumble", 0 }, { "hiss", 30 },
                                      { "crush_on", 1 }, { "crushmode", 4 }, { "bits", 8 }, { "rate", 8000 },
                                      { "lowcut", 300 }, { "highcut", 3800 }, { "cut_slope", 1 }, { "width", 0 }, { "output", 8.1f } } },
            { "Distant Vocal Memory", nullptr,
                                    { { "tape_type", 2 }, { "saturation", 25 }, { "wow", 30 }, { "flutter", 18 }, { "age", 60 },
                                      { "dropouts", 20 }, { "crackle", 10 }, { "hiss", 15 }, { "rumble", 0 },
                                      { "space_on", 1 }, { "space_type", 2 }, { "space_decay", 2.5f }, { "space_mix", 30 },
                                      { "lowcut", 250 }, { "highcut", 6000 }, { "output", 5.8f } } },

            { "Old Radio Broadcast", "RADIO & RECORDS",
                                    { { "saturation", 50 }, { "wow", 10 }, { "flutter", 20 }, { "age", 40 },
                                      { "crackle", 20 }, { "hiss", 35 }, { "rumble", 0 }, { "hum", 20 }, { "hum_freq", 1 },
                                      { "crush_on", 1 }, { "crushmode", 0 }, { "bits", 12 }, { "rate", 16000 },
                                      { "lowcut", 300 }, { "highcut", 4500 }, { "cut_slope", 1 }, { "width", 0 }, { "tilt", 10 }, { "output", 6.8f } } },
            { "78 RPM Gramophone", nullptr,
                                    { { "tape_on", 0 }, { "vinyl_rpm", 2 }, { "crackle", 65 }, { "crackle_size", 70 }, { "hiss", 45 },
                                      { "rumble", 25 }, { "wear", 55 }, { "warp", 25 },
                                      { "lowcut", 250 }, { "highcut", 5000 }, { "cut_slope", 1 }, { "width", 0 },
                                      { "space_on", 1 }, { "space_type", 0 }, { "space_decay", 0.5f }, { "space_mix", 8 }, { "output", 7.9f } } },
            { "Shellac Jazz Record", nullptr,
                                    { { "tape_on", 0 }, { "vinyl_rpm", 2 }, { "crackle", 45 }, { "crackle_size", 55 }, { "hiss", 35 },
                                      { "rumble", 15 }, { "wear", 35 }, { "warp", 15 },
                                      { "lowcut", 150 }, { "highcut", 6500 }, { "width", 0 }, { "output", 6.4f } } },
            { "Dusty 45 Single", nullptr,
                                    { { "saturation", 25 }, { "wow", 8 }, { "flutter", 6 }, { "age", 25 },
                                      { "vinyl_rpm", 1 }, { "crackle", 40 }, { "crackle_size", 50 }, { "hiss", 15 }, { "rumble", 20 },
                                      { "wear", 25 }, { "warp", 15 }, { "lowcut", 40 }, { "highcut", 13000 }, { "output", 0.3f } } },
            { "Spring Room Guitar", nullptr,
                                    { { "tape_type", 4 }, { "saturation", 35 }, { "wow", 12 }, { "flutter", 10 }, { "age", 30 },
                                      { "crackle", 0 }, { "hiss", 8 }, { "rumble", 0 }, { "hum", 10 },
                                      { "space_on", 1 }, { "space_type", 1 }, { "space_decay", 1.8f }, { "space_tone", 55 }, { "space_mix", 30 },
                                      { "lowcut", 70 }, { "highcut", 12000 }, { "output", 1.8f } } },
            { "Distant Party Next Door", nullptr,
                                    { { "saturation", 30 }, { "wow", 15 }, { "flutter", 10 }, { "age", 80 },
                                      { "crackle", 0 }, { "hiss", 5 }, { "rumble", 0 },
                                      { "lowcut", 60 }, { "highcut", 1200 }, { "cut_slope", 1 }, { "width", 30 }, { "tilt", -30 },
                                      { "space_on", 1 }, { "space_type", 0 }, { "space_decay", 1.2f }, { "space_tone", 20 }, { "space_mix", 30 },
                                      { "output", 1.9f } } },

            { "Warm Tape Glue", "MIX BUS",
                                    { { "tape_type", 3 }, { "saturation", 35 }, { "wow", 3 }, { "flutter", 4 }, { "age", 10 },
                                      { "vinyl_on", 0 }, { "lowcut", 20 }, { "highcut", 20000 }, { "output", -1.3f } } },
            { "Reel 7.5 Saturation", nullptr,
                                    { { "tape_type", 4 }, { "saturation", 55 }, { "wow", 6 }, { "flutter", 8 }, { "age", 25 },
                                      { "vinyl_on", 0 }, { "lowcut", 20 }, { "highcut", 20000 }, { "output", -1.1f } } },
            { "Mix Bus Tape Kiss", nullptr,
                                    { { "tape_type", 2 }, { "saturation", 20 }, { "wow", 4 }, { "flutter", 5 }, { "age", 12 },
                                      { "crackle", 6 }, { "hiss", 5 }, { "rumble", 3 }, { "follow", 70 },
                                      { "lowcut", 25 }, { "highcut", 18000 }, { "magnitude", 70 }, { "output", -0.1f } } },
            { "Memory Loop", nullptr,
                                    { { "tape_type", 1 }, { "saturation", 35 }, { "wow", 40 }, { "flutter", 25 }, { "age", 65 },
                                      { "dropouts", 45 }, { "azimuth", 35 }, { "crackle", 15 }, { "hiss", 20 }, { "wear", 30 },
                                      { "flux", 50 }, { "lowcut", 120 }, { "highcut", 7000 }, { "output", 3.2f } } },
        };
        return p;
    }

    //--------------------------------------------------------------------------
    juce::String pctText (float v, int)  { return juce::String (juce::roundToInt (v)) + " %"; }
    juce::String hzText (float v, int)
    {
        return v >= 1000.0f ? juce::String (v / 1000.0f, v >= 10000.0f ? 1 : 2) + " kHz"
                            : juce::String (juce::roundToInt (v)) + " Hz";
    }
    float hzFromText (const juce::String& t)
    {
        const float v = t.getFloatValue();
        return t.containsIgnoreCase ("k") ? v * 1000.0f : v;
    }
    juce::String dbText (float v, int)   { return (v > 0.04f ? "+" : "") + juce::String (v, 1) + " dB"; }
}

//==============================================================================
juce::StringArray VelvetLofiAudioProcessor::presetNames()
{
    juce::StringArray names;
    for (const auto& p : factoryPresets()) names.add (p.name);
    return names;
}

juce::String VelvetLofiAudioProcessor::presetSection (int index)
{
    const auto& p = factoryPresets();
    if (! juce::isPositiveAndBelow (index, (int) p.size()) || p[(size_t) index].section == nullptr) return {};
    return p[(size_t) index].section;
}

int VelvetLofiAudioProcessor::getNumPrograms() { return (int) factoryPresets().size(); }

const juce::String VelvetLofiAudioProcessor::getProgramName (int index)
{
    const auto& p = factoryPresets();
    return juce::isPositiveAndBelow (index, (int) p.size()) ? juce::String (p[(size_t) index].name) : juce::String();
}

void VelvetLofiAudioProcessor::applyPreset (int index)
{
    const auto& presets = factoryPresets();
    if (! juce::isPositiveAndBelow (index, (int) presets.size()))
        return;

    for (auto* param : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (param))
        {
            // the transport-stop behaviour is a preference, not part of a sound: presets keep it
            if (rp->getParameterID() == "noise_stop") continue;
            float value = rp->convertFrom0to1 (rp->getDefaultValue());
            for (const auto& [id, v] : presets[(size_t) index].values)
                if (rp->getParameterID() == id) value = v;
            rp->beginChangeGesture();
            rp->setValueNotifyingHost (rp->convertTo0to1 (value));
            rp->endChangeGesture();
        }

    currentPreset.store (index);
    apvts.state.setProperty ("preset", index, nullptr);
}

VelvetLofiAudioProcessor::VelvetLofiAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createLayout())
{
    for (int i = 0; i < pCount; ++i)
    {
        rawParams[(size_t) i] = apvts.getRawParameterValue (paramIds[i]);
        jassert (rawParams[(size_t) i] != nullptr);
    }
    engine.setScope (&scope);
}

juce::AudioProcessorValueTreeState::ParameterLayout VelvetLofiAudioProcessor::createLayout()
{
    using Range = juce::NormalisableRange<float>;
    using Attr = juce::AudioParameterFloatAttributes;
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    auto skewed = [] (float lo, float hi, float interval, float centre)
    {
        Range r (lo, hi, interval);
        r.setSkewForCentre (centre);
        return r;
    };
    auto addFloat = [&params] (const char* id, const char* name, Range range, float def, Attr attr)
    {
        params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name, range, def, attr));
    };
    auto addPct = [&] (const char* id, const char* name, float def)
    {
        addFloat (id, name, Range (0.0f, 100.0f, 0.1f), def, Attr().withLabel ("%").withStringFromValueFunction (pctText));
    };
    auto addBool = [&params] (const char* id, const char* name, bool def)
    {
        params.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, def));
    };
    auto addChoice = [&params] (const char* id, const char* name, const juce::StringArray& items, int def)
    {
        params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, items, def));
    };
    const auto hzAttr = Attr().withLabel ("Hz").withStringFromValueFunction (hzText).withValueFromStringFunction (hzFromText);

    // ---- version 1 parameters (order, IDs and ranges must stay)
    // TAPE
    addBool  ("tape_on",    "Tape On",    true);
    addPct   ("saturation", "Saturation", 30.0f);
    addPct   ("wow",        "Wow",        25.0f);
    addPct   ("flutter",    "Flutter",    20.0f);
    addPct   ("age",        "Age",        30.0f);
    // VINYL / NOISE
    addBool  ("vinyl_on",   "Vinyl On",   true);
    addPct   ("crackle",    "Crackle",    25.0f);
    addPct   ("hiss",       "Hiss",       15.0f);
    addPct   ("rumble",     "Rumble",     10.0f);
    addPct   ("follow",     "Noise Follow", 0.0f);
    // CRUSH
    addBool  ("crush_on",   "Crush On",   false);
    addChoice ("crushmode", "Crush Mode", crushModeNames, 0);
    addFloat ("bits",       "Bits",       Range (2.0f, 16.0f, 0.1f), 12.0f,
              Attr().withLabel ("bit").withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " bit"; }));
    addFloat ("rate",       "Sample Rate", skewed (1000.0f, 48000.0f, 1.0f, 12000.0f), 26000.0f,
              Attr().withLabel ("kHz")
                    .withStringFromValueFunction ([] (float v, int) { return juce::String (v / 1000.0f, 1) + " kHz"; })
                    .withValueFromStringFunction ([] (const juce::String& t)
                    {
                        const float v = t.getFloatValue();
                        return t.containsIgnoreCase ("k") || v < 100.0f ? v * 1000.0f : v;
                    }));
    // TONE / OUTPUT
    addFloat ("lowcut",     "Low Cut",    skewed (20.0f, 2000.0f, 1.0f, 150.0f), 40.0f, hzAttr);
    addFloat ("highcut",    "High Cut",   skewed (500.0f, 20000.0f, 1.0f, 4000.0f), 12000.0f, hzAttr);
    addFloat ("width",      "Width",      Range (0.0f, 150.0f, 0.1f), 100.0f, Attr().withLabel ("%").withStringFromValueFunction (pctText));
    addPct   ("mix",        "Mix",        100.0f);
    addFloat ("output",     "Output",     Range (-24.0f, 12.0f, 0.1f), 0.0f, Attr().withLabel ("dB").withStringFromValueFunction (dbText));

    // ---- version 2 parameters (appended; defaults keep the version 1 sound)
    addChoice ("tape_type", "Tape Type", tapeTypeNames, 0);
    addFloat ("wow_rate",     "Wow Rate",     skewed (0.1f, 4.0f, 0.01f, 0.8f), vlofi::kDefWowHz,
              Attr().withLabel ("Hz").withStringFromValueFunction ([] (float v, int) { return juce::String (v, 2) + " Hz"; }));
    addFloat ("flutter_rate", "Flutter Rate", skewed (2.0f, 20.0f, 0.01f, 7.5f), vlofi::kDefFlutHz,
              Attr().withLabel ("Hz").withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " Hz"; }));
    addPct   ("dropouts",     "Dropouts",     0.0f);
    addPct   ("azimuth",      "Azimuth",      0.0f);
    addChoice ("vinyl_rpm",   "Record Speed", rpmNames, 0);
    addPct   ("wear",         "Wear",         0.0f);
    addPct   ("warp",         "Warp",         0.0f);
    addPct   ("crackle_size", "Crackle Size", 50.0f);
    addPct   ("hum",          "Hum",          0.0f);
    addChoice ("hum_freq",    "Hum Frequency", humNames, 0);
    addPct   ("duck",         "Noise Duck",   0.0f);
    addBool  ("noise_stop",   "Noise Stops With Transport", true);
    addPct   ("jitter",       "Jitter",       0.0f);
    addBool  ("space_on",     "Space On",     false);
    addChoice ("space_type",  "Space Type",   spaceTypeNames, 0);
    addFloat ("space_decay",  "Space Decay",  skewed (0.2f, 6.0f, 0.01f, 1.2f), 1.0f,
              Attr().withLabel ("s").withStringFromValueFunction ([] (float v, int) { return juce::String (v, 2) + " s"; }));
    addPct   ("space_tone",   "Space Tone",   50.0f);
    addPct   ("space_mix",    "Space Mix",    25.0f);
    addPct   ("magnitude",    "Magnitude",    100.0f);
    addFloat ("input",        "Input",        Range (-24.0f, 24.0f, 0.1f), 0.0f, Attr().withLabel ("dB").withStringFromValueFunction (dbText));
    addFloat ("tilt",         "Tilt",         Range (-100.0f, 100.0f, 0.1f), 0.0f,
              Attr().withLabel ("%").withStringFromValueFunction ([] (float v, int)
              {
                  const int r = juce::roundToInt (v);
                  return r == 0 ? juce::String ("0 %") : (r > 0 ? "+" : "") + juce::String (r) + " %";
              }));
    addChoice ("cut_slope",   "Cut Slope",    slopeNames, 0);
    addPct   ("flux",         "Flux",         0.0f);

    return { params.begin(), params.end() };
}

float VelvetLofiAudioProcessor::get (const char* id) const
{
    for (int i = 0; i < pCount; ++i)
        if (std::strcmp (paramIds[i], id) == 0)
            return rawParams[(size_t) i]->load();
    jassertfalse;
    return 0.0f;
}

vlofi::Params VelvetLofiAudioProcessor::currentParams() const
{
    auto v = [this] (P p) { return rawParams[(size_t) p]->load(); };
    vlofi::Params p;
    p.tapeOn        = v (pTapeOn) > 0.5f;
    p.saturation    = v (pSaturation) / 100.0f;
    p.wow           = v (pWow) / 100.0f;
    p.flutter       = v (pFlutter) / 100.0f;
    p.age           = v (pAge) / 100.0f;
    p.vinylOn       = v (pVinylOn) > 0.5f;
    p.crackle       = v (pCrackle) / 100.0f;
    p.hiss          = v (pHiss) / 100.0f;
    p.rumble        = v (pRumble) / 100.0f;
    p.follow        = v (pFollow) / 100.0f;
    p.crushOn       = v (pCrushOn) > 0.5f;
    p.crushMode     = juce::roundToInt (v (pCrushMode));
    p.bits          = v (pBits);
    p.rateHz        = v (pRate);
    p.lowCutHz      = v (pLowCut);
    p.highCutHz     = v (pHighCut);
    p.width         = v (pWidth) / 100.0f;
    p.mix           = v (pMix) / 100.0f;
    p.outputDb      = v (pOutput);
    p.tapeType      = juce::roundToInt (v (pTapeType));
    p.wowRateHz     = v (pWowRate);
    p.flutterRateHz = v (pFlutterRate);
    p.dropouts      = v (pDropouts) / 100.0f;
    p.azimuth       = v (pAzimuth) / 100.0f;
    p.rpm           = juce::roundToInt (v (pRpm));
    p.wear          = v (pWear) / 100.0f;
    p.warp          = v (pWarp) / 100.0f;
    p.crackleSize   = v (pCrackleSize) / 100.0f;
    p.hum           = v (pHum) / 100.0f;
    p.humFreq       = juce::roundToInt (v (pHumFreq));
    p.duck          = v (pDuck) / 100.0f;
    p.stopNoise     = v (pNoiseStop) > 0.5f;
    p.jitter        = v (pJitter) / 100.0f;
    p.spaceOn       = v (pSpaceOn) > 0.5f;
    p.spaceType     = juce::roundToInt (v (pSpaceType));
    p.spaceDecay    = v (pSpaceDecay);
    p.spaceTone     = v (pSpaceTone) / 100.0f;
    p.spaceMix      = v (pSpaceMix) / 100.0f;
    p.magnitude     = v (pMagnitude) / 100.0f;
    p.inputDb       = v (pInput);
    p.tilt          = v (pTilt) / 100.0f;
    p.slope24       = juce::roundToInt (v (pCutSlope)) == 1;
    p.flux          = v (pFlux) / 100.0f;
    return p;
}

bool VelvetLofiAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    const auto& in  = layouts.getMainInputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    // mono -> mono, stereo -> stereo, and mono -> stereo
    return in == out || (in == juce::AudioChannelSet::mono() && out == juce::AudioChannelSet::stereo());
}

double VelvetLofiAudioProcessor::getTailLengthSeconds() const
{
    // the tape line itself is short; with SPACE on the room or spring rings on
    const bool spaceOn = rawParams[pSpaceOn]->load() > 0.5f;
    return spaceOn ? 0.1 + 1.2 * (double) rawParams[pSpaceDecay]->load() : 0.05;
}

void VelvetLofiAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
    engine.setParams (currentParams());
    seenPlaying = false;
    setLatencySamples (engine.latencySamples());
    prepared = true;
}

void VelvetLofiAudioProcessor::reset()
{
    if (prepared)
        engine.resetState();
}

void VelvetLofiAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numIn  = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    const int n      = buffer.getNumSamples();

    for (int ch = numIn; ch < numOut; ++ch)
        buffer.clear (ch, 0, n);

    const int numCh = juce::jmin (buffer.getNumChannels(), 2);
    if (numCh == 0 || n == 0 || ! prepared)
        return;

    // mono in, stereo out: process the mono input on both sides
    if (numIn == 1 && numOut >= 2 && buffer.getNumChannels() >= 2)
        buffer.copyFrom (1, 0, buffer, 0, 0, n);

    auto p = currentParams();
    // The noise rests while the host transport is stopped, but only once the host has been seen
    // playing: hosts that never report a running transport (offline editors, some standalone hosts)
    // always get the noise.
    bool stopped = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (pos->getIsPlaying()) seenPlaying = true;
            stopped = seenPlaying && ! pos->getIsPlaying();
        }
    p.hostStopped = stopped;
    transportStopped.store (stopped);
    engine.setParams (p);

    vlofi::Meters m;
    engine.process (buffer.getWritePointer (0), numCh > 1 ? buffer.getWritePointer (1) : nullptr, numCh, n, m);

    inLevel.store (m.inPeak);
    outLevel.store (m.outPeak);
    wowCents.store (m.cents);
    if (m.clicks > 0) crackleEvents.fetch_add (m.clicks);
}

juce::AudioProcessorEditor* VelvetLofiAudioProcessor::createEditor()
{
    return new VelvetLofiAudioProcessorEditor (*this);
}

void VelvetLofiAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("version", JucePlugin_VersionString, nullptr);
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void VelvetLofiAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;

    auto tree = juce::ValueTree::fromXml (*xml);

    // A state saved by an older version has no entry for the newer parameters. APVTS would leave those
    // at whatever value they have now, so first put every parameter missing from the state back to its
    // default: an old project then sounds exactly as it was saved.
    for (int i = 0; i < pCount; ++i)
    {
        bool found = false;
        for (const auto& child : tree)
            if (child.getProperty ("id").toString() == paramIds[i]) { found = true; break; }
        if (! found)
            if (auto* rp = apvts.getParameter (paramIds[i]))
                rp->setValueNotifyingHost (rp->getDefaultValue());
    }

    apvts.replaceState (tree);

    // APVTS skips a parameter whose stored (denormalised) value equals the one it already has, even when
    // the parameter's own normalised value differs (a toggle set to 0.63 by a host is "on" = 1 in the
    // state, but would keep reporting 0.63). Put every parameter exactly on its stored value.
    for (int i = 0; i < pCount; ++i)
        if (auto* rp = apvts.getParameter (paramIds[i]))
        {
            const float want = rp->convertTo0to1 (rawParams[(size_t) i]->load());
            if (std::abs (rp->getValue() - want) > 1.0e-6f)
                rp->setValueNotifyingHost (want);
        }

    currentPreset.store (juce::jlimit (0, getNumPrograms() - 1, (int) apvts.state.getProperty ("preset", 0)));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VelvetLofiAudioProcessor();
}
