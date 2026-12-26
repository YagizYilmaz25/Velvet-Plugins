#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Common.h"
#include <map>
#include <cstring>

const juce::StringArray VelvetDriveAudioProcessor::pedalNames     { "Off", "Overdrive", "Distortion", "Fuzz" };
const juce::StringArray VelvetDriveAudioProcessor::ampNames       { "Clean", "Crunch", "Lead", "Modern",   // added in 1.2.0 below (append only: saved sessions keep their index)
                                                                    "Tweed 50", "Custom 100", "Blue Lead", "German Lead", "Iron Dual", "Red Thrash", "Steel Modern" };
const juce::StringArray VelvetDriveAudioProcessor::cabChoiceNames { "1x12 Open", "2x12 Blue", "4x12 Green", "4x12 V-Type", "User IR",
                                                                    "4x10 Tweed", "4x12 Hi-Power", "4x12 Oversize V" };
const juce::StringArray VelvetDriveAudioProcessor::micChoiceNames { "Dynamic", "Ribbon", "Condenser" };
const juce::StringArray VelvetDriveAudioProcessor::qualityNames   { "4x", "8x", "16x" };

namespace
{
    // Level match (measured offline with guitar DI recordings at -8 dBFS peak, BS.1770 loudness): added to the
    // preset's Output, so every factory preset plays at about -16 LUFS for the same playing.
    float presetLevelDb (const juce::String& name)
    {
        static const std::map<juce::String, float> trims {
        // LEVEL-TRIMS-BEGIN
        { "Default Crunch", -3.0f },
        { "Glass Clean", 4.3f },
        { "Edge of Breakup", -3.0f },
        { "Blues Overdrive", -3.9f },
        { "Vintage British Crunch", -4.1f },
        { "Classic Rock Lead", -4.9f },
        { "80s Hair Lead", -3.2f },
        { "Modern Metal", -3.2f },
        { "Djent Tight", -2.4f },
        { "Thrash Scoop", -2.9f },
        { "Grunge Distortion", -4.9f },
        { "Fuzz Wall", -6.6f },
        { "Sputter Fuzz", -2.4f },
        { "Synth Grit", -3.4f },
        { "Bass Drive", 0.2f },
        { "Lo-Fi Room Crunch", -1.1f },
        { "Tight Thrash Rhythm", -1.6f },
        { "Modern Metal Wall", -3.3f },
        { "Low Tuned Djent", -1.5f },
        { "Doom Sludge", -4.1f },
        { "Arena Rock Rhythm", -2.6f },
        { "Shred Lead", -3.3f },
        { "Chimey EL84 Crunch", 0.1f },
        { "Stoner Fuzz", -12.1f },
        // LEVEL-TRIMS-END
        };
        const auto it = trims.find (name);
        return it != trims.end() ? it->second : 0.0f;
    }

    const std::vector<velvet::FactoryPreset>& presets()
    {
        static const std::vector<velvet::FactoryPreset> list {
            { "Default Crunch",     {} },
            { "Glass Clean",        { { "amp", 0 }, { "gain", 3.5f }, { "bright", 1 }, { "treble", 6.5f }, { "cab", 0 }, { "mic", 2 }, { "gate", -72 } } },
            { "Edge of Breakup",    { { "amp", 0 }, { "gain", 7 }, { "master", 7 }, { "sag", 70 }, { "cab", 1 } } },
            { "Blues Overdrive",    { { "pedal", 1 }, { "pdrive", 35 }, { "ptone", 50 }, { "plevel", 4 }, { "amp", 1 }, { "gain", 4 }, { "cab", 0 } } },
            { "Vintage British Crunch", { { "amp", 1 }, { "gain", 6 }, { "master", 6 }, { "mid", 7 }, { "treble", 6 }, { "cab", 2 } } },
            { "Classic Rock Lead",  { { "amp", 2 }, { "gain", 6 }, { "pedal", 1 }, { "pdrive", 20 }, { "plevel", 6 }, { "mid", 6.5f }, { "cab", 2 } } },
            { "80s Hair Lead",      { { "amp", 2 }, { "gain", 8 }, { "presence", 7 }, { "treble", 7 }, { "cab", 3 }, { "micpos", 20 } } },
            { "Modern Metal",       { { "amp", 3 }, { "gain", 6.5f }, { "tight", 110 }, { "pedal", 1 }, { "pdrive", 0 }, { "plevel", 6 }, { "bass", 6 }, { "mid", 4 }, { "treble", 6.5f }, { "presence", 6 }, { "cab", 3 }, { "gate", -55 } } },
            { "Djent Tight",        { { "amp", 3 }, { "gain", 7.5f }, { "tight", 160 }, { "pedal", 1 }, { "pdrive", 0 }, { "plevel", 8 }, { "mid", 6 }, { "cab", 3 }, { "micpos", 15 }, { "gate", -50 }, { "gaterel", 60 } } },
            { "Thrash Scoop",       { { "amp", 3 }, { "gain", 7 }, { "mid", 2 }, { "bass", 7 }, { "treble", 7 }, { "tight", 90 }, { "cab", 3 }, { "gate", -55 } } },
            { "Grunge Distortion",  { { "pedal", 2 }, { "pdrive", 70 }, { "ptone", 40 }, { "plevel", -3 }, { "amp", 1 }, { "gain", 3.5f }, { "cab", 2 } } },
            { "Fuzz Wall",          { { "pedal", 3 }, { "pdrive", 80 }, { "ptone", 45 }, { "plevel", -4 }, { "amp", 0 }, { "gain", 4 }, { "cab", 2 }, { "mic", 1 } } },
            { "Sputter Fuzz",       { { "pedal", 3 }, { "pdrive", 90 }, { "pbias", 70 }, { "ptone", 60 }, { "amp", 1 }, { "gain", 3 }, { "cab", 1 } } },
            { "Synth Grit",         { { "pedal", 2 }, { "pdrive", 40 }, { "ampon", 0 }, { "cabon", 0 }, { "mix", 60 }, { "gateon", 0 } } },
            { "Bass Drive",         { { "amp", 1 }, { "gain", 4 }, { "bass", 7 }, { "mix", 60 }, { "cab", 2 }, { "mic", 1 } } },
            { "Lo-Fi Room Crunch",  { { "amp", 1 }, { "gain", 5 }, { "cab", 0 }, { "micdist", 90 }, { "mic", 1 }, { "treble", 4 } } },
            // ---- added in 1.2.0 ----
            { "Tight Thrash Rhythm", { { "amp", 9 }, { "gain", 6.2f }, { "bass", 5 }, { "mid", 5.5f }, { "treble", 6.5f }, { "presence", 6.5f }, { "depth", 5.5f },
                                       { "tight", 70 }, { "gate", -58 }, { "gaterel", 80 }, { "pedal", 1 }, { "pdrive", 0 }, { "ptone", 60 }, { "plevel", 8 },
                                       { "cab", 7 }, { "mic", 0 }, { "micpos", 25 }, { "micdist", 10 }, { "mic2", 1 }, { "mic2blend", 25 }, { "lowcut", 85 }, { "highcut", 9500 } } },
            { "Modern Metal Wall",  { { "amp", 8 }, { "gain", 6.8f }, { "bass", 5.5f }, { "mid", 4.5f }, { "treble", 6.5f }, { "presence", 6 }, { "depth", 6 },
                                       { "tight", 90 }, { "gate", -56 }, { "gaterel", 70 }, { "pedal", 1 }, { "pdrive", 0 }, { "ptone", 65 }, { "plevel", 9 },
                                       { "cab", 7 }, { "mic", 0 }, { "micpos", 30 }, { "micdist", 10 }, { "mic2", 1 }, { "mic2blend", 30 }, { "lowcut", 90 }, { "highcut", 9000 } } },
            { "Low Tuned Djent",    { { "amp", 10 }, { "gain", 6.5f }, { "bass", 4.5f }, { "mid", 6 }, { "treble", 6.5f }, { "presence", 6.5f }, { "master", 4.5f }, { "depth", 4.5f },
                                       { "tight", 140 }, { "gate", -52 }, { "gaterel", 45 }, { "pedal", 1 }, { "pdrive", 0 }, { "ptone", 70 }, { "plevel", 9 },
                                       { "cab", 7 }, { "mic", 0 }, { "micpos", 20 }, { "micdist", 5 }, { "lowcut", 100 }, { "highcut", 10000 } } },
            { "Doom Sludge",        { { "amp", 8 }, { "gain", 6 }, { "bass", 7 }, { "mid", 5.5f }, { "treble", 5 }, { "presence", 4.5f }, { "master", 6.5f }, { "depth", 7.5f }, { "sag", 65 },
                                       { "gate", -62 }, { "gaterel", 250 }, { "pedal", 3 }, { "pdrive", 55 }, { "ptone", 40 }, { "plevel", -2 },
                                       { "cab", 7 }, { "mic", 1 }, { "micpos", 45 }, { "micdist", 30 }, { "lowcut", 50 }, { "highcut", 8000 } } },
            { "Arena Rock Rhythm",  { { "amp", 7 }, { "gain", 4.8f }, { "mid", 6.5f }, { "treble", 6 }, { "presence", 5.5f }, { "master", 6 }, { "tight", 60 }, { "gate", -64 },
                                       { "cab", 3 }, { "mic", 0 }, { "micpos", 30 }, { "mic2", 1 }, { "mic2blend", 25 }, { "lowcut", 80 }, { "highcut", 11000 } } },
            { "Shred Lead",         { { "amp", 6 }, { "gain", 7 }, { "bass", 4.5f }, { "mid", 7 }, { "treble", 6 }, { "presence", 6 }, { "master", 6 }, { "tight", 100 }, { "gate", -62 },
                                       { "pedal", 1 }, { "pdrive", 10 }, { "ptone", 55 }, { "plevel", 6 },
                                       { "cab", 7 }, { "mic", 0 }, { "micpos", 35 }, { "mic2", 1 }, { "mic2blend", 35 }, { "lowcut", 100 }, { "highcut", 8500 } } },
            { "Chimey EL84 Crunch", { { "amp", 4 }, { "gain", 5 }, { "bass", 4.5f }, { "mid", 6 }, { "treble", 6.5f }, { "presence", 5.5f }, { "master", 6.5f }, { "sag", 55 },
                                       { "cab", 5 }, { "mic", 0 }, { "micpos", 35 }, { "gate", -68 } } },
            { "Stoner Fuzz",        { { "amp", 5 }, { "gain", 5 }, { "bass", 6 }, { "mid", 5.5f }, { "treble", 5 }, { "presence", 4.5f }, { "master", 7 }, { "depth", 7 },
                                       { "gate", -68 }, { "gaterel", 300 }, { "pedal", 3 }, { "pdrive", 75 }, { "ptone", 45 }, { "plevel", -3 },
                                       { "cab", 6 }, { "mic", 1 }, { "micpos", 40 }, { "micdist", 35 }, { "lowcut", 45 }, { "highcut", 7500 } } },
        };
        return list;
    }
}

VelvetDriveAudioProcessor::VelvetDriveAudioProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createLayout())
{
    for (auto* prm : getParameters())
        if (auto* wid = dynamic_cast<juce::AudioProcessorParameterWithID*> (prm))
            paramIds.push_back (wid->paramID.toStdString());
    for (const auto& id : paramIds)
        if (auto* raw = apvts.getRawParameterValue (juce::String (id))) paramCache.emplace (std::string_view (id), raw);
    startTimerHz (15);
}

juce::AudioProcessorValueTreeState::ParameterLayout VelvetDriveAudioProcessor::createLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    using Range = juce::NormalisableRange<float>;
    using Attr = juce::AudioParameterFloatAttributes;
    auto add = [&] (auto p) { params.push_back (std::move (p)); };
    auto pct = Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; });
    auto db = Attr().withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + juce::String (v, 1) + " dB"; });
    auto ten = Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1); });
    auto onOff = [&] (const char* id, const char* name, bool def) { add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, def)); };

    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "input", 1 }, "Input", Range (-24.0f, 24.0f, 0.1f), 0.0f, db));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "tight", 1 }, "Tight", velvet::logRange (20.0f, 400.0f), 20.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return v <= 20.5f ? juce::String ("Off") : juce::String (juce::roundToInt (v)) + " Hz"; })));
    onOff ("gateon", "Gate On", true);
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "gate", 1 }, "Gate Threshold", Range (-90.0f, -20.0f, 0.1f), -62.0f, db));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "gaterel", 1 }, "Gate Release", velvet::logRange (10.0f, 1000.0f), 120.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " ms"; })));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "pedal", 1 }, "Pedal", pedalNames, 0));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "pdrive", 1 }, "Pedal Drive", Range (0.0f, 100.0f, 0.1f), 50.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "ptone", 1 }, "Pedal Tone", Range (0.0f, 100.0f, 0.1f), 50.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "plevel", 1 }, "Pedal Level", Range (-24.0f, 12.0f, 0.1f), 0.0f, db));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "pbias", 1 }, "Fuzz Bias", Range (0.0f, 100.0f, 0.1f), 0.0f, pct));
    onOff ("ampon", "Amp On", true);
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "amp", 1 }, "Amp", ampNames, 1));
    for (auto [id, name, def] : { std::tuple { "gain", "Gain", 5.0f }, { "bass", "Bass", 5.0f }, { "mid", "Middle", 5.0f }, { "treble", "Treble", 5.0f },
                                  { "presence", "Presence", 5.0f }, { "master", "Master", 5.0f } })
        add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name, Range (0.0f, 10.0f, 0.01f), def, ten));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "sag", 1 }, "Sag", Range (0.0f, 100.0f, 0.1f), 50.0f, pct));
    onOff ("bright", "Bright", false);
    onOff ("cabon", "Cab On", true);
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "cab", 1 }, "Cabinet", cabChoiceNames, 2));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "mic", 1 }, "Microphone", micChoiceNames, 0));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "micpos", 1 }, "Mic Position", Range (0.0f, 100.0f, 0.1f), 30.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return v < 15 ? juce::String ("Centre") : v > 85 ? juce::String ("Edge") : juce::String (juce::roundToInt (v)) + " %"; })));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "micdist", 1 }, "Mic Distance", Range (0.0f, 100.0f, 0.1f), 20.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v * 0.3f)) + " cm"; })));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "mix", 1 }, "Mix", Range (0.0f, 100.0f, 0.1f), 100.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "out", 1 }, "Output", Range (-24.0f, 12.0f, 0.1f), 0.0f, db));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "quality", 1 }, "Quality", qualityNames, 1));
    // ---- added in 1.2.0 (at the end, so hosts and saved sessions see the older parameters unchanged) ----
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "depth", 1 }, "Depth", Range (0.0f, 10.0f, 0.01f), 5.0f, ten));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "mic2", 1 }, "Mic 2", micChoiceNames, 1));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "mic2blend", 1 }, "Mic 2 Blend", Range (0.0f, 100.0f, 0.1f), 0.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "lowcut", 1 }, "Low Cut", velvet::logRange (20.0f, 400.0f), 20.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return v <= 20.5f ? juce::String ("Off") : juce::String (juce::roundToInt (v)) + " Hz"; })));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "highcut", 1 }, "High Cut", velvet::logRange (2000.0f, 20000.0f), 20000.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return v >= 19900.0f ? juce::String ("Off") : velvet::hzText (v); })));
    return { params.begin(), params.end() };
}

float VelvetDriveAudioProcessor::getParam (const char* id) const
{
    // audio thread: a hash lookup on the id, no string allocation (the table is built once in the constructor)
    if (const auto it = paramCache.find (std::string_view (id)); it != paramCache.end()) return it->second->load();
    if (auto* p = apvts.getRawParameterValue (id)) return p->load();
    return 0.0f;
}

dv::Params VelvetDriveAudioProcessor::readParams() const
{
    dv::Params p;
    p.inputDb = getParam ("input"); p.tightHz = getParam ("tight");
    p.gateOn = getParam ("gateon") > 0.5f; p.gateDb = getParam ("gate"); p.gateReleaseMs = getParam ("gaterel");
    p.pedal = appliedPedal >= 0 ? appliedPedal : (int) getParam ("pedal"); p.pDrive = getParam ("pdrive") / 100.0f; p.pTone = getParam ("ptone") / 100.0f;
    p.pLevelDb = getParam ("plevel"); p.pBias = getParam ("pbias") / 100.0f;
    p.ampOn = getParam ("ampon") > 0.5f; p.amp = appliedAmp >= 0 ? appliedAmp : (int) getParam ("amp");
    p.gain = getParam ("gain"); p.bass = getParam ("bass"); p.mid = getParam ("mid"); p.treble = getParam ("treble");
    p.presence = getParam ("presence"); p.master = getParam ("master"); p.sag = getParam ("sag") / 100.0f; p.bright = getParam ("bright") > 0.5f ? 1.0f : 0.0f;
    p.mix = getParam ("mix") / 100.0f; p.outDb = getParam ("out");
    p.depth = getParam ("depth");
    return p;
}

void VelvetDriveAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate; maxBlock = juce::jmax (16, samplesPerBlock);
    for (int q = 0; q < 3; ++q) engines[(size_t) q].prepare (sr, maxBlock, q + 2);
    activeQuality = juce::jlimit (0, 2, (int) getParam ("quality"));
    cab.prepare ({ sr, (juce::uint32) maxBlock, 2 });
    cab.reset();
    for (auto& f : post) f.reset();
    appliedAmp = appliedPedal = -1; switching = false; switchGain = 1.0f;
    prepared = true;
    updateCab (true);
    setLatencySamples (juce::roundToInt (getEngine().latencySamples() + (float) cab.getLatency()));
}

bool VelvetDriveAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    return in == out || (in == juce::AudioChannelSet::mono() && out == juce::AudioChannelSet::stereo());
}

void VelvetDriveAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int nIn = getTotalNumInputChannels(), nOut = getTotalNumOutputChannels();
    for (int c = nIn; c < nOut; ++c) buffer.copyFrom (c, 0, buffer, 0, 0, n);   // mono guitar in -> stereo out

    // Amp model, pedal type and quality switch with a short dip (~6 ms out, ~10 ms in), so a change never clicks.
    {
        const int wantAmp = (int) getParam ("amp"), wantPedal = (int) getParam ("pedal"), wantQ = juce::jlimit (0, 2, (int) getParam ("quality"));
        if (appliedAmp < 0) { appliedAmp = wantAmp; appliedPedal = wantPedal; if (wantQ != activeQuality) { activeQuality = wantQ; latencyDirty = true; } }
        if (! switching && (wantAmp != appliedAmp || wantPedal != appliedPedal || wantQ != activeQuality)) switching = true;
    }
    auto& e = getEngine();
    e.setParams (readParams());
    const float fsF = (float) sr;
    const float lcHz = getParam ("lowcut"), hcHz = getParam ("highcut");
    const bool lcOn = lcHz > 20.5f, hcOn = hcHz < 19900.0f;
    for (int c = 0; c < 2; ++c)
    {
        post[(size_t) (c * 3)].set (dv::SVF::HP, lcHz, 0.5412f, 0.0f, fsF);
        post[(size_t) (c * 3 + 1)].set (dv::SVF::HP, lcHz, 1.3066f, 0.0f, fsF);
        post[(size_t) (c * 3 + 2)].set (dv::SVF::LP, hcHz, 0.7071f, 0.0f, fsF);
    }
    const float stepOut = 1.0f / (0.006f * fsF), stepIn = 1.0f / (0.010f * fsF);
    // a mono guitar on a stereo track (both channels identical) is processed once and copied: half the CPU
    const bool dualMono = buffer.getNumChannels() >= 2 && n > 0
                          && std::memcmp (buffer.getReadPointer (0), buffer.getReadPointer (1), sizeof (float) * (size_t) n) == 0;
    const int nch = dualMono ? 1 : juce::jmin (2, buffer.getNumChannels());

    // process in chunks no larger than the prepared block size
    for (int s = 0; s < n; s += maxBlock)
    {
        const int m = juce::jmin (maxBlock, n - s);
        juce::AudioBuffer<float> sub (buffer.getArrayOfWritePointers(), dualMono ? 1 : buffer.getNumChannels(), s, m);
        e.process (sub);
        if (switching || switchGain < 1.0f)
        {
            float g = switchGain;
            for (int i = 0; i < m; ++i)
            {
                g = switching ? juce::jmax (0.0f, g - stepOut) : juce::jmin (1.0f, g + stepIn);
                for (int c = 0; c < nch; ++c) sub.getWritePointer (c)[i] *= g;
            }
            switchGain = g;
            if (switching && switchGain <= 0.0f)
            {
                // silent now: take over the new selections and start the engine from a clean state
                appliedAmp = (int) getParam ("amp"); appliedPedal = (int) getParam ("pedal");
                const int wantQ = juce::jlimit (0, 2, (int) getParam ("quality"));
                if (wantQ != activeQuality) { activeQuality = wantQ; latencyDirty = true; }
                engines[(size_t) activeQuality].reset();
                engines[(size_t) activeQuality].setParams (readParams());
                switching = false;
            }
        }
        if (getParam ("cabon") > 0.5f && cabReady.load())
        {
            juce::dsp::AudioBlock<float> blk (sub);
            juce::dsp::ProcessContextReplacing<float> ctx (blk);
            cab.process (ctx);
        }
        for (int c = 0; c < nch; ++c)
        {
            float* x = sub.getWritePointer (c);
            if (lcOn) for (int i = 0; i < m; ++i) x[i] = post[(size_t) (c * 3 + 1)].process (post[(size_t) (c * 3)].process (x[i]));
            if (hcOn) for (int i = 0; i < m; ++i) x[i] = post[(size_t) (c * 3 + 2)].process (x[i]);
        }
    }
    if (dualMono) for (int c = 1; c < buffer.getNumChannels(); ++c) buffer.copyFrom (c, 0, buffer, 0, 0, n);
}

void VelvetDriveAudioProcessor::updateCab (bool force)
{
    if (! prepared) return;
    const int c = (int) getParam ("cab");
    const int mic = (int) getParam ("mic"), mic2 = (int) getParam ("mic2");
    const float pos = getParam ("micpos") / 100.0f, dist = getParam ("micdist") / 100.0f, blend2 = getParam ("mic2blend") / 100.0f;
    const juce::String key = c == 4 ? "user:" + userIR.getFullPathName()
                                    : juce::String (c) + "/" + juce::String (mic) + "/" + juce::String (pos, 2) + "/" + juce::String (dist, 2) + "/" + juce::String (sr)
                                      + "/" + juce::String (mic2) + "/" + juce::String (blend2, 2);
    if (! force && key == lastCabKey) return;
    lastCabKey = key;
    if (c == 4)
    {
        if (userIR.existsAsFile())
            cab.loadImpulseResponse (userIR, juce::dsp::Convolution::Stereo::no, juce::dsp::Convolution::Trim::yes, 0, juce::dsp::Convolution::Normalise::yes);
    }
    else
    {
        const int spec = c < 4 ? c : c + 1;   // 5 4x10 Tweed -> 6, 6 4x12 Hi-Power -> 7, 7 4x12 Oversize V -> 8
        cab.loadImpulseResponse (dv::designCabBlend (spec, mic, pos, dist, mic2, blend2, sr), sr, juce::dsp::Convolution::Stereo::no, juce::dsp::Convolution::Trim::no, juce::dsp::Convolution::Normalise::no);
    }
    cabReady.store (true);
}

void VelvetDriveAudioProcessor::timerCallback()
{
    updateCab (false);
    const int lat = juce::roundToInt (getEngine().latencySamples() + (float) cab.getLatency());
    if (latencyDirty.exchange (false) || lat != getLatencySamples()) setLatencySamples (lat);
}

void VelvetDriveAudioProcessor::loadUserIR (const juce::File& f)
{
    if (! f.existsAsFile()) return;
    userIR = f;
    if (auto* p = apvts.getParameter ("cab")) p->setValueNotifyingHost (p->convertTo0to1 (4.0f));
    updateCab (true);
}

int VelvetDriveAudioProcessor::getNumPrograms() { return (int) presets().size(); }
const juce::String VelvetDriveAudioProcessor::getProgramName (int i) { return presets()[(size_t) juce::jlimit (0, getNumPrograms() - 1, i)].name; }
void VelvetDriveAudioProcessor::setCurrentProgram (int i)
{
    // Hosts (FL Studio among them) call this with the program that is already selected, e.g. right after
    // restoring a project. Re-applying the factory preset then would wipe the user's own settings, so only a
    // real change of program applies one. The preset bar uses selectFactoryPreset().
    i = juce::jlimit (0, getNumPrograms() - 1, i);
    if (i == currentPreset) return;
    selectFactoryPreset (i);
}

void VelvetDriveAudioProcessor::selectFactoryPreset (int i)
{
    currentPreset = juce::jlimit (0, getNumPrograms() - 1, i);
    const float quality = getParam ("quality");   // presets keep the chosen quality
    const auto& fp = presets()[(size_t) currentPreset];
    velvet::applyFactoryPreset (*this, apvts, fp);
    if (auto* p = apvts.getParameter ("quality")) p->setValueNotifyingHost (p->convertTo0to1 (quality));
    if (const float trim = presetLevelDb (fp.name); trim != 0.0f)
        if (auto* p = apvts.getParameter ("out")) p->setValueNotifyingHost (p->convertTo0to1 (juce::jlimit (-24.0f, 12.0f, getParam ("out") + trim)));
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
}

juce::AudioProcessorEditor* VelvetDriveAudioProcessor::createEditor() { return new VelvetDriveAudioProcessorEditor (*this); }

void VelvetDriveAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("preset", currentPreset, nullptr);
    state.setProperty ("userIR", userIR.getFullPathName(), nullptr);
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void VelvetDriveAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    apvts.replaceState (juce::ValueTree::fromXml (*xml));
    // a host may have left a switch at an in-between value (e.g. 0.48 = off); store it as exactly 0 or 1 again
    for (auto* prm : getParameters())
        if (auto* b = dynamic_cast<juce::AudioParameterBool*> (prm))
            if (const float v = prm->getValue(); v > 0.0f && v < 1.0f) prm->setValueNotifyingHost (b->get() ? 1.0f : 0.0f);
    currentPreset = juce::jlimit (0, getNumPrograms() - 1, (int) apvts.state.getProperty ("preset", 0));
    const juce::String path = apvts.state.getProperty ("userIR", "").toString();
    userIR = path.isNotEmpty() ? juce::File (path) : juce::File();
    lastCabKey.clear();
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VelvetDriveAudioProcessor(); }
