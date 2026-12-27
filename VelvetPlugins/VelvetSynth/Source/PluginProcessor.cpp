#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <map>

namespace
{
    const juce::StringArray kModes      { "Poly", "Mono", "Unison", "Para" };
    const juce::StringArray kWaves      { "Triangle", "Shark", "Saw", "Square", "Wide Pulse", "Narrow Pulse",
                                          // 2.1
                                          "Sine", "WT Analog", "WT Vocal", "WT Digital", "WT Organ", "WT Glass",
                                          "WT PWM", "WT Reed", "WT 8-Bit" };
    const juce::StringArray kRanges     { "LO", "32'", "16'", "8'", "4'", "2'" };
    // choice lists: new items only ever go at the end (saved projects store the index)
    const juce::StringArray kLfoWaves   { "Triangle", "Square", "Saw", "Ramp", "S&H", "Smooth", "Sine" };
    const juce::StringArray kLfoDivs    { "1/1", "1/2", "1/4", "1/4T", "1/8", "1/8T", "1/16", "1/16T", "1/32" };
    const double kLfoDivBeats[9]        { 4.0, 2.0, 1.0, 2.0 / 3.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
    const juce::StringArray kChorus     { "Off", "I", "II", "I+II", "Vintage I", "Vintage II", "Vintage I+II" };
    const juce::StringArray kArpModes   { "Up", "Down", "Up-Down", "Random", "Played" };
    const juce::StringArray kArpRates   { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" };
    const juce::StringArray kEchoDivs   { "1/16", "1/8T", "1/8", "1/8.", "1/4", "1/4.", "1/2" };
    const juce::StringArray kVerbTypes  { "Plate", "Room", "Hall", "Chamber" };
    // 2.0
    const juce::StringArray kOscPhase   { "Auto", "Free", "Random", "Reset" };
    const juce::StringArray kFilterTypes { "Ladder 24 dB", "Ladder 18 dB", "Ladder 12 dB", "SEM 12 dB", "SEM Band-Pass" };
    const juce::StringArray kFmModes    { "Linear", "Exponential" };
    const juce::StringArray kQuality    { "Normal", "HQ" };
    const juce::StringArray kModSources { "Off", "LFO 1", "LFO 2", "Filter Env", "Amp Env", "Mod Env", "Velocity", "Mod Wheel",
                                          "Aftertouch", "Key", "Random", "Pitch Bend", "Unison Index",
                                          "Macro 1", "Macro 2", "Macro 3", "Macro 4", "Noise" };
    const juce::StringArray kModDests   { "Off", "Pitch", "Osc 1 Pitch", "Osc 2 Pitch", "Osc 3 Pitch", "Osc 4 Pitch",
                                          "Osc 1 Level", "Osc 2 Level", "Osc 3 Level", "Osc 4 Level", "Pulse Width",
                                          "Cutoff", "Resonance", "Filter Morph", "Amp", "Pan", "LFO 1 Rate", "LFO 2 Rate",
                                          "Drive", "Noise", "Unison Detune", "FM Amount", "Echo Mix", "Reverb Mix",
                                          "WT Position", "FM 3>4 Amount", "Ring Mod", "Noise Tone", "LFO 1 Depth", "LFO 2 Depth" };
    const juce::StringArray kFmRatios   { "Osc", "1:0.5", "1:1", "1:1.5", "1:2", "1:3", "1:3.5", "1:4", "1:5", "1:7", "1:9", "1:14",
                                          "1:1.41", "1:2.76", "1:5.4", "1:11" };

    double lfoRateFor (bool sync, int div, float freeRate, double bpm)
    {
        if (! sync) return freeRate;
        const double beats = kLfoDivBeats[juce::jlimit (0, 8, div)];
        return juce::jlimit (20.0, 400.0, bpm) / 60.0 / beats;
    }
}

const juce::StringArray& velvetModSourceNames() { return kModSources; }
const juce::StringArray& velvetModDestNames()   { return kModDests; }

VelvetSynthAudioProcessor::VelvetSynthAudioProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createLayout())
{
    presetName = "Init";
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            paramCache[rp->getParameterID().toStdString()] = apvts.getRawParameterValue (rp->getParameterID());
}

juce::AudioProcessorValueTreeState::ParameterLayout VelvetSynthAudioProcessor::createLayout()
{
    using Range = juce::NormalisableRange<float>;
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    auto skewed = [] (float lo, float hi, float interval, float centre)
    {
        Range r (lo, hi, interval);
        r.setSkewForCentre (centre);
        return r;
    };
    // the parameter's unit is shown by the host after its value (e.g. "2200.0 Hz")
    auto unitOf = [] (const juce::String& id) -> juce::String
    {
        static const std::map<juce::String, juce::String> units {
            { "glide", "s" }, { "bend", "st" }, { "tune", "ct" }, { "cutoff", "Hz" }, { "hpf", "Hz" }, { "prehpf", "Hz" },
            { "lforate", "Hz" }, { "lfo2rate", "Hz" }, { "volume", "dB" }, { "verbdecay", "s" }, { "lfodelay", "s" },
            { "o1tune", "st" }, { "o2tune", "st" }, { "o3tune", "st" }, { "o4tune", "st" },
            { "fa", "s" }, { "fd", "s" }, { "fr", "s" }, { "aa", "s" }, { "ad", "s" }, { "ar", "s" },
            { "ma", "s" }, { "md", "s" }, { "mr", "s" }, { "fs", "" }, { "as", "" }, { "ms", "" },
            { "fmdecay", "s" }, { "fm2decay", "s" } };
        const auto it = units.find (id);
        return it != units.end() ? it->second : juce::String ("%");
    };
    int paramVersion = 1;   // 1 = parameters of 1.x, 2 = added in 2.0
    auto addFloat = [&params, &unitOf, &paramVersion] (const juce::String& id, const juce::String& name, Range r, float def)
    {
        params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, paramVersion }, name, r, def,
                              juce::AudioParameterFloatAttributes().withLabel (unitOf (id))));
    };
    auto addChoice = [&params, &paramVersion] (const juce::String& id, const juce::String& name, const juce::StringArray& items, int def)
    {
        params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, paramVersion }, name, items, def));
    };
    auto addBool = [&params, &paramVersion] (const juce::String& id, const juce::String& name, bool def)
    {
        params.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, paramVersion }, name, def));
    };
    auto addInt = [&params, &paramVersion] (const juce::String& id, const juce::String& name, int lo, int hi, int def)
    {
        params.push_back (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { id, paramVersion }, name, lo, hi, def));
    };

    // play
    addChoice ("mode", "Voice Mode", kModes, 0);
    addFloat  ("glide", "Glide", skewed (0.0f, 2.0f, 0.001f, 0.15f), 0.0f);
    addBool   ("legato", "Legato", false);
    addFloat  ("bend", "Bend Range", Range (1.0f, 12.0f, 1.0f), 2.0f);
    addFloat  ("tune", "Master Tune", Range (-100.0f, 100.0f, 0.1f), 0.0f);
    addInt    ("transpose", "Transpose", -24, 24, 0);

    // oscillators
    const int   defWave[4]  = { 2, 2, 3, 0 };
    const int   defRange[4] = { 3, 3, 2, 3 };
    const float defLevel[4] = { 100.0f, 80.0f, 0.0f, 0.0f };
    const float defTune[4]  = { 0.0f, 0.07f, 0.0f, 0.0f };
    for (int o = 0; o < 4; ++o)
    {
        const juce::String n (o + 1), pre = "o" + n;
        addChoice (pre + "wave",  "Osc " + n + " Wave",  kWaves,  defWave[o]);
        addChoice (pre + "range", "Osc " + n + " Range", kRanges, defRange[o]);
        addFloat  (pre + "tune",  "Osc " + n + " Tune",  Range (-7.0f, 7.0f, 0.01f), defTune[o]);
        addFloat  (pre + "level", "Osc " + n + " Level", Range (0.0f, 100.0f, 0.1f), defLevel[o]);
    }
    addFloat  ("noise", "Noise", Range (0.0f, 100.0f, 0.1f), 0.0f);
    addChoice ("noisecolor", "Noise Color", juce::StringArray { "White", "Pink" }, 0);
    addFloat  ("mixdrive", "Mixer Drive", Range (0.0f, 100.0f, 0.1f), 15.0f);

    // filter
    addFloat ("cutoff", "Cutoff", skewed (20.0f, 20000.0f, 0.1f, 900.0f), 2200.0f);
    addFloat ("reso", "Resonance", Range (0.0f, 100.0f, 0.1f), 20.0f);
    addFloat ("envamt", "Filter Env Amount", Range (-100.0f, 100.0f, 0.1f), 35.0f);
    addFloat ("keytrack", "Key Track", Range (0.0f, 100.0f, 0.1f), 50.0f);
    addFloat ("velfilter", "Velocity > Filter", Range (0.0f, 100.0f, 0.1f), 30.0f);

    auto timeRange = [&skewed] (float hi, float centre) { return skewed (0.001f, hi, 0.001f, centre); };
    addFloat ("fa", "Filter Attack",  timeRange (10.0f, 0.5f), 0.005f);
    addFloat ("fd", "Filter Decay",   timeRange (10.0f, 0.8f), 0.45f);
    addFloat ("fs", "Filter Sustain", Range (0.0f, 1.0f, 0.001f), 0.3f);
    addFloat ("fr", "Filter Release", timeRange (10.0f, 0.8f), 0.35f);
    addFloat ("aa", "Amp Attack",  timeRange (10.0f, 0.5f), 0.003f);
    addFloat ("ad", "Amp Decay",   timeRange (10.0f, 0.8f), 0.4f);
    addFloat ("as", "Amp Sustain", Range (0.0f, 1.0f, 0.001f), 0.8f);
    addFloat ("ar", "Amp Release", timeRange (10.0f, 0.8f), 0.3f);
    addFloat ("velamp", "Velocity > Amp", Range (0.0f, 100.0f, 0.1f), 50.0f);

    // modulation
    addChoice ("lfowave", "LFO Wave", kLfoWaves, 0);
    addFloat  ("lforate", "LFO Rate", skewed (0.05f, 200.0f, 0.01f, 4.0f), 5.0f);
    addBool   ("lfosync", "LFO Sync", false);
    addChoice ("lfodiv", "LFO Division", kLfoDivs, 4);
    addFloat  ("lfopitch", "LFO > Pitch", Range (0.0f, 100.0f, 0.1f), 0.0f);
    addFloat  ("lfofilter", "LFO > Filter", Range (0.0f, 100.0f, 0.1f), 0.0f);
    addFloat  ("lfopw", "LFO > Pulse Width", Range (0.0f, 100.0f, 0.1f), 0.0f);
    addFloat  ("lfoamp", "LFO > Amp", Range (0.0f, 100.0f, 0.1f), 0.0f);
    addFloat  ("wheel", "Mod Wheel Depth", Range (0.0f, 100.0f, 0.1f), 100.0f);
    addFloat  ("atfilter", "Aftertouch > Filter", Range (0.0f, 100.0f, 0.1f), 30.0f);

    // character
    addFloat ("analog", "Analog Drift", Range (0.0f, 100.0f, 0.1f), 35.0f);
    addFloat ("unidetune", "Unison Detune", Range (0.0f, 100.0f, 0.1f), 25.0f);
    addFloat ("width", "Stereo Width", Range (0.0f, 100.0f, 0.1f), 60.0f);

    // effects
    addBool   ("dist", "Drive On", false);
    addFloat  ("distdrive", "Drive", Range (0.0f, 100.0f, 0.1f), 45.0f);
    addFloat  ("disttone", "Drive Tone", Range (0.0f, 100.0f, 0.1f), 50.0f);
    addFloat  ("distlevel", "Drive Level", Range (0.0f, 100.0f, 0.1f), 50.0f);
    addChoice ("chorus", "Chorus", kChorus, 0);
    addFloat  ("chorusmix", "Chorus Mix", Range (0.0f, 100.0f, 0.1f), 50.0f);

    // arpeggiator
    addBool   ("arp", "Arp On", false);
    addChoice ("arpmode", "Arp Mode", kArpModes, 0);
    addInt    ("arpoct", "Arp Octaves", 1, 4, 1);
    addChoice ("arprate", "Arp Rate", kArpRates, 3);
    addFloat  ("arpgate", "Arp Gate", Range (5.0f, 100.0f, 0.1f), 60.0f);
    addBool   ("arplatch", "Arp Latch", false);

    addFloat ("volume", "Volume", Range (-30.0f, 6.0f, 0.1f), -6.0f);

    // 1.1.0: space effects (appended so the old parameter order and saved projects stay the same)
    addFloat  ("hpf", "High-Pass", skewed (20.0f, 2000.0f, 0.1f, 200.0f), 20.0f);
    addChoice ("echodiv", "Echo Time", kEchoDivs, 3);
    addFloat  ("echofb", "Echo Feedback", Range (0.0f, 90.0f, 0.1f), 35.0f);
    addFloat  ("echotone", "Echo Tone", Range (0.0f, 100.0f, 0.1f), 50.0f);
    addFloat  ("echomix", "Echo Mix", Range (0.0f, 100.0f, 0.1f), 0.0f);
    addChoice ("verbtype", "Reverb Type", kVerbTypes, 0);
    addFloat  ("verbdecay", "Reverb Decay", skewed (0.3f, 10.0f, 0.01f, 2.5f), 2.5f);
    addFloat  ("verbmix", "Reverb Mix", Range (0.0f, 100.0f, 0.1f), 0.0f);

    // 2.0 (appended; every default reproduces the 1.x sound)
    paramVersion = 2;
    addInt    ("unicount", "Unison Voices", 1, vsynth::kMaxUnison, 1);
    addFloat  ("uniblend", "Unison Blend", Range (0.0f, 100.0f, 0.1f), 70.0f);
    addChoice ("oscphase", "Osc Phase", kOscPhase, 0);
    addInt    ("polyphony", "Polyphony", 1, vsynth::Engine::kMaxVoices, 8);
    addChoice ("filtertype", "Filter Type", kFilterTypes, 0);
    addFloat  ("filtermorph", "Filter Morph", Range (0.0f, 100.0f, 0.1f), 0.0f);
    addFloat  ("prehpf", "Pre-Filter High-Pass", skewed (20.0f, 2000.0f, 0.1f, 200.0f), 20.0f);
    addBool   ("sync", "Osc 2 Sync", false);
    addFloat  ("fm", "FM Amount", Range (0.0f, 100.0f, 0.1f), 0.0f);
    addChoice ("fmmode", "FM Mode", kFmModes, 0);
    addFloat  ("lfodelay", "LFO Delay", skewed (0.0f, 4.0f, 0.001f, 0.8f), 0.0f);
    addBool   ("lforetrig", "LFO Key Retrigger", false);
    addChoice ("lfo2wave", "LFO 2 Wave", kLfoWaves, 0);
    addFloat  ("lfo2rate", "LFO 2 Rate", skewed (0.05f, 200.0f, 0.01f, 4.0f), 2.0f);
    addBool   ("lfo2sync", "LFO 2 Sync", false);
    addChoice ("lfo2div", "LFO 2 Division", kLfoDivs, 4);
    addFloat  ("ma", "Mod Env Attack",  timeRange (10.0f, 0.5f), 0.01f);
    addFloat  ("md", "Mod Env Decay",   timeRange (10.0f, 0.8f), 0.5f);
    addFloat  ("ms", "Mod Env Sustain", Range (0.0f, 1.0f, 0.001f), 0.0f);
    addFloat  ("mr", "Mod Env Release", timeRange (10.0f, 0.8f), 0.5f);
    for (int i = 1; i <= vsynth::kNumModSlots; ++i)
    {
        const juce::String n (i);
        addChoice ("m" + n + "src", "Mod " + n + " Source", kModSources, 0);
        addChoice ("m" + n + "dst", "Mod " + n + " Destination", kModDests, 0);
        addFloat  ("m" + n + "amt", "Mod " + n + " Amount", Range (-100.0f, 100.0f, 0.1f), 0.0f);
    }
    for (int i = 1; i <= 4; ++i)
        addFloat ("macro" + juce::String (i), "Macro " + juce::String (i), Range (0.0f, 100.0f, 0.1f), 0.0f);
    addFloat  ("chorushiss", "Chorus Hiss", Range (0.0f, 100.0f, 0.1f), 0.0f);
    addChoice ("quality", "Quality", kQuality, 0);

    // 2.1 (appended; every default keeps the 2.0 sound)
    paramVersion = 3;
    addFloat  ("wtpos", "Wavetable Position", Range (0.0f, 100.0f, 0.1f), 0.0f);
    addFloat  ("noisetone", "Noise Tone", Range (-100.0f, 100.0f, 0.1f), 0.0f);
    addFloat  ("ring", "Ring Mod 1x2", Range (0.0f, 100.0f, 0.1f), 0.0f);
    addChoice ("fmratio", "FM 1>2 Ratio", kFmRatios, 0);
    addFloat  ("fmfb", "FM Feedback", Range (0.0f, 100.0f, 0.1f), 0.0f);
    addFloat  ("fmenv", "FM 1>2 Envelope", Range (0.0f, 100.0f, 0.1f), 0.0f);
    addFloat  ("fmdecay", "FM 1>2 Env Decay", timeRange (10.0f, 0.8f), 0.6f);
    addFloat  ("fmvel", "Velocity > FM", Range (0.0f, 100.0f, 0.1f), 0.0f);
    addFloat  ("fm2", "FM 3>4 Amount", Range (0.0f, 100.0f, 0.1f), 0.0f);
    addChoice ("fm2ratio", "FM 3>4 Ratio", kFmRatios, 0);
    addFloat  ("fm2env", "FM 3>4 Envelope", Range (0.0f, 100.0f, 0.1f), 0.0f);
    addFloat  ("fm2decay", "FM 3>4 Env Decay", timeRange (10.0f, 0.8f), 0.3f);

    return { params.begin(), params.end() };
}

// cached raw parameter pointers: the lookup by a short std::string never allocates (small-string buffer),
// unlike building a juce::String for every call on the audio thread
float VelvetSynthAudioProcessor::getParam (const char* id) const
{
    const auto it = paramCache.find (std::string (id));
    if (it != paramCache.end()) return it->second->load (std::memory_order_relaxed);
    jassertfalse;
    return 0.0f;
}

namespace
{
    // "m1src", "m1dst", "m1amt", ... built once
    const std::array<std::array<const char*, 3>, vsynth::kNumModSlots> modIds {{
        {{ "m1src", "m1dst", "m1amt" }}, {{ "m2src", "m2dst", "m2amt" }}, {{ "m3src", "m3dst", "m3amt" }}, {{ "m4src", "m4dst", "m4amt" }},
        {{ "m5src", "m5dst", "m5amt" }}, {{ "m6src", "m6dst", "m6amt" }}, {{ "m7src", "m7dst", "m7amt" }}, {{ "m8src", "m8dst", "m8amt" }} }};
}

vsynth::Params VelvetSynthAudioProcessor::readParams (double bpm) const
{
    vsynth::Params p;
    p.mode       = (int) getParam ("mode");
    p.glideSec   = getParam ("glide");
    p.legato     = getParam ("legato") > 0.5f;
    p.bendRange  = getParam ("bend");
    p.masterTune = getParam ("tune");
    p.transpose  = (int) getParam ("transpose");

    static const char* waveIds[4]  = { "o1wave", "o2wave", "o3wave", "o4wave" };
    static const char* rangeIds[4] = { "o1range", "o2range", "o3range", "o4range" };
    static const char* tuneIds[4]  = { "o1tune", "o2tune", "o3tune", "o4tune" };
    static const char* levelIds[4] = { "o1level", "o2level", "o3level", "o4level" };
    for (int o = 0; o < 4; ++o)
    {
        auto& op = p.osc[(size_t) o];
        op.wave  = (int) getParam (waveIds[o]);
        op.range = (int) getParam (rangeIds[o]);
        op.tune  = getParam (tuneIds[o]);
        op.level = getParam (levelIds[o]) / 100.0f;      // the engine squares it (audio-taper mixer pots)
    }
    p.noise     = getParam ("noise") / 100.0f;          // squared in the engine too
    p.pinkNoise = (int) getParam ("noisecolor") == 1;
    p.mixDrive  = getParam ("mixdrive") / 100.0f;

    p.cutoffHz    = getParam ("cutoff");
    p.reso        = getParam ("reso") / 100.0f;
    p.envAmount   = getParam ("envamt") / 100.0f;
    p.keyTrack    = getParam ("keytrack") / 100.0f;
    p.velToFilter = getParam ("velfilter") / 100.0f;

    p.fA = getParam ("fa"); p.fD = getParam ("fd"); p.fS = getParam ("fs"); p.fR = getParam ("fr");
    p.aA = getParam ("aa"); p.aD = getParam ("ad"); p.aS = getParam ("as"); p.aR = getParam ("ar");
    p.velToAmp = getParam ("velamp") / 100.0f;

    p.lfoWave = (int) getParam ("lfowave");
    p.lfoRateHz = (float) lfoRateFor (getParam ("lfosync") > 0.5f, (int) getParam ("lfodiv"), getParam ("lforate"), bpm);

    const float lp = getParam ("lfopitch") / 100.0f;
    p.lfoPitch  = 12.0f * lp * lp;              // fine control of gentle vibrato, up to an octave
    p.lfoFilter = 4.0f * getParam ("lfofilter") / 100.0f;
    p.lfoPw     = getParam ("lfopw") / 100.0f;
    p.lfoAmp    = getParam ("lfoamp") / 100.0f;
    p.wheelDepth = getParam ("wheel") / 100.0f;
    p.atFilter  = 3.0f * getParam ("atfilter") / 100.0f;

    p.analog    = getParam ("analog") / 100.0f;
    p.uniDetune = getParam ("unidetune") / 100.0f;
    p.width     = getParam ("width") / 100.0f;

    p.distOn    = getParam ("dist") > 0.5f;
    p.distDrive = getParam ("distdrive") / 100.0f;
    p.distTone  = getParam ("disttone") / 100.0f;
    p.distLevel = getParam ("distlevel") / 100.0f;
    p.chorusMode = (int) getParam ("chorus");
    p.chorusMix  = getParam ("chorusmix") / 100.0f;

    p.volumeDb = getParam ("volume");

    // 2.0
    p.uniCount    = (int) getParam ("unicount");
    p.uniBlend    = getParam ("uniblend") / 100.0f;
    p.oscPhase    = (int) getParam ("oscphase");
    p.polyphony   = (int) getParam ("polyphony");
    p.filterType  = (int) getParam ("filtertype");
    p.filterMorph = getParam ("filtermorph") / 100.0f;
    p.preHpfHz    = getParam ("prehpf");
    p.sync        = getParam ("sync") > 0.5f;
    p.fmAmount    = getParam ("fm") / 100.0f;
    p.fmMode      = (int) getParam ("fmmode");
    p.lfoDelaySec = getParam ("lfodelay");
    p.lfoRetrig   = getParam ("lforetrig") > 0.5f;
    p.lfo2Wave    = (int) getParam ("lfo2wave");
    p.lfo2RateHz  = (float) lfoRateFor (getParam ("lfo2sync") > 0.5f, (int) getParam ("lfo2div"), getParam ("lfo2rate"), bpm);
    p.mA = getParam ("ma"); p.mD = getParam ("md"); p.mS = getParam ("ms"); p.mR = getParam ("mr");
    for (int i = 0; i < vsynth::kNumModSlots; ++i)
    {
        auto& slot = p.mod[(size_t) i];
        slot.src    = (int) getParam (modIds[(size_t) i][0]);
        slot.dst    = (int) getParam (modIds[(size_t) i][1]);
        slot.amount = getParam (modIds[(size_t) i][2]) / 100.0f;
    }
    static const char* macroIds[4] = { "macro1", "macro2", "macro3", "macro4" };
    for (int m = 0; m < 4; ++m) p.macro[(size_t) m] = getParam (macroIds[m]) / 100.0f;
    p.chorusHiss  = getParam ("chorushiss") / 100.0f;

    // 2.1
    p.wtPos      = getParam ("wtpos") / 100.0f;
    p.noiseTone  = getParam ("noisetone") / 100.0f;
    p.ring       = getParam ("ring") / 100.0f;
    p.fmRatio    = (int) getParam ("fmratio");
    p.fmFeedback = getParam ("fmfb") / 100.0f;
    p.fmEnvAmt   = getParam ("fmenv") / 100.0f;
    p.fmDecay    = getParam ("fmdecay");
    p.fmVel      = getParam ("fmvel") / 100.0f;
    p.fm2Amount  = getParam ("fm2") / 100.0f;
    p.fm2Ratio   = (int) getParam ("fm2ratio");
    p.fm2EnvAmt  = getParam ("fm2env") / 100.0f;
    p.fm2Decay   = getParam ("fm2decay");
    return p;
}

vsynth::SpaceParams VelvetSynthAudioProcessor::readSpace() const
{
    vsynth::SpaceParams sp;
    sp.hpfHz        = getParam ("hpf");
    sp.echoDiv      = (int) getParam ("echodiv");
    sp.echoFeedback = getParam ("echofb") / 100.0f;
    sp.echoTone     = getParam ("echotone") / 100.0f;
    sp.echoMix      = getParam ("echomix") / 100.0f;
    sp.verbType     = (int) getParam ("verbtype");
    sp.verbDecay    = getParam ("verbdecay");
    sp.verbMix      = getParam ("verbmix") / 100.0f;
    return sp;
}

vsynth::Arpeggiator::Settings VelvetSynthAudioProcessor::readArp() const
{
    vsynth::Arpeggiator::Settings s;
    s.enabled = getParam ("arp") > 0.5f;
    s.mode    = (int) getParam ("arpmode");
    s.octaves = (int) getParam ("arpoct");
    s.rate    = (int) getParam ("arprate");
    s.gate    = getParam ("arpgate") / 100.0f;
    s.latch   = getParam ("arplatch") > 0.5f;
    return s;
}

bool VelvetSynthAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void VelvetSynthAudioProcessor::setupOversampling (double sampleRate, int maxBlock)
{
    // keep the internal rate around 176-192 kHz whatever the host runs at (HQ: twice that)
    int order = 0;
    if (sampleRate < 70000.0)       order = 2;   // 44.1 / 48 kHz  -> 4x
    else if (sampleRate < 140000.0) order = 1;   // 88.2 / 96 kHz  -> 2x
    osFactorNormal = 1 << order;
    osFactorHQ = 2 << order;

    auto make = [maxBlock] (int ord) -> std::unique_ptr<juce::dsp::Oversampling<float>>
    {
        if (ord <= 0) return {};
        auto o = std::make_unique<juce::dsp::Oversampling<float>> (2, (size_t) ord,
                     juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
        o->initProcessing ((size_t) juce::jmax (1, maxBlock));
        o->reset();
        return o;
    };
    osNormal = make (order);
    osHQ = make (order + 1);

    directBuffer.setSize (2, juce::jmax (1, maxBlock));
    hqActive = getParam ("quality") > 0.5f;
    hqPending = false;
    oversampler = hqActive ? osHQ.get() : osNormal.get();
    osFactor = hqActive ? osFactorHQ : osFactorNormal;
    updateLatency();
}

void VelvetSynthAudioProcessor::updateLatency()
{
    const float osLatency = oversampler != nullptr ? oversampler->getLatencyInSamples() : 0.0f;
    const float blepLatency = (float) vsynth::BlepTables::kZ / (float) osFactor;
    setLatencySamples (juce::roundToInt (osLatency + blepLatency));
}

// HQ on / off: the voices fade out (5 ms), then the engine switches its internal rate
void VelvetSynthAudioProcessor::applyQuality (bool hq)
{
    hqActive = hq;
    hqPending = false;
    oversampler = hq ? osHQ.get() : osNormal.get();
    osFactor = hq ? osFactorHQ : osFactorNormal;
    if (oversampler != nullptr) oversampler->reset();
    engine.setInternalRate (osFactor);
    updateLatency();
}

void VelvetSynthAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    setupOversampling (sampleRate, samplesPerBlock);
    engine.prepare (sampleRate, osFactor);
    engine.setParams (readParams (120.0));
    arp.prepare (sampleRate);
    space.setParams (readSpace());
    space.prepare (sampleRate, samplesPerBlock);
    keyboardState.reset();
}

void VelvetSynthAudioProcessor::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn())                     engine.noteOn (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff())               engine.noteOff (m.getNoteNumber());    // includes note-on with velocity 0
    else if (m.isPitchWheel())            engine.pitchBend ((float) (m.getPitchWheelValue() - 8192) / 8192.0f);
    else if (m.isSustainPedalOn())        engine.setSustain (true);
    else if (m.isSustainPedalOff())       engine.setSustain (false);
    else if (m.isAllSoundOff())           engine.allSoundOff();                  // CC 120: silence within 5 ms
    else if (m.isAllNotesOff())           engine.allNotesOff();                  // CC 123: release every note
    else if (m.isResetAllControllers())   engine.resetControllers();             // CC 121
    else if (m.isController() && m.getControllerNumber() == 1)
                                          engine.modWheel ((float) m.getControllerValue() / 127.0f);
    else if (m.isChannelPressure())       engine.setPressure ((float) m.getChannelPressureValue() / 127.0f);
    else if (m.isAftertouch())            engine.setPressure ((float) m.getAfterTouchValue() / 127.0f);
}

void VelvetSynthAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    if (numSamples <= 0) return;

    keyboardState.processNextMidiBuffer (midi, 0, numSamples, true);

    // host tempo / position
    double bpm = 120.0, ppq = 0.0;
    bool playing = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            if (auto q = pos->getPpqPosition()) ppq = *q;
            playing = pos->getIsPlaying();
        }

    engine.setParams (readParams (bpm));
    arp.process (midi, numSamples, readArp(), bpm, playing, ppq);

    // quality (HQ) switch: fade the voices out first, then change the internal rate
    const bool wantHq = getParam ("quality") > 0.5f;
    if (wantHq != hqActive)
    {
        if (! hqPending) { engine.allSoundOff(); hqPending = true; }
        else if (engine.isSilent()) applyQuality (wantHq);
    }
    else hqPending = false;

    // render at the internal rate
    float* osL = nullptr;
    float* osR = nullptr;
    std::unique_ptr<juce::dsp::AudioBlock<float>> upBlock;
    juce::dsp::AudioBlock<float> hostBlock;

    if (buffer.getNumChannels() >= 2)
        hostBlock = juce::dsp::AudioBlock<float> (buffer).getSubsetChannelBlock (0, 2);
    else
    {
        directBuffer.setSize (2, numSamples, false, false, true);
        hostBlock = juce::dsp::AudioBlock<float> (directBuffer).getSubsetChannelBlock (0, 2).getSubBlock (0, (size_t) numSamples);
    }
    hostBlock.clear();

    juce::dsp::AudioBlock<float> up;
    if (oversampler != nullptr)
    {
        up = oversampler->processSamplesUp (hostBlock);   // input is silence; we overwrite the upsampled block
        osL = up.getChannelPointer (0);
        osR = up.getChannelPointer (1);
    }
    else
    {
        osL = hostBlock.getChannelPointer (0);
        osR = hostBlock.getChannelPointer (1);
    }

    int pos = 0;
    for (const auto meta : midi)
    {
        const int when = juce::jlimit (0, numSamples, meta.samplePosition);
        if (when > pos)
        {
            engine.render (osL + pos * osFactor, osR + pos * osFactor, (when - pos) * osFactor);
            pos = when;
        }
        handleMidi (meta.getMessage());
    }
    if (pos < numSamples)
        engine.render (osL + pos * osFactor, osR + pos * osFactor, (numSamples - pos) * osFactor);

    if (oversampler != nullptr)
        oversampler->processSamplesDown (hostBlock);

    float* L = hostBlock.getChannelPointer (0);
    float* R = hostBlock.getChannelPointer (1);
    engine.postChorus (L, R, numSamples);
    {
        auto sp = readSpace();
        sp.echoMix = juce::jlimit (0.0f, 1.0f, sp.echoMix + engine.getEchoMod());
        sp.verbMix = juce::jlimit (0.0f, 1.0f, sp.verbMix + engine.getReverbMod());
        space.setParams (sp);
    }
    space.process (L, R, numSamples, bpm);
    engine.postOutput (L, R, numSamples);

    if (buffer.getNumChannels() == 1)
    {
        float* out = buffer.getWritePointer (0);
        for (int i = 0; i < numSamples; ++i) out[i] = 0.5f * (L[i] + R[i]);
    }
    for (int ch = 2; ch < buffer.getNumChannels(); ++ch) buffer.clear (ch, 0, numSamples);

    // UI feeds (at most every ~5 ms, so tiny host blocks stay cheap)
    uiCountdown -= numSamples;
    if (uiCountdown <= 0)
    {
        uiCountdown = juce::roundToInt (getSampleRate() * 0.005);
        for (int n = 0; n < 128; ++n)
            noteLevels[(size_t) n].store (engine.getNoteLevel (n));
        outputLevel.store (juce::jmax (hostBlock.getSingleChannelBlock (0).findMinAndMax().getLength(),
                                       hostBlock.getSingleChannelBlock (1).findMinAndMax().getLength()) * 0.5f);
        lfoValue.store (engine.getLfoValue());
        fenvValue.store (engine.getFilterEnv());
        aenvValue.store (engine.getAmpEnv());
        menvValue.store (engine.getModEnv());
        lfo2Value.store (engine.getLfo2Value());
        activeVoices.store (engine.activeVoiceCount());
    }

    int w = scopeWrite.load (std::memory_order_relaxed);
    for (int i = 0; i < numSamples; ++i)
    {
        scope[(size_t) w] = 0.5f * (L[i] + R[i]);
        w = (w + 1) & (kScopeSize - 1);
    }
    scopeWrite.store (w, std::memory_order_release);
}

void VelvetSynthAudioProcessor::copyScope (float* dest, int n) const
{
    n = juce::jmin (n, kScopeSize);
    int r = (scopeWrite.load (std::memory_order_acquire) - n) & (kScopeSize - 1);
    for (int i = 0; i < n; ++i)
    {
        dest[i] = scope[(size_t) r];
        r = (r + 1) & (kScopeSize - 1);
    }
}

//==============================================================================
void VelvetSynthAudioProcessor::resetToDefaults()
{
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            rp->setValueNotifyingHost (rp->getDefaultValue());
}

void VelvetSynthAudioProcessor::applyPresetValues (const vsynth::PresetValues& values)
{
    resetToDefaults();
    for (const auto& kv : values)
        if (auto* p = apvts.getParameter (kv.first))
            p->setValueNotifyingHost (p->convertTo0to1 (kv.second));
}

void VelvetSynthAudioProcessor::setCurrentProgram (int index)
{
    const auto& list = vsynth::factoryPresets();
    if (index < 0 || index >= (int) list.size()) return;
    currentProgram = index;
    applyPresetValues (list[(size_t) index].values);
    setPresetName (juce::String::fromUTF8 (list[(size_t) index].name));
}

const juce::String VelvetSynthAudioProcessor::getProgramName (int index)
{
    const auto& list = vsynth::factoryPresets();
    if (index < 0 || index >= (int) list.size()) return {};
    return juce::String::fromUTF8 (list[(size_t) index].name);
}

juce::String VelvetSynthAudioProcessor::getPresetName() const
{
    const juce::ScopedLock sl (presetLock);
    return presetName;
}

void VelvetSynthAudioProcessor::setPresetName (const juce::String& n)
{
    const juce::ScopedLock sl (presetLock);
    presetName = n;
}

juce::File VelvetSynthAudioProcessor::userPresetFolder()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
               .getChildFile ("Velvet Synth").getChildFile ("Presets");
}

bool VelvetSynthAudioProcessor::saveUserPreset (const juce::File& file, const juce::String& name)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    if (xml == nullptr) return false;
    xml->setAttribute ("presetName", name);
    file.getParentDirectory().createDirectory();
    if (! xml->writeTo (file)) return false;
    setPresetName (name);
    return true;
}

bool VelvetSynthAudioProcessor::loadUserPreset (const juce::File& file)
{
    auto xml = juce::XmlDocument::parse (file);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return false;
    const auto name = currentPresetName (xml->getStringAttribute ("presetName", file.getFileNameWithoutExtension()));
    auto tree = juce::ValueTree::fromXml (*xml);
    // set through the parameters so the host sees the change
    resetToDefaults();
    for (int i = 0; i < tree.getNumChildren(); ++i)
    {
        const auto child = tree.getChild (i);
        const auto id = child.getProperty ("id").toString();
        if (auto* p = apvts.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 ((float) child.getProperty ("value")));
    }
    setPresetName (name);
    return true;
}

//==============================================================================
juce::AudioProcessorEditor* VelvetSynthAudioProcessor::createEditor()
{
    return new VelvetSynthAudioProcessorEditor (*this);
}

void VelvetSynthAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    xml->setAttribute ("version", JucePlugin_VersionString);
    xml->setAttribute ("presetName", getPresetName());
    xml->setAttribute ("program", currentProgram);
    xml->setAttribute ("uiPage", editorPage);
    if (editorScale > 0.0f) xml->setAttribute ("uiScale", (double) editorScale);
    copyXmlToBinary (*xml, destData);
}

// Preset names used before 2.0, mapped to their current names (the presets themselves keep their place).
juce::String VelvetSynthAudioProcessor::currentPresetName (const juce::String& storedName)
{
    static const std::map<juce::String, const char*> names {
        { "Blinding Lead",          "Synthwave Lead Bright" },
        { juce::String::fromUTF8 ("Blinding Lead Geni\xc5\x9f"), "Synthwave Lead Wide" },
        { "Save Your Tears Pluck",  "Night Drive Pluck" },
        { "After Hours Pad",        "Midnight Velvet Pad" },
        { "Dawn FM Strings",        "Retro Pop Strings Wide" },
        { "Blinding Bas",           "Retro Pop Bass" },
        { "Starboy Bas",            "Dark Pop Bass" },
        { "Take My Breath Arp",     "Disco Pulse Arp" },
        { "Out of Time Keys",       "City Pop Keys" },
        { "Nightcall Lead",         "Dark Synthwave Lead" },
        { "Nightcall Bas",          "Dark Synthwave Bass" },
        { "Nightcall Nakarat Bas",  "Synthwave Drive Bass" },
        { "Nightcall Arp",          "Midnight Arp" },
        { "Nightcall Strings",      "Dark Synthwave Strings" },
        { "Roadgame Lead",          "Highway Lead" },
        { "OutRun Lead",            "Sunset Chase Lead" },
        { "Testarossa Brass",       "Retro Brass Stab" },
        { "Odd Look Pad",           "Neon Haze Pad" },
        { "ProtoVision Arp",        "Neon Grid Arp" } };
    const auto it = names.find (storedName);
    return it != names.end() ? juce::String::fromUTF8 (it->second) : storedName;
}

void VelvetSynthAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;

    setPresetName (currentPresetName (xml->getStringAttribute ("presetName", "Init")));
    currentProgram = juce::jlimit (0, juce::jmax (0, getNumPrograms() - 1), xml->getIntAttribute ("program", 0));
    editorScale = (float) xml->getDoubleAttribute ("uiScale", editorScale);
    editorPage = juce::jlimit (0, 2, xml->getIntAttribute ("uiPage", 0));

    auto tree = juce::ValueTree::fromXml (*xml);
    // Parameters missing from the saved state (a 1.x project has none of the 2.0 ones) get their defaults,
    // which reproduce the 1.x sound. (APVTS would otherwise keep whatever value they had before.)
    for (auto* param : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (param))
            if (! tree.getChildWithProperty ("id", rp->getParameterID()).isValid())
            {
                juce::ValueTree child ("PARAM");
                child.setProperty ("id", rp->getParameterID(), nullptr);
                child.setProperty ("value", rp->convertFrom0to1 (rp->getDefaultValue()), nullptr);
                tree.appendChild (child, nullptr);
            }
    apvts.replaceState (tree);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VelvetSynthAudioProcessor();
}
