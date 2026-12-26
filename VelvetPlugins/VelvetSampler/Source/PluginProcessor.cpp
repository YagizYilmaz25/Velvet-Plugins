#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Common.h"

using velvet::logRange;
using velvet::hzText;

const juce::StringArray VelvetSamplerAudioProcessor::modeNames     { "Classic", "Slice", "One-Shot" };
const juce::StringArray VelvetSamplerAudioProcessor::loopNames     { "Off", "Loop", "Ping-Pong" };
const juce::StringArray VelvetSamplerAudioProcessor::voiceNames    { "Poly", "Mono", "Legato" };
const juce::StringArray VelvetSamplerAudioProcessor::filterNames   { "Off", "LP12", "LP24", "BP", "HP" };
const juce::StringArray VelvetSamplerAudioProcessor::lfoShapeNames { "Sine", "Tri", "Saw", "Square", "S&H" };
const juce::StringArray VelvetSamplerAudioProcessor::lfoDestNames  { "Pitch", "Cutoff", "Volume", "Pan" };
const juce::StringArray VelvetSamplerAudioProcessor::sliceNames    { "Auto", "4", "8", "16", "32" };
const juce::StringArray VelvetSamplerAudioProcessor::warpNames     { "Off", "Repitch", "Stretch" };
const juce::StringArray VelvetSamplerAudioProcessor::stretchNames  { "Drums", "Balanced", "Smooth" };
const juce::StringArray VelvetSamplerAudioProcessor::characterNames { "Clean", "Vintage 12-Bit", "Vintage 8-Bit", "Tape" };

namespace
{
    // Factory sounds change only the "playing" side (envelopes, filter, LFO, character, tempo sync...),
    // never the sample itself, its root, start/end, loop points or slices.
    const std::vector<velvet::FactoryPreset>& presets()
    {
        static const std::vector<velvet::FactoryPreset> list {
            { "Init", {} },
            { "Lo-Fi Chop",            { { "character", 1 }, { "drive", 20 }, { "ftype", 1 }, { "cutoff", 9000 }, { "gain", -1.5f } } },
            { "Vintage 12-Bit Drums",  { { "character", 1 }, { "drive", 30 }, { "velamp", 40 }, { "gain", -2.0f } } },
            { "Crunchy 8-Bit",         { { "character", 2 }, { "drive", 45 }, { "gain", -2.2f } } },
            { "Tape Warmth",           { { "character", 3 }, { "drive", 25 }, { "ftype", 1 }, { "cutoff", 14000 }, { "gain", -1.0f } } },
            { "Soft Pad",              { { "attack", 0.8f }, { "release", 2.5f }, { "ftype", 2 }, { "cutoff", 3500 }, { "lfodest", 1 }, { "lfoamt", 15 }, { "lforate", 0.3f }, { "gain", 2.0f } } },
            { "Plucked Keys",          { { "decay", 0.6f }, { "sustain", 30 }, { "release", 0.4f }, { "ftype", 1 }, { "cutoff", 2500 }, { "fenv", 50 }, { "fdecay", 0.4f }, { "gain", 6.5f } } },
            { "Vocal Chop",            { { "attack", 0.005f }, { "release", 0.12f }, { "ftype", 4 }, { "cutoff", 250 }, { "choke", 1 }, { "gain", 1.5f } } },
            { "Mono Bass Glide",       { { "voice", 1 }, { "glide", 80 }, { "ftype", 2 }, { "cutoff", 900 }, { "reso", 30 }, { "velamp", 30 }, { "gain", 1.5f } } },
            { "Wobble Filter",         { { "ftype", 2 }, { "cutoff", 800 }, { "reso", 50 }, { "lfodest", 1 }, { "lfoamt", 60 }, { "lforate", 4 }, { "gain", 3.0f } } },
            { "Tremolo Gate",          { { "lfodest", 2 }, { "lfoamt", 80 }, { "lfoshape", 3 }, { "lforate", 8 }, { "gain", 2.0f } } },
            { "Warped Loop",           { { "warp", 2 }, { "stretchmode", 0 } } },
            { "Turntable Loop",        { { "warp", 1 } } },
            { "Reverse Swell",         { { "reverse", 1 }, { "attack", 0.3f }, { "release", 0.6f } } },
            { "Velocity Dynamic Hits", { { "velamp", 100 }, { "velstart", 40 }, { "fvel", 50 }, { "ftype", 1 }, { "cutoff", 6000 } } },
            { "Choked Slices",         { { "choke", 1 }, { "release", 0.05f } } },
        };
        return list;
    }
    bool isSampleParam (const juce::String& id)
    {
        for (auto* k : { "mode", "root", "start", "end", "loop", "loopstart", "loopend", "xfade", "srcbpm", "slices", "sens" })
            if (id == k) return true;
        return false;
    }

    juce::String noteName (int n) { return juce::MidiMessage::getMidiNoteName (n, true, true, 4); }
    juce::String secText (float s) { return s < 1.0f ? juce::String (juce::roundToInt (s * 1000.0f)) + " ms" : juce::String (s, 2) + " s"; }
}

VelvetSamplerAudioProcessor::VelvetSamplerAudioProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createLayout())
{
    formats.registerBasicFormats();
    startTimerHz (10);
}

juce::AudioProcessorValueTreeState::ParameterLayout VelvetSamplerAudioProcessor::createLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    using Range = juce::NormalisableRange<float>;
    using Attr = juce::AudioParameterFloatAttributes;
    auto pct = Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; });
    auto bip = Attr().withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + juce::String (juce::roundToInt (v)) + " %"; });
    auto sec = Attr().withStringFromValueFunction ([] (float v, int) { return secText (v); });
    auto add = [&] (auto p) { params.push_back (std::move (p)); };
    auto timeRange = [] (float lo, float hi, float centre) { Range r (lo, hi, 0.0001f); r.setSkewForCentre (centre); return r; };

    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "mode", 1 }, "Mode", modeNames, 0));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "root", 1 }, "Root Key", Range (0.0f, 127.0f, 1.0f), 60.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return noteName (juce::roundToInt (v)); })));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "transpose", 1 }, "Transpose", Range (-24.0f, 24.0f, 1.0f), 0.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + juce::String (juce::roundToInt (v)) + " st"; })));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "fine", 1 }, "Fine", Range (-100.0f, 100.0f, 0.1f), 0.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + juce::String (v, 1) + " ct"; })));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "bend", 1 }, "Bend Range", Range (0.0f, 24.0f, 1.0f), 2.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " st"; })));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "start", 1 }, "Start", Range (0.0f, 1.0f, 0.00001f), 0.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "end", 1 }, "End", Range (0.0f, 1.0f, 0.00001f), 1.0f, pct));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "loop", 1 }, "Loop", loopNames, 0));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "loopstart", 1 }, "Loop Start", Range (0.0f, 1.0f, 0.00001f), 0.25f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "loopend", 1 }, "Loop End", Range (0.0f, 1.0f, 0.00001f), 1.0f, pct));
    Range xf (0.0f, 500.0f, 0.1f); xf.setSkewForCentre (40.0f);
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "xfade", 1 }, "Loop Crossfade", xf, 30.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " ms"; })));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "reverse", 1 }, "Reverse", juce::StringArray { "Off", "On" }, 0));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "voice", 1 }, "Voice Mode", voiceNames, 0));
    Range gl (0.0f, 2000.0f, 0.1f); gl.setSkewForCentre (150.0f);
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "glide", 1 }, "Glide", gl, 60.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " ms"; })));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "velamp", 1 }, "Velocity", Range (0.0f, 100.0f, 0.1f), 70.0f, pct));

    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "attack", 1 },  "Attack",  timeRange (0.0005f, 10.0f, 0.3f), 0.002f, sec));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "decay", 1 },   "Decay",   timeRange (0.005f, 15.0f, 0.6f), 0.3f, sec));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "sustain", 1 }, "Sustain", Range (0.0f, 100.0f, 0.1f), 100.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "release", 1 }, "Release", timeRange (0.005f, 15.0f, 0.6f), 0.25f, sec));

    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "ftype", 1 }, "Filter Type", filterNames, 0));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "cutoff", 1 }, "Cutoff", logRange (20.0f, 20000.0f), 20000.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return hzText (v); })));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "reso", 1 }, "Resonance", Range (0.0f, 100.0f, 0.1f), 10.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "fenv", 1 }, "Filter Env", Range (-100.0f, 100.0f, 0.1f), 0.0f, bip));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "keytrack", 1 }, "Key Track", Range (0.0f, 100.0f, 0.1f), 0.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "fvel", 1 }, "Filter Velocity", Range (0.0f, 100.0f, 0.1f), 0.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "fattack", 1 },  "Filter Attack",  timeRange (0.0005f, 10.0f, 0.3f), 0.005f, sec));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "fdecay", 1 },   "Filter Decay",   timeRange (0.005f, 15.0f, 0.6f), 0.4f, sec));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "fsustain", 1 }, "Filter Sustain", Range (0.0f, 100.0f, 0.1f), 0.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "frelease", 1 }, "Filter Release", timeRange (0.005f, 15.0f, 0.6f), 0.3f, sec));

    Range lr (0.05f, 20.0f, 0.01f); lr.setSkewForCentre (3.0f);
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "lforate", 1 }, "LFO Rate", lr, 4.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 2) + " Hz"; })));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "lfoshape", 1 }, "LFO Shape", lfoShapeNames, 0));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "lfodest", 1 }, "LFO Destination", lfoDestNames, 0));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "lfoamt", 1 }, "LFO Amount", Range (0.0f, 100.0f, 0.1f), 0.0f, pct));

    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "slices", 1 }, "Slices", sliceNames, 0));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "sens", 1 }, "Slice Sensitivity", Range (0.0f, 100.0f, 0.1f), 50.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "gain", 1 }, "Gain", Range (-36.0f, 12.0f, 0.1f), 0.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + juce::String (v, 1) + " dB"; })));
    // 2.0 (appended so older projects keep their parameter order)
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "warp", 1 }, "Tempo Sync", warpNames, 0));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "srcbpm", 1 }, "Sample BPM", Range (40.0f, 240.0f, 0.01f), 120.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 2) + " BPM"; })));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "stretchmode", 1 }, "Stretch Mode", stretchNames, 1));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "choke", 1 }, "Choke", juce::StringArray { "Off", "On" }, 0));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "character", 1 }, "Character", characterNames, 0));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "drive", 1 }, "Drive", Range (0.0f, 100.0f, 0.1f), 0.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "velstart", 1 }, "Velocity Start", Range (0.0f, 100.0f, 0.1f), 0.0f, pct));
    return { params.begin(), params.end() };
}

float VelvetSamplerAudioProcessor::getParam (const char* id) const
{
    if (auto* v = apvts.getRawParameterValue (id)) return v->load();
    jassertfalse;
    return 0.0f;
}

void VelvetSamplerAudioProcessor::setParam (const char* id, float plain)
{
    if (auto* p = apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (plain));
        p->endChangeGesture();
    }
}

smp::Params VelvetSamplerAudioProcessor::readParams() const
{
    smp::Params p;
    p.mode = (int) getParam ("mode");
    p.root = juce::roundToInt (getParam ("root"));
    p.transpose = getParam ("transpose");
    p.fine = getParam ("fine");
    p.bendRange = getParam ("bend");
    p.start = getParam ("start");
    p.end = juce::jmax (p.start + 0.0005f, getParam ("end"));
    p.loopMode = (int) getParam ("loop");
    p.loopStart = getParam ("loopstart");
    p.loopEnd = juce::jmax (p.loopStart + 0.0005f, getParam ("loopend"));
    p.xfadeMs = getParam ("xfade");
    p.reverse = getParam ("reverse") > 0.5f;
    p.voiceMode = (int) getParam ("voice");
    p.glideMs = getParam ("glide");
    p.velAmp = getParam ("velamp") / 100.0f;
    p.a = getParam ("attack"); p.d = getParam ("decay"); p.s = getParam ("sustain") / 100.0f; p.r = getParam ("release");
    p.filterType = (int) getParam ("ftype");
    p.cutoff = getParam ("cutoff");
    p.reso = getParam ("reso") / 100.0f;
    p.fenv = getParam ("fenv") / 100.0f;
    p.keytrack = getParam ("keytrack") / 100.0f;
    p.fvel = getParam ("fvel") / 100.0f;
    p.fa = getParam ("fattack"); p.fd = getParam ("fdecay"); p.fs = getParam ("fsustain") / 100.0f; p.fr = getParam ("frelease");
    p.lfoRate = getParam ("lforate");
    p.lfoShape = (int) getParam ("lfoshape");
    p.lfoDest = (int) getParam ("lfodest");
    p.lfoAmt = getParam ("lfoamt") / 100.0f;
    p.gainDb = getParam ("gain");
    p.warp = juce::jlimit (0, 2, (int) getParam ("warp"));
    p.srcBpm = getParam ("srcbpm");
    p.hostBpm = (float) hostBpm;
    p.stretchMode = juce::jlimit (0, 2, (int) getParam ("stretchmode"));
    p.choke = getParam ("choke") > 0.5f;
    p.character = juce::jlimit (0, 3, (int) getParam ("character"));
    p.drive = getParam ("drive") / 100.0f;
    p.velStart = getParam ("velstart") / 100.0f;
    return p;
}

//==============================================================================
bool VelvetSamplerAudioProcessor::isSupportedFile (const juce::String& path) const
{
    return formats.findFormatForFileExtension (juce::File (path).getFileExtension()) != nullptr;
}

bool VelvetSamplerAudioProcessor::loadFile (const juce::File& f, juce::String* error, bool fromUser)
{
    auto fail = [&] (const juce::String& msg) { lastError = msg; if (error) *error = msg; return false; };
    if (! f.existsAsFile()) return fail ("File not found: " + f.getFileName());
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (f));
    if (reader == nullptr) return fail ("Unsupported file: " + f.getFileName());
    if (! installFromReader (*reader, f.getFileNameWithoutExtension(), f.getFullPathName(), fromUser))
        return fail ("File is empty: " + f.getFileName());
    return true;
}

bool VelvetSamplerAudioProcessor::installFromReader (juce::AudioFormatReader& reader, const juce::String& name, const juce::String& path, bool fromUser)
{
    const auto maxFrames = (juce::int64) (reader.sampleRate * 600.0);   // 10 minutes
    const int n = (int) juce::jmin (reader.lengthInSamples, maxFrames);
    if (n < 16) return false;

    juce::AudioBuffer<float> buf ((int) juce::jlimit (1u, 2u, reader.numChannels), n);
    reader.read (&buf, 0, n, 0, true, buf.getNumChannels() > 1);
    auto s = smp::analysis::makeSample (buf, reader.sampleRate, name, path);

    if (currentSample != nullptr) retired.push_back (currentSample);
    currentSample = s;
    {
        const juce::SpinLock::ScopedLockType sl (swapLock);
        pendingForAudio = s;
        hasPending.store (true);
    }
    apvts.state.setProperty ("samplePath", path, nullptr);
    lastError.clear();
    sampleVersion.fetch_add (1);
    if (fromUser)
    {
        // a new sample starts with neutral slice settings and, for loops, its own tempo
        for (int i = 0; i < smp::kMaxSlices; ++i) setSliceSetting (i, 0.0f, 0.0f, false);
        if (s->detectedBpm > 0.0) setParam ("srcbpm", (float) s->detectedBpm);
    }
    refreshSlices();
    return true;
}

void VelvetSamplerAudioProcessor::setSliceSetting (int slice, float semis, float gainDb, bool reversed)
{
    if (slice < 0 || slice >= smp::kMaxSlices) return;
    auto tree = apvts.state.getOrCreateChildWithName ("SLICES", nullptr);
    tree.setProperty ("t" + juce::String (slice), semis, nullptr);
    tree.setProperty ("g" + juce::String (slice), gainDb, nullptr);
    tree.setProperty ("r" + juce::String (slice), reversed, nullptr);
    engine.sliceSemis[(size_t) slice].store (semis);
    engine.sliceGainDb[(size_t) slice].store (gainDb);
    engine.sliceRev[(size_t) slice].store (reversed);
}

void VelvetSamplerAudioProcessor::syncSlicesFromState()
{
    auto tree = apvts.state.getChildWithName ("SLICES");
    for (int i = 0; i < smp::kMaxSlices; ++i)
    {
        const auto k = juce::String (i);
        engine.sliceSemis[(size_t) i].store (tree.isValid() ? juce::jlimit (-24.0f, 24.0f, (float) tree.getProperty ("t" + k, 0.0f)) : 0.0f);
        engine.sliceGainDb[(size_t) i].store (tree.isValid() ? juce::jlimit (-48.0f, 12.0f, (float) tree.getProperty ("g" + k, 0.0f)) : 0.0f);
        engine.sliceRev[(size_t) i].store (tree.isValid() && (bool) tree.getProperty ("r" + k, false));
    }
}

void VelvetSamplerAudioProcessor::detectRoot()
{
    if (currentSample == nullptr || currentSample->detectedHz <= 0.0) return;
    const double midi = 69.0 + 12.0 * std::log2 (currentSample->detectedHz / 440.0);
    const int root = juce::jlimit (0, 127, juce::roundToInt (midi));
    const double cents = (midi - root) * 100.0;
    setParam ("root", (float) root);
    setParam ("fine", (float) juce::jlimit (-100.0, 100.0, -cents));   // compensate so the root plays in tune
}

void VelvetSamplerAudioProcessor::refreshSlices()
{
    auto& e = engine;
    if (currentSample == nullptr) { e.sliceCount.store (0); return; }
    static const int divs[5] = { 0, 4, 8, 16, 32 };
    int out[smp::kMaxSlices + 1];
    const float st = getParam ("start"), en = juce::jmax (st + 0.0005f, getParam ("end"));
    const int count = smp::analysis::computeSlices (*currentSample, divs[juce::jlimit (0, 4, (int) getParam ("slices"))],
                                                    getParam ("sens") / 100.0f, st, en, out);
    for (int i = 0; i <= count; ++i) e.slicePos[(size_t) i].store (out[i]);
    e.sliceCount.store (count);
    lastSens = getParam ("sens"); lastSlices = (int) getParam ("slices"); lastStart = st; lastEnd = en;
}

void VelvetSamplerAudioProcessor::timerCallback()
{
    // free samples the audio thread no longer uses
    retired.erase (std::remove_if (retired.begin(), retired.end(), [] (const smp::SampleData::Ptr& p) { return p->getReferenceCount() <= 1; }),
                   retired.end());
    if (getParam ("sens") != lastSens || (int) getParam ("slices") != lastSlices || getParam ("start") != lastStart
        || juce::jmax (getParam ("start") + 0.0005f, getParam ("end")) != lastEnd)
        refreshSlices();
}

//==============================================================================
bool VelvetSamplerAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void VelvetSamplerAudioProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate);
    engine.setParams (readParams());
    keyboardState.reset();
}

void VelvetSamplerAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();
    if (n == 0 || buffer.getNumChannels() == 0) return;

    if (hasPending.load())
    {
        const juce::SpinLock::ScopedTryLockType tl (swapLock);
        if (tl.isLocked())
        {
            engine.setSample (pendingForAudio);   // old pointer is released here; the message thread frees the memory
            pendingForAudio = nullptr;
            hasPending.store (false);
        }
    }

    keyboardState.processNextMidiBuffer (midi, 0, n, true);
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto bpm = pos->getBpm()) if (*bpm > 1.0) hostBpm = *bpm;
    engine.setParams (readParams());

    float* L = buffer.getWritePointer (0);
    float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    int pos = 0;
    for (const auto meta : midi)
    {
        const int at = juce::jlimit (0, n, meta.samplePosition);
        if (at > pos) { engine.render (L, R, pos, at - pos); pos = at; }
        engine.handleMidi (meta.getMessage());
    }
    if (pos < n) engine.render (L, R, pos, n - pos);
}

juce::AudioProcessorEditor* VelvetSamplerAudioProcessor::createEditor() { return new VelvetSamplerAudioProcessorEditor (*this); }

// The sample's audio travels inside the project (FLAC, up to ~3 minutes), so the project still opens
// with its sound when the file was moved, renamed or the project was sent to another computer.
static constexpr double kEmbedMaxSeconds = 180.0;

void VelvetSamplerAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("stateVersion", 2, nullptr);
    state.removeProperty ("sampleData", nullptr);
    if (auto s = currentSample; s != nullptr && s->numFrames / s->sampleRate <= kEmbedMaxSeconds)
    {
        if (embedCache.getSize() == 0 || embedVersion != sampleVersion.load())
        {
            embedCache.reset();
            juce::FlacAudioFormat flac;
            auto* mos = new juce::MemoryOutputStream (embedCache, false);
            const double rate = juce::jlimit (8000.0, 192000.0, s->sampleRate);   // FLAC caps the rate
            std::unique_ptr<juce::AudioFormatWriter> w (flac.createWriterFor (mos, rate, (unsigned int) s->numChannels, 24, {}, 5));
            if (w != nullptr)
            {
                const float* chans[2] = { s->channel (0, false), s->channel (juce::jmin (1, s->numChannels - 1), false) };
                w->writeFromFloatArrays (chans, s->numChannels, s->numFrames);
                w.reset();
            }
            else { delete mos; embedCache.reset(); }
            embedVersion = sampleVersion.load();
        }
        if (embedCache.getSize() > 0)
        {
            state.setProperty ("sampleData", embedCache.toBase64Encoding(), nullptr);
            state.setProperty ("sampleName", s->name, nullptr);
        }
    }
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void VelvetSamplerAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    auto tree = juce::ValueTree::fromXml (*xml);
    const juce::String embedded = tree.getProperty ("sampleData").toString();
    const juce::String embeddedName = tree.getProperty ("sampleName").toString();
    tree.removeProperty ("sampleData", nullptr);
    apvts.replaceState (tree);
    currentPreset = juce::jlimit (0, getNumPrograms() - 1, (int) apvts.state.getProperty ("preset", 0));
    syncSlicesFromState();
    const juce::String path = apvts.state.getProperty ("samplePath").toString();
    juce::File f (path);
    if (path.isNotEmpty() && f.existsAsFile() && loadFile (f, nullptr, false)) return;
    if (embedded.isNotEmpty())
    {
        juce::MemoryBlock mb;
        if (mb.fromBase64Encoding (embedded))
        {
            juce::FlacAudioFormat flac;
            std::unique_ptr<juce::AudioFormatReader> r (flac.createReaderFor (new juce::MemoryInputStream (mb, true), true));
            if (r != nullptr && installFromReader (*r, embeddedName.isNotEmpty() ? embeddedName : f.getFileNameWithoutExtension(), path, false))
            {
                apvts.state.setProperty ("samplePath", path, nullptr);   // keep looking for the original next time
                return;
            }
        }
    }
    if (path.isNotEmpty()) lastError = "Missing sample: " + f.getFileName();
}

int VelvetSamplerAudioProcessor::getNumPrograms() { return (int) presets().size(); }
const juce::String VelvetSamplerAudioProcessor::getProgramName (int i) { return presets()[(size_t) juce::jlimit (0, getNumPrograms() - 1, i)].name; }
void VelvetSamplerAudioProcessor::setCurrentProgram (int i)
{
    currentPreset = juce::jlimit (0, getNumPrograms() - 1, i);
    for (auto* prm : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
            if (! isSampleParam (rp->getParameterID())) rp->setValueNotifyingHost (rp->getDefaultValue());
    for (const auto& [id, value] : presets()[(size_t) currentPreset].values)
        if (auto* rp = apvts.getParameter (id)) rp->setValueNotifyingHost (rp->convertTo0to1 (value));
    apvts.state.setProperty ("preset", currentPreset, nullptr);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VelvetSamplerAudioProcessor(); }
