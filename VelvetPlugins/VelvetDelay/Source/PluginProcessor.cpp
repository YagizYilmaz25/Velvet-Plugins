#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Common.h"

using velvet::logRange;
using velvet::hzText;

const juce::StringArray VelvetDelayAudioProcessor::modeNames   { "Digital", "Tape", "Analog", "Diffuse", "Multi-Head", "Reverse", "Cassette" };
const juce::StringArray VelvetDelayAudioProcessor::stereoNames { "Stereo", "Ping-Pong", "Wide", "Mono" };
const juce::StringArray VelvetDelayAudioProcessor::syncNames   { "Sync", "ms" };
const juce::StringArray VelvetDelayAudioProcessor::linkNames   { "Free", "Link", "Ratio" };
const juce::StringArray VelvetDelayAudioProcessor::divisionNames { "1/64", "1/32", "1/16 T", "1/16", "1/8 T", "1/16 D", "1/8", "1/4 T",
                                                                   "1/8 D", "1/4", "1/2 T", "1/4 D", "1/2", "1/2 D", "1 Bar" };
const juce::StringArray VelvetDelayAudioProcessor::headNames { "1", "2", "3", "1+2", "1+3", "2+3", "1+2+3" };
const juce::StringArray VelvetDelayAudioProcessor::timeChangeNames { "Auto", "Glide", "Jump" };
const juce::StringArray VelvetDelayAudioProcessor::filterPosNames { "Repeats", "All Echoes" };

namespace
{
    // Parameter ids in layout order (v1 ids first, v2 ids appended)
    enum PI { pMode, pStereo, pSync, pLink, pDivL, pDivR, pMsL, pMsR, pFeedback, pLowCut, pHighCut, pDrive, pMod, pDiffusion,
              pDuck, pDuckRel, pFreeze, pWidth, pMix, pOutput,
              pGroove, pFeel, pRatio, pHeads, pTimeChg, pFiltPos, pNoise, pDuckAtt, pDryKill, pGlide, pModRate, pNum };
    const char* const ids[pNum] = { "mode", "stereo", "sync", "link", "divl", "divr", "msl", "msr", "feedback", "lowcut", "highcut",
                                    "drive", "mod", "diffusion", "duck", "duckrel", "freeze", "width", "mix", "output",
                                    "groove", "feel", "ratio", "heads", "timechg", "filtpos", "noise", "duckatt", "drykill", "glide", "modrate" };

    struct Preset { const char* category; velvet::FactoryPreset p; };

    // A bool parameter that reports its normalised value snapped to 0/1 (what it actually does), so the value the
    // host reads back always equals the value that is saved and restored. Same type/ID as before for old projects.
    struct SnapBool : juce::AudioParameterBool
    {
        using juce::AudioParameterBool::AudioParameterBool;
        float getValue() const override { return get() ? 1.0f : 0.0f; }
    };

    // Division indices: 0 1/64, 1 1/32, 2 1/16T, 3 1/16, 4 1/8T, 5 1/16D, 6 1/8, 7 1/4T, 8 1/8D, 9 1/4, 10 1/2T, 11 1/4D, 12 1/2, 13 1/2D, 14 1 Bar
    // Modes: 0 Digital 1 Tape 2 Analog 3 Diffuse 4 Multi-Head 5 Reverse 6 Cassette. Stereo: 0 Stereo 1 Ping-Pong 2 Wide 3 Mono.
    // "output" values are level-matching trims measured by the test harness (all presets within +-1 dB of the mean).
    const std::vector<Preset>& presets()
    {
        static const std::vector<Preset> p {
            // ---- v1 presets (indices kept) ----
            { "Temel",   { "Init - Tape 1/8",          { { "mode", 1 } } } },
            { "Vokal",   { "Vocal Slap",               { { "mode", 1 }, { "sync", 1 }, { "msl", 110 }, { "feedback", 8 }, { "mix", 18 }, { "highcut", 6500 }, { "drive", 30 } } } },
            { "Temel",   { "Quarter Tape Echo",        { { "mode", 1 }, { "divl", 9 }, { "feedback", 42 }, { "mix", 25 }, { "highcut", 5500 }, { "mod", 40 } } } },
            { "Temel",   { "Dotted 1/8 Ping-Pong",     { { "mode", 0 }, { "stereo", 1 }, { "divl", 8 }, { "feedback", 45 }, { "mix", 25 }, { "lowcut", 200 } } } },
            { "Dub",     { "Dub Echo",                 { { "mode", 1 }, { "divl", 11 }, { "feedback", 78 }, { "drive", 60 }, { "lowcut", 220 }, { "highcut", 2800 },
                                                         { "mod", 55 }, { "mix", 35 } } } },
            { "Temel",   { "Analog Bucket",            { { "mode", 2 }, { "divl", 6 }, { "feedback", 50 }, { "mix", 28 }, { "mod", 35 } } } },
            { "Ambient", { "Ambient Wash",             { { "mode", 3 }, { "divl", 9 }, { "feedback", 72 }, { "diffusion", 85 }, { "mix", 40 }, { "width", 130 } } } },
            { "Vokal",   { "Ducked Vocal Throw",       { { "mode", 0 }, { "divl", 9 }, { "feedback", 40 }, { "duck", 75 }, { "duckrel", 220 }, { "mix", 35 }, { "lowcut", 250 } , { "output", 1.5f } } } },
            { "Temel",   { "Wide Doubler",             { { "mode", 0 }, { "stereo", 2 }, { "sync", 1 }, { "msl", 12 }, { "feedback", 0 }, { "mix", 35 } , { "output", 1.0f } } } },
            { "Lo-Fi",   { "Lo-Fi Space",              { { "mode", 2 }, { "divl", 9 }, { "feedback", 60 }, { "highcut", 2400 }, { "drive", 70 }, { "mod", 75 }, { "mix", 35 } } } },
            { "Deneysel",{ "Runaway (Careful!)",       { { "mode", 1 }, { "divl", 6 }, { "feedback", 104 }, { "drive", 50 }, { "highcut", 4000 }, { "mix", 35 } , { "output", -1.0f } } } },
            { "Ritim",   { "Rhythmic 1/16 Stereo",     { { "mode", 0 }, { "link", 0 }, { "divl", 3 }, { "divr", 5 }, { "feedback", 35 }, { "mix", 22 } } } },

            // ---- v2 presets ----
            { "Gitar",   { "Slapback Rockabilly",      { { "mode", 1 }, { "stereo", 3 }, { "sync", 1 }, { "msl", 95 }, { "feedback", 12 }, { "drive", 40 },
                                                         { "lowcut", 150 }, { "highcut", 5000 }, { "mod", 20 }, { "mix", 32 }, { "filtpos", 1 } } } },
            { "Dub",     { "Dub Tape Echo",            { { "mode", 4 }, { "heads", 4 }, { "divl", 6 }, { "feedback", 72 }, { "drive", 45 }, { "lowcut", 180 },
                                                         { "highcut", 3200 }, { "mod", 45 }, { "mix", 35 }, { "noise", 15 } } } },
            { "Vokal",   { "Vocal 1/4 Dotted",         { { "mode", 1 }, { "divl", 11 }, { "feedback", 30 }, { "lowcut", 250 }, { "highcut", 6000 }, { "filtpos", 1 },
                                                         { "duck", 50 }, { "drive", 15 }, { "mod", 15 }, { "mix", 24 } } } },
            { "Vokal",   { "Trap Vocal Throw",         { { "mode", 0 }, { "stereo", 1 }, { "divl", 9 }, { "feedback", 45 }, { "lowcut", 300 }, { "highcut", 7000 },
                                                         { "filtpos", 1 }, { "duck", 35 }, { "duckatt", 2 }, { "duckrel", 350 }, { "mix", 30 } , { "output", 1.0f } } } },
            { "Synth",   { "Synthwave Ping-Pong",      { { "mode", 2 }, { "stereo", 1 }, { "divl", 8 }, { "feedback", 55 }, { "mod", 40 }, { "lowcut", 150 },
                                                         { "highcut", 6500 }, { "mix", 30 } } } },
            { "Ambient", { "Ambient Cloud",            { { "mode", 3 }, { "divl", 12 }, { "feedback", 80 }, { "diffusion", 95 }, { "width", 140 }, { "highcut", 7000 },
                                                         { "mod", 60 }, { "lowcut", 180 }, { "mix", 45 } , { "output", -0.5f } } } },
            { "Lo-Fi",   { "Lo-Fi Cassette Echo",      { { "mode", 6 }, { "divl", 9 }, { "feedback", 45 }, { "noise", 45 }, { "mod", 60 }, { "drive", 40 },
                                                         { "lowcut", 120 }, { "mix", 30 } } } },
            { "Gitar",   { "Triple Head Tape",         { { "mode", 4 }, { "heads", 6 }, { "divl", 6 }, { "feedback", 50 }, { "mod", 35 }, { "drive", 30 },
                                                         { "highcut", 6000 }, { "mix", 28 } } } },
            { "Gitar",   { "Analog Chorus Echo",       { { "mode", 2 }, { "sync", 1 }, { "msl", 280 }, { "feedback", 35 }, { "mod", 80 }, { "modrate", 2.2f },
                                                         { "mix", 30 } } } },
            { "Vokal",   { "Reverse Vocal Swell",      { { "mode", 5 }, { "divl", 12 }, { "feedback", 30 }, { "lowcut", 200 }, { "highcut", 8000 }, { "filtpos", 1 },
                                                         { "drive", 0 }, { "mix", 35 } , { "output", 1.0f } } } },
            { "Gitar",   { "Reverse Guitar Dream",     { { "mode", 5 }, { "stereo", 2 }, { "divl", 9 }, { "feedback", 50 }, { "drive", 10 }, { "width", 120 },
                                                         { "highcut", 9000 }, { "mix", 40 } , { "output", 0.5f } } } },
            { "Ritim",   { "Swing Shuffle Echo",       { { "mode", 0 }, { "divl", 6 }, { "groove", 66.7f }, { "feedback", 40 }, { "lowcut", 150 }, { "mix", 25 } } } },
            { "Ritim",   { "Laid-Back Drag Tape",      { { "mode", 1 }, { "divl", 6 }, { "feel", 15 }, { "feedback", 40 }, { "mod", 25 }, { "highcut", 6000 }, { "mix", 25 } } } },
            { "Ritim",   { "Pushed Pop Echo",          { { "mode", 0 }, { "divl", 9 }, { "feel", -8 }, { "feedback", 30 }, { "lowcut", 200 }, { "highcut", 9000 },
                                                         { "filtpos", 1 }, { "mix", 22 } } } },
            { "Gitar",   { "Lead Guitar Dotted 1/8",   { { "mode", 1 }, { "divl", 8 }, { "feedback", 35 }, { "mod", 25 }, { "highcut", 5500 }, { "duck", 40 },
                                                         { "mix", 26 } } } },
            { "Gitar",   { "Dotted Eighth Cascade",    { { "mode", 0 }, { "link", 0 }, { "divl", 8 }, { "divr", 9 }, { "feedback", 45 }, { "lowcut", 180 },
                                                         { "highcut", 8000 }, { "mix", 28 } } } },
            { "Ritim",   { "Stereo Ratio Echo",        { { "mode", 1 }, { "link", 2 }, { "ratio", 75 }, { "divl", 9 }, { "feedback", 40 }, { "mod", 20 }, { "mix", 25 } } } },
            { "Ambient", { "Infinite Hold Pad",        { { "mode", 3 }, { "divl", 9 }, { "feedback", 97 }, { "diffusion", 80 }, { "mod", 50 }, { "lowcut", 200 },
                                                         { "highcut", 6000 }, { "mix", 40 }, { "width", 130 } , { "output", -1.5f } } } },
            { "Deneysel",{ "Self-Oscillation Siren",   { { "mode", 1 }, { "divl", 9 }, { "feedback", 106 }, { "drive", 60 }, { "glide", 700 }, { "highcut", 3500 },
                                                         { "lowcut", 150 }, { "mix", 30 } , { "output", -0.5f } } } },
            { "Vokal",   { "Telephone Slap",           { { "mode", 0 }, { "sync", 1 }, { "msl", 70 }, { "feedback", 15 }, { "lowcut", 600 }, { "highcut", 2800 },
                                                         { "filtpos", 1 }, { "mix", 35 } , { "output", 1.5f } } } },
            { "Davul",   { "Drum Room Flam",           { { "mode", 0 }, { "sync", 1 }, { "msl", 28 }, { "msr", 34 }, { "link", 0 }, { "feedback", 18 },
                                                         { "width", 130 }, { "mix", 22 } } } },
            { "Davul",   { "Snare Dub Throw",          { { "mode", 1 }, { "divl", 8 }, { "feedback", 65 }, { "lowcut", 400 }, { "highcut", 3000 }, { "drive", 50 },
                                                         { "mod", 30 }, { "mix", 35 } } } },
            { "Synth",   { "Soft Piano Echo",          { { "mode", 1 }, { "divl", 9 }, { "feedback", 30 }, { "mod", 15 }, { "drive", 10 }, { "highcut", 7000 },
                                                         { "mix", 18 } } } },
            { "Synth",   { "Long Tape Pad",            { { "mode", 1 }, { "divl", 12 }, { "feedback", 55 }, { "mod", 45 }, { "highcut", 4500 }, { "width", 120 },
                                                         { "mix", 35 } } } },
            { "Lo-Fi",   { "Cassette Warble Keys",     { { "mode", 6 }, { "sync", 1 }, { "msl", 220 }, { "feedback", 30 }, { "mod", 85 }, { "noise", 60 },
                                                         { "drive", 35 }, { "mix", 30 } } } },
            { "Gitar",   { "Dark BBD Repeats",         { { "mode", 2 }, { "divl", 11 }, { "feedback", 60 }, { "drive", 40 }, { "mod", 30 }, { "mix", 28 } } } },
            { "Davul",   { "Trap Hi-Hat Ping",         { { "mode", 0 }, { "stereo", 1 }, { "divl", 3 }, { "feedback", 30 }, { "lowcut", 800 }, { "filtpos", 1 },
                                                         { "mix", 20 } } } },
            { "Synth",   { "80s Digital Wide",         { { "mode", 0 }, { "stereo", 2 }, { "divl", 9 }, { "feedback", 35 }, { "lowcut", 150 }, { "highcut", 12000 },
                                                         { "mix", 25 } } } },
            { "Vokal",   { "Ducked Ping-Pong Vocal",   { { "mode", 1 }, { "stereo", 1 }, { "divl", 9 }, { "feedback", 40 }, { "duck", 70 }, { "duckatt", 2 },
                                                         { "duckrel", 300 }, { "lowcut", 220 }, { "highcut", 6500 }, { "filtpos", 1 }, { "mix", 30 } , { "output", 1.0f } } } },
            { "Lo-Fi",   { "Bedroom Pop Slap",         { { "mode", 6 }, { "stereo", 3 }, { "sync", 1 }, { "msl", 120 }, { "feedback", 15 }, { "noise", 20 },
                                                         { "mod", 40 }, { "mix", 25 } } } },
            { "Dub",     { "Space Tape Spring",        { { "mode", 4 }, { "heads", 5 }, { "divl", 9 }, { "feedback", 60 }, { "drive", 35 }, { "mod", 40 },
                                                         { "lowcut", 150 }, { "highcut", 4000 }, { "mix", 32 } } } },
            { "Deneysel",{ "Reverse Ping-Pong Spiral", { { "mode", 5 }, { "stereo", 1 }, { "divl", 9 }, { "feedback", 65 }, { "mix", 35 }, { "highcut", 7000 } , { "output", 1.0f } } } },
        };
        return p;
    }
}

VelvetDelayAudioProcessor::VelvetDelayAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createLayout())
{
    for (auto* id : ids) rawParams.push_back (apvts.getRawParameterValue (id));
}

juce::AudioProcessorValueTreeState::ParameterLayout VelvetDelayAudioProcessor::createLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    using Range = juce::NormalisableRange<float>;
    using Attr = juce::AudioParameterFloatAttributes;
    auto pct = Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; })
                     .withValueFromStringFunction ([] (const juce::String& t) { return t.retainCharacters ("-0123456789.").getFloatValue(); });
    auto add = [&] (auto p) { params.push_back (std::move (p)); };

    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "mode", 1 },   "Mode",   modeNames, 1));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "stereo", 1 }, "Stereo", stereoNames, 0));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "sync", 1 },   "Time Mode", syncNames, 0));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "link", 1 },   "Link", linkNames, 1));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "divl", 1 },   "Time L (Sync)", divisionNames, 6));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "divr", 1 },   "Time R (Sync)", divisionNames, 8));
    auto msText = [] (float v, int) { return v >= 1000.0f ? juce::String (v / 1000.0f, 2) + " s" : (v < 100.0f ? juce::String (v, 1) : juce::String (juce::roundToInt (v))) + " ms"; };
    auto msParse = [] (const juce::String& t) { const float v = t.retainCharacters ("0123456789.").getFloatValue(); return t.containsIgnoreCase ("ms") || ! t.containsIgnoreCase ("s") ? v : v * 1000.0f; };
    auto msAttr = Attr().withStringFromValueFunction (msText).withValueFromStringFunction (msParse);
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "msl", 1 }, "Time L (ms)", logRange (1.0f, 3900.0f), 375.0f, msAttr));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "msr", 1 }, "Time R (ms)", logRange (1.0f, 3900.0f), 500.0f, msAttr));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "feedback", 1 }, "Feedback", Range (0.0f, 110.0f, 0.1f), 45.0f, pct));
    auto hzParse = [] (const juce::String& t) { const float v = t.retainCharacters ("0123456789.").getFloatValue(); return t.containsIgnoreCase ("k") ? v * 1000.0f : v; };
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "lowcut", 1 }, "Low Cut", logRange (20.0f, 2000.0f), 120.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return v <= 20.5f ? juce::String ("Off") : hzText (v); })
                  .withValueFromStringFunction ([hzParse] (const juce::String& t) { return t.containsIgnoreCase ("off") ? 20.0f : hzParse (t); })));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "highcut", 1 }, "High Cut", logRange (800.0f, 20000.0f), 9000.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return v >= 19900.0f ? juce::String ("Off") : hzText (v); })
                  .withValueFromStringFunction ([hzParse] (const juce::String& t) { return t.containsIgnoreCase ("off") ? 20000.0f : hzParse (t); })));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "drive", 1 }, "Drive", Range (0.0f, 100.0f, 0.1f), 25.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "mod", 1 }, "Modulation", Range (0.0f, 100.0f, 0.1f), 30.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "diffusion", 1 }, "Diffusion", Range (0.0f, 100.0f, 0.1f), 60.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "duck", 1 }, "Ducking", Range (0.0f, 100.0f, 0.1f), 0.0f, pct));
    auto msInt = Attr().withStringFromValueFunction ([] (float v, int) { return v < 10.0f ? juce::String (v, 1) + " ms" : juce::String (juce::roundToInt (v)) + " ms"; })
                       .withValueFromStringFunction (msParse);
    Range rel (20.0f, 1500.0f, 1.0f); rel.setSkewForCentre (250.0f);
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "duckrel", 1 }, "Duck Release", rel, 250.0f, msInt));
    add (std::make_unique<SnapBool> (juce::ParameterID { "freeze", 1 }, "Freeze", false));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "width", 1 }, "Width", Range (0.0f, 150.0f, 0.1f), 100.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "mix", 1 }, "Mix", Range (0.0f, 100.0f, 0.1f), 30.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "output", 1 }, "Output", Range (-24.0f, 12.0f, 0.1f), 0.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + juce::String (v, 1) + " dB"; })
                  .withValueFromStringFunction ([] (const juce::String& t) { return t.retainCharacters ("-0123456789.").getFloatValue(); })));

    // ---- v2 (appended; defaults keep the v1 sound) ----
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "groove", 2 }, "Groove", Range (50.0f, 75.0f, 0.1f), 50.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return v < 50.05f ? juce::String ("Straight") : juce::String (v, 1) + " %"; })
                  .withValueFromStringFunction ([] (const juce::String& t) { return t.containsIgnoreCase ("str") ? 50.0f : t.retainCharacters ("0123456789.").getFloatValue(); })));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "feel", 2 }, "Feel", Range (-50.0f, 50.0f, 0.1f), 0.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return std::abs (v) < 0.05f ? juce::String ("0 ms") : (v > 0 ? "+" : "") + juce::String (v, 1) + " ms"; })
                  .withValueFromStringFunction ([] (const juce::String& t) { return t.retainCharacters ("-0123456789.").getFloatValue(); })));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "ratio", 2 }, "R Ratio", logRange (25.0f, 200.0f), 75.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v / 100.0f, 2) + "x"; })
                  .withValueFromStringFunction ([] (const juce::String& t) { const float v = t.retainCharacters ("0123456789.").getFloatValue(); return t.contains ("%") || v > 4.0f ? v : v * 100.0f; })));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "heads", 2 }, "Heads", headNames, 6));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "timechg", 2 }, "Time Change", timeChangeNames, 0));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "filtpos", 2 }, "Filter On", filterPosNames, 0));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "noise", 2 }, "Noise / Age", Range (0.0f, 100.0f, 0.1f), 0.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "duckatt", 2 }, "Duck Attack", logRange (0.1f, 100.0f), 4.0f, msInt));
    add (std::make_unique<SnapBool> (juce::ParameterID { "drykill", 2 }, "Dry Kill", false));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "glide", 2 }, "Glide Time", logRange (10.0f, 2000.0f), 120.0f, msInt));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "modrate", 2 }, "Mod Rate", logRange (0.25f, 4.0f), 1.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 2) + "x"; })
                  .withValueFromStringFunction ([] (const juce::String& t) { return t.retainCharacters ("0123456789.").getFloatValue(); })));
    return { params.begin(), params.end() };
}

float VelvetDelayAudioProcessor::getParam (const char* id) const
{
    if (auto* v = apvts.getRawParameterValue (id)) return v->load();
    jassertfalse;
    return 0.0f;
}

cy::Params VelvetDelayAudioProcessor::readParams() const
{
    auto v = [this] (int i) { return rawParams[(size_t) i]->load(); };
    cy::Params p;
    p.mode = (int) v (pMode);
    p.stereo = (int) v (pStereo);
    p.sync = (int) v (pSync) == 0;
    p.link = (int) v (pLink);
    p.divL = (int) v (pDivL);
    p.divR = (int) v (pDivR);
    p.msL = v (pMsL);
    p.msR = v (pMsR);
    p.feedback = v (pFeedback) / 100.0f;
    p.lowCutHz = v (pLowCut);
    p.highCutHz = v (pHighCut);
    p.drive = v (pDrive) / 100.0f;
    p.mod = v (pMod) / 100.0f;
    p.diffusion = v (pDiffusion) / 100.0f;
    p.duck = v (pDuck) / 100.0f;
    p.duckReleaseMs = v (pDuckRel);
    p.freeze = v (pFreeze) > 0.5f;
    p.width = v (pWidth) / 100.0f;
    p.mix = v (pMix) / 100.0f;
    p.outDb = v (pOutput);
    p.groove = v (pGroove) / 100.0f;
    p.feelMs = v (pFeel);
    p.ratio = v (pRatio) / 100.0f;
    p.heads = (int) v (pHeads);
    p.timeChange = (int) v (pTimeChg);
    p.filterPos = (int) v (pFiltPos);
    p.noise = v (pNoise) / 100.0f;
    p.duckAttackMs = v (pDuckAtt);
    p.dryKill = v (pDryKill) > 0.5f;
    p.glideMs = v (pGlide);
    p.modRate = v (pModRate);
    return p;
}

int VelvetDelayAudioProcessor::getNumPrograms() { return (int) presets().size(); }
const juce::String VelvetDelayAudioProcessor::getProgramName (int i)
{
    return i >= 0 && i < (int) presets().size() ? juce::String (presets()[(size_t) i].p.name) : juce::String();
}
juce::String VelvetDelayAudioProcessor::getProgramCategory (int i)
{
    return i >= 0 && i < (int) presets().size() ? juce::String (presets()[(size_t) i].category) : juce::String();
}
void VelvetDelayAudioProcessor::setCurrentProgram (int i)
{
    if (i < 0 || i >= (int) presets().size()) return;
    currentPreset = i;
    userPresetName.clear();
    velvet::applyFactoryPreset (*this, apvts, presets()[(size_t) i].p);
}

bool VelvetDelayAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    const auto& in = layouts.getMainInputChannelSet();
    return in == out || (in == juce::AudioChannelSet::mono() && out == juce::AudioChannelSet::stereo());
}

void VelvetDelayAudioProcessor::prepareToPlay (double sampleRate, int)
{
    engine.setParams (readParams());
    engine.prepare (sampleRate);
    engine.setParams (readParams());
    setLatencySamples (0);
}

void VelvetDelayAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() == 0) return;
    for (int c = getTotalNumInputChannels(); c < buffer.getNumChannels(); ++c)
        if (c > 0) buffer.copyFrom (c, 0, buffer, 0, 0, n);   // mono in -> stereo out

    cy::BlockInfo info;
    info.bpm = lastBpm.load();   // keep the last known tempo if the host skips it for a block
    if (auto* ph = getPlayHead())
        if (const auto pos = ph->getPosition())
            if (const auto bpm = pos->getBpm()) if (*bpm > 1.0) info.bpm = *bpm;
    lastBpm.store (info.bpm);

    engine.setParams (readParams());
    engine.process (buffer.getWritePointer (0), buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr, n, info);
}

juce::AudioProcessorEditor* VelvetDelayAudioProcessor::createEditor() { return new VelvetDelayAudioProcessorEditor (*this); }

void VelvetDelayAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    xml->setAttribute ("program", currentPreset);
    xml->setAttribute ("canyonVersion", 2);
    if (userPresetName.isNotEmpty()) xml->setAttribute ("userPreset", userPresetName);
    copyXmlToBinary (*xml, destData);
}

void VelvetDelayAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;

    // Parameters missing from the saved state (e.g. a v1 project) fall back to their defaults,
    // which keep the v1 sound, instead of keeping whatever value this instance had before.
    for (auto* id : ids)
    {
        bool found = false;
        for (auto* child : xml->getChildWithTagNameIterator ("PARAM"))
            if (child->getStringAttribute ("id") == id) { found = true; break; }
        if (! found)
            if (auto* rp = apvts.getParameter (id))
            {
                auto* c = xml->createNewChildElement ("PARAM");
                c->setAttribute ("id", id);
                c->setAttribute ("value", rp->convertFrom0to1 (rp->getDefaultValue()));
            }
    }
    currentPreset = juce::jlimit (0, getNumPrograms() - 1, xml->getIntAttribute ("program", 0));
    userPresetName = xml->getStringAttribute ("userPreset");
    apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::File VelvetDelayAudioProcessor::userPresetFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Velvet").getChildFile ("Canyon Presets");
}

bool VelvetDelayAudioProcessor::saveUserPreset (const juce::File& f)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    if (xml == nullptr) return false;
    xml->setAttribute ("canyonVersion", 2);
    f.getParentDirectory().createDirectory();
    if (! xml->writeTo (f)) return false;
    userPresetName = f.getFileNameWithoutExtension();
    return true;
}

bool VelvetDelayAudioProcessor::loadUserPreset (const juce::File& f)
{
    auto xml = juce::XmlDocument::parse (f);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return false;
    for (auto* prm : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
            rp->setValueNotifyingHost (rp->getDefaultValue());
    for (auto* child : xml->getChildWithTagNameIterator ("PARAM"))
        if (auto* rp = apvts.getParameter (child->getStringAttribute ("id")))
            rp->setValueNotifyingHost (rp->convertTo0to1 ((float) child->getDoubleAttribute ("value")));
    userPresetName = f.getFileNameWithoutExtension();
    return true;
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VelvetDelayAudioProcessor(); }
