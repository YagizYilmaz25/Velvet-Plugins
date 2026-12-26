#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Common.h"

using velvet::logRange;
using velvet::hzText;

const juce::StringArray VelvetLayerAudioProcessor::intervalNames  { "5th Up", "4th Up", "4th Down", "12th Up" };
const juce::StringArray VelvetLayerAudioProcessor::bloomModeNames { "Flow", "Freeze" };
const juce::StringArray VelvetLayerAudioProcessor::spaceNames  { "Hall", "Plate", "Room", "Shimmer" };
const juce::StringArray VelvetLayerAudioProcessor::panNames    { "1/16", "1/8", "1/4", "1/2", "1 Bar", "2 Bars" };
const juce::StringArray VelvetLayerAudioProcessor::capBarNames { "1 Bar", "2 Bars", "4 Bars", "8 Bars" };
const juce::StringArray VelvetLayerAudioProcessor::capSrcNames { "Layer", "Full Mix" };
const juce::StringArray VelvetLayerAudioProcessor::moduleNames { "Harmony", "Bloom", "Space", "Texture", "Motion" };
const juce::StringArray VelvetLayerAudioProcessor::qualityNames     { "Low Latency", "Normal", "Pad" };
const juce::StringArray VelvetLayerAudioProcessor::formantModeNames { "Off", "Up Layers", "All Layers" };
const juce::StringArray VelvetLayerAudioProcessor::subToneNames     { "Soft", "2 kHz", "3.5 kHz", "5 kHz", "Open" };
const juce::StringArray VelvetLayerAudioProcessor::doubleModeNames  { "Spectral", "Natural" };

namespace
{
    // parameter ids of each module (used by roll + locks)
    const std::array<std::vector<const char*>, 5>& moduleParams()
    {
        static const std::array<std::vector<const char*>, 5> m { {
            { "sub", "up", "air", "inter", "interval", "double", "detune" },
            { "bloom", "bloomsize", "follow", "bloommode" },
            { "spacemode", "decay", "spaceamt" },
            { "wobble", "lofi", "lowcut", "highcut", "wowrate", "flutrate" },
            { "panrate", "pandepth", "width" } } };
        return m;
    }

    // Factory programs. Indices 0-11 are the v2 programs (same order, so old projects keep their program number).
    // Section index per program: see presetSections(). Levels are matched by the "output" trim (vhost RMS, +-1 dB).
    struct Program { int section; velvet::FactoryPreset preset; };
    const std::vector<Program>& programs()
    {
        static const std::vector<Program> p {
            // ---- v2 programs (0-11) ----
            { 0, { "Init - Octave Layer",   {} } },
            { 0, { "Sub Foundation",        { { "sub", 70 }, { "up", 0 }, { "double", 20 }, { "bloom", 25 }, { "spaceamt", 25 }, { "lowcut", 20 }, { "subtone", 1 } } } },
            { 0, { "Octave Stack",          { { "sub", 45 }, { "up", 65 }, { "air", 15 }, { "double", 30 }, { "lowcut", 20 }, { "output", -1.0f } } } },
            { 4, { "Glass Halo",            { { "up", 50 }, { "air", 45 }, { "bloom", 50 }, { "spacemode", 3 }, { "decay", 9 }, { "spaceamt", 55 }, { "lowcut", 300 } } } },
            { 6, { "Power Fifth",           { { "up", 40 }, { "inter", 55 }, { "interval", 0 }, { "double", 25 }, { "bloom", 35 }, { "output", -1.0f } } } },
            { 1, { "Wide Double",           { { "up", 0 }, { "double", 80 }, { "detune", 12 }, { "bloom", 15 }, { "spaceamt", 20 }, { "width", 140 }, { "output", -1.5f } } } },
            { 4, { "Bloom Pad",             { { "up", 35 }, { "bloom", 85 }, { "bloomsize", 6 }, { "follow", 70 }, { "spaceamt", 50 }, { "decay", 7 }, { "output", -1.0f } } } },
            { 4, { "Frozen Choir",          { { "up", 40 }, { "inter", 30 }, { "interval", 3 }, { "bloom", 90 }, { "bloommode", 1 }, { "spaceamt", 55 } } } },
            { 5, { "Lo-Fi Keys Layer",      { { "up", 50 }, { "double", 30 }, { "bloom", 40 }, { "lofi", 45 }, { "wobble", 40 }, { "highcut", 5000 }, { "spacemode", 2 }, { "output", -3.5f } } } },
            { 2, { "Dark Under",            { { "sub", 60 }, { "up", 0 }, { "inter", 35 }, { "interval", 2 }, { "bloom", 45 }, { "highcut", 3500 }, { "lowcut", 20 }, { "subtone", 1 } } } },
            { 4, { "Shimmer Rise",          { { "up", 55 }, { "air", 35 }, { "bloom", 60 }, { "spacemode", 3 }, { "decay", 14 }, { "spaceamt", 70 }, { "width", 160 }, { "output", -1.0f } } } },
            { 5, { "Tape Ghost",            { { "up", 45 }, { "bloom", 50 }, { "wobble", 60 }, { "lofi", 15 }, { "highcut", 6500 }, { "spaceamt", 40 } } } },
            // ---- v3 programs ----
            { 1, { "Pop Vocal Octave Halo", { { "up", 45 }, { "air", 12 }, { "double", 30 }, { "attack", 45 }, { "bloom", 25 }, { "spacemode", 1 }, { "decay", 2.5f },
                                              { "spaceamt", 25 }, { "lowcut", 160 }, { "highcut", 14000 }, { "pandepth", 0 } } } },
            { 1, { "Pop Lead Wide Double",  { { "up", 0 }, { "double", 75 }, { "detune", 9 }, { "dbltime", 16 }, { "bloom", 10 }, { "spacemode", 2 }, { "decay", 1.6f },
                                              { "spaceamt", 18 }, { "width", 140 }, { "pandepth", 0 }, { "output", -1.5f } } } },
            { 1, { "R&B Fifths Soft",       { { "up", 25 }, { "inter", 45 }, { "interval", 0 }, { "double", 25 }, { "bloom", 40 }, { "bloomsize", 4 }, { "decay", 4 },
                                              { "spaceamt", 35 }, { "highcut", 8000 }, { "wobble", 15 } } } },
            { 1, { "R&B Night Choir",       { { "up", 35 }, { "inter", 30 }, { "interval", 3 }, { "fmtmode", 2 }, { "bloom", 60 }, { "bloomsize", 5 }, { "decay", 6 },
                                              { "spaceamt", 40 }, { "highcut", 9000 } } } },
            { 2, { "Trap Bell Octaves",     { { "up", 55 }, { "air", 30 }, { "double", 0 }, { "attack", 60 }, { "bloom", 20 }, { "spacemode", 1 }, { "decay", 2 },
                                              { "spaceamt", 25 }, { "lowcut", 300 }, { "panrate", 1 }, { "pandepth", 25 } } } },
            { 2, { "Trap Dark Sub Melody",  { { "sub", 55 }, { "subtone", 1 }, { "up", 20 }, { "double", 15 }, { "bloom", 30 }, { "highcut", 6000 }, { "lowcut", 20 },
                                              { "spacemode", 2 }, { "decay", 2 }, { "spaceamt", 25 } } } },
            { 2, { "Drill Low Fourth",      { { "sub", 45 }, { "subtone", 2 }, { "up", 0 }, { "inter", 30 }, { "interval", 2 }, { "attack", 50 }, { "double", 15 },
                                              { "spacemode", 1 }, { "decay", 1.8f }, { "spaceamt", 20 }, { "lowcut", 20 } } } },
            { 3, { "Synthwave Lead Double", { { "up", 40 }, { "double", 60 }, { "detune", 12 }, { "dbltime", 22 }, { "bloom", 25 }, { "decay", 3 }, { "spaceamt", 35 },
                                              { "wobble", 20 }, { "width", 150 }, { "output", -1.0f } } } },
            { 3, { "Synthwave Octave Echo", { { "up", 60 }, { "octdelay", 27 }, { "double", 30 }, { "bloom", 20 }, { "spacemode", 1 }, { "decay", 3.5f }, { "spaceamt", 30 },
                                              { "panrate", 2 }, { "pandepth", 30 }, { "output", 0.5f } } } },
            { 3, { "House Organ Stack",     { { "sub", 30 }, { "up", 45 }, { "inter", 40 }, { "interval", 3 }, { "attack", 50 }, { "bloom", 15 }, { "spacemode", 2 },
                                              { "decay", 1.2f }, { "spaceamt", 20 }, { "lowcut", 150 }, { "output", -0.5f } } } },
            { 4, { "Cinematic Bloom Wide",  { { "sub", 30 }, { "up", 40 }, { "bloom", 80 }, { "bloomsize", 7 }, { "follow", 70 }, { "decay", 10 }, { "spaceamt", 55 },
                                              { "width", 170 }, { "quality", 2 }, { "pandepth", 10 }, { "output", -1.5f } } } },
            { 4, { "Ambient Shimmer Wash",  { { "up", 50 }, { "air", 40 }, { "bloom", 85 }, { "bloomsize", 8 }, { "spacemode", 3 }, { "decay", 14 }, { "spaceamt", 70 },
                                              { "width", 170 }, { "quality", 2 }, { "panrate", 5 }, { "pandepth", 30 }, { "output", -1.0f } } } },
            { 4, { "Cinematic Low Drone",   { { "sub", 50 }, { "subtone", 1 }, { "up", 20 }, { "bloom", 85 }, { "bloomsize", 9 }, { "decay", 12 }, { "spaceamt", 50 },
                                              { "highcut", 5000 }, { "lowcut", 20 }, { "quality", 2 }, { "output", -1.5f } } } },
            { 5, { "Lo-Fi Keys Wobble",     { { "up", 40 }, { "double", 30 }, { "bloom", 35 }, { "lofi", 30 }, { "wobble", 45 }, { "wowrate", 0.8f }, { "flutrate", 7 },
                                              { "highcut", 5500 }, { "spacemode", 2 }, { "decay", 1.8f }, { "spaceamt", 30 }, { "output", -1.5f } } } },
            { 5, { "Lo-Fi Tape Choir",      { { "up", 35 }, { "inter", 30 }, { "interval", 0 }, { "bloom", 55 }, { "wobble", 35 }, { "wowrate", 0.5f }, { "lofi", 15 },
                                              { "highcut", 6000 }, { "spaceamt", 35 } } } },
            { 6, { "Indie Guitar Octaver",  { { "up", 55 }, { "octdelay", 27 }, { "double", 25 }, { "detune", 5 }, { "attack", 50 }, { "bloom", 0 }, { "spacemode", 2 },
                                              { "decay", 1.5f }, { "spaceamt", 20 }, { "lowcut", 150 }, { "pandepth", 0 }, { "output", 1.0f } } } },
            { 6, { "Rock Lead Fifth Stack", { { "up", 30 }, { "inter", 45 }, { "interval", 0 }, { "double", 35 }, { "attack", 50 }, { "bloom", 10 }, { "spacemode", 1 },
                                              { "decay", 2 }, { "spaceamt", 20 }, { "pandepth", 0 }, { "output", 0.5f } } } },
            { 6, { "Acoustic Wide Double",  { { "up", 0 }, { "double", 70 }, { "detune", 7 }, { "dbltime", 20 }, { "bloom", 0 }, { "spacemode", 2 }, { "decay", 1.4f },
                                              { "spaceamt", 15 }, { "width", 130 }, { "pandepth", 0 } } } },
            { 7, { "Anadolu Saz Double",    { { "up", 35 }, { "double", 55 }, { "detune", 6 }, { "dbltime", 14 }, { "attack", 60 }, { "bloom", 10 }, { "spacemode", 2 },
                                              { "decay", 1.5f }, { "spaceamt", 22 }, { "lowcut", 180 }, { "pandepth", 0 } } } },
            { 7, { "Anadolu Ney Halo",      { { "up", 30 }, { "inter", 25 }, { "interval", 1 }, { "bloom", 45 }, { "decay", 5 }, { "spaceamt", 40 }, { "wobble", 10 },
                                              { "highcut", 10000 }, { "output", 0.5f } } } },
            { 8, { "Live Octave Low Latency", { { "quality", 0 }, { "up", 60 }, { "double", 20 }, { "attack", 40 }, { "bloom", 0 }, { "spaceamt", 20 }, { "pandepth", 0 }, { "output", 1.0f } } } },
        };
        return p;
    }
}

VelvetLayerAudioProcessor::VelvetLayerAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createLayout())
{
    setLatencySamples (ly::latencyFor (1, 48000.0));
    startTimerHz (10);
}

void VelvetLayerAudioProcessor::timerCallback()
{
    const int lat = pendingLatency.exchange (-1);
    if (lat >= 0 && lat != getLatencySamples()) setLatencySamples (lat);
}

juce::StringArray VelvetLayerAudioProcessor::presetSections()
{
    return { "BASICS", "POP & R&B", "HIP-HOP & TRAP", "ELECTRONIC & SYNTHWAVE", "CINEMATIC & AMBIENT", "LO-FI", "ROCK & ACOUSTIC", "ANADOLU", "LIVE" };
}

int VelvetLayerAudioProcessor::getPresetSection (int program) const
{
    return program >= 0 && program < (int) programs().size() ? programs()[(size_t) program].section : 0;
}

juce::AudioProcessorValueTreeState::ParameterLayout VelvetLayerAudioProcessor::createLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    using Range = juce::NormalisableRange<float>;
    using Attr = juce::AudioParameterFloatAttributes;
    auto pct = Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; });
    auto ms  = Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " ms"; });
    auto add = [&] (auto p) { params.push_back (std::move (p)); };
    auto onOff = [&] (const char* id, const char* name) { add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, true)); };

    onOff ("harmon", "Harmony On");
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "sub", 2 }, "Sub -1 Oct", Range (0.0f, 100.0f, 0.1f), 0.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "up", 2 }, "Octave +1", Range (0.0f, 100.0f, 0.1f), 60.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "air", 2 }, "Air +2 Oct", Range (0.0f, 100.0f, 0.1f), 0.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "inter", 2 }, "Interval Level", Range (0.0f, 100.0f, 0.1f), 0.0f, pct));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "interval", 2 }, "Interval", intervalNames, 0));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "double", 2 }, "Double", Range (0.0f, 100.0f, 0.1f), 35.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "detune", 2 }, "Double Detune", Range (2.0f, 25.0f, 0.1f), 9.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " ct"; })));
    onOff ("bloomon", "Bloom On");
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "bloom", 2 }, "Bloom", Range (0.0f, 100.0f, 0.1f), 45.0f, pct));
    Range bsz (0.3f, 12.0f, 0.01f); bsz.setSkewForCentre (3.0f);
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "bloomsize", 2 }, "Bloom Length", bsz, 3.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " s"; })));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "follow", 2 }, "Follow", Range (0.0f, 100.0f, 0.1f), 60.0f, pct));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "bloommode", 2 }, "Bloom Mode", bloomModeNames, 0));
    onOff ("spaceon", "Space On");
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "spacemode", 1 }, "Space Mode", spaceNames, 0));
    Range dec (0.5f, 20.0f, 0.01f); dec.setSkewForCentre (5.0f);
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "decay", 1 }, "Decay", dec, 5.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " s"; })));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "spaceamt", 1 }, "Space Amount", Range (0.0f, 100.0f, 0.1f), 40.0f, pct));

    onOff ("textureon", "Texture On");
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "wobble", 1 }, "Wobble", Range (0.0f, 100.0f, 0.1f), 10.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "lofi", 1 }, "Lo-Fi", Range (0.0f, 100.0f, 0.1f), 0.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "lowcut", 1 }, "Low Cut", logRange (20.0f, 2000.0f), 120.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return v <= 20.5f ? juce::String ("Off") : hzText (v); })));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "highcut", 1 }, "High Cut", logRange (1000.0f, 20000.0f), 12000.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return v >= 19900.0f ? juce::String ("Off") : hzText (v); })));

    onOff ("motionon", "Motion On");
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "panrate", 1 }, "Pan Rate", panNames, 3));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "pandepth", 1 }, "Pan Depth", Range (0.0f, 100.0f, 0.1f), 15.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "width", 1 }, "Width", Range (0.0f, 200.0f, 0.1f), 115.0f, pct));

    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "layer", 1 }, "Layer Level", Range (-36.0f, 12.0f, 0.1f), 0.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + juce::String (v, 1) + " dB"; })));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "dry", 1 }, "Dry", Range (0.0f, 100.0f, 0.1f), 100.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "output", 1 }, "Output", Range (-24.0f, 12.0f, 0.1f), 0.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + juce::String (v, 1) + " dB"; })));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "capbars", 1 }, "Capture Length", capBarNames, 2));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "capsrc", 1 }, "Capture Source", capSrcNames, 0));

    // ---- v3 (appended; states saved by v2 get the v2 behaviour for these, see applyLegacyDefaults) ----
    auto st = Attr().withStringFromValueFunction ([] (float v, int) { return (v > 0.05f ? "+" : "") + juce::String (v, 1) + " st"; });
    auto ms1 = Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " ms"; });
    auto hz2 = Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 2) + " Hz"; });
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "quality", 3 }, "Quality", qualityNames, 1));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "fmtmode", 3 }, "Formant Keep", formantModeNames, 1));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "formant", 3 }, "Formant Shift", Range (-12.0f, 12.0f, 0.1f), 0.0f, st));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "attack", 3 }, "Attack Keep", Range (0.0f, 100.0f, 0.1f), 35.0f, pct));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "subtone", 3 }, "Sub Tone", subToneNames, 0));
    add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "monobass", 3 }, "Mono Bass", true));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "dblmode", 3 }, "Double Mode", doubleModeNames, 1));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "dbltime", 3 }, "Double Delay", Range (10.0f, 30.0f, 0.1f), 18.0f, ms1));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "octdelay", 3 }, "Octave Pre-Delay", Range (0.0f, 30.0f, 0.1f), 0.0f, ms1));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "wowrate", 3 }, "Wow Rate", logRange (0.3f, 3.0f), 0.6f, hz2));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "flutrate", 3 }, "Flutter Rate", logRange (5.0f, 15.0f), 5.82f, hz2));
    return { params.begin(), params.end() };
}

float VelvetLayerAudioProcessor::getParam (const char* id) const
{
    if (auto* v = apvts.getRawParameterValue (id)) return v->load();
    jassertfalse;
    return 0.0f;
}

ly::Params VelvetLayerAudioProcessor::readParams() const
{
    ly::Params p;
    p.harmOn = getParam ("harmon") > 0.5f; p.sub = getParam ("sub") / 100.0f; p.up = getParam ("up") / 100.0f; p.air = getParam ("air") / 100.0f;
    p.inter = getParam ("inter") / 100.0f; p.interval = (int) getParam ("interval"); p.dbl = getParam ("double") / 100.0f; p.detuneCents = getParam ("detune");
    p.bloomOn = getParam ("bloomon") > 0.5f; p.bloom = getParam ("bloom") / 100.0f; p.bloomSec = getParam ("bloomsize");
    p.follow = getParam ("follow") / 100.0f; p.freeze = (int) getParam ("bloommode") == 1;
    p.spaceOn = getParam ("spaceon") > 0.5f; p.spaceMode = (int) getParam ("spacemode"); p.decay = getParam ("decay"); p.spaceAmt = getParam ("spaceamt") / 100.0f;
    p.textureOn = getParam ("textureon") > 0.5f; p.wobble = getParam ("wobble") / 100.0f; p.lofi = getParam ("lofi") / 100.0f;
    p.lowCutHz = getParam ("lowcut"); p.highCutHz = getParam ("highcut");
    p.motionOn = getParam ("motionon") > 0.5f; p.panRate = (int) getParam ("panrate"); p.panDepth = getParam ("pandepth") / 100.0f; p.width = getParam ("width") / 100.0f;
    p.layerDb = getParam ("layer"); p.dry = getParam ("dry") / 100.0f; p.outDb = getParam ("output");
    p.quality = (int) getParam ("quality"); p.formantMode = (int) getParam ("fmtmode"); p.formantSt = getParam ("formant");
    p.attackKeep = getParam ("attack") / 100.0f; p.subTone = (int) getParam ("subtone"); p.monoBass = getParam ("monobass") > 0.5f;
    p.doubleMode = (int) getParam ("dblmode"); p.doubleMs = getParam ("dbltime"); p.octDelayMs = getParam ("octdelay");
    p.wowHz = getParam ("wowrate"); p.flutterHz = getParam ("flutrate");
    return p;
}

//==============================================================================
VelvetLayerAudioProcessor::Snapshot VelvetLayerAudioProcessor::snapshot() const
{
    Snapshot s;
    for (const auto& list : moduleParams())
        for (auto* id : list) s.push_back ({ id, getParam (id) });
    return s;
}

void VelvetLayerAudioProcessor::setPlain (const juce::String& id, float v)
{
    if (auto* p = apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (v));
        p->endChangeGesture();
    }
}

// "Smart" roll: musical ranges, biased by the input's brightness (bright input -> lower,
// darker layers; dull input -> higher, airier layers). Locked modules are left alone.
void VelvetLayerAudioProcessor::roll()
{
    undoStack.push_back (snapshot());
    if (undoStack.size() > 32) undoStack.erase (undoStack.begin());
    ++rollCount;
    auto& r = random;
    const float bright = engine.uiBrightness.load();
    auto between = [&] (float a, float b) { return a + (b - a) * r.nextFloat(); };
    auto pick = [&] (std::initializer_list<float> weights)
    {
        float total = 0; for (float w : weights) total += w;
        float x = r.nextFloat() * total; int i = 0;
        for (float w : weights) { if ((x -= w) <= 0.0f) return i; ++i; }
        return i - 1;
    };

    if (! locks[0])
    {
        // tasteful recipes (all consonant); bright input leans lower, dull input leans higher
        struct Recipe { float sub, up, air, inter; int interval; };
        static const Recipe dark[] = { { 0.65f, 0.0f, 0.0f, 0.0f, 0 }, { 0.5f, 0.35f, 0.0f, 0.0f, 0 }, { 0.55f, 0.0f, 0.0f, 0.35f, 2 }, { 0.0f, 0.45f, 0.0f, 0.4f, 0 } };
        static const Recipe airy[] = { { 0.0f, 0.6f, 0.0f, 0.0f, 0 }, { 0.0f, 0.55f, 0.35f, 0.0f, 0 }, { 0.3f, 0.6f, 0.15f, 0.0f, 0 }, { 0.0f, 0.4f, 0.0f, 0.35f, 3 }, { 0.0f, 0.45f, 0.0f, 0.45f, 1 } };
        const Recipe& rc = bright > 0.55f ? dark[(size_t) r.nextInt (4)] : airy[(size_t) r.nextInt (5)];
        auto vary = [&] (float v) { return v <= 0.0f ? 0.0f : juce::jlimit (0.0f, 100.0f, 100.0f * v * between (0.85f, 1.15f)); };
        setPlain ("sub", vary (rc.sub)); setPlain ("up", vary (rc.up)); setPlain ("air", vary (rc.air));
        setPlain ("inter", vary (rc.inter)); setPlain ("interval", (float) rc.interval);
        setPlain ("double", r.nextFloat() < 0.25f ? 0.0f : between (15.0f, 55.0f));
        setPlain ("detune", between (5.0f, 14.0f));
    }
    if (! locks[1])
    {
        setPlain ("bloom", between (20.0f, 80.0f));
        setPlain ("bloomsize", std::exp (between (std::log (1.2f), std::log (8.0f))));
        setPlain ("follow", between (40.0f, 85.0f));
        setPlain ("bloommode", r.nextFloat() < 0.12f ? 1.0f : 0.0f);
    }
    if (! locks[2])
    {
        setPlain ("spacemode", (float) (bright > 0.55f ? pick ({ 3, 1, 2, 2 }) : pick ({ 2, 2, 1, 4 })));
        setPlain ("decay", std::exp (between (std::log (2.0f), std::log (12.0f))));
        setPlain ("spaceamt", between (25.0f, 70.0f));
    }
    if (! locks[3])
    {
        setPlain ("wobble", between (0.0f, 60.0f));
        setPlain ("lofi", r.nextFloat() < 0.3f ? between (15.0f, 55.0f) : 0.0f);
        setPlain ("lowcut", std::exp (between (std::log (150.0f), std::log (600.0f))));
        setPlain ("highcut", std::exp (between (std::log (bright > 0.55f ? 2500.0f : 4500.0f), std::log (bright > 0.55f ? 7000.0f : 13000.0f))));
    }
    if (! locks[4])
    {
        setPlain ("panrate", (float) pick ({ 1, 2, 3, 3, 2, 1 }));
        setPlain ("pandepth", between (0.0f, 70.0f));
        setPlain ("width", between (90.0f, 150.0f));
    }
}

bool VelvetLayerAudioProcessor::undo()
{
    if (undoStack.empty()) return false;
    for (const auto& [id, v] : undoStack.back()) setPlain (id, v);
    undoStack.pop_back();
    return true;
}

juce::File VelvetLayerAudioProcessor::capture()
{
    static const int bars[4] = { 1, 2, 4, 8 };
    const int nb = bars[juce::jlimit (0, 3, (int) getParam ("capbars"))];
    const bool full = (int) getParam ("capsrc") == 1;
    auto& e = engine;
    const int64_t written = e.capWritten.load (std::memory_order_acquire);
    int64_t want = (int64_t) (nb * 4.0 * 60.0 / juce::jlimit (20.0, 999.0, bpm.load()) * sampleRate);
    want = juce::jmin (want, (int64_t) e.capLen - (int64_t) sampleRate, written);
    if (want < 64) return {};

    juce::AudioBuffer<float> out (2, (int) want);
    for (int c = 0; c < 2; ++c)
    {
        const auto& ring = full ? e.capFull[c] : e.capWet[c];
        float* d = out.getWritePointer (c);
        for (int64_t i = 0; i < want; ++i) d[i] = ring[(size_t) ((written - want + i) % e.capLen)];
    }
    // 5 ms fades so the clip drops in click-free
    const int f = juce::jmin ((int) want / 4, (int) (0.005 * sampleRate));
    out.applyGainRamp (0, f, 0.0f, 1.0f);
    out.applyGainRamp ((int) want - f, f, 1.0f, 0.0f);

    auto dir = juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("Velvet Layer Captures");
    dir.createDirectory();
    auto file = dir.getChildFile ("Layer " + juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H-%M-%S") + (full ? " full" : "") + ".wav");
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> os (file.createOutputStream());
    if (os == nullptr) return {};
    std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (os.get(), sampleRate, 2, 24, {}, 0));
    if (writer == nullptr) return {};
    os.release();
    writer->writeFromAudioSampleBuffer (out, 0, out.getNumSamples());
    return file;
}

//==============================================================================
int VelvetLayerAudioProcessor::getNumPrograms() { return (int) programs().size(); }
const juce::String VelvetLayerAudioProcessor::getProgramName (int i)
{
    return i >= 0 && i < (int) programs().size() ? juce::String (programs()[(size_t) i].preset.name) : juce::String();
}
void VelvetLayerAudioProcessor::setCurrentProgram (int i)
{
    if (i < 0 || i >= (int) programs().size()) return;
    currentPreset = i;
    velvet::applyFactoryPreset (*this, apvts, programs()[(size_t) i].preset);
}

bool VelvetLayerAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono()) return false;
    const auto& in = layouts.getMainInputChannelSet();
    return in == out || (in == juce::AudioChannelSet::mono() && out == juce::AudioChannelSet::stereo());
}

void VelvetLayerAudioProcessor::prepareToPlay (double sr, int)
{
    sampleRate = sr;
    const auto p = readParams();
    engine.prepare (sr, p.quality);
    engine.setParams (p);
    prepared = true;
    pendingLatency.store (-1);
    updateLatency();   // layers are time-aligned with the (delayed) dry signal
}

void VelvetLayerAudioProcessor::updateLatency()
{
    const int lat = prepared ? engine.getLatency() : ly::latencyFor ((int) getParam ("quality"), sampleRate);
    if (lat != getLatencySamples()) setLatencySamples (lat);
}

void VelvetLayerAudioProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    // host bypass: the input delayed by the reported latency (no jump in time when bypass toggles)
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() == 0) return;
    if (getTotalNumInputChannels() == 1 && buffer.getNumChannels() > 1) buffer.copyFrom (1, 0, buffer, 0, 0, n);
    engine.processBypassed (buffer.getWritePointer (0), buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr, n);
}

void VelvetLayerAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() == 0) return;
    if (getTotalNumInputChannels() == 1 && buffer.getNumChannels() > 1) buffer.copyFrom (1, 0, buffer, 0, 0, n);

    ly::BlockInfo info;
    if (auto* ph = getPlayHead())
        if (const auto pos = ph->getPosition())
        {
            info.playing = pos->getIsPlaying();
            if (const auto b = pos->getBpm()) info.bpm = *b;
            if (const auto q = pos->getPpqPosition()) info.ppq = *q; else info.playing = false;
        }
    bpm.store (info.bpm);
    engine.setParams (readParams());
    engine.process (buffer.getWritePointer (0), buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr, n, info);
    if (engine.takeLatencyChange()) pendingLatency.store (engine.getLatency());   // QUALITY changed the STFT size: reported by timerCallback
}

juce::AudioProcessorEditor* VelvetLayerAudioProcessor::createEditor() { return new VelvetLayerAudioProcessorEditor (*this); }

void VelvetLayerAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    xml->setAttribute ("program", currentPreset);
    juce::String l; for (bool b : locks) l << (b ? "1" : "0");
    xml->setAttribute ("locks", l);
    xml->setAttribute ("stateVersion", 3);
    if (editorScale > 0.0f) xml->setAttribute ("editorScale", (double) editorScale);
    copyXmlToBinary (*xml, destData);
}

// A state saved before v3 has none of the v3 parameters: give those the v2 behaviour so old projects sound the same
// (formants not corrected, no attack ducking, spectral double, layers not mono-summed in the bass).
void VelvetLayerAudioProcessor::applyLegacyDefaults (const juce::XmlElement& xml)
{
    static const std::pair<const char*, float> legacy[] = {
        { "quality", 1.0f }, { "fmtmode", 0.0f }, { "formant", 0.0f }, { "attack", 0.0f }, { "subtone", 0.0f }, { "monobass", 0.0f },
        { "dblmode", 0.0f }, { "dbltime", 18.0f }, { "octdelay", 0.0f }, { "wowrate", 0.6f }, { "flutrate", 5.82f } };
    for (const auto& [id, value] : legacy)
    {
        bool found = false;
        for (auto* child : xml.getChildIterator())
            if (child->getStringAttribute ("id") == id) { found = true; break; }
        if (! found)
            if (auto* p = apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (value));
    }
}

void VelvetLayerAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    currentPreset = juce::jlimit (0, getNumPrograms() - 1, xml->getIntAttribute ("program", 0));
    const auto l = xml->getStringAttribute ("locks");
    for (int i = 0; i < 5 && i < l.length(); ++i) locks[(size_t) i] = l[i] == '1';
    editorScale = (float) xml->getDoubleAttribute ("editorScale", editorScale);
    apvts.replaceState (juce::ValueTree::fromXml (*xml));
    applyLegacyDefaults (*xml);
    updateLatency();
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VelvetLayerAudioProcessor(); }
