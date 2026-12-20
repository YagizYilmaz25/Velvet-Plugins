#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Common.h"

const juce::StringArray VelvetAmpAudioProcessor::pedalNames   { "Overdrive", "Distortion", "Fuzz", "Capture" };
const juce::StringArray VelvetAmpAudioProcessor::chorusModes  { "Juno I", "Juno II", "Juno I+II", "Dimension", "Ensemble", "Wide" };
const juce::StringArray VelvetAmpAudioProcessor::ampNames     { "Clean", "Crunch", "Lead", "Modern", "BassPick", "Capture", "Tweed 50", "Custom 100", "Blue Lead", "German Lead" };
const juce::StringArray VelvetAmpAudioProcessor::bassVoices   { "Vintage", "Modern", "Grit" };
const juce::StringArray VelvetAmpAudioProcessor::bassMidFreqs { "220 Hz", "450 Hz", "800 Hz", "1.6 kHz", "3 kHz" };
const juce::StringArray VelvetAmpAudioProcessor::cabNames     { "1x12 Open", "2x12 Blue", "4x12 Green", "4x12 V-Type", "8x10 Bass", "1x15 Bass", "User IR", "4x10 Tweed", "4x12 Hi-Power" };
const juce::StringArray VelvetAmpAudioProcessor::micNames     { "Dynamic", "Ribbon", "Condenser" };
const juce::StringArray VelvetAmpAudioProcessor::delayModes   { "Digital", "Tape", "Analog", "Diffuse" };
const juce::StringArray VelvetAmpAudioProcessor::reverbModes  { "Room", "Chamber", "Hall", "Plate" };
const juce::StringArray VelvetAmpAudioProcessor::qualityNames { "4x", "8x", "16x" };
const juce::StringArray VelvetAmpAudioProcessor::inputNames   { "Input 1", "Input 2", "1 + 2" };
const juce::StringArray VelvetAmpAudioProcessor::vibeModes    { "Chorus", "Vibrato" };
const juce::StringArray VelvetAmpAudioProcessor::wahModes     { "Pedal", "Auto" };
const juce::StringArray VelvetAmpAudioProcessor::rotarySpeeds { "Slow", "Fast" };

namespace
{
    struct RigPreset
    {
        const char* name;
        std::vector<std::pair<const char*, float>> values;
        const char* ampCapture = nullptr;     // words matched against capture names
        const char* pedalCapture = nullptr;
    };

    const std::vector<RigPreset>& rigPresets()
    {
        static const std::vector<RigPreset> list {
            { "Velvet Crunch",            {} },
            { "Twin Clean",               { { "amp", 5 }, { "cab", 1 }, { "mic", 1 }, { "treble", 4 }, { "presence", 4 }, { "revon", 1 }, { "revmix", 22 }, { "gate", -75 } }, "TwinVerb Norm Bright" },
            { "AC15 Top Boost",           { { "amp", 5 }, { "cab", 1 }, { "revon", 1 }, { "revmode", 0 }, { "revmix", 15 } }, "VOXAC15 TopBoost" },
            { "British Crunch",           { { "amp", 5 }, { "cab", 2 } }, "JCM2000 Crunch" },
            { "JCM900 Lead",              { { "amp", 5 }, { "cab", 2 }, { "dlyon", 1 }, { "dlyms", 380 }, { "dlymix", 18 } }, "JCM90050WDualVerbChBG12" },
            { "5150 Metal",               { { "amp", 5 }, { "cab", 3 }, { "gate", -55 } }, "5150 BlockLetter Boosted" },
            { "6505+ Red + Drive",        { { "amp", 5 }, { "cab", 3 }, { "gate", -55 } }, "6505+ Red MXR Drive" },
            { "Mark III Lead",            { { "amp", 5 }, { "cab", 3 }, { "dlyon", 1 }, { "dlyms", 420 }, { "dlymix", 20 } }, "III Red 805" },
            { "Splawn Rock",              { { "amp", 5 }, { "cab", 2 } }, "Splawn Gear 2" },
            { "Magnatone Pushed",         { { "amp", 5 }, { "cab", 1 }, { "revon", 1 }, { "revmix", 15 } }, "Magnatone Pushed TS9" },
            { "Swedish HM-2",             { { "amp", 5 }, { "pedalon", 1 }, { "pedal", 3 }, { "cab", 2 }, { "gate", -55 } }, "JCM2000 Crunch", "HM-2 SWEDE" },
            { "Klone into Twin",          { { "amp", 5 }, { "pedalon", 1 }, { "pedal", 3 }, { "cab", 1 }, { "mic", 1 }, { "treble", 4 }, { "presence", 3.5f }, { "revon", 1 }, { "revmix", 18 } }, "TwinVerb Vibrato Bright", "Klone plus BB medGain" },
            { "Ambient Clean",            { { "amp", 5 }, { "cab", 1 }, { "mic", 1 }, { "choon", 1 }, { "chomode", 3 }, { "chomix", 50 }, { "dlyon", 1 }, { "dlymode", 1 }, { "dlyms", 460 }, { "dlyfb", 50 }, { "dlymix", 30 },
                                            { "revon", 1 }, { "revmode", 2 }, { "revdecay", 5.5f }, { "revmix", 40 } }, "Magnatone Ch1 Norm" },
            { "Velvet Modern Metal",      { { "amp", 3 }, { "gain", 6.5f }, { "tight", 110 }, { "pedalon", 1 }, { "pedal", 0 }, { "pdrive", 0 }, { "plevel", 6 }, { "mid", 4 }, { "treble", 6.5f }, { "cab", 3 }, { "gate", -55 } } },
            { "Velvet Blues",             { { "amp", 1 }, { "gain", 4 }, { "pedalon", 1 }, { "pedal", 0 }, { "pdrive", 35 }, { "plevel", 4 }, { "cab", 0 }, { "revon", 1 }, { "revmix", 15 } } },
            { "Juno Clean",               { { "amp", 5 }, { "cab", 1 }, { "mic", 1 }, { "treble", 4 }, { "out", -3 }, { "choon", 1 }, { "chomode", 2 }, { "chomix", 45 }, { "revon", 1 }, { "revmix", 20 } }, "TwinVerb Norm Bright" },
            { "BassPick Vintage",         { { "amp", 4 }, { "bpvoice", 0 }, { "gain", 4.5f }, { "bass", 6 }, { "mid", 5.5f }, { "bpmidf", 1 }, { "treble", 4.5f }, { "cab", 4 }, { "mic", 0 }, { "micpos", 40 }, { "tight", 20 }, { "gateon", 0 } } },
            { "BassPick Modern Slap",     { { "amp", 4 }, { "bpvoice", 1 }, { "gain", 5 }, { "bass", 6.5f }, { "mid", 3.5f }, { "bpmidf", 2 }, { "treble", 6.5f }, { "presence", 6.5f }, { "bright", 1 }, { "cab", 4 }, { "mic", 2 }, { "tight", 20 }, { "gateon", 0 } } },
            { "BassPick Grit",            { { "amp", 4 }, { "bpvoice", 2 }, { "gain", 6.5f }, { "bass", 5.5f }, { "mid", 6 }, { "bpmidf", 3 }, { "treble", 5.5f }, { "bpblend", 25 }, { "cab", 4 }, { "tight", 20 } } },
            { "BassPick 1x15 Dub",        { { "amp", 4 }, { "bpvoice", 0 }, { "gain", 3.5f }, { "bass", 7 }, { "mid", 4 }, { "bpmidf", 0 }, { "treble", 3 }, { "presence", 3 }, { "cab", 5 }, { "mic", 1 }, { "tight", 20 }, { "gateon", 0 } } },
            { "Bass DI Preamp",           { { "amp", 5 }, { "cabon", 0 }, { "gateon", 0 } }, "DP3X" },
            // Batuhan Mutlugil (Duman): Telecaster (bridge pickup) straight into a 50 W EL84 tweed combo with
            // 4x10 and 1x15 cabs, a Tube Screamer as a push, a germanium overdrive for leads, compressor,
            // analog delay, vibe and tremolo. Voiced for a single-coil bridge pickup.
            { "Batuhan Clean",            { { "amp", 6 }, { "gain", 2.4f }, { "bass", 5 }, { "mid", 5.5f }, { "treble", 6.5f }, { "presence", 5.5f }, { "master", 5 }, { "sag", 45 }, { "bright", 1 },
                                            { "cab", 7 }, { "mic", 0 }, { "micpos", 35 }, { "gate", -70 },
                                            { "cmpon", 1 }, { "cmpsus", 45 }, { "cmptone", 55 }, { "cmpblend", 60 },
                                            { "revon", 1 }, { "revmode", 3 }, { "revdecay", 1.8f }, { "revmix", 16 }, { "out", 4 } } },
            { "Batuhan Crunch",           { { "amp", 6 }, { "gain", 5.2f }, { "bass", 4.5f }, { "mid", 6.5f }, { "treble", 6 }, { "presence", 5.5f }, { "master", 6.5f }, { "sag", 55 },
                                            { "cab", 7 }, { "mic", 0 }, { "micpos", 35 }, { "gate", -68 },
                                            { "pedalon", 1 }, { "pedal", 0 }, { "pdrive", 15 }, { "ptone", 55 }, { "plevel", 4 },
                                            { "cmpon", 1 }, { "cmpsus", 30 }, { "cmptone", 55 }, { "cmpblend", 45 },
                                            { "revon", 1 }, { "revmode", 0 }, { "revdecay", 1.2f }, { "revmix", 12 } } },
            { "Batuhan Solo",             { { "amp", 6 }, { "gain", 6.5f }, { "bass", 4.5f }, { "mid", 7 }, { "treble", 6 }, { "presence", 6 }, { "master", 7 }, { "sag", 60 },
                                            { "cab", 7 }, { "mic", 0 }, { "micpos", 30 }, { "gate", -62 },
                                            { "pedalon", 1 }, { "pedal", 0 }, { "pdrive", 30 }, { "ptone", 60 }, { "plevel", 3 },
                                            { "geon", 1 }, { "gedrive", 45 }, { "getone", 55 }, { "gelevel", 3 },
                                            { "dlyon", 1 }, { "dlymode", 2 }, { "dlyms", 420 }, { "dlyfb", 30 }, { "dlytone", 4500 }, { "dlymix", 20 },
                                            { "revon", 1 }, { "revmode", 0 }, { "revdecay", 1.2f }, { "revmix", 10 }, { "out", 1.5f } } },
            { "Batuhan Vibe",             { { "amp", 6 }, { "gain", 4.6f }, { "bass", 4.5f }, { "mid", 6 }, { "treble", 6 }, { "presence", 5.5f }, { "master", 6 }, { "sag", 55 },
                                            { "cab", 7 }, { "mic", 0 }, { "micpos", 35 }, { "gate", -68 },
                                            { "pedalon", 1 }, { "pedal", 0 }, { "pdrive", 12 }, { "ptone", 50 }, { "plevel", 3 },
                                            { "uvon", 1 }, { "uvmode", 0 }, { "uvspeed", 2.2f }, { "uvint", 65 },
                                            { "revon", 1 }, { "revmode", 0 }, { "revdecay", 1.4f }, { "revmix", 14 }, { "out", 4 } } },
            // Sakin - "Bu Defa": ringing open chords around A, near-clean amp, body at 180-250 Hz, top rolling off from
            // about 4-5 kHz, little below 90 Hz, light room. The part is double-tracked and panned hard left/right on the
            // record, so record it twice. "Final" adds a light overdrive for the louder last section (after 3:02).
            { "Sakin Bu Defa",            { { "amp", 0 }, { "gain", 3.5f }, { "bass", 5 }, { "mid", 5.5f }, { "treble", 5.5f }, { "presence", 4 },
                                            { "cab", 1 }, { "mic", 0 }, { "tight", 90 },
                                            { "eqon", 1 }, { "eq200", 1 }, { "eq6k4", -3 },
                                            { "revon", 1 }, { "revmode", 0 }, { "revdecay", 1.2f }, { "revmix", 12 } } },
            { "Sakin Bu Defa Final",      { { "amp", 0 }, { "gain", 3.5f }, { "bass", 5 }, { "mid", 5.5f }, { "treble", 5.5f }, { "presence", 4 },
                                            { "cab", 1 }, { "mic", 0 }, { "tight", 90 },
                                            { "pedalon", 1 }, { "pedal", 0 }, { "pdrive", 25 }, { "ptone", 50 }, { "plevel", 3 },
                                            { "eqon", 1 }, { "eq200", 1 }, { "eq6k4", -3 },
                                            { "revon", 1 }, { "revmode", 0 }, { "revdecay", 1.2f }, { "revmix", 12 } } },
            // Pink Floyd - "Comfortably Numb" solos (David Gilmour, The Wall): Strat into a Muff-style fuzz and a
            // sustainer, a clean 70s British 100 W head into a 4x12 with high-power speakers, a rotating speaker mixed
            // in low, a long delay kept quiet. Solo 1 is the neck + bridge pickups (rounder), Solo 2 the bridge pickup.
            { "Comfortably Numb Solo 1",  { { "amp", 7 }, { "gain", 4 }, { "bass", 5 }, { "mid", 6 }, { "treble", 5.5f }, { "presence", 5 }, { "master", 6 }, { "sag", 40 },
                                            { "cab", 8 }, { "mic", 0 }, { "micpos", 40 }, { "gate", -70 },
                                            { "cmpon", 1 }, { "cmpsus", 40 }, { "cmptone", 50 }, { "cmpblend", 80 },
                                            { "pedalon", 1 }, { "pedal", 2 }, { "pdrive", 60 }, { "ptone", 50 }, { "plevel", 0 },
                                            { "rton", 1 }, { "rtspeed", 0 }, { "rtdepth", 55 }, { "rtmix", 25 },
                                            { "dlyon", 1 }, { "dlymode", 0 }, { "dlyms", 370 }, { "dlyfb", 25 }, { "dlytone", 6000 }, { "dlymix", 14 },
                                            { "revon", 1 }, { "revmode", 2 }, { "revdecay", 2.4f }, { "revmix", 14 }, { "out", -1.5f } } },
            { "Comfortably Numb Solo 2",  { { "amp", 7 }, { "gain", 4.5f }, { "bass", 5 }, { "mid", 6 }, { "treble", 5.5f }, { "presence", 5.5f }, { "master", 6.5f }, { "sag", 40 },
                                            { "cab", 8 }, { "mic", 0 }, { "micpos", 35 }, { "gate", -68 },
                                            { "cmpon", 1 }, { "cmpsus", 45 }, { "cmptone", 50 }, { "cmpblend", 80 },
                                            { "pedalon", 1 }, { "pedal", 2 }, { "pdrive", 70 }, { "ptone", 60 }, { "plevel", 0 },
                                            { "rton", 1 }, { "rtspeed", 0 }, { "rtdepth", 55 }, { "rtmix", 22 },
                                            { "dlyon", 1 }, { "dlymode", 0 }, { "dlyms", 370 }, { "dlyfb", 30 }, { "dlytone", 6000 }, { "dlymix", 16 },
                                            { "revon", 1 }, { "revmode", 2 }, { "revdecay", 2.4f }, { "revmix", 14 }, { "out", -3 } } },
            // Alter Bridge - "Blackbird" solos: Myles Kennedy first (humbucker guitar into a German lead channel),
            // then Mark Tremonti (humbucker guitar into a boutique US lead channel). Both voiced for a bridge humbucker.
            // The delays, the boost and the wah are guesses from their usual live rigs, not documented for this song.
            { "Blackbird Kennedy Solo",   { { "amp", 9 }, { "gain", 6 }, { "bass", 5 }, { "mid", 6.5f }, { "treble", 6 }, { "presence", 5.5f }, { "master", 6 }, { "sag", 40 },
                                            { "tight", 90 }, { "cab", 3 }, { "mic", 0 }, { "micpos", 30 }, { "gate", -60 },
                                            { "pedalon", 1 }, { "pedal", 0 }, { "pdrive", 10 }, { "ptone", 55 }, { "plevel", 5 },
                                            { "dlyon", 1 }, { "dlymode", 2 }, { "dlyms", 420 }, { "dlyfb", 25 }, { "dlytone", 4500 }, { "dlymix", 18 },
                                            { "revon", 1 }, { "revmode", 3 }, { "revdecay", 1.8f }, { "revmix", 12 } } },
            { "Blackbird Tremonti Solo",  { { "amp", 8 }, { "gain", 6.5f }, { "bass", 5 }, { "mid", 6 }, { "treble", 6 }, { "presence", 6 }, { "master", 6 }, { "sag", 45 },
                                            { "tight", 80 }, { "cab", 3 }, { "mic", 0 }, { "micpos", 25 }, { "gate", -58 },
                                            { "wahpos", 55 }, { "wahmode", 0 },
                                            { "dlyon", 1 }, { "dlymode", 0 }, { "dlyms", 380 }, { "dlyfb", 22 }, { "dlytone", 6000 }, { "dlymix", 16 },
                                            { "revon", 1 }, { "revmode", 2 }, { "revdecay", 2.0f }, { "revmix", 10 } } },
        };
        return list;
    }
}

VelvetAmpAudioProcessor::VelvetAmpAudioProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createLayout())
{
    lib.scan();
    startTimerHz (15);
}

juce::AudioProcessorValueTreeState::ParameterLayout VelvetAmpAudioProcessor::createLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    using Range = juce::NormalisableRange<float>;
    using Attr = juce::AudioParameterFloatAttributes;
    auto add = [&] (auto p) { params.push_back (std::move (p)); };
    auto pct = Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; });
    auto db = Attr().withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + juce::String (v, 1) + " dB"; });
    auto ten = Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1); });
    auto ms = Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " ms"; });
    auto onOff = [&] (const char* id, const char* name, bool def) { add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, def)); };
    auto choice = [&] (const char* id, const char* name, const juce::StringArray& c, int def) { add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, c, def)); };
    auto flt = [&] (const char* id, const char* name, Range r, float def, Attr a) { add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name, r, def, a)); };

    choice ("inch", "Input Channel", inputNames, 0);
    flt ("input", "Input", Range (-24.0f, 24.0f, 0.1f), 0.0f, db);
    flt ("tight", "Tight", velvet::logRange (20.0f, 400.0f), 20.0f,
         Attr().withStringFromValueFunction ([] (float v, int) { return v <= 20.5f ? juce::String ("Off") : juce::String (juce::roundToInt (v)) + " Hz"; }));
    onOff ("gateon", "Gate On", true);
    flt ("gate", "Gate Threshold", Range (-90.0f, -20.0f, 0.1f), -64.0f, db);
    flt ("gaterel", "Gate Release", velvet::logRange (10.0f, 1000.0f), 120.0f, ms);
    onOff ("tunermute", "Mute While Tuning", false);

    onOff ("pedalon", "Drive Pedal On", false);
    choice ("pedal", "Drive Pedal Type", pedalNames, 0);
    flt ("pdrive", "Pedal Drive", Range (0.0f, 100.0f, 0.1f), 50.0f, pct);
    flt ("ptone", "Pedal Tone", Range (0.0f, 100.0f, 0.1f), 50.0f, pct);
    flt ("plevel", "Pedal Level", Range (-24.0f, 12.0f, 0.1f), 0.0f, db);
    flt ("pbias", "Fuzz Bias", Range (0.0f, 100.0f, 0.1f), 0.0f, pct);

    onOff ("eqon", "EQ Pedal On", false);
    for (auto [id, name] : { std::pair { "eq100", "EQ 100 Hz" }, { "eq200", "EQ 200 Hz" }, { "eq400", "EQ 400 Hz" }, { "eq800", "EQ 800 Hz" },
                             { "eq1k6", "EQ 1.6 kHz" }, { "eq3k2", "EQ 3.2 kHz" }, { "eq6k4", "EQ 6.4 kHz" } })
        flt (id, name, Range (-15.0f, 15.0f, 0.1f), 0.0f, db);
    flt ("eqlevel", "EQ Level", Range (-15.0f, 15.0f, 0.1f), 0.0f, db);

    choice ("amp", "Amp", ampNames, 1);
    choice ("bpvoice", "BassPick Voice", bassVoices, 0);
    choice ("bpmidf", "BassPick Mid Frequency", bassMidFreqs, 1);
    flt ("bpblend", "BassPick DI Blend", Range (0.0f, 100.0f, 0.1f), 0.0f, pct);
    for (auto [id, name] : { std::pair { "gain", "Gain" }, { "bass", "Bass" }, { "mid", "Middle" }, { "treble", "Treble" }, { "presence", "Presence" }, { "master", "Master" } })
        flt (id, name, Range (0.0f, 10.0f, 0.01f), 5.0f, ten);
    flt ("sag", "Sag", Range (0.0f, 100.0f, 0.1f), 50.0f, pct);
    onOff ("bright", "Bright", false);

    onOff ("cabon", "Cab On", true);
    onOff ("cabauto", "Auto Cab Bypass", true);
    choice ("cab", "Cabinet", cabNames, 2);
    choice ("mic", "Microphone", micNames, 0);
    flt ("micpos", "Mic Position", Range (0.0f, 100.0f, 0.1f), 30.0f, pct);
    flt ("micdist", "Mic Distance", Range (0.0f, 100.0f, 0.1f), 20.0f,
         Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v * 0.3f)) + " cm"; }));

    onOff ("choon", "Chorus On", false);
    choice ("chomode", "Chorus Mode", chorusModes, 0);
    flt ("chorate", "Chorus Rate", Range (0.25f, 4.0f, 0.01f, 0.5f), 1.0f, Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 2) + "x"; }));
    flt ("chodepth", "Chorus Depth", Range (0.0f, 2.0f, 0.01f), 1.0f, Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + " %"; }));
    flt ("chomix", "Chorus Mix", Range (0.0f, 100.0f, 0.1f), 50.0f, pct);

    onOff ("dlyon", "Delay On", false);
    choice ("dlymode", "Delay Mode", delayModes, 1);
    flt ("dlyms", "Delay Time", velvet::logRange (40.0f, 1500.0f), 380.0f, ms);
    flt ("dlyfb", "Delay Feedback", Range (0.0f, 95.0f, 0.1f), 35.0f, pct);
    flt ("dlytone", "Delay Tone", velvet::logRange (1500.0f, 16000.0f), 6000.0f,
         Attr().withStringFromValueFunction ([] (float v, int) { return velvet::hzText (v); }));
    flt ("dlymix", "Delay Mix", Range (0.0f, 100.0f, 0.1f), 20.0f, pct);

    onOff ("revon", "Reverb On", false);
    choice ("revmode", "Reverb Mode", reverbModes, 2);
    flt ("revdecay", "Reverb Decay", velvet::logRange (0.3f, 12.0f), 2.2f,
         Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " s"; }));
    flt ("revmix", "Reverb Mix", Range (0.0f, 100.0f, 0.1f), 20.0f, pct);

    flt ("out", "Output", Range (-24.0f, 12.0f, 0.1f), 0.0f, db);
    choice ("quality", "Quality", qualityNames, 1);

    // ---- added in 1.4.0 (kept at the end so hosts and saved setups see the older parameters unchanged) ----
    onOff ("cmpon", "Comp On", false);
    flt ("cmpsus", "Comp Sustain", Range (0.0f, 100.0f, 0.1f), 40.0f, pct);
    flt ("cmptone", "Comp Tone", Range (0.0f, 100.0f, 0.1f), 50.0f, pct);
    flt ("cmpblend", "Comp Blend", Range (0.0f, 100.0f, 0.1f), 60.0f, pct);
    flt ("cmplevel", "Comp Level", Range (-12.0f, 12.0f, 0.1f), 0.0f, db);
    onOff ("geon", "Germanium OD On", false);
    flt ("gedrive", "Germanium Drive", Range (0.0f, 100.0f, 0.1f), 45.0f, pct);
    flt ("getone", "Germanium Tone", Range (0.0f, 100.0f, 0.1f), 50.0f, pct);
    flt ("gelevel", "Germanium Level", Range (-24.0f, 12.0f, 0.1f), 0.0f, db);
    onOff ("uvon", "Vibe On", false);
    choice ("uvmode", "Vibe Mode", vibeModes, 0);
    flt ("uvspeed", "Vibe Speed", velvet::logRange (0.4f, 10.0f), 2.0f, Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 2) + " Hz"; }));
    flt ("uvint", "Vibe Intensity", Range (0.0f, 100.0f, 0.1f), 60.0f, pct);
    onOff ("tron", "Tremolo On", false);
    flt ("trspeed", "Tremolo Speed", velvet::logRange (1.0f, 14.0f), 5.0f, Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 2) + " Hz"; }));
    flt ("trdepth", "Tremolo Depth", Range (0.0f, 100.0f, 0.1f), 50.0f, pct);
    flt ("trshape", "Tremolo Shape", Range (0.0f, 100.0f, 0.1f), 0.0f, pct);
    // ---- added in 1.5.0 ----
    onOff ("wahon", "Wah On", false);
    flt ("wahpos", "Wah Position", Range (0.0f, 100.0f, 0.1f), 50.0f, pct);
    choice ("wahmode", "Wah Mode", wahModes, 0);
    flt ("wahsens", "Wah Sensitivity", Range (0.0f, 100.0f, 0.1f), 50.0f, pct);
    flt ("wahq", "Wah Width", Range (0.0f, 100.0f, 0.1f), 50.0f, pct);
    onOff ("rton", "Rotary On", false);
    choice ("rtspeed", "Rotary Speed", rotarySpeeds, 0);
    flt ("rtdepth", "Rotary Depth", Range (0.0f, 100.0f, 0.1f), 60.0f, pct);
    flt ("rtmix", "Rotary Mix", Range (0.0f, 100.0f, 0.1f), 50.0f, pct);
    return { params.begin(), params.end() };
}

float VelvetAmpAudioProcessor::getParam (const char* id) const
{
    if (auto* p = apvts.getRawParameterValue (id)) return p->load();
    return 0.0f;
}

void VelvetAmpAudioProcessor::setParam (const char* id, float v)
{
    if (auto* p = apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v));
}

void VelvetAmpAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate; maxBlock = juce::jlimit (16, 2048, samplesPerBlock);
    for (int q = 0; q < 3; ++q) { drivePedal[(size_t) q].prepare (sr, maxBlock, q + 2); driveAmp[(size_t) q].prepare (sr, maxBlock, q + 2); }
    activeQuality = juce::jlimit (0, 2, (int) getParam ("quality"));
    ampNam.prepare (sr, maxBlock);
    pedalNam.prepare (sr, maxBlock);
    cab.prepare ({ sr, (juce::uint32) maxBlock, 1 });
    cab.reset();
    delay.prepare (sr);
    chorus.prepare (sr);
    bassAmp.prepare (sr, maxBlock);
    comp.prepare (sr); germ.prepare (sr, maxBlock); vibe.prepare (sr); trem.prepare (sr); wah.prepare (sr); rotary.prepare (sr);
    for (auto& f : geq) f.reset();
    reverb.prepare (sr);
    tuner.prepare (sr);
    mono.setSize (1, maxBlock); stereo.setSize (2, maxBlock); wet.setSize (2, maxBlock);
    gateGains.assign ((size_t) maxBlock, 1.0f);
    cleanCopy.assign ((size_t) maxBlock, 0.0f);
    for (auto* f : { &eqBass, &eqMid, &eqTreble, &eqPresence, &tightHp }) f->reset();
    prepared = true;
    updateCab (true);
    updateLatency();
}

bool VelvetAmpAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono()) return false;
    return in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

bool VelvetAmpAudioProcessor::cabIsBypassedByCapture() const
{
    return getParam ("cabauto") > 0.5f && (int) getParam ("amp") == kCapture && ampNam.hasModel() && ampNam.cabIncluded();
}

void VelvetAmpAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const auto t0 = juce::Time::getHighResolutionTicks();
    const int n = buffer.getNumSamples();
    const int nIn = getTotalNumInputChannels(), nOut = getTotalNumOutputChannels();
    const bool pedalOn = getParam ("pedalon") > 0.5f;
    const int pedalType = (int) getParam ("pedal");           // 0 OD, 1 Dist, 2 Fuzz, 3 Capture
    const int ampSrc = (int) getParam ("amp");                // 0..3 Velvet guitar amps, 4 BassPick, 5 Capture, 6 Tweed 50, 7 Custom 100, 8 Blue Lead, 9 German Lead
    const bool velvetPedal = pedalOn && pedalType <= 2, capPedal = pedalOn && pedalType == 3;
    const bool capAmp = ampSrc == kCapture, bassPick = ampSrc == kBassPick;

    const int q = juce::jlimit (0, 2, (int) getParam ("quality"));
    if (q != activeQuality) { activeQuality = q; drivePedal[(size_t) q].reset(); driveAmp[(size_t) q].reset(); }
    auto& pedE = drivePedal[(size_t) activeQuality];
    auto& ampE = driveAmp[(size_t) activeQuality];

    // ---- Velvet drive pedal (pedal only) and Velvet amp (amp only) ----
    {
        dv::Params dp;
        dp.inputDb = 0.0f; dp.tightHz = 20.0f; dp.gateOn = false; dp.mix = 1.0f; dp.outDb = 0.0f;
        dp.ampOn = false; dp.pedal = pedalType + 1;
        dp.pDrive = getParam ("pdrive") / 100.0f; dp.pTone = getParam ("ptone") / 100.0f; dp.pLevelDb = getParam ("plevel"); dp.pBias = getParam ("pbias") / 100.0f;
        pedE.setParams (dp);
        dv::Params ap;
        ap.inputDb = 0.0f; ap.tightHz = 20.0f; ap.gateOn = false; ap.mix = 1.0f; ap.outDb = 0.0f; ap.pedal = 0;
        ap.ampOn = true; ap.amp = ampSrc >= kTweed ? ampSrc - 2 : juce::jmin (ampSrc, 3);   // engine models: 4 tweed, 5 custom 100, 6 blue lead, 7 german lead
        bp::Params bpp;
        bpp.voice = (int) getParam ("bpvoice"); bpp.midFreq = (int) getParam ("bpmidf"); bpp.blend = getParam ("bpblend") / 100.0f;
        bpp.gain = getParam ("gain"); bpp.bass = getParam ("bass"); bpp.mid = getParam ("mid"); bpp.treble = getParam ("treble");
        bpp.presence = getParam ("presence"); bpp.master = getParam ("master"); bpp.sag = getParam ("sag") / 100.0f; bpp.bright = getParam ("bright") > 0.5f;
        bassAmp.setParams (bpp);
        ap.gain = getParam ("gain"); ap.bass = getParam ("bass"); ap.mid = getParam ("mid"); ap.treble = getParam ("treble");
        ap.presence = getParam ("presence"); ap.master = getParam ("master"); ap.sag = getParam ("sag") / 100.0f; ap.bright = getParam ("bright") > 0.5f ? 1.0f : 0.0f;
        ampE.setParams (ap);
    }

    const float fsF = (float) sr;
    // capture tone controls (post-amp EQ when the amp is a capture)
    eqBass.set (dv::SVF::LowShelf, 120.0f, 0.7f, capAmp ? (getParam ("bass") - 5.0f) * 2.0f : 0.0f, fsF);
    eqMid.set (dv::SVF::Bell, 700.0f, 0.8f, capAmp ? (getParam ("mid") - 5.0f) * 2.0f : 0.0f, fsF);
    eqTreble.set (dv::SVF::HighShelf, 3000.0f, 0.7f, capAmp ? (getParam ("treble") - 5.0f) * 2.0f : 0.0f, fsF);
    eqPresence.set (dv::SVF::HighShelf, 6500.0f, 0.7f, capAmp ? (getParam ("presence") - 5.0f) * 1.6f : 0.0f, fsF);
    tightHp.set (dv::SVF::HP, juce::jmax (20.0f, getParam ("tight")), 0.7071f, 0.0f, fsF);
    // EQ pedal: 7-band graphic (100 Hz ... 6.4 kHz, octave spaced)
    const bool eqOn = getParam ("eqon") > 0.5f;
    {
        static const char* ids[7] = { "eq100", "eq200", "eq400", "eq800", "eq1k6", "eq3k2", "eq6k4" };
        static const float hz[7] = { 100, 200, 400, 800, 1600, 3200, 6400 };
        for (int b = 0; b < 7; ++b)
            geq[(size_t) b].set (b == 0 ? dv::SVF::LowShelf : (b == 6 ? dv::SVF::HighShelf : dv::SVF::Bell), hz[b], 1.4f, getParam (ids[b]), fsF);
    }
    const float eqLevel = juce::Decibels::decibelsToGain (getParam ("eqlevel"));
    // compressor, germanium overdrive, vibe, tremolo
    const bool cmpOn = getParam ("cmpon") > 0.5f, geOn = getParam ("geon") > 0.5f, uvOn = getParam ("uvon") > 0.5f, trOn = getParam ("tron") > 0.5f;
    comp.setParams ({ getParam ("cmpsus") / 100.0f, getParam ("cmptone") / 100.0f, getParam ("cmpblend") / 100.0f, getParam ("cmplevel") });
    germ.setParams ({ getParam ("gedrive") / 100.0f, getParam ("getone") / 100.0f, getParam ("gelevel") });
    vibe.setParams ({ (int) getParam ("uvmode"), getParam ("uvspeed"), getParam ("uvint") / 100.0f });
    trem.setParams ({ getParam ("trspeed"), getParam ("trdepth") / 100.0f, getParam ("trshape") / 100.0f });
    const bool wahOn = getParam ("wahon") > 0.5f, rtOn = getParam ("rton") > 0.5f;
    wah.setParams ({ getParam ("wahpos") / 100.0f, (int) getParam ("wahmode"), getParam ("wahsens") / 100.0f, getParam ("wahq") / 100.0f });
    rotary.setParams ({ (int) getParam ("rtspeed"), getParam ("rtdepth") / 100.0f, getParam ("rtmix") / 100.0f });

    // chorus / delay / reverb
    const bool choOn = getParam ("choon") > 0.5f;
    ch::Params cp; cp.mode = (int) getParam ("chomode"); cp.rate = getParam ("chorate"); cp.depth = getParam ("chodepth"); cp.mix = getParam ("chomix") / 100.0f;
    chorus.setParams (cp);
    dl::Params dl; dl.mode = (int) getParam ("dlymode"); dl.sync = false; dl.msL = dl.msR = getParam ("dlyms"); dl.link = true;
    dl.feedback = getParam ("dlyfb") / 100.0f; dl.highCutHz = getParam ("dlytone"); dl.lowCutHz = 120.0f; dl.mix = getParam ("dlyon") > 0.5f ? getParam ("dlymix") / 100.0f : 0.0f;   // keeps tails ringing out when switched off
    dl.stereo = 2; dl.width = 1.0f; dl.mod = 0.3f;
    delay.setParams (dl);
    vrev::Params rp; rp.mode = (int) getParam ("revmode"); rp.decaySec = getParam ("revdecay"); rp.size = 0.55f; rp.predelayMs = 18.0f; rp.lowCutHz = 150.0f; rp.highCutHz = 9000.0f;
    reverb.setParams (rp);
    const bool revOn = getParam ("revon") > 0.5f; const float revMix = getParam ("revmix") / 100.0f;
    const bool cabOn = getParam ("cabon") > 0.5f && cabReady.load() && ! cabIsBypassedByCapture();
    const bool tunerMute = getParam ("tunermute") > 0.5f;

    const float inGain = juce::Decibels::decibelsToGain (getParam ("input"));
    const float outTarget = juce::Decibels::decibelsToGain (getParam ("out"));
    const float capIn = juce::Decibels::decibelsToGain ((getParam ("gain") - 5.0f) * 2.4f);
    const float capOut = juce::Decibels::decibelsToGain ((getParam ("master") - 5.0f) * 2.0f);
    const float pedIn = juce::Decibels::decibelsToGain ((getParam ("pdrive") - 50.0f) * 0.24f);
    const float pedOut = juce::Decibels::decibelsToGain (getParam ("plevel"));
    const int inch = (int) getParam ("inch");

    // gate constants
    const float gateThr = juce::Decibels::decibelsToGain (getParam ("gate"));
    const bool gateOn = getParam ("gateon") > 0.5f;
    const float gateRel = std::exp (-1.0f / (0.001f * juce::jmax (5.0f, getParam ("gaterel")) * fsF));
    const float gateAtk = std::exp (-1.0f / (0.0008f * fsF)), envRel = std::exp (-1.0f / (0.012f * fsF));
    const int holdLen = (int) (0.04 * sr);

    float inPk = 0.0f, outPk = 0.0f;
    for (int s0 = 0; s0 < n; s0 += maxBlock)
    {
        const int m = juce::jmin (maxBlock, n - s0);
        float* x = mono.getWritePointer (0);
        // ---- input: pick channel(s) ----
        for (int i = 0; i < m; ++i)
        {
            const float a = buffer.getSample (0, s0 + i);
            const float b = nIn > 1 ? buffer.getSample (1, s0 + i) : a;
            const float v = (inch == 0 || nIn < 2) ? a : (inch == 1 ? b : 0.5f * (a + b));
            x[i] = tightHp.process (v * inGain);
            inPk = juce::jmax (inPk, std::abs (x[i]));
        }
        tuner.push (x, m);
        std::copy (x, x + m, cleanCopy.begin());
        // gate detector keyed from the clean input
        for (int i = 0; i < m; ++i)
        {
            const float a = std::abs (x[i]);
            gateEnv = a > gateEnv ? a : gateEnv * envRel;
            if (! gateOn) gateOpen = true;
            else if (gateOpen) { if (gateEnv < gateThr * 0.5f) { if (++gateHold > holdLen) gateOpen = false; } else gateHold = 0; }
            else if (gateEnv > gateThr) { gateOpen = true; gateHold = 0; }
            const float tg = gateOpen ? 1.0f : 0.0f;
            gateGain = tg + (gateGain - tg) * (tg > gateGain ? gateAtk : gateRel);
            gateGains[(size_t) i] = gateGain;
        }
        juce::AudioBuffer<float> sub (mono.getArrayOfWritePointers(), 1, 0, m);
        // ---- wah (first on the board), then the compressor ----
        wah.process (x, m, wahOn);
        comp.process (x, m, cmpOn);
        // ---- pedal 1: drive (Velvet or capture) ----
        if (velvetPedal) pedE.process (sub);
        else if (capPedal)
        {
            for (int i = 0; i < m; ++i) x[i] *= pedIn;
            if (pedalNam.process (x, m)) for (int i = 0; i < m; ++i) x[i] *= pedOut;
        }
        // ---- germanium overdrive, then the vibe ----
        germ.process (x, m, geOn);
        vibe.process (x, m, uvOn);
        // ---- pedal 2: graphic EQ ----
        if (eqOn)
            for (int i = 0; i < m; ++i)
            {
                float v = x[i];
                for (auto& f : geq) v = f.process (v);
                x[i] = v * eqLevel;
            }
        // ---- amp ----
        if (bassPick) bassAmp.process (x, m);
        else if (! capAmp) ampE.process (sub);
        else
        {
            for (int i = 0; i < m; ++i) x[i] *= capIn;
            if (ampNam.process (x, m))
                for (int i = 0; i < m; ++i)
                    x[i] = eqPresence.process (eqTreble.process (eqMid.process (eqBass.process (x[i])))) * capOut;
            else
                for (int i = 0; i < m; ++i) x[i] = 0.0f;   // no capture loaded yet: stay silent rather than send the raw DI
        }
        for (int i = 0; i < m; ++i) x[i] *= gateGains[(size_t) i];
        if (tunerMute) for (int i = 0; i < m; ++i) x[i] = 0.0f;
        // ---- cabinet ----
        if (cabOn)
        {
            juce::dsp::AudioBlock<float> blk (mono.getArrayOfWritePointers(), 1, (size_t) m);
            juce::dsp::ProcessContextReplacing<float> ctx (blk);
            cab.process (ctx);
        }
        // ---- FX loop (stereo): chorus -> delay -> reverb ----
        float* L = stereo.getWritePointer (0); float* R = stereo.getWritePointer (1);
        for (int i = 0; i < m; ++i) L[i] = R[i] = x[i];
        if (choOn || chorusFade > 0.0f)
        {
            // footswitch crossfade (~15 ms) so the chorus pedal never clicks
            float* cl = wet.getWritePointer (0); float* cr = wet.getWritePointer (1);
            std::copy (L, L + m, cl); std::copy (R, R + m, cr);
            chorus.process (cl, cr, m);
            const float target = choOn ? 1.0f : 0.0f, step = 1.0f / (0.015f * fsF);
            for (int i = 0; i < m; ++i)
            {
                chorusFade = target > chorusFade ? juce::jmin (target, chorusFade + step) : juce::jmax (target, chorusFade - step);
                L[i] += (cl[i] - L[i]) * chorusFade; R[i] += (cr[i] - R[i]) * chorusFade;
            }
            if (chorusFade <= 0.0f) chorus.reset();
        }
        rotary.process (L, R, m, rtOn);
        trem.process (L, R, m, trOn);
        delay.process (L, R, m, dl::BlockInfo {});
        if (revOn)
        {
            reverb.process (L, R, wet.getWritePointer (0), wet.getWritePointer (1), m);
            const float* wl = wet.getReadPointer (0); const float* wr = wet.getReadPointer (1);
            for (int i = 0; i < m; ++i) { L[i] += wl[i] * revMix * 0.9f; R[i] += wr[i] * revMix * 0.9f; }
        }
        const float k = 1.0f - std::exp (-1.0f / (0.03f * fsF));
        for (int i = 0; i < m; ++i)
        {
            smoothedOut += (outTarget - smoothedOut) * k;
            L[i] *= smoothedOut; R[i] *= smoothedOut;
            // transparent safety limiter above -1 dBFS (the audio interface never clips)
            for (float* v : { &L[i], &R[i] })
            {
                const float a = std::abs (*v);
                if (a > 0.89f) *v = std::copysign (0.89f + 0.11f * std::tanh ((a - 0.89f) / 0.11f), *v);
            }
            outPk = juce::jmax (outPk, std::abs (L[i]), std::abs (R[i]));
        }
        for (int c = 0; c < nOut; ++c) buffer.copyFrom (c, s0, stereo, juce::jmin (c, 1), 0, m);
        // scope: last kScope samples (clean input vs. output), shifted in
        {
            const int sN = juce::jmin (m, dv::kScope);
            for (int i = 0; i < dv::kScope - sN; ++i) { uiScopeIn[(size_t) i].store (uiScopeIn[(size_t) (i + sN)].load()); uiScopeOut[(size_t) i].store (uiScopeOut[(size_t) (i + sN)].load()); }
            for (int i = 0; i < sN; ++i)
            {
                const int j = m - sN + i;
                uiScopeIn[(size_t) (dv::kScope - sN + i)].store (cleanCopy[(size_t) j]);
                uiScopeOut[(size_t) (dv::kScope - sN + i)].store (L[j]);
            }
        }
    }
    uiInPeak.store (inPk); uiOutPeak.store (outPk); uiGate.store (gateGain); uiHeat.store (capAmp || bassPick ? 0.5f : ampE.uiHeat.load());
    const double secs = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - t0);
    uiCpu.store ((float) (secs / ((double) n / sr)));
}

void VelvetAmpAudioProcessor::updateLatency()
{
    const int lat = juce::roundToInt ((int) getParam ("amp") == kBassPick ? bassAmp.latencySamples() : driveAmp[(size_t) activeQuality].latencySamples()) + ampNam.latency() + pedalNam.latency() + cab.getLatency();
    if (lat != lastLatency) { lastLatency = lat; setLatencySamples (lat); }
}

void VelvetAmpAudioProcessor::updateCab (bool force)
{
    if (! prepared) return;
    const int c = (int) getParam ("cab"), mic = (int) getParam ("mic");
    const float pos = getParam ("micpos") / 100.0f, dist = getParam ("micdist") / 100.0f;
    const juce::String key = c == kUserCab ? "user:" + userIR.getFullPathName()
                                    : juce::String (c) + "/" + juce::String (mic) + "/" + juce::String (pos, 2) + "/" + juce::String (dist, 2) + "/" + juce::String (sr);
    if (! force && key == lastCabKey) return;
    lastCabKey = key;
    if (c == kUserCab)
    {
        if (userIR.existsAsFile())
            cab.loadImpulseResponse (userIR, juce::dsp::Convolution::Stereo::no, juce::dsp::Convolution::Trim::yes, 0, juce::dsp::Convolution::Normalise::yes);
    }
    else
        cab.loadImpulseResponse (dv::designCab (c == kTweedCab ? 6 : (c == kHiPowerCab ? 7 : c), mic, pos, dist, sr), sr, juce::dsp::Convolution::Stereo::no, juce::dsp::Convolution::Trim::no, juce::dsp::Convolution::Normalise::no);
    cabReady.store (true);
}

void VelvetAmpAudioProcessor::timerCallback()
{
    // pick a matching speaker when switching between guitar amps and the BassPick bass amp
    const int amp = (int) getParam ("amp"), c = (int) getParam ("cab");
    if (lastAmpSeen >= 0 && amp != lastAmpSeen)
    {
        if (amp == kBassPick && ! isBassCab (c) && c != kUserCab) setParam ("cab", 4.0f);
        else if (amp != kBassPick && lastAmpSeen == kBassPick && isBassCab (c)) setParam ("cab", amp == kTweed ? (float) kTweedCab : 2.0f);
    }
    lastAmpSeen = amp;
    updateCab (false);
    updateLatency();
}

void VelvetAmpAudioProcessor::loadAmpCapture (const juce::String& id)
{
    if (auto* c = lib.find (id))
    {
        ampNam.load (c->file, c->id, c->name, c->outDb, c->cab);
        setParam ("amp", (float) kCapture);
    }
}

void VelvetAmpAudioProcessor::loadPedalCapture (const juce::String& id)
{
    if (auto* c = lib.find (id))
    {
        pedalNam.load (c->file, c->id, c->name, c->outDb, false);
        setParam ("pedal", 3.0f);
        setParam ("pedalon", 1.0f);
    }
}

void VelvetAmpAudioProcessor::loadUserIR (const juce::File& f)
{
    if (! f.existsAsFile()) return;
    userIR = f;
    setParam ("cab", (float) kUserCab);
    updateCab (true);
}

int VelvetAmpAudioProcessor::getNumPrograms() { return (int) rigPresets().size(); }
const juce::String VelvetAmpAudioProcessor::getProgramName (int i) { return rigPresets()[(size_t) juce::jlimit (0, getNumPrograms() - 1, i)].name; }

void VelvetAmpAudioProcessor::setCurrentProgram (int i)
{
    // Hosts (FL Studio among them) may call this with the program that is already selected, e.g. right
    // after restoring a project or a preset. Re-applying the factory preset then would wipe the user's
    // own settings, so only a real change of program applies one. The preset bar uses selectFactoryPreset().
    i = juce::jlimit (0, getNumPrograms() - 1, i);
    if (i == currentPreset) return;
    selectFactoryPreset (i);
}

void VelvetAmpAudioProcessor::selectFactoryPreset (int i)
{
    currentPreset = juce::jlimit (0, getNumPrograms() - 1, i);
    userSetupName.clear();
    const auto& rp = rigPresets()[(size_t) currentPreset];
    const float quality = getParam ("quality"), inch = getParam ("inch"), input = getParam ("input");
    velvet::FactoryPreset fp { rp.name, {} };
    for (const auto& v : rp.values) fp.values.push_back ({ v.first, v.second });
    velvet::applyFactoryPreset (*this, apvts, fp);
    setParam ("quality", quality); setParam ("inch", inch); setParam ("input", input);   // these belong to the user's setup, not the preset
    if (rp.ampCapture != nullptr) { const auto id = lib.findByName (rp.ampCapture); if (id.isNotEmpty()) loadAmpCapture (id); }
    if (rp.pedalCapture != nullptr) { const auto id = lib.findByName (rp.pedalCapture, "Pedal"); if (id.isNotEmpty()) loadPedalCapture (id); }
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
}

juce::AudioProcessorEditor* VelvetAmpAudioProcessor::createEditor() { return new VelvetAmpAudioProcessorEditor (*this); }

std::unique_ptr<juce::XmlElement> VelvetAmpAudioProcessor::createStateXml()
{
    auto state = apvts.copyState();
    state.setProperty ("preset", currentPreset, nullptr);
    state.setProperty ("ampCapture", ampNam.getId(), nullptr);
    state.setProperty ("pedalCapture", pedalNam.getId(), nullptr);
    state.setProperty ("userIR", userIR.getFullPathName(), nullptr);
    state.setProperty ("setupName", userSetupName, nullptr);
    return state.createXml();
}

void VelvetAmpAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = createStateXml())
        copyXmlToBinary (*xml, destData);
}

void VelvetAmpAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
        applyStateXml (*xml);
}

void VelvetAmpAudioProcessor::applyStateXml (const juce::XmlElement& xml)
{
    apvts.replaceState (juce::ValueTree::fromXml (xml));
    currentPreset = juce::jlimit (0, getNumPrograms() - 1, (int) apvts.state.getProperty ("preset", 0));
    userSetupName = apvts.state.getProperty ("setupName", "").toString();
    const juce::String a = apvts.state.getProperty ("ampCapture", "").toString(), p = apvts.state.getProperty ("pedalCapture", "").toString();
    if (auto* c = lib.find (a)) ampNam.load (c->file, c->id, c->name, c->outDb, c->cab);
    if (auto* c = lib.find (p)) pedalNam.load (c->file, c->id, c->name, c->outDb, false);
    const juce::String ir = apvts.state.getProperty ("userIR", "").toString();
    userIR = ir.isNotEmpty() ? juce::File (ir) : juce::File();
    lastCabKey.clear();
}

bool VelvetAmpAudioProcessor::saveUserSetup (const juce::String& name)
{
    const auto clean = name.trim();
    if (clean.isEmpty()) return false;
    const auto previous = userSetupName;
    userSetupName = clean;
    auto xml = createStateXml();
    if (xml == nullptr || ! va::UserSetups::write (va::UserSetups::fileFor (clean), *xml)) { userSetupName = previous; return false; }
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
    return true;
}

bool VelvetAmpAudioProcessor::loadUserSetup (const juce::File& file)
{
    auto xml = va::UserSetups::read (file, apvts.state.getType());
    if (xml == nullptr) return false;
    applyStateXml (*xml);
    userSetupName = file.getFileNameWithoutExtension();   // the file name is the setup's name, even if it was renamed
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
    return true;
}

bool VelvetAmpAudioProcessor::hasStandaloneSetup()
{
    return va::UserSetups::standaloneSettingsOptions().getDefaultFile().existsAsFile();
}

bool VelvetAmpAudioProcessor::importStandaloneSetup()
{
    auto xml = va::UserSetups::readStandaloneLastState (apvts.state.getType());
    if (xml == nullptr) return false;
    applyStateXml (*xml);
    if (userSetupName.isEmpty()) userSetupName = "Standalone";
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
    return true;
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VelvetAmpAudioProcessor(); }
