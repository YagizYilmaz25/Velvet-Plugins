#include "PluginProcessor.h"
#include "PluginEditor.h"

// Choice lists only grow at the end (saved projects store the index)
const juce::StringArray VelvetCompAudioProcessor::modeNames    { "Bus", "FET", "Opto", "Clean", "Vari-Mu", "Master" };
const juce::StringArray VelvetCompAudioProcessor::hqNames      { "Off", "2x", "4x" };
const juce::StringArray VelvetCompAudioProcessor::channelNames { "Stereo", "Mid", "Side", "Mid/Side" };

namespace
{
    struct Preset
    {
        const char* group;
        const char* name;
        std::vector<std::pair<const char*, float>> values;
    };

    // Values not listed fall back to the parameter's default.
    // MAKEUP values were measured so the preset comes out at about the input level on typical material.
    // The first 21 keep their place (projects store the program number); new ones are appended.
    const std::vector<Preset>& factoryPresets()
    {
        static const std::vector<Preset> p = {
            { "", "Init", {} },

            // ---- Drums ----
            { "DRUMS", "Drum Bus Glue",      { { "mode", 0 }, { "threshold", -20 }, { "ratio", 4 }, { "attack", 10 }, { "release", 100 }, { "autorel", 1 },
                                               { "knee", 4 }, { "schpf", 60 }, { "color", 30 }, { "makeup", 6.0f } } },
            { "DRUMS", "Drum Bus Punch",     { { "mode", 0 }, { "threshold", -22 }, { "ratio", 4 }, { "attack", 30 }, { "release", 100 },
                                               { "knee", 3 }, { "schpf", 90 }, { "color", 35 }, { "makeup", 5.5f } } },
            { "DRUMS", "Drum Smash (All)",   { { "mode", 1 }, { "all", 1 }, { "threshold", -32 }, { "attack", 0.8f }, { "release", 60 },
                                               { "knee", 2 }, { "color", 65 }, { "mix", 35 }, { "makeup", 18.5f } } },
            { "DRUMS", "Parallel Drum Crush", { { "mode", 1 }, { "threshold", -30 }, { "ratio", 8 }, { "attack", 0.2f }, { "release", 80 },
                                               { "knee", 2 }, { "color", 45 }, { "mix", 40 }, { "makeup", 16.5f } } },
            { "DRUMS", "Kick Punch",         { { "mode", 1 }, { "threshold", -18 }, { "ratio", 4 }, { "attack", 3 }, { "release", 80 },
                                               { "knee", 3 }, { "color", 30 }, { "makeup", 6.0f } } },
            { "DRUMS", "Snare Snap",         { { "mode", 0 }, { "threshold", -20 }, { "ratio", 4 }, { "attack", 3 }, { "release", 120 },
                                               { "knee", 3 }, { "schpf", 120 }, { "color", 25 }, { "makeup", 6.5f } } },
            { "DRUMS", "Room Crush",         { { "mode", 1 }, { "all", 1 }, { "threshold", -30 }, { "attack", 0.02f }, { "release", 120 },
                                               { "knee", 2 }, { "color", 70 }, { "makeup", 25.0f } } },
            { "DRUMS", "Trap Drum Bus",      { { "mode", 0 }, { "threshold", -18 }, { "ratio", 4 }, { "attack", 10 }, { "release", 50 },
                                               { "knee", 4 }, { "schpf", 120 }, { "color", 30 }, { "makeup", 3.5f } } },
            { "DRUMS", "Hi-Hat Tame",        { { "mode", 3 }, { "threshold", -24 }, { "ratio", 3 }, { "attack", 1 }, { "release", 50 },
                                               { "knee", 6 }, { "makeup", 8.0f } } },

            // ---- Mix bus ----
            { "MIX BUS", "Mix Bus Glue 2:1",     { { "mode", 0 }, { "threshold", -14 }, { "ratio", 2 }, { "attack", 30 }, { "release", 300 },
                                                   { "autorel", 1 }, { "knee", 6 }, { "schpf", 60 }, { "color", 20 }, { "makeup", 2.5f } } },
            { "MIX BUS", "Mix Bus Gentle 1.5:1", { { "mode", 0 }, { "threshold", -16 }, { "ratio", 1.5f }, { "attack", 30 }, { "release", 300 },
                                                   { "knee", 8 }, { "schpf", 40 }, { "color", 10 }, { "makeup", 3.0f } } },
            { "MIX BUS", "Master Glue 4:1",      { { "mode", 0 }, { "threshold", -10 }, { "ratio", 4 }, { "attack", 10 }, { "release", 100 },
                                                   { "autorel", 1 }, { "knee", 4 }, { "schpf", 80 }, { "color", 15 }, { "makeup", 1.0f } } },
            { "MIX BUS", "Bus Transparent",      { { "mode", 3 }, { "threshold", -16 }, { "ratio", 2 }, { "attack", 20 }, { "release", 250 },
                                                   { "knee", 8 }, { "schpf", 40 }, { "makeup", 1.5f } } },

            // ---- Vocals & instruments ----
            { "VOCALS & INSTRUMENTS", "Vocal FET Forward",    { { "mode", 1 }, { "threshold", -24 }, { "ratio", 4 }, { "attack", 0.5f }, { "release", 100 },
                                                                { "knee", 3 }, { "schpf", 80 }, { "color", 40 }, { "makeup", 8.5f } } },
            { "VOCALS & INSTRUMENTS", "Vocal Opto Smooth",    { { "mode", 2 }, { "threshold", -24 }, { "ratio", 3 }, { "release", 300 },
                                                                { "knee", 6 }, { "schpf", 80 }, { "color", 25 }, { "makeup", 4.5f } } },
            { "VOCALS & INSTRUMENTS", "Rap Vocal Aggressive", { { "mode", 1 }, { "threshold", -28 }, { "ratio", 8 }, { "attack", 0.2f }, { "release", 60 },
                                                                { "knee", 2 }, { "schpf", 100 }, { "color", 55 }, { "makeup", 13.0f } } },
            { "VOCALS & INSTRUMENTS", "Bass Even",            { { "mode", 2 }, { "threshold", -22 }, { "ratio", 4 }, { "release", 250 },
                                                                { "knee", 6 }, { "color", 25 }, { "makeup", 5.5f } } },
            { "VOCALS & INSTRUMENTS", "808 Control",          { { "mode", 0 }, { "threshold", -16 }, { "ratio", 3 }, { "attack", 20 }, { "release", 150 },
                                                                { "knee", 6 }, { "color", 15 }, { "makeup", 2.0f } } },
            { "VOCALS & INSTRUMENTS", "Acoustic Guitar",      { { "mode", 2 }, { "threshold", -20 }, { "ratio", 2.5f }, { "release", 400 },
                                                                { "knee", 8 }, { "schpf", 80 }, { "color", 15 }, { "makeup", 2.0f } } },
            { "VOCALS & INSTRUMENTS", "Piano Smooth",         { { "mode", 3 }, { "threshold", -22 }, { "ratio", 2 }, { "attack", 25 }, { "release", 300 },
                                                                { "knee", 8 }, { "makeup", 2.5f } } },

            // ================= 2.0 =================
            // ---- Mastering ----
            { "MASTERING", "Tube Master Glue",       { { "mode", 4 }, { "threshold", -14 }, { "ratio", 1.5f }, { "attack", 30 }, { "release", 600 },
                                                       { "knee", 12 }, { "schpf", 90 }, { "color", 20 }, { "hq", 1 }, { "makeup", 1.5f } } },
            { "MASTERING", "Transparent Master 1.5:1", { { "mode", 5 }, { "threshold", -12 }, { "ratio", 1.5f }, { "attack", 20 }, { "release", 250 },
                                                       { "knee", 10 }, { "schpf", 60 }, { "lookahead", 2 }, { "makeup", 1.5f } } },
            { "MASTERING", "Master Punch 2:1",       { { "mode", 5 }, { "threshold", -14 }, { "ratio", 2 }, { "attack", 30 }, { "release", 120 },
                                                       { "knee", 6 }, { "schpf", 100 }, { "makeup", 2.5f } } },
            { "MASTERING", "Mid Glue, Wide Sides",   { { "mode", 0 }, { "threshold", -16 }, { "ratio", 2 }, { "attack", 30 }, { "release", 300 },
                                                       { "autorel", 1 }, { "knee", 6 }, { "schpf", 80 }, { "color", 15 }, { "chan", 1 }, { "makeup", 1.5f } } },
            { "MASTERING", "Side Tamer",             { { "mode", 3 }, { "threshold", -26 }, { "ratio", 3 }, { "attack", 10 }, { "release", 200 },
                                                       { "knee", 8 }, { "schpf", 150 }, { "chan", 2 }, { "range", 6 }, { "makeup", 0.5f } } },

            // ---- Drums (2.0) ----
            { "DRUMS", "Drum Bus Look-Ahead",       { { "mode", 0 }, { "threshold", -20 }, { "ratio", 4 }, { "attack", 1 }, { "release", 120 },
                                                      { "knee", 4 }, { "schpf", 80 }, { "lookahead", 1 }, { "color", 25 }, { "makeup", 9.5f } } },
            { "DRUMS", "Tube Drum Bus",             { { "mode", 4 }, { "threshold", -24 }, { "ratio", 2 }, { "attack", 10 }, { "release", 300 },
                                                      { "knee", 10 }, { "schpf", 60 }, { "color", 45 }, { "hq", 1 }, { "makeup", 11.0f } } },
            { "DRUMS", "Kick Sidechain Duck (Ext)", { { "mode", 3 }, { "threshold", -30 }, { "ratio", 10 }, { "attack", 0.5f }, { "release", 120 },
                                                      { "knee", 2 }, { "extsc", 1 }, { "range", 18 }, { "makeup", 0.0f } } },

            // ---- Vocals & instruments (2.0) ----
            { "VOCALS & INSTRUMENTS", "Vocal Tube Leveler", { { "mode", 4 }, { "threshold", -26 }, { "ratio", 2 }, { "attack", 15 }, { "release", 400 },
                                                              { "knee", 12 }, { "schpf", 90 }, { "color", 35 }, { "makeup", 11.5f } } },
            { "VOCALS & INSTRUMENTS", "Vocal Serial Grab",  { { "mode", 1 }, { "threshold", -26 }, { "ratio", 6 }, { "attack", 0.4f }, { "release", 80 },
                                                              { "hold", 20 }, { "knee", 3 }, { "schpf", 100 }, { "range", 12 }, { "color", 35 }, { "makeup", 11.0f } } },
            { "VOCALS & INSTRUMENTS", "De-Esser (S Sounds)", { { "mode", 3 }, { "threshold", -30 }, { "ratio", 6 }, { "attack", 0.3f }, { "release", 60 },
                                                              { "knee", 4 }, { "schpf", 500 }, { "scbellf", 7000 }, { "scbellg", 18 }, { "range", 8 },
                                                              { "lookahead", 1 }, { "makeup", 0.0f } } },
            { "VOCALS & INSTRUMENTS", "Podcast Voice",      { { "mode", 2 }, { "threshold", -28 }, { "ratio", 3 }, { "release", 400 },
                                                              { "knee", 8 }, { "schpf", 100 }, { "color", 10 }, { "makeup", 8.5f } } },
            { "VOCALS & INSTRUMENTS", "808 Sustain Hold",   { { "mode", 0 }, { "threshold", -20 }, { "ratio", 4 }, { "attack", 25 }, { "release", 200 },
                                                              { "hold", 40 }, { "knee", 6 }, { "color", 20 }, { "makeup", 6.5f } } },
            { "VOCALS & INSTRUMENTS", "Bass Clean Look-Ahead", { { "mode", 5 }, { "threshold", -22 }, { "ratio", 4 }, { "attack", 2 }, { "release", 180 },
                                                              { "hold", 30 }, { "knee", 6 }, { "lookahead", 3 }, { "makeup", 8.0f } } },
        };
        return p;
    }
}

// Meters keep the largest value until the UI reads (and resets) them
static void holdMax (std::atomic<float>& a, float v)
{
    float cur = a.load();
    while (v > cur && ! a.compare_exchange_weak (cur, v)) {}
}

//==============================================================================
juce::StringArray VelvetCompAudioProcessor::presetNames()
{
    juce::StringArray names;
    for (const auto& p : factoryPresets()) names.add (p.name);
    return names;
}

juce::String VelvetCompAudioProcessor::presetGroup (int index)
{
    const auto& p = factoryPresets();
    return juce::isPositiveAndBelow (index, (int) p.size()) ? juce::String (p[(size_t) index].group) : juce::String();
}

int VelvetCompAudioProcessor::getNumPrograms() { return (int) factoryPresets().size(); }

const juce::String VelvetCompAudioProcessor::getProgramName (int index)
{
    const auto& p = factoryPresets();
    return juce::isPositiveAndBelow (index, (int) p.size()) ? juce::String (p[(size_t) index].name) : juce::String();
}

void VelvetCompAudioProcessor::applyPreset (int index)
{
    const auto& presets = factoryPresets();
    if (! juce::isPositiveAndBelow (index, (int) presets.size()))
        return;

    for (auto* param : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (param))
        {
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

VelvetCompAudioProcessor::VelvetCompAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                          .withInput  ("Sidechain", juce::AudioChannelSet::stereo(), false)),
      apvts (*this, &undo, "PARAMETERS", createLayout())
{
    for (auto* param : getParameters())
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (param))
            raw[p->getParameterID()] = apvts.getRawParameterValue (p->getParameterID());
}

juce::AudioProcessorValueTreeState::ParameterLayout VelvetCompAudioProcessor::createLayout()
{
    using Range = juce::NormalisableRange<float>;
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    auto skewed = [] (float lo, float hi, float interval, float centre)
    {
        Range r (lo, hi, interval);
        r.setSkewForCentre (centre);
        return r;
    };
    auto attrs = [] (const char* unit, int decimals)
    {
        return juce::AudioParameterFloatAttributes()   // the text carries the unit (a label too would read "dB dB" in hosts)
                   .withStringFromValueFunction ([unit, decimals] (float v, int) { return juce::String (v, decimals) + " " + unit; });
    };
    auto addFloat = [&params] (const char* id, int version, const char* name, Range range, float def, juce::AudioParameterFloatAttributes a)
    {
        params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, version }, name, range, def, a));
    };
    auto addBool = [&params] (const char* id, int version, const char* name, bool def)
    {
        params.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, version }, name, def));
    };

    params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "mode", 1 }, "Mode", modeNames, 0));

    addFloat ("threshold", 1, "Threshold", Range (-48.0f, 0.0f, 0.1f),            -18.0f, attrs ("dB", 1));
    addFloat ("ratio",     1, "Ratio",     skewed (1.0f, 20.0f, 0.1f, 4.0f),        4.0f,
              juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + ":1"; }));
    addFloat ("attack",    1, "Attack",    skewed (0.02f, 100.0f, 0.01f, 5.0f),    10.0f, attrs ("ms", 2));
    addFloat ("release",   1, "Release",   skewed (20.0f, 2000.0f, 1.0f, 250.0f), 200.0f, attrs ("ms", 0));
    addFloat ("knee",      1, "Knee",      Range (0.0f, 18.0f, 0.1f),               6.0f, attrs ("dB", 1));
    addFloat ("schpf",     1, "SC High-Pass", skewed (20.0f, 500.0f, 1.0f, 100.0f), 20.0f,
              juce::AudioParameterFloatAttributes()
                  .withStringFromValueFunction ([] (float v, int) { return v <= 21.0f ? juce::String ("Off") : juce::String (juce::roundToInt (v)) + " Hz"; }));
    addFloat ("color",     1, "Color",     Range (0.0f, 100.0f, 0.1f),             30.0f, attrs ("%", 0));
    addFloat ("makeup",    1, "Makeup",    Range (-12.0f, 24.0f, 0.1f),             0.0f, attrs ("dB", 1));
    addFloat ("mix",       1, "Mix",       Range (0.0f, 100.0f, 0.1f),            100.0f, attrs ("%", 0));
    addFloat ("link",      1, "Stereo Link", Range (0.0f, 100.0f, 0.1f),          100.0f, attrs ("%", 0));
    addFloat ("output",    1, "Output",    Range (-24.0f, 12.0f, 0.1f),             0.0f, attrs ("dB", 1));
    addBool  ("autorel",   1, "Auto Release", false);
    addBool  ("autogain",  1, "Auto Gain",    false);
    addBool  ("all",       1, "All Buttons",  false);

    // ---- 2.0 (appended; IDs above never change) ----
    addFloat ("lookahead", 2, "Look-Ahead", Range (0.0f, 10.0f, 0.01f), 0.0f, attrs ("ms", 2));
    addFloat ("hold",      2, "Hold",       skewed (0.0f, 500.0f, 0.1f, 50.0f), 0.0f, attrs ("ms", 1));
    addFloat ("range",     2, "Range",      Range (0.0f, 60.0f, 0.1f), 60.0f,
              juce::AudioParameterFloatAttributes()
                  .withStringFromValueFunction ([] (float v, int) { return v >= 59.95f ? juce::String ("Unlimited") : juce::String (v, 1) + " dB"; }));
    addFloat ("sclpf",     2, "SC Low-Pass", skewed (200.0f, 20000.0f, 1.0f, 4000.0f), 20000.0f,
              juce::AudioParameterFloatAttributes()
                  .withStringFromValueFunction ([] (float v, int) { return v >= 19900.0f ? juce::String ("Off")
                                                                       : (v >= 1000.0f ? juce::String (v / 1000.0f, 1) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz"); }));
    addBool  ("sclisten",  2, "SC Listen", false);
    addBool  ("extsc",     2, "External Sidechain", false);
    params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "hq", 2 },   "Oversampling", hqNames, 0));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "chan", 2 }, "Channels", channelNames, 0));
    addFloat ("scbellf",   2, "SC EQ Freq", skewed (100.0f, 16000.0f, 1.0f, 2000.0f), 3000.0f,
              juce::AudioParameterFloatAttributes()
                  .withStringFromValueFunction ([] (float v, int) { return v >= 1000.0f ? juce::String (v / 1000.0f, 1) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz"; }));
    addFloat ("scbellg",   2, "SC EQ Gain", Range (-24.0f, 24.0f, 0.1f), 0.0f, attrs ("dB", 1));

    return { params.begin(), params.end() };
}

float VelvetCompAudioProcessor::get (const char* id) const
{
    auto it = raw.find (id);
    jassert (it != raw.end());
    return it != raw.end() ? it->second->load() : 0.0f;
}

vcomp::Settings VelvetCompAudioProcessor::currentSettings() const
{
    vcomp::Settings s;
    s.mode        = juce::jlimit (0, (int) vcomp::numModes - 1, (int) get ("mode"));
    s.threshold   = get ("threshold");
    s.ratio       = get ("ratio");
    s.kneeDb      = get ("knee");
    s.attackMs    = get ("attack");
    s.releaseMs   = get ("release");
    s.autoRelease = get ("autorel") > 0.5f;
    s.allButtons  = s.mode == vcomp::fet && get ("all") > 0.5f;
    s.scHpfHz     = get ("schpf");
    s.link        = get ("link") / 100.0f;
    s.color       = (s.mode == vcomp::clean || s.mode == vcomp::master) ? 0.0f : get ("color") / 100.0f;
    s.scLpfHz     = get ("sclpf");
    s.lookaheadMs = get ("lookahead");
    s.holdMs      = get ("hold");
    s.rangeDb     = get ("range");
    s.scListen    = get ("sclisten") > 0.5f;
    s.scBellHz    = get ("scbellf");
    s.scBellDb    = get ("scbellg");
    s.makeupDb    = get ("makeup") + (get ("autogain") > 0.5f ? vcomp::autoMakeupDb (s) : 0.0f);
    return s;
}

bool VelvetCompAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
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

void VelvetCompAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    bypassDelay.prepare (2, (int) std::ceil (sampleRate * 0.1) + 8192);   // more than any latency this plugin reports
    sr = sampleRate;
    maxBlock = juce::jmax (1, samplesPerBlock);

    using OS = juce::dsp::Oversampling<float>;
    for (int k = 0; k < 2; ++k)
    {
        os[k]   = std::make_unique<OS> (2, (size_t) (k + 1), OS::filterHalfBandFIREquiripple, true, true);
        osSc[k] = std::make_unique<OS> (2, (size_t) (k + 1), OS::filterHalfBandFIREquiripple, true, true);
        os[k]->initProcessing ((size_t) maxBlock);
        osSc[k]->initProcessing ((size_t) maxBlock);
    }

    const auto s = currentSettings();
    activeHq = juce::jlimit (0, 2, (int) get ("hq"));
    const double rate = sr * (double) (1 << activeHq);
    for (auto& e : engines)
    {
        e.prepare (rate);
        e.setSettings (s);
    }
    active = 0;
    fadeLeft = 0;
    fadeLen = juce::jmax (1, (int) (0.03 * rate));
    activeMode = s.mode;
    activeAll = s.allButtons;
    activeLook = s.lookaheadMs;

    const int osMax = maxBlock * 4;
    for (auto* b : { &work, &dry, &alt, &altDry, &sc })
        b->setSize (2, osMax);

    mixS.reset (rate, 0.05);  mixS.setCurrentAndTargetValue (get ("mix") / 100.0f);
    makeS.reset (rate, 0.05); makeS.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (s.makeupDb));
    outS.reset (sampleRate, 0.05);  outS.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (get ("output")));
    lastLatency = -1;
    updateLatency (s);
    prepared = true;
}

void VelvetCompAudioProcessor::updateLatency (const vcomp::Settings& s)
{
    const int factor = 1 << activeHq;
    const double rate = sr * factor;
    const double osLat = activeHq > 0 ? (double) os[activeHq - 1]->getLatencyInSamples() : 0.0;
    const int lat = (int) std::lround ((double) vcomp::Engine::lookaheadSamples (s.lookaheadMs, rate) / factor + osLat);
    if (lat != lastLatency)
    {
        lastLatency = lat;
        setLatencySamples (lat);
    }
}

// A change of character (mode, ALL or look-ahead) crossfades from the old engine to a copy running the new
// settings, so the switch never clicks. The copy starts from the old engine's state (same gain reduction).
void VelvetCompAudioProcessor::startFadeIfNeeded (const vcomp::Settings& s)
{
    if (s.mode == activeMode && s.allButtons == activeAll && std::abs (s.lookaheadMs - activeLook) < 1.0e-4f)
        return;

    const int next = 1 - active;
    engines[next] = engines[active];
    engines[next].setSettings (s);
    active = next;
    fadeLeft = fadeLen;
    activeMode = s.mode;
    activeAll = s.allButtons;
    activeLook = s.lookaheadMs;
}

void VelvetCompAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    auto mainIn = getBusBuffer (buffer, true, 0);
    const int n = buffer.getNumSamples();
    for (int ch = getMainBusNumInputChannels(); ch < getMainBusNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, n);

    const int numCh = juce::jmin (mainIn.getNumChannels(), 2);
    if (numCh == 0 || n == 0 || ! prepared)
        return;

    if (n > maxBlock)
    {
        // a host sending a bigger block than announced: process it in pieces
        for (int pos = 0; pos < n; pos += maxBlock)
        {
            const int len = juce::jmin (maxBlock, n - pos);
            juce::AudioBuffer<float> part (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), pos, len);
            juce::MidiBuffer dummy;
            processBlock (part, dummy);
        }
        return;
    }

    auto s = currentSettings();

    // oversampling change: restart the engines at the new rate (rare; the output fades in again)
    const int hq = juce::jlimit (0, 2, (int) get ("hq"));
    if (hq != activeHq)
    {
        activeHq = hq;
        const double rate = sr * (double) (1 << activeHq);
        for (auto& e : engines) { e.prepare (rate); e.setSettings (s); }
        fadeLeft = 0;
        fadeLen = juce::jmax (1, (int) (0.03 * rate));
        for (auto& o : os) o->reset();
        for (auto& o : osSc) o->reset();
        mixS.reset (rate, 0.05);  mixS.setCurrentAndTargetValue (get ("mix") / 100.0f);
        makeS.reset (rate, 0.05); makeS.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (s.makeupDb));
        outS.setCurrentAndTargetValue (0.0f);
    }

    startFadeIfNeeded (s);
    engines[active].setSettings (s);
    updateLatency (s);

    float inPk = 0.0f;
    for (int c = 0; c < numCh; ++c) inPk = juce::jmax (inPk, mainIn.getMagnitude (c, 0, n));
    holdMax (inLevel, inPk);

    // ---- channel mode: work on L/R, or on M/S with a mask of what gets compressed
    const int chan = numCh > 1 ? juce::jlimit (0, 3, (int) get ("chan")) : 0;
    const int mask = chan == 1 ? 1 : (chan == 2 ? 2 : 3);
    const float* L = mainIn.getReadPointer (0);
    const float* R = mainIn.getReadPointer (numCh > 1 ? 1 : 0);
    for (int i = 0; i < n; ++i)
    {
        if (chan == 0) { work.setSample (0, i, L[i]); work.setSample (1, i, R[i]); }
        else           { work.setSample (0, i, 0.5f * (L[i] + R[i])); work.setSample (1, i, 0.5f * (L[i] - R[i])); }
    }

    // ---- external side-chain
    // With EXT SC on, only the side-chain input drives the detector (nothing routed = no compression,
    // as on a hardware unit with an empty key input).
    const bool useSc = get ("extsc") > 0.5f;
    bool scLive = false;
    if (useSc)
    {
        sc.clear (0, n); sc.clear (1, n);
        if (getBusCount (true) > 1)
        {
            auto side = getBusBuffer (buffer, true, 1);
            if (side.getNumChannels() > 0)
            {
                const float* a = side.getReadPointer (0);
                const float* b = side.getReadPointer (side.getNumChannels() > 1 ? 1 : 0);
                float pk = 0.0f;
                for (int i = 0; i < n; ++i) { sc.setSample (0, i, a[i]); sc.setSample (1, i, b[i]); pk = juce::jmax (pk, std::abs (a[i]), std::abs (b[i])); }
                scLive = pk > 1.0e-5f;
            }
        }
    }
    scConnected.store (scLive);

    // ---- up-sample
    const int factor = 1 << activeHq;
    const int N = n * factor;
    float* wl; float* wr; const float* sl = nullptr; const float* srr = nullptr;
    juce::dsp::AudioBlock<float> workBlock (work.getArrayOfWritePointers(), 2, (size_t) n);
    juce::dsp::AudioBlock<float> upMain;
    if (activeHq > 0)
    {
        upMain = os[activeHq - 1]->processSamplesUp (workBlock);
        wl = upMain.getChannelPointer (0); wr = upMain.getChannelPointer (1);
        if (useSc)
        {
            juce::dsp::AudioBlock<float> scBlock (sc.getArrayOfWritePointers(), 2, (size_t) n);
            auto upSc = osSc[activeHq - 1]->processSamplesUp (scBlock);
            sl = upSc.getChannelPointer (0); srr = upSc.getChannelPointer (1);
        }
    }
    else
    {
        wl = work.getWritePointer (0); wr = work.getWritePointer (1);
        if (useSc) { sl = sc.getReadPointer (0); srr = sc.getReadPointer (1); }
    }
    float* wR = numCh > 1 ? wr : nullptr;

    // ---- compress (at the oversampled rate)
    float* dl = dry.getWritePointer (0);
    float* dr = dry.getWritePointer (1);
    float gr = 0.0f;
    if (fadeLeft > 0)
    {
        float* al = alt.getWritePointer (0);
        float* ar = alt.getWritePointer (1);
        juce::FloatVectorOperations::copy (al, wl, N);
        if (wR != nullptr) juce::FloatVectorOperations::copy (ar, wR, N);
        float grOld = 0.0f;
        engines[1 - active].process (al, wR != nullptr ? ar : nullptr, N, grOld, sl, srr,
                                     altDry.getWritePointer (0), altDry.getWritePointer (1), mask);
        engines[active].process (wl, wR, N, gr, sl, srr, dl, dr, mask);

        const float* adl = altDry.getReadPointer (0);
        const float* adr = altDry.getReadPointer (1);
        for (int i = 0; i < N; ++i)
        {
            const float t = fadeLeft > 0 ? (float) fadeLeft / (float) fadeLen : 0.0f; // weight of the old engine
            const float gOld = std::sin (t * juce::MathConstants<float>::halfPi);
            const float gNew = std::cos (t * juce::MathConstants<float>::halfPi);
            wl[i] = wl[i] * gNew + al[i] * gOld;
            dl[i] = dl[i] * gNew + adl[i] * gOld;
            if (wR != nullptr) { wR[i] = wR[i] * gNew + ar[i] * gOld; dr[i] = dr[i] * gNew + adr[i] * gOld; }
            if (fadeLeft > 0) --fadeLeft;
        }
        gr = juce::jmax (gr, grOld);
    }
    else
    {
        engines[active].process (wl, wR, N, gr, sl, srr, dl, dr, mask);
    }
    holdMax (grDb, gr);

    // ---- parallel mix and makeup, still at the high rate (dry and wet stay exactly aligned)
    const bool listen = s.scListen;
    mixS.setTargetValue (listen ? 1.0f : get ("mix") / 100.0f);
    makeS.setTargetValue (listen ? 1.0f : juce::Decibels::decibelsToGain (s.makeupDb));
    const int chans = numCh > 1 ? 2 : 1;
    for (int i = 0; i < N; ++i)
    {
        const float m = mixS.getNextValue();
        const float mk = makeS.getNextValue();
        // in a mid-only / side-only mode the untouched channel keeps unity gain
        const float mk0 = (mask & 1) ? mk : 1.0f, mk1 = (mask & 2) ? mk : 1.0f;
        wl[i] = dl[i] * (1.0f - m) + wl[i] * mk0 * m;
        if (chans > 1) wr[i] = dr[i] * (1.0f - m) + wr[i] * mk1 * m;
    }

    // ---- down-sample
    if (activeHq > 0)
        os[activeHq - 1]->processSamplesDown (workBlock);

    // ---- back to L/R, output gain
    outS.setTargetValue (juce::Decibels::decibelsToGain (get ("output")));
    float* oL = mainIn.getWritePointer (0);
    float* oR = numCh > 1 ? mainIn.getWritePointer (1) : nullptr;
    const float* w0 = work.getReadPointer (0);
    const float* w1 = work.getReadPointer (1);
    for (int i = 0; i < n; ++i)
    {
        const float o = outS.getNextValue();
        if (chan == 0 || oR == nullptr)
        {
            oL[i] = w0[i] * o;
            if (oR != nullptr) oR[i] = w1[i] * o;
        }
        else
        {
            oL[i] = (w0[i] + w1[i]) * o;
            oR[i] = (w0[i] - w1[i]) * o;
        }
    }

    float outPk = 0.0f;
    for (int c = 0; c < numCh; ++c) outPk = juce::jmax (outPk, mainIn.getMagnitude (c, 0, n));
    holdMax (outLevel, outPk);
}

juce::AudioProcessorEditor* VelvetCompAudioProcessor::createEditor()
{
    return new VelvetCompAudioProcessorEditor (*this);
}

void VelvetCompAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("stateVersion", 2, nullptr);
    state.setProperty ("uiScale", editorScale, nullptr);
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void VelvetCompAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
    {
        (void) apvts.copyState();   // flush the live values into the tree first, so every saved value is applied
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
        // A host can leave a switch or menu at an in-between value (e.g. 0.4 for "off"); restoring "off"
        // then changes nothing inside JUCE. Snap every parameter to its legal value so getValue() matches.
        for (auto* prm : getParameters())
            if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
            {
                const float snapped = rp->convertTo0to1 (rp->convertFrom0to1 (rp->getValue()));
                if (std::abs (snapped - rp->getValue()) > 1.0e-6f)
                    rp->setValueNotifyingHost (snapped);
            }
        currentPreset.store ((int) apvts.state.getProperty ("preset", 0));
        editorScale = (float) apvts.state.getProperty ("uiScale", 0.0f);
        undo.clearUndoHistory();
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VelvetCompAudioProcessor();
}
