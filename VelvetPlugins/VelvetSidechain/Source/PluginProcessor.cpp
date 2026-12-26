#include "PluginProcessor.h"
#include "PluginEditor.h"

const juce::StringArray VelvetSidechainAudioProcessor::modeNames    { "Shape", "Spectral" };
const juce::StringArray VelvetSidechainAudioProcessor::triggerNames { "Sync", "MIDI", "Audio" };
const juce::StringArray VelvetSidechainAudioProcessor::rateNames    { "1 Bar", "1/2", "1/4", "1/8", "1/16", "1/4T", "1/8T", "1/4.", "1/8.",
                                                                       "2 Bars", "4 Bars", "1/32", "1/16T", "1/16." };
const juce::StringArray VelvetSidechainAudioProcessor::noteNames    { "All Notes", "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
const juce::StringArray VelvetSidechainAudioProcessor::sourceNames  { "Sidechain", "Input" };
const juce::StringArray VelvetSidechainAudioProcessor::bandNames    { "Full", "3-Band" };

namespace
{
    juce::NormalisableRange<float> logRange (float lo, float hi)
    {
        return { lo, hi,
                 [] (float s, float e, float x) { return s * std::pow (e / s, x); },
                 [] (float s, float e, float v) { return std::log (v / s) / std::log (e / s); },
                 [] (float s, float e, float v) { return juce::jlimit (s, e, v); } };
    }

    juce::String hzText (float hz)
    {
        return hz >= 1000.0f ? juce::String (hz / 1000.0f, 2) + " kHz" : juce::String (juce::roundToInt (hz)) + " Hz";
    }

    struct Preset
    {
        const char* name;
        int curve;
        std::vector<std::pair<const char*, float>> values;
        const char* category = "Genel";
    };

    // Values are in plain (non-normalised) units; choices by index.
    const std::vector<Preset>& factoryPresets()
    {
        static const std::vector<Preset> presets {
            { "Init - Classic 1/4",        0, { { "mode", 0 }, { "trigger", 0 }, { "rate", 2 }, { "depth", 100 }, { "bands", 0 } } },
            { "Kick > Bass (Lows Only)",   1, { { "mode", 0 }, { "trigger", 0 }, { "rate", 2 }, { "depth", 100 }, { "bands", 1 },
                                                { "lowx", 160 }, { "highx", 2500 }, { "lowdepth", 100 }, { "middepth", 25 }, { "highdepth", 0 } } },
            { "EDM Pump",                  5, { { "mode", 0 }, { "trigger", 0 }, { "rate", 2 }, { "depth", 100 }, { "smooth", 1.0f } } },
            { "Pad Breathing",             2, { { "mode", 0 }, { "trigger", 0 }, { "rate", 2 }, { "depth", 60 }, { "smooth", 3.0f } } },
            { "Half-Time Duck",            4, { { "mode", 0 }, { "trigger", 0 }, { "rate", 1 }, { "depth", 90 } } },
            { "Trance Gate 1/16",          9, { { "mode", 0 }, { "trigger", 0 }, { "rate", 2 }, { "depth", 100 }, { "smooth", 1.5f } } },
            { "Bounce 1/8",                8, { { "mode", 0 }, { "trigger", 0 }, { "rate", 2 }, { "depth", 85 } } },
            { "Swing Groove",             10, { { "mode", 0 }, { "trigger", 0 }, { "rate", 1 }, { "depth", 80 } } },
            { "Kick Trigger (Audio)",      0, { { "mode", 0 }, { "trigger", 2 }, { "source", 0 }, { "rate", 2 }, { "thresh", -24 },
                                                { "hold", 80 }, { "sclow", 20 }, { "schigh", 400 } } },
            { "MIDI Trigger",              1, { { "mode", 0 }, { "trigger", 1 }, { "rate", 3 }, { "depth", 100 } } },
            { "Vocal Space (Spectral)",    0, { { "mode", 1 }, { "amount", 55 }, { "range", 9 }, { "specatt", 10 }, { "specrel", 160 },
                                                { "sclow", 150 }, { "schigh", 9000 } } },
            { "Kick Carve (Spectral)",     0, { { "mode", 1 }, { "amount", 85 }, { "range", 15 }, { "specatt", 2 }, { "specrel", 90 },
                                                { "sclow", 20 }, { "schigh", 320 } } },
            { "Snare vs Guitars (Spectral)", 0, { { "mode", 1 }, { "amount", 65 }, { "range", 10 }, { "specatt", 4 }, { "specrel", 120 },
                                                { "sclow", 150 }, { "schigh", 6000 } } },

            // ---- 1.1.0: Trap (appended so saved program numbers stay valid) ----
            // Trap kicks rarely sit on every beat, so these follow the real kick (sidechain) or the piano roll (MIDI).
            // Threshold -12 dB: the detector re-arms 4 dB below it, so 1/16 kick doubles at 140+ BPM still trigger twice.
            { "Trap - 808 Duck (Kick In)",    12, { { "mode", 0 }, { "trigger", 2 }, { "source", 0 }, { "rate", 3 }, { "depth", 100 },
                                                    { "attack", 1.0f }, { "thresh", -12 }, { "hold", 70 }, { "sclow", 20 }, { "schigh", 250 },
                                                    { "bands", 1 }, { "lowx", 120 }, { "highx", 2500 },
                                                    { "lowdepth", 100 }, { "middepth", 60 }, { "highdepth", 0 } }, "Trap" },
            { "Trap - 808 Duck (MIDI)",       12, { { "mode", 0 }, { "trigger", 1 }, { "rate", 3 }, { "depth", 100 }, { "attack", 1.0f },
                                                    { "bands", 1 }, { "lowx", 120 }, { "highx", 2500 },
                                                    { "lowdepth", 100 }, { "middepth", 60 }, { "highdepth", 0 } }, "Trap" },
            { "Trap - Melody Duck (Kick In)",  2, { { "mode", 0 }, { "trigger", 2 }, { "source", 0 }, { "rate", 3 }, { "depth", 45 },
                                                    { "smooth", 1.5f }, { "thresh", -12 }, { "hold", 70 }, { "sclow", 20 }, { "schigh", 250 } }, "Trap" },
            { "Trap - Half-Time Pump",        13, { { "mode", 0 }, { "trigger", 0 }, { "rate", 1 }, { "depth", 70 }, { "smooth", 1.5f } }, "Trap" },
            { "Trap - Triplet Gate 1/8T",      7, { { "mode", 0 }, { "trigger", 0 }, { "rate", 6 }, { "depth", 100 }, { "smooth", 1.5f } }, "Trap" },

            // ---- 1.1.0: House ----
            { "House - Classic Pump 1/4",     13, { { "mode", 0 }, { "trigger", 0 }, { "rate", 2 }, { "depth", 85 }, { "smooth", 1.0f } }, "House" },
            { "House - Bass Off-Beat",        14, { { "mode", 0 }, { "trigger", 0 }, { "rate", 2 }, { "depth", 100 }, { "smooth", 1.0f },
                                                    { "bands", 1 }, { "lowx", 180 }, { "highx", 2500 },
                                                    { "lowdepth", 100 }, { "middepth", 70 }, { "highdepth", 20 } }, "House" },
            { "House - Deep Pad Pump",         5, { { "mode", 0 }, { "trigger", 0 }, { "rate", 2 }, { "depth", 100 }, { "smooth", 2.0f } }, "House" },
            { "House - Mix Bus Pump",         13, { { "mode", 0 }, { "trigger", 0 }, { "rate", 2 }, { "depth", 35 }, { "smooth", 1.5f } }, "House" },
            { "House - Kick In (Audio)",      13, { { "mode", 0 }, { "trigger", 2 }, { "source", 0 }, { "rate", 2 }, { "depth", 90 },
                                                    { "thresh", -24 }, { "hold", 120 }, { "sclow", 20 }, { "schigh", 300 } }, "House" },

            // ---- 2.0 ----
            { "Lo-fi Swing Duck",             2, { { "mode", 0 }, { "trigger", 0 }, { "rate", 3 }, { "depth", 55 }, { "smooth", 2.0f },
                                                   { "swing", 58 } }, "Groove" },
            { "Afro House Swing Pump",       13, { { "mode", 0 }, { "trigger", 0 }, { "rate", 3 }, { "depth", 70 }, { "smooth", 1.5f },
                                                   { "swing", 40 }, { "bands", 1 }, { "lowx", 200 }, { "lowdepth", 100 }, { "middepth", 55 }, { "highdepth", 15 } }, "Groove" },
            { "Drum & Bass Roll 1/8",        12, { { "mode", 0 }, { "trigger", 0 }, { "rate", 3 }, { "depth", 90 }, { "smooth", 1.0f },
                                                   { "bands", 1 }, { "lowx", 150 }, { "lowdepth", 100 }, { "middepth", 40 }, { "highdepth", 0 } }, "Groove" },
            { "Techno Rumble Duck (Kick In)", 12, { { "mode", 0 }, { "trigger", 2 }, { "source", 0 }, { "rate", 2 }, { "depth", 100 },
                                                    { "attack", 1.0f }, { "thresh", -18 }, { "hold", 90 }, { "sclow", 20 }, { "schigh", 200 },
                                                    { "bands", 1 }, { "lowx", 180 }, { "lowdepth", 100 }, { "middepth", 30 }, { "highdepth", 0 } }, "Groove" },
            { "Synthwave Pad Pump",           5, { { "mode", 0 }, { "trigger", 0 }, { "rate", 2 }, { "depth", 75 }, { "smooth", 2.5f } }, "Groove" },
            { "Velocity Duck (MIDI)",         0, { { "mode", 0 }, { "trigger", 1 }, { "rate", 3 }, { "depth", 100 }, { "velsens", 80 }, { "attack", 1.0f } }, "Groove" },
            { "Slow Swell 2 Bars",           14, { { "mode", 0 }, { "trigger", 0 }, { "rate", 9 }, { "depth", 85 }, { "smooth", 3.0f } }, "FX" },
            { "Stutter Gate 1/32",            7, { { "mode", 0 }, { "trigger", 0 }, { "rate", 11 }, { "depth", 100 }, { "smooth", 0.8f } }, "FX" },
            { "Podcast Music Bed (Spectral)", 0, { { "mode", 1 }, { "amount", 80 }, { "range", 14 }, { "specatt", 15 }, { "specrel", 350 },
                                                   { "sclow", 120 }, { "schigh", 7000 }, { "spsens", 6 } }, "Spectral" },
            { "Mix Bus Kick Space (Spectral)", 0, { { "mode", 1 }, { "amount", 50 }, { "range", 6 }, { "specatt", 2 }, { "specrel", 80 },
                                                   { "sclow", 20 }, { "schigh", 250 } }, "Spectral" },
        };
        return presets;
    }
}

VelvetSidechainAudioProcessor::VelvetSidechainAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",     juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output",    juce::AudioChannelSet::stereo(), true)
                          .withInput  ("Sidechain", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, &undo, "PARAMETERS", createLayout())
{
    curvePoints = sc::curvePresets()[0].points;
    publishCurve();
}

juce::AudioProcessorValueTreeState::ParameterLayout VelvetSidechainAudioProcessor::createLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    using Range = juce::NormalisableRange<float>;
    using Attr = juce::AudioParameterFloatAttributes;
    auto pct = Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; });
    auto ms1 = Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " ms"; });
    auto ms0 = Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " ms"; });
    auto hz  = Attr().withStringFromValueFunction ([] (float v, int) { return hzText (v); });

    auto add = [&] (auto p) { params.push_back (std::move (p)); };
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "mode", 1 },    "Mode",    modeNames, 0));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "trigger", 1 }, "Trigger", triggerNames, 0));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "rate", 1 },    "Rate",    rateNames, 2));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "source", 1 },  "Trigger Source", sourceNames, 0));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "bands", 1 },   "Bands",   bandNames, 0));

    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "depth", 1 },  "Depth",  Range (0.0f, 100.0f, 0.1f), 100.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "offset", 1 }, "Offset", Range (-50.0f, 50.0f, 0.1f), 0.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + juce::String (juce::roundToInt (v)) + " %"; })));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "attack", 1 }, "Attack", Range (0.0f, 5.0f, 0.01f), 1.5f, ms1));
    Range smooth (0.0f, 20.0f, 0.01f); smooth.setSkewForCentre (3.0f);
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "smooth", 1 }, "Smooth", smooth, 0.5f, ms1));

    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "thresh", 1 }, "Threshold", Range (-60.0f, 0.0f, 0.1f), -24.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " dB"; })));
    Range hold (10.0f, 500.0f, 1.0f); hold.setSkewForCentre (80.0f);
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "hold", 1 }, "Hold", hold, 60.0f, ms0));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "sclow", 1 }, "SC Low Cut", logRange (20.0f, 2000.0f), 20.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return v <= 20.5f ? juce::String ("Off") : hzText (v); })));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "schigh", 1 }, "SC High Cut", logRange (200.0f, 20000.0f), 20000.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return v >= 19900.0f ? juce::String ("Off") : hzText (v); })));

    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "lowx", 1 },  "Low Crossover",  logRange (40.0f, 1000.0f), 150.0f, hz));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "highx", 1 }, "High Crossover", logRange (1000.0f, 12000.0f), 2500.0f, hz));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "lowdepth", 1 },  "Low Depth",  Range (0.0f, 100.0f, 0.1f), 100.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "middepth", 1 },  "Mid Depth",  Range (0.0f, 100.0f, 0.1f), 100.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "highdepth", 1 }, "High Depth", Range (0.0f, 100.0f, 0.1f), 100.0f, pct));

    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "amount", 1 }, "Amount", Range (0.0f, 100.0f, 0.1f), 60.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "range", 1 },  "Range",  Range (3.0f, 30.0f, 0.1f), 15.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return "-" + juce::String (v, 1) + " dB"; })));
    Range satt (1.0f, 100.0f, 0.1f); satt.setSkewForCentre (10.0f);
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "specatt", 1 }, "Spectral Attack", satt, 8.0f, ms1));
    Range srel (20.0f, 1000.0f, 1.0f); srel.setSkewForCentre (150.0f);
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "specrel", 1 }, "Spectral Release", srel, 140.0f, ms0));

    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "mix", 1 },    "Mix",    Range (0.0f, 100.0f, 0.1f), 100.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "output", 1 }, "Output", Range (-24.0f, 12.0f, 0.1f), 0.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + juce::String (v, 1) + " dB"; })));

    // ---- 2.0 (appended) ----
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "swing", 2 }, "Swing", Range (0.0f, 100.0f, 0.1f), 0.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "nudge", 2 }, "Nudge", Range (-5.0f, 20.0f, 0.01f), 0.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + juce::String (v, 1) + " ms"; })));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "velsens", 2 }, "Velocity", Range (0.0f, 100.0f, 0.1f), 0.0f, pct));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "midinote", 2 }, "MIDI Note", noteNames, 0));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "spsens", 2 }, "Sensitivity", Range (-24.0f, 24.0f, 0.1f), 0.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + juce::String (v, 1) + " dB"; })));
    add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "sclisten", 2 }, "SC Listen", false));

    return { params.begin(), params.end() };
}

float VelvetSidechainAudioProcessor::getParam (const char* id) const
{
    if (auto* v = apvts.getRawParameterValue (id)) return v->load();
    jassertfalse;
    return 0.0f;
}

sc::Params VelvetSidechainAudioProcessor::readParams() const
{
    sc::Params p;
    p.mode       = (int) getParam ("mode");
    p.trigger    = (int) getParam ("trigger");
    p.rate       = (int) getParam ("rate");
    p.source     = (int) getParam ("source");
    p.multiband  = (int) getParam ("bands") == 1;
    p.depth      = getParam ("depth") / 100.0f;
    p.offset     = getParam ("offset") / 100.0f;
    p.attackMs   = getParam ("attack");
    p.smoothMs   = getParam ("smooth");
    p.threshDb   = getParam ("thresh");
    p.holdMs     = getParam ("hold");
    p.scLowHz    = getParam ("sclow");
    p.scHighHz   = getParam ("schigh");
    p.lowXHz     = getParam ("lowx");
    p.highXHz    = getParam ("highx");
    p.bandDepth[0] = getParam ("lowdepth") / 100.0f;
    p.bandDepth[1] = getParam ("middepth") / 100.0f;
    p.bandDepth[2] = getParam ("highdepth") / 100.0f;
    p.specAmount    = getParam ("amount") / 100.0f;
    p.specRangeDb   = getParam ("range");
    p.specAttackMs  = getParam ("specatt");
    p.specReleaseMs = getParam ("specrel");
    p.mix   = getParam ("mix") / 100.0f;
    p.outDb = getParam ("output");
    p.swing       = getParam ("swing") / 200.0f;   // 100 % = the second cycle starts half a cycle late
    p.nudgeMs     = getParam ("nudge");
    p.velSens     = getParam ("velsens") / 100.0f;
    p.specSensDb  = getParam ("spsens");
    p.scListen    = getParam ("sclisten") > 0.5f;
    return p;
}

//==============================================================================
// Curve handling

void VelvetSidechainAudioProcessor::publishCurve()
{
    std::array<float, sc::kTableSize> t {};
    sc::renderCurve (curvePoints, t.data());
    {
        const juce::SpinLock::ScopedLockType sl (tableLock);
        sharedTable = t;
    }
    curveVersion.fetch_add (1);
}

void VelvetSidechainAudioProcessor::setCurvePoints (std::vector<sc::CurvePoint> pts, int presetIndex)
{
    if (pts.size() < 2) return;
    std::sort (pts.begin(), pts.end(), [] (const auto& a, const auto& b) { return a.x < b.x; });
    pts.front().x = 0.0f;
    pts.back().x = 1.0f;
    for (auto& pt : pts) { pt.y = juce::jlimit (0.0f, 1.0f, pt.y); pt.tension = juce::jlimit (-1.0f, 1.0f, pt.tension); }
    if ((int) pts.size() > sc::kMaxPoints) pts.resize ((size_t) sc::kMaxPoints);
    curvePoints = std::move (pts);
    curvePreset = presetIndex;
    publishCurve();
}

void VelvetSidechainAudioProcessor::loadCurvePreset (int index)
{
    const auto& list = sc::curvePresets();
    if (index >= 0 && index < (int) list.size())
        setCurvePoints (list[(size_t) index].points, index);
}

//==============================================================================
int VelvetSidechainAudioProcessor::getNumPrograms() { return (int) factoryPresets().size(); }

juce::String VelvetSidechainAudioProcessor::getProgramCategory (int index) const
{
    const auto& list = factoryPresets();
    return index >= 0 && index < (int) list.size() ? juce::String (list[(size_t) index].category) : juce::String();
}

const juce::String VelvetSidechainAudioProcessor::getProgramName (int index)
{
    const auto& list = factoryPresets();
    return index >= 0 && index < (int) list.size() ? juce::String (list[(size_t) index].name) : juce::String();
}

void VelvetSidechainAudioProcessor::applyPreset (int index)
{
    const auto& list = factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    currentPreset = index;

    // start from defaults so presets are complete snapshots
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            rp->setValueNotifyingHost (rp->getDefaultValue());

    for (const auto& [id, value] : list[(size_t) index].values)
        if (auto* rp = apvts.getParameter (id))
            rp->setValueNotifyingHost (rp->convertTo0to1 (value));

    loadCurvePreset (list[(size_t) index].curve);
    undo.clearUndoHistory();
}

//==============================================================================
bool VelvetSidechainAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    if (layouts.getMainInputChannelSet() != out)
        return false;
    if (layouts.inputBuses.size() > 1)
    {
        const auto& side = layouts.getChannelSet (true, 1);
        if (! side.isDisabled() && side != juce::AudioChannelSet::mono() && side != juce::AudioChannelSet::stereo())
            return false;
    }
    return true;
}

void VelvetSidechainAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    bypassDelay.prepare (2, (int) std::ceil (sampleRate * 0.1) + 8192);   // more than any latency this plugin reports
    currentSampleRate = sampleRate;
    const auto p = readParams();
    engine.prepare (sampleRate, p.mode, p.trigger);
    engine.setParams (p);
    engineCurveVersion = -1;
    reportedMode.store (p.mode);
    reportedTrigger.store (p.trigger == 0 ? 0 : 1);
    setLatencySamples (sc::Engine::latencyFor (p.mode, p.trigger, sampleRate));
    noteOns.reserve ((size_t) juce::jmax (256, samplesPerBlock));
    noteVel.reserve ((size_t) juce::jmax (256, samplesPerBlock));
}

void VelvetSidechainAudioProcessor::handleAsyncUpdate()
{
    setLatencySamples (sc::Engine::latencyFor (reportedMode.load(), reportedTrigger.load(), currentSampleRate));
}

void VelvetSidechainAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    if (numSamples == 0) return;

    auto mainBus = getBusBuffer (buffer, true, 0);
    const int mainCh = juce::jmin (mainBus.getNumChannels(), 2);
    if (mainCh == 0) return;

    int sideCh = 0;
    const float* side[2] { nullptr, nullptr };
    if (getBusCount (true) > 1 && getBus (true, 1)->isEnabled())
    {
        auto sideBus = getBusBuffer (buffer, true, 1);
        sideCh = juce::jmin (sideBus.getNumChannels(), 2);
        for (int c = 0; c < sideCh; ++c) side[c] = sideBus.getReadPointer (c);
    }

    // curve table hand-off (never blocks the audio thread)
    const int v = curveVersion.load();
    if (v != engineCurveVersion)
    {
        const juce::SpinLock::ScopedTryLockType tl (tableLock);
        if (tl.isLocked()) { engine.setCurveTable (sharedTable.data()); engineCurveVersion = v; }
    }

    const auto p = readParams();
    const int trigPath = p.trigger == 0 ? 0 : 1;   // Sync runs without look-ahead
    if (p.mode != engine.getMode() || (p.mode == 0 && trigPath != engine.getTrigger()))
    {
        engine.setMode (p.mode, p.trigger);   // no allocation on the audio thread; fades back in
        reportedMode.store (p.mode);
        reportedTrigger.store (trigPath);
        triggerAsyncUpdate();
    }
    engine.setParams (p);

    sc::BlockInfo info;
    if (auto* ph = getPlayHead())
    {
        if (const auto pos = ph->getPosition())
        {
            info.playing = pos->getIsPlaying();
            if (const auto bpm = pos->getBpm()) info.bpm = *bpm;
            if (const auto ppq = pos->getPpqPosition()) info.ppq = *ppq; else info.playing = false;
        }
    }

    noteOns.clear();
    noteVel.clear();
    const int noteFilter = (int) getParam ("midinote");   // 0 = all, 1..12 = only that note name (C = 1)
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (m.isNoteOn() && (noteFilter == 0 || m.getNoteNumber() % 12 == noteFilter - 1)
            && noteOns.size() < noteOns.capacity())
        {
            noteOns.push_back (juce::jlimit (0, numSamples - 1, meta.samplePosition));
            noteVel.push_back (m.getFloatVelocity());
        }
    }

    float* mainPtr[2] { mainBus.getWritePointer (0), mainCh > 1 ? mainBus.getWritePointer (1) : nullptr };
    engine.process (mainPtr, mainCh, side, sideCh, numSamples, info, noteOns.data(), (int) noteOns.size(), noteVel.data());

    // clear any extra output channels
    for (int ch = mainCh; ch < getTotalNumOutputChannels(); ++ch)
        if (ch < buffer.getNumChannels()) buffer.clear (ch, 0, numSamples);
}

juce::AudioProcessorEditor* VelvetSidechainAudioProcessor::createEditor()
{
    return new VelvetSidechainAudioProcessorEditor (*this);
}

void VelvetSidechainAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("stateVersion", 2, nullptr);
    state.setProperty ("uiScale", (double) editorScale.load(), nullptr);
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    auto* curve = xml->createNewChildElement ("Curve");
    curve->setAttribute ("preset", curvePreset);
    curve->setAttribute ("program", currentPreset);
    for (const auto& pt : curvePoints)
    {
        auto* e = curve->createNewChildElement ("P");
        e->setAttribute ("x", pt.x); e->setAttribute ("y", pt.y); e->setAttribute ("t", pt.tension);
    }
    copyXmlToBinary (*xml, destData);
}

void VelvetSidechainAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;

    if (auto* curve = xml->getChildByName ("Curve"))
    {
        std::vector<sc::CurvePoint> pts;
        for (auto* e : curve->getChildIterator())
            pts.push_back ({ (float) e->getDoubleAttribute ("x"), (float) e->getDoubleAttribute ("y"), (float) e->getDoubleAttribute ("t") });
        currentPreset = curve->getIntAttribute ("program", 0);
        if (pts.size() >= 2) setCurvePoints (pts, curve->getIntAttribute ("preset", -1));
        xml->removeChildElement (curve, true);
    }
    (void) apvts.copyState();   // flush pending parameter writes into the tree before replacing it
    apvts.replaceState (juce::ValueTree::fromXml (*xml));

    // JUCE skips the host notification when a restored value equals the old one after snapping: set each one again
    for (auto* param : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (param))
        {
            const float v = rp->convertFrom0to1 (rp->getValue());
            rp->setValueNotifyingHost (rp->convertTo0to1 (rp->getNormalisableRange().snapToLegalValue (v)));
        }
    editorScale.store ((float) (double) apvts.state.getProperty ("uiScale", 0.0));
    undo.clearUndoHistory();
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VelvetSidechainAudioProcessor();
}
