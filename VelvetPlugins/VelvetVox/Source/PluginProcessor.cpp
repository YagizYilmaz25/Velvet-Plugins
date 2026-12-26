#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "VoxArtists.h"

const juce::StringArray VelvetVoxAudioProcessor::styleNames { "Pop", "Rap", "Rock", "R&B", "Akustik", "Podcast" };
const juce::StringArray VelvetVoxAudioProcessor::verbNames  { "Plate", "Room", "Chamber", "Hall" };
const juce::StringArray VelvetVoxAudioProcessor::delayNames { "1/16", "1/8", "1/8.", "1/4", "1/4.", "1/2" };
const juce::StringArray VelvetVoxAudioProcessor::compStyleNames { "Temiz", "FET", "Opto" };
const juce::StringArray VelvetVoxAudioProcessor::satTypeNames { juce::String::fromUTF8 ("Tüp"), "Bant", "Konsol" };
const juce::StringArray VelvetVoxAudioProcessor::dsModeNames { "Tiz bant", juce::String::fromUTF8 ("Tüm ses") };

juce::StringArray VelvetVoxAudioProcessor::tuneKeyNames()
{
    juce::StringArray k { "Oto" };
    for (int i = 0; i < 12; ++i) k.add (vtune::noteName (i));
    return k;
}

juce::StringArray VelvetVoxAudioProcessor::artistNames()
{
    juce::StringArray n { juce::String::fromUTF8 ("Stil ayarı") };
    for (const auto& a : vox::artists()) n.add (styleNames[a.style] + ": " + juce::String::fromUTF8 (a.name));
    return n;
}

namespace
{
    juce::StringArray defaultNotes()
    {
        return { juce::String::fromUTF8 ("Henüz dinlemedim: genel ayarlar açık."),
                 juce::String::fromUTF8 ("LEARN'e bas, vokali 8 saniye çal: zinciri sesine göre kurayım.") };
    }
}

namespace
{
    juce::NormalisableRange<float> logRange (float lo, float hi)
    {
        return { lo, hi,
                 [] (float s, float e, float x) { return s * std::pow (e / s, x); },
                 [] (float s, float e, float v) { return std::log (v / s) / std::log (e / s); },
                 [] (float s, float e, float v) { return juce::jlimit (s, e, v); } };
    }
    juce::String hzText (float hz) { return hz >= 1000.0f ? juce::String (hz / 1000.0f, 2) + " kHz" : juce::String (juce::roundToInt (hz)) + " Hz"; }
    juce::String dbText (float v)  { return (v > 0.05f ? "+" : "") + juce::String (v, 1) + " dB"; }
    juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }

    // every float parameter: id, plain value <-> Settings field
    struct FloatMap { const char* id; float vox::Settings::* field; float scale; };
    const std::vector<FloatMap>& floatMap()
    {
        using S = vox::Settings;
        static const std::vector<FloatMap> m {
            { "input", &S::inputDb, 1 }, { "output", &S::outDb, 1 },
            { "gate_thr", &S::gateThrDb, 1 }, { "gate_range", &S::gateRangeDb, 1 },
            { "hpf", &S::hpfHz, 1 }, { "mud_f", &S::mudHz, 1 }, { "mud_g", &S::mudDb, 1 },
            { "nasal_f", &S::nasalHz, 1 }, { "nasal_g", &S::nasalDb, 1 }, { "harsh_f", &S::harshHz, 1 }, { "harsh_g", &S::harshDb, 1 },
            { "ds_f", &S::dsHz, 1 }, { "ds_thr", &S::dsThrDb, 1 }, { "ds_range", &S::dsRangeDb, 1 },
            { "comp_thr", &S::compThrDb, 1 }, { "comp_ratio", &S::compRatio, 1 }, { "comp_att", &S::compAttMs, 1 }, { "comp_rel", &S::compRelMs, 1 },
            { "leveler", &S::leveler, 100 }, { "sat_drive", &S::satDrive, 100 },
            { "body", &S::bodyDb, 1 }, { "pres_f", &S::presenceHz, 1 }, { "pres_g", &S::presenceDb, 1 }, { "air", &S::airDb, 1 },
            { "verb_mix", &S::verbMix, 100 }, { "verb_decay", &S::verbDecay, 1 }, { "verb_pre", &S::verbPreMs, 1 },
            { "dly_mix", &S::dlyMix, 100 }, { "dly_fb", &S::dlyFb, 100 },
            { "comp_mix", &S::compMix, 100 }, { "harsh_dyn", &S::harshDyn, 100 },
            { "dbl_mix", &S::dblMix, 100 }, { "dbl_width", &S::dblWidth, 100 },
        };
        return m;
    }
    struct BoolMap { const char* id; bool vox::Settings::* field; };
    const std::vector<BoolMap>& boolMap()
    {
        using S = vox::Settings;
        static const std::vector<BoolMap> m {
            { "gate_on", &S::gateOn }, { "clean_on", &S::cleanOn }, { "ds_on", &S::dsOn }, { "comp_on", &S::compOn },
            { "sat_on", &S::satOn }, { "tone_on", &S::toneOn }, { "verb_on", &S::verbOn }, { "dly_on", &S::dlyOn }, { "limit_on", &S::limitOn },
            { "dbl_on", &S::dblOn }, { "ds_listen", &S::dsListen },
        };
        return m;
    }
}

//==============================================================================
VelvetVoxAudioProcessor::VelvetVoxAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createLayout())
{
    notes = defaultNotes();
    status = u8 ("Hazır");
    worker.startThread (juce::Thread::Priority::low);
    startTimerHz (15);
}

VelvetVoxAudioProcessor::~VelvetVoxAudioProcessor()
{
    stopTimer();
    worker.stopThread (4000);
}

juce::AudioProcessorValueTreeState::ParameterLayout VelvetVoxAudioProcessor::createLayout()
{
    // the defaults are the chain built for a typical voice in the Pop style
    const auto d = vox::buildChain (vox::defaultProfile(), vox::Pop, 1.0f).s;

    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    using Range = juce::NormalisableRange<float>;
    using Attr = juce::AudioParameterFloatAttributes;
    auto add = [&] (auto p) { params.push_back (std::move (p)); };
    auto db  = Attr().withStringFromValueFunction ([] (float v, int) { return dbText (v); });
    auto hz  = Attr().withStringFromValueFunction ([] (float v, int) { return hzText (v); });
    auto pct = Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; });
    auto ms  = Attr().withStringFromValueFunction ([] (float v, int) { return (v < 10.0f ? juce::String (v, 1) : juce::String (juce::roundToInt (v))) + " ms"; });
    auto fl  = [&] (const char* id, const char* name, Range r, float def, Attr a)
    { add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name, r, juce::jlimit (r.start, r.end, def), a)); };
    auto bl  = [&] (const char* id, const char* name, bool def) { add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, def)); };

    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "style", 1 }, "Style", styleNames, 0));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "artist", 1 }, "Tone Preset", artistNames(), 0));
    fl ("intensity", "Intensity", Range (0.0f, 150.0f, 0.1f), 100.0f, pct);
    fl ("input",  "Input",  Range (-24.0f, 24.0f, 0.1f), d.inputDb, db);
    fl ("output", "Output", Range (-24.0f, 12.0f, 0.1f), d.outDb, db);
    bl ("limit_on", "Limiter", d.limitOn);

    bl ("gate_on", "Gate On", d.gateOn);
    fl ("gate_thr", "Gate Threshold", Range (-80.0f, -20.0f, 0.1f), d.gateThrDb, Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " dB"; }));
    fl ("gate_range", "Gate Range", Range (0.0f, 30.0f, 0.1f), d.gateRangeDb, Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " dB"; }));

    bl ("clean_on", "Clean EQ On", d.cleanOn);
    fl ("hpf", "Low Cut", logRange (20.0f, 300.0f), d.hpfHz, Attr().withStringFromValueFunction ([] (float v, int) { return v <= 20.5f ? juce::String ("Off") : hzText (v); }));
    fl ("mud_f", "Mud Freq", logRange (120.0f, 700.0f), d.mudHz, hz);
    fl ("mud_g", "Mud", Range (-12.0f, 6.0f, 0.1f), d.mudDb, db);
    fl ("nasal_f", "Nasal Freq", logRange (500.0f, 2500.0f), d.nasalHz, hz);
    fl ("nasal_g", "Nasal", Range (-12.0f, 6.0f, 0.1f), d.nasalDb, db);
    fl ("harsh_f", "Harsh Freq", logRange (1500.0f, 7000.0f), d.harshHz, hz);
    fl ("harsh_g", "Harsh", Range (-12.0f, 6.0f, 0.1f), d.harshDb, db);

    bl ("ds_on", "De-Esser On", d.dsOn);
    fl ("ds_f", "De-Ess Freq", logRange (3000.0f, 12000.0f), d.dsHz, hz);
    fl ("ds_thr", "De-Ess Threshold", Range (-30.0f, 10.0f, 0.1f), d.dsThrDb, Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " dB"; }));
    fl ("ds_range", "De-Ess Range", Range (0.0f, 18.0f, 0.1f), d.dsRangeDb, Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " dB"; }));

    bl ("comp_on", "Compressor On", d.compOn);
    fl ("comp_thr", "Comp Threshold", Range (-50.0f, 0.0f, 0.1f), d.compThrDb, Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " dB"; }));
    Range ratio (1.0f, 20.0f, 0.01f); ratio.setSkewForCentre (4.0f);
    fl ("comp_ratio", "Comp Ratio", ratio, d.compRatio, Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " : 1"; }));
    fl ("comp_att", "Comp Attack", logRange (0.1f, 100.0f), d.compAttMs, ms);
    fl ("comp_rel", "Comp Release", logRange (20.0f, 1000.0f), d.compRelMs, ms);
    fl ("leveler", "Leveler", Range (0.0f, 100.0f, 0.1f), d.leveler * 100.0f, pct);

    bl ("sat_on", "Saturation On", d.satOn);
    fl ("sat_drive", "Saturation", Range (0.0f, 100.0f, 0.1f), d.satDrive * 100.0f, pct);

    bl ("tone_on", "Tone EQ On", d.toneOn);
    fl ("body", "Body", Range (-6.0f, 6.0f, 0.1f), d.bodyDb, db);
    fl ("pres_f", "Presence Freq", logRange (2000.0f, 8000.0f), d.presenceHz, hz);
    fl ("pres_g", "Presence", Range (-6.0f, 9.0f, 0.1f), d.presenceDb, db);
    fl ("air", "Air", Range (-6.0f, 9.0f, 0.1f), d.airDb, db);

    bl ("verb_on", "Reverb On", d.verbOn);
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "verb_type", 1 }, "Reverb Type", verbNames, d.verbType));
    fl ("verb_mix", "Reverb Send", Range (0.0f, 100.0f, 0.1f), d.verbMix * 100.0f, pct);
    fl ("verb_decay", "Reverb Decay", logRange (0.3f, 6.0f), d.verbDecay, Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 2) + " s"; }));
    fl ("verb_pre", "Reverb Pre-Delay", Range (0.0f, 150.0f, 0.1f), d.verbPreMs, ms);

    bl ("dly_on", "Delay On", d.dlyOn);
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "dly_div", 1 }, "Delay Time", delayNames, d.dlyDiv));
    fl ("dly_mix", "Delay Send", Range (0.0f, 100.0f, 0.1f), d.dlyMix * 100.0f, pct);
    fl ("dly_fb", "Delay Feedback", Range (0.0f, 90.0f, 0.1f), d.dlyFb * 100.0f, pct);

    // pitch correction at the start of the chain (Velvet Tune engine), added in 1.2
    bl ("tune_on", "Tune On", false);
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "tune_key", 1 }, "Tune Key", tuneKeyNames(), 0));
    {
        juce::StringArray sc;
        for (const auto& x : vtune::scales()) sc.add (juce::String::fromUTF8 (x.name));
        add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "tune_scale", 1 }, "Tune Scale", sc, vtune::kScaleMajor));
    }
    Range speed (0.0f, 400.0f, 0.1f); speed.setSkewForCentre (40.0f);
    fl ("tune_speed", "Tune Speed", speed, 20.0f, Attr().withStringFromValueFunction ([] (float v, int)
        { return v < 0.5f ? juce::String::fromUTF8 ("0 ms (sert)") : (v < 10.0f ? juce::String (v, 1) : juce::String (juce::roundToInt (v))) + " ms"; }));
    fl ("tune_humanize", "Tune Humanize", Range (0.0f, 100.0f, 0.1f), 20.0f, pct);
    fl ("tune_amount", "Tune Amount", Range (0.0f, 100.0f, 0.1f), 100.0f, pct);

    // ---- added in 1.4 (appended; projects saved before get the neutral values, see setStateInformation) ----
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "comp_style", 1 }, "Comp Style", compStyleNames, d.compStyle));
    fl ("comp_mix", "Comp Mix", Range (0.0f, 100.0f, 0.1f), d.compMix * 100.0f, pct);
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "sat_type", 1 }, "Saturation Type", satTypeNames, d.satType));
    fl ("harsh_dyn", "Harsh Dynamic", Range (0.0f, 100.0f, 0.1f), d.harshDyn * 100.0f, pct);
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "ds_mode", 1 }, "De-Ess Mode", dsModeNames, d.dsMode));
    bl ("ds_listen", "De-Ess Listen", false);
    bl ("dbl_on", "Doubler On", d.dblOn);
    fl ("dbl_mix", "Doubler Mix", Range (0.0f, 100.0f, 0.1f), d.dblMix * 100.0f, pct);
    fl ("dbl_width", "Doubler Width", Range (0.0f, 100.0f, 0.1f), d.dblWidth * 100.0f, pct);
    fl ("tune_flex", "Tune Flex", Range (0.0f, 100.0f, 0.1f), 0.0f, pct);
    fl ("tune_vibrato", "Tune Vibrato", Range (-100.0f, 100.0f, 0.1f), 0.0f, Attr().withStringFromValueFunction ([] (float v, int)
        { const int x = juce::roundToInt (v); return x == 0 ? juce::String::fromUTF8 ("doğal") : (x > 0 ? "+" : "") + juce::String (x) + " %"; }));
    return { params.begin(), params.end() };
}

float VelvetVoxAudioProcessor::getParam (const char* id) const
{
    if (auto* v = apvts.getRawParameterValue (id)) return v->load();
    jassertfalse;
    return 0.0f;
}

vox::Settings VelvetVoxAudioProcessor::readSettings() const
{
    vox::Settings s;
    for (const auto& m : floatMap()) s.*(m.field) = getParam (m.id) / m.scale;
    for (const auto& m : boolMap())  s.*(m.field) = getParam (m.id) > 0.5f;
    s.verbType = (int) getParam ("verb_type");
    s.dlyDiv = (int) getParam ("dly_div");
    s.compStyle = (int) getParam ("comp_style");
    s.satType = (int) getParam ("sat_type");
    s.dsMode = (int) getParam ("ds_mode");
    return s;
}

void VelvetVoxAudioProcessor::setParamGesture (const char* id, float plain)
{
    if (auto* p = apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (plain));
        p->endChangeGesture();
    }
}

void VelvetVoxAudioProcessor::applyToParameters (const vox::BuildResult& br, bool includeSwitches)
{
    auto set = [this] (const char* id, float plain)
    {
        if (auto* p = apvts.getParameter (id))
        {
            const float v = p->convertTo0to1 (plain);
            if (std::abs (v - p->getValue()) < 1.0e-6f) return;
            p->beginChangeGesture();
            p->setValueNotifyingHost (v);
            p->endChangeGesture();
        }
    };
    for (const auto& m : floatMap()) set (m.id, br.s.*(m.field) * m.scale);
    set ("verb_type", (float) br.s.verbType);
    set ("dly_div", (float) br.s.dlyDiv);
    set ("comp_style", (float) br.s.compStyle);
    set ("sat_type", (float) br.s.satType);
    set ("ds_mode", (float) br.s.dsMode);
    if (includeSwitches)
    {
        set ("verb_on", br.s.verbOn ? 1.0f : 0.0f);
        set ("dly_on", br.s.dlyOn ? 1.0f : 0.0f);
        set ("dbl_on", br.s.dblOn ? 1.0f : 0.0f);
    }
}

//==============================================================================
bool VelvetVoxAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    const auto& in = layouts.getMainInputChannelSet();
    return in == out || (in == juce::AudioChannelSet::mono() && out == juce::AudioChannelSet::stereo());
}

void VelvetVoxAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    maxBlock = juce::jmax (512, samplesPerBlock);
    chain.setSettings (readSettings());
    chain.prepare (sr, maxBlock);
    baseLatency = chain.latencySamples();
    tune.prepare (sr, 2);
    tune.reset();
    tuneWanted.store (getParam ("tune_on") > 0.5f ? 1 : 0);
    tuneRunning = tuneWanted.load();
    setLatencySamples (baseLatency + (tuneRunning ? tune.latencySamples() : 0));

    if (learnState.load() == (int) LearnState::listening)
        learnState.store ((int) LearnState::idle);
    if (learnState.load() == (int) LearnState::idle)
    {
        capture.assign ((size_t) (sr * 25.0), 0.0f);
        capturePos.store (0); captureActive.store (0);
    }
}

void VelvetVoxAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() == 0) return;
    if (getTotalNumInputChannels() == 1 && buffer.getNumChannels() > 1)
        buffer.copyFrom (1, 0, buffer, 0, 0, n);   // mono in -> stereo out
    const bool stereo = buffer.getNumChannels() > 1;

    double bpm = lastBpm.load();
    if (auto* ph = getPlayHead())
        if (const auto pos = ph->getPosition())
            if (const auto b = pos->getBpm()) if (*b > 1.0) bpm = *b;
    lastBpm.store (bpm);

    // ---- learn: record the raw input ----
    if (learnState.load() == (int) LearnState::listening && ! capture.empty())
    {
        int pos = capturePos.load (std::memory_order_relaxed);
        const auto* l = buffer.getReadPointer (0);
        const auto* r = stereo ? buffer.getReadPointer (1) : l;
        double e = 0.0;
        const int take = juce::jmin (n, (int) capture.size() - pos);
        for (int i = 0; i < take; ++i)
        {
            const float m = 0.5f * (l[i] + r[i]);
            capture[(size_t) (pos + i)] = m;
            e += (double) m * m;
        }
        capturePos.store (pos + take, std::memory_order_release);
        if (take > 0 && 10.0 * std::log10 (e / take + 1e-12) > -60.0)
            captureActive.fetch_add (take);
        if (captureActive.load() >= (int) (kLearnTarget * sr) || pos + take >= (int) capture.size())
        {
            learnState.store ((int) LearnState::analysing);
            jobLearn.store (1);
        }
    }

    // ---- pitch correction (first in the chain) ----
    const int want = tuneWanted.load();
    if (want != tuneRunning) { tuneRunning = want; if (want) tune.reset(); }
    if (tuneRunning)
    {
        vtune::Settings ts;
        ts.key = (int) getParam ("tune_key") - 1;
        ts.scale = (int) getParam ("tune_scale");
        ts.speedMs = getParam ("tune_speed");
        ts.humanize = getParam ("tune_humanize") / 100.0f;
        ts.amount = getParam ("tune_amount") / 100.0f;
        ts.flex = getParam ("tune_flex") / 100.0f;
        ts.vibrato = getParam ("tune_vibrato") / 100.0f;
        tune.setSettings (ts);
        const bool monoIn = getTotalNumInputChannels() == 1 || ! stereo;
        float* tch[2] = { buffer.getWritePointer (0), stereo ? buffer.getWritePointer (1) : nullptr };
        tune.process (tch, monoIn ? 1 : 2, n);
        if (monoIn && stereo) buffer.copyFrom (1, 0, buffer, 0, 0, n);
    }

    chain.setSettings (readSettings());
    for (int start = 0; start < n; start += maxBlock)
    {
        const int len = juce::jmin (maxBlock, n - start);
        chain.process (buffer.getWritePointer (0) + start, stereo ? buffer.getWritePointer (1) + start : nullptr, len, bpm);
    }
}

//==============================================================================
void VelvetVoxAudioProcessor::toggleLearn()
{
    const auto st = getLearnState();
    if (st == LearnState::idle)
    {
        if (capture.empty()) { status = u8 ("Önce çalmayı başlat (FL Studio'da play)."); return; }
        capturePos.store (0); captureActive.store (0);
        learnState.store ((int) LearnState::listening);
        status = u8 ("Dinliyorum...");
    }
    else if (st == LearnState::listening)
        finishCapture (true);
}

void VelvetVoxAudioProcessor::finishCapture (bool)
{
    if (captureActive.load() >= (int) (2.0 * sr))
    {
        learnState.store ((int) LearnState::analysing);
        jobLearn.store (1);
    }
    else
    {
        learnState.store ((int) LearnState::idle);
        status = u8 ("Durduruldu: en az 2 saniye şarkı lazım.");
    }
}

float VelvetVoxAudioProcessor::getLearnSeconds() const { return (float) captureActive.load() / (float) sr; }
float VelvetVoxAudioProcessor::getLearnProgress() const { return juce::jlimit (0.0f, 1.0f, getLearnSeconds() / kLearnTarget); }

void VelvetVoxAudioProcessor::requestRebuild()
{
    const int style = (int) getParam ("style");
    const float intensity = getParam ("intensity") / 100.0f;
    const int artist = (int) getParam ("artist");
    const bool styleChanged = style != appliedStyle.load() || artist != appliedArtist.load();
    if (artist != appliedArtist.load() && artist == 0)
    {
        // back to the style's own settings: a pitch correction the previous preset switched on goes off again
        if (const auto* prev = vox::artistFor (appliedArtist.load(), style))
            if (prev->tune.on) setParamGesture ("tune_on", 0.0f);
    }
    if (artist != appliedArtist.load())
        if (const auto* a = vox::artistFor (artist, style))
        {
            // an artist preset brings its pitch correction (on with its speed, or off)
            const auto t = vox::artistTune (*a);
            setParamGesture ("tune_on", t.on ? 1.0f : 0.0f);
            if (t.on)
            {
                setParamGesture ("tune_speed", t.speedMs);
                setParamGesture ("tune_humanize", t.humanize * 100.0f);
                setParamGesture ("tune_amount", t.amount * 100.0f);
            }
        }
    appliedStyle.store (style);
    appliedIntensity.store (intensity);
    appliedArtist.store (artist);
    const auto* art = vox::artistFor (artist, style);

    bool haveClip;
    { std::lock_guard<std::mutex> g (clipLock); haveClip = ! clip.empty(); }
    if (profile.learned && haveClip)
    {
        std::lock_guard<std::mutex> g (resultLock);
        rebuildProfile = profile;
        rebuildStyle = style; rebuildIntensity = intensity; rebuildArtist = artist;
        rebuildSwitches = rebuildSwitches || styleChanged;
        jobRebuild.store (1);
        return;
    }
    auto br = vox::buildChain (profile.learned ? profile : vox::defaultProfile(), style, intensity, art != nullptr ? &art->ref : nullptr);
    applyToParameters (br, styleChanged);
    notes.clear();
    if (profile.learned) for (auto& l : br.notes) notes.add (u8 (l.c_str()));
    else notes = defaultNotes();
    if (art != nullptr) notes.insert (0, u8 (art->name) + ": " + u8 (art->note));
}

void VelvetVoxAudioProcessor::Worker::run()
{
    while (! threadShouldExit())
    {
        wait (40);
        auto& o = owner;
        if (o.jobLearn.exchange (0) == 1)
        {
            const int n = o.capturePos.load (std::memory_order_acquire);
            std::vector<float> c (o.capture.begin(), o.capture.begin() + n);
            auto p = vox::analyse (c.data(), (int) c.size(), o.sr);
            vox::BuildResult br;
            if (p.valid)
            {
                const int st = (int) o.getParam ("style");
                const auto* art = vox::artistFor ((int) o.getParam ("artist"), st);
                br = vox::buildChain (p, st, o.getParam ("intensity") / 100.0f, art != nullptr ? &art->ref : nullptr);
                if (art != nullptr) br.notes.insert (br.notes.begin(), std::string (art->name) + ": " + art->note);
                vox::fitChain (br, c, o.sr, p);
            }
            std::lock_guard<std::mutex> g (o.resultLock);
            o.resultReady = true; o.resultIsLearn = true;
            o.resultProfile = p; o.resultBuild = br; o.resultClip = std::move (c);
            o.resultMessage = juce::String::fromUTF8 (p.message.c_str());
        }
        if (o.jobRebuild.exchange (0) == 1)
        {
            vox::Profile p; int style, artist; float intensity;
            { std::lock_guard<std::mutex> g (o.resultLock); p = o.rebuildProfile; style = o.rebuildStyle; intensity = o.rebuildIntensity; artist = o.rebuildArtist; }
            const auto* art = vox::artistFor (artist, style);
            auto br = vox::buildChain (p, style, intensity, art != nullptr ? &art->ref : nullptr);
            if (art != nullptr) br.notes.insert (br.notes.begin(), std::string (art->name) + ": " + art->note);
            {
                std::lock_guard<std::mutex> g (o.clipLock);
                vox::fitChain (br, o.clip, o.sr, p);
            }
            std::lock_guard<std::mutex> g (o.resultLock);
            o.resultReady = true; o.resultIsLearn = false; o.resultBuild = br;
        }
    }
}

void VelvetVoxAudioProcessor::updateTuneLatency()
{
    const int want = getParam ("tune_on") > 0.5f ? 1 : 0;
    if (want == tuneWanted.load()) return;
    tuneWanted.store (want);
    setLatencySamples (baseLatency + (want ? vtune::Engine::latencyFor (sr, false) : 0));
}

void VelvetVoxAudioProcessor::timerCallback()
{
    updateTuneLatency();
    {
        std::unique_lock<std::mutex> g (resultLock, std::try_to_lock);
        if (g.owns_lock() && pendingProfileLoad)
        {
            pendingProfileLoad = false;
            profile = pendingProfile;
            notes.clear();
            if (profile.learned) notes.addLines (pendingNotes);
            else notes = defaultNotes();
            ++profileVersion;
        }
        if (g.owns_lock() && resultReady)
        {
            resultReady = false;
            if (resultIsLearn)
            {
                if (resultProfile.valid)
                {
                    profile = resultProfile;
                    { std::lock_guard<std::mutex> cg (clipLock); clip = std::move (resultClip); }
                    applyToParameters (resultBuild, true);
                    appliedStyle.store ((int) getParam ("style"));
                    appliedIntensity.store (getParam ("intensity") / 100.0f);
                    appliedArtist.store ((int) getParam ("artist"));
                    notes.clear();
                    for (auto& l : resultBuild.notes) notes.add (u8 (l.c_str()));
                    status = u8 ("Zincir sesine göre kuruldu. Stil ya da yoğunluğu değiştirebilirsin.");
                    ++profileVersion;
                }
                else
                    status = resultMessage;
                learnState.store ((int) LearnState::idle);
            }
            else
            {
                const bool sw = rebuildSwitches;
                rebuildSwitches = false;
                applyToParameters (resultBuild, sw);
                notes.clear();
                for (auto& l : resultBuild.notes) notes.add (u8 (l.c_str()));
            }
        }
    }

    // style / artist / intensity changed by the user -> rebuild the chain from what we learned
    int style = (int) getParam ("style");
    const int artist = (int) getParam ("artist");
    const float intensity = getParam ("intensity") / 100.0f;
    if (appliedStyle.load() < 0) { appliedStyle.store (style); appliedIntensity.store (intensity); appliedArtist.store (artist); return; }
    if (artist > 0 && artist <= (int) vox::artists().size())
    {
        const int artistStyle = vox::artists()[(size_t) artist - 1].style;
        if (artistStyle != style)
        {
            if (artist != appliedArtist.load())   // an artist of another style was picked: follow it
                setParamGesture ("style", (float) artistStyle);
            else                                  // the style was changed: the artist no longer applies
                setParamGesture ("artist", 0.0f);
            return;                               // rebuild on the next tick, with both values settled
        }
    }
    if (style != appliedStyle.load() || artist != appliedArtist.load() || std::abs (intensity - appliedIntensity.load()) > 0.004f)
        requestRebuild();
}

//==============================================================================
juce::AudioProcessorEditor* VelvetVoxAudioProcessor::createEditor() { return new VelvetVoxAudioProcessorEditor (*this); }

void VelvetVoxAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    if (profile.learned)
    {
        auto* pr = xml->createNewChildElement ("VoxProfile");
        pr->setAttribute ("activeSec", profile.activeSec);
        pr->setAttribute ("noise", profile.noiseDb);   pr->setAttribute ("level", profile.levelDb);
        pr->setAttribute ("loud", profile.loudDb);     pr->setAttribute ("activeThr", profile.activeThrDb);
        pr->setAttribute ("f0", profile.f0Median);     pr->setAttribute ("f0low", profile.f0Low);
        pr->setAttribute ("sibHz", profile.sibHz);     pr->setAttribute ("dsHigh", profile.dsRelHigh);
        pr->setAttribute ("dsBase", profile.dsRelBase); pr->setAttribute ("lev50", profile.levP50);
        pr->setAttribute ("lev90", profile.levP90);
        juce::StringArray sp;
        for (float v : profile.spec) sp.add (juce::String (v, 2));
        pr->setAttribute ("spec", sp.joinIntoString (" "));
        pr->setAttribute ("notes", notes.joinIntoString ("\n"));
    }
    copyXmlToBinary (*xml, destData);
}

void VelvetVoxAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;

    vox::Profile p;
    juce::String savedNotes;
    if (auto* pr = xml->getChildByName ("VoxProfile"))
    {
        p.valid = p.learned = true;
        p.activeSec = (float) pr->getDoubleAttribute ("activeSec");
        p.noiseDb = (float) pr->getDoubleAttribute ("noise", -75);   p.levelDb = (float) pr->getDoubleAttribute ("level", -20);
        p.loudDb = (float) pr->getDoubleAttribute ("loud", -14);     p.activeThrDb = (float) pr->getDoubleAttribute ("activeThr", -60);
        p.f0Median = (float) pr->getDoubleAttribute ("f0");          p.f0Low = (float) pr->getDoubleAttribute ("f0low");
        p.sibHz = (float) pr->getDoubleAttribute ("sibHz", 6500);    p.dsRelHigh = (float) pr->getDoubleAttribute ("dsHigh", -4);
        p.dsRelBase = (float) pr->getDoubleAttribute ("dsBase", -22); p.levP50 = (float) pr->getDoubleAttribute ("lev50", -20);
        p.levP90 = (float) pr->getDoubleAttribute ("lev90", -14);
        juce::StringArray sp; sp.addTokens (pr->getStringAttribute ("spec"), " ", "");
        for (int i = 0; i < vox::kBands && i < sp.size(); ++i) p.spec[(size_t) i] = sp[i].getFloatValue();
        savedNotes = pr->getStringAttribute ("notes");
        xml->removeChildElement (pr, true);
    }
    {
        std::lock_guard<std::mutex> g (resultLock);
        pendingProfile = p;
        pendingNotes = savedNotes;
        pendingProfileLoad = true;
    }
    // projects saved before 1.4 don't have the new parameters: give them the values that sound
    // exactly like 1.3 (Clean compressor, no parallel, tube saturation, static EQ, no doubler)
    {
        static const std::vector<std::pair<const char*, float>> neutral {
            { "comp_style", 0.0f }, { "comp_mix", 100.0f }, { "sat_type", 0.0f }, { "harsh_dyn", 0.0f },
            { "ds_mode", 0.0f }, { "ds_listen", 0.0f }, { "dbl_on", 0.0f }, { "dbl_mix", 35.0f }, { "dbl_width", 80.0f },
            { "tune_flex", 0.0f }, { "tune_vibrato", 0.0f } };
        for (const auto& [id, v] : neutral)
        {
            bool found = false;
            for (auto* c : xml->getChildIterator())
                if (c->getStringAttribute ("id") == id) { found = true; break; }
            if (! found)
            {
                auto* c = xml->createNewChildElement ("PARAM");
                c->setAttribute ("id", id);
                c->setAttribute ("value", v);
            }
        }
    }
    apvts.replaceState (juce::ValueTree::fromXml (*xml));
    // a bool / choice parameter can hold an in-between normalised value (hosts send e.g. 0.86); the
    // state load then leaves it as it is because the plain value did not change: snap it
    for (auto* prm : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
        {
            const float v = rp->getValue(), snapped = rp->convertTo0to1 (rp->convertFrom0to1 (v));
            if (std::abs (snapped - v) > 1.0e-6f) rp->setValueNotifyingHost (snapped);
        }
    // the loaded values are the chain: don't rebuild it because style / intensity "changed"
    appliedStyle.store ((int) getParam ("style"));
    appliedIntensity.store (getParam ("intensity") / 100.0f);
    appliedArtist.store ((int) getParam ("artist"));
    { std::lock_guard<std::mutex> g (clipLock); clip.clear(); }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VelvetVoxAudioProcessor(); }
