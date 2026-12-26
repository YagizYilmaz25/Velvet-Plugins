#include "PluginProcessor.h"
#include "PluginEditor.h"

const juce::StringArray VelvetLimitAudioProcessor::styleNames { "Transparent", "Balanced", "Punchy", "Aggressive", "Modern", "Safe" };
const juce::StringArray VelvetLimitAudioProcessor::ditherNames { "Off", "24 bit", "20 bit", "18 bit", "16 bit" };
const juce::StringArray VelvetLimitAudioProcessor::shapeNames { "None", "Basic", "Optimized" };

juce::StringArray VelvetLimitAudioProcessor::targetNames()
{
    juce::StringArray names;
    for (const auto& t : vlim::targets())
        names.add (t.lufs < 0.0f ? juce::String (t.name) + " (" + juce::String ((int) t.lufs) + " LUFS)" : juce::String (t.name));
    return names;
}

namespace
{
    constexpr float kMinGainDb = -12.0f, kMaxGainDb = 24.0f;
    constexpr double kMaxListenSeconds = 180.0;

    struct Preset { const char* name; std::vector<std::pair<const char*, float>> values; };

    // GAIN is never part of a preset (it depends on the song: use AUTO). Unlisted values: default.
    // target index: 0 Off, 1 Spotify, 2 Spotify Loud, 3 Apple Music, 4 YouTube, 5 Amazon, 6 Tidal, 7 Deezer, 8 Club, 9 Podcast
    const std::vector<Preset>& factoryPresets()
    {
        static const std::vector<Preset> p = {
            { "Init", {} },
            { "Spotify Pop",       { { "target", 1 }, { "style", 1 }, { "ceiling", -1.0f }, { "release", 120 } } },
            { "Rap Loud",          { { "target", 2 }, { "style", 2 }, { "ceiling", -2.0f }, { "release", 80 },  { "clip", 35 } } },
            { "Trap 808",          { { "target", 8 }, { "style", 2 }, { "ceiling", -1.0f }, { "release", 60 },  { "clip", 50 } } },
            { "Club / EDM",        { { "target", 8 }, { "style", 3 }, { "ceiling", -1.0f }, { "release", 50 },  { "clip", 60 } } },
            { "Rock Master",       { { "target", 1 }, { "style", 1 }, { "ceiling", -1.0f }, { "release", 150 }, { "clip", 25 } } },
            { "Acoustic / Jazz",   { { "target", 3 }, { "style", 0 }, { "ceiling", -1.0f }, { "release", 300 } } },
            { "Lo-fi Chill",       { { "target", 1 }, { "style", 0 }, { "ceiling", -1.0f }, { "release", 250 }, { "clip", 15 } } },
            { "Classical / Film",  { { "target", 3 }, { "style", 0 }, { "ceiling", -1.0f }, { "release", 500 } } },
            { "YouTube Video",     { { "target", 4 }, { "style", 1 }, { "ceiling", -1.0f }, { "release", 120 } } },
            { "Podcast Voice",     { { "target", 9 }, { "style", 1 }, { "ceiling", -1.0f }, { "release", 80 } } },
            { "Safety Limiter",    { { "target", 0 }, { "style", 0 }, { "ceiling", -0.3f }, { "release", 200 } } },
            // 2.0
            { "Modern Master",           { { "target", 1 }, { "style", 4 }, { "ceiling", -1.0f }, { "release", 100 }, { "rellink", 60 }, { "dcfilter", 1 } } },
            { "Streaming Safe",          { { "target", 1 }, { "style", 5 }, { "ceiling", -1.0f }, { "release", 180 }, { "dcfilter", 1 } } },
            { "CD Master 16-bit",        { { "target", 0 }, { "style", 4 }, { "ceiling", -0.3f }, { "release", 120 }, { "rellink", 70 }, { "dcfilter", 1 }, { "dither", 4 }, { "shaping", 2 } } },
            { "Hip-Hop Punch",           { { "target", 2 }, { "style", 4 }, { "ceiling", -1.0f }, { "release", 70 },  { "clip", 30 }, { "rellink", 50 } } },
            { "EDM Max Loud",            { { "target", 8 }, { "style", 4 }, { "ceiling", -1.0f }, { "release", 45 },  { "clip", 55 }, { "rellink", 40 } } },
            { "Acoustic Transparent",    { { "target", 3 }, { "style", 5 }, { "ceiling", -1.0f }, { "release", 350 }, { "rellink", 100 } } },
            { "Metal Wall",              { { "target", 1 }, { "style", 4 }, { "ceiling", -1.0f }, { "release", 60 },  { "clip", 40 }, { "rellink", 80 } } },
            { "Synthwave Gloss",         { { "target", 1 }, { "style", 4 }, { "ceiling", -1.0f }, { "release", 140 }, { "clip", 15 }, { "rellink", 60 } } },
        };
        return p;
    }
}

//==============================================================================
class AnalyserThread : public juce::Thread
{
public:
    explicit AnalyserThread (VelvetLimitAudioProcessor& p) : juce::Thread ("Velvet Zenith AUTO"), proc (p) {}
    void run() override { proc.runAnalysis(); }
private:
    VelvetLimitAudioProcessor& proc;
};

//==============================================================================
VelvetLimitAudioProcessor::VelvetLimitAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, &undo, "PARAMETERS", createLayout())
{
    for (auto* param : getParameters())
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (param))
            raw[p->getParameterID()] = apvts.getRawParameterValue (p->getParameterID());

    analyser = std::make_unique<AnalyserThread> (*this);
}

VelvetLimitAudioProcessor::~VelvetLimitAudioProcessor()
{
    cancelPendingUpdate();
    cancelFlag = true;
    analyser->stopThread (5000);
}

juce::AudioProcessorValueTreeState::ParameterLayout VelvetLimitAudioProcessor::createLayout()
{
    using Range = juce::NormalisableRange<float>;
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    auto addFloat = [&params] (const char* id, const char* name, Range range, float def, const char* unit)
    {
        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { id, 1 }, name, range, def,
            juce::AudioParameterFloatAttributes().withLabel (unit)));
    };

    Range release (1.0f, 1000.0f, 1.0f);
    release.setSkewForCentre (120.0f);

    addFloat ("gain",    "Gain",    Range (kMinGainDb, kMaxGainDb, 0.1f), 0.0f, "dB");
    addFloat ("ceiling", "Ceiling", Range (-3.0f, 0.0f, 0.1f),           -1.0f, "dBTP");
    addFloat ("release", "Release", release,                              120.0f, "ms");
    addFloat ("link",    "Stereo Link", Range (0.0f, 100.0f, 1.0f),       100.0f, "%");
    addFloat ("clip",    "Clip",    Range (0.0f, 100.0f, 1.0f),             0.0f, "%");
    params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "style", 1 }, "Style", styleNames, 1));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "target", 1 }, "Target", targetNames(), 1));
    params.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "autorel", 1 },   "Auto Release", true));
    params.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "truepeak", 1 },  "True Peak", true));
    params.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "match", 1 },     "Level Match", false));
    params.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "delta", 1 },     "Delta", false));

    // 2.0 (appended: old projects keep their values, new ones get these defaults)
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "rellink", 2 }, "Release Link",
                          Range (0.0f, 100.0f, 1.0f), 100.0f, juce::AudioParameterFloatAttributes().withLabel ("%")));
    params.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "dcfilter", 2 }, "DC Filter", false));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "dither", 2 }, "Dither", ditherNames, 0));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "shaping", 2 }, "Noise Shaping", shapeNames, 2));

    return { params.begin(), params.end() };
}

float VelvetLimitAudioProcessor::get (const char* id) const
{
    auto it = raw.find (id);
    jassert (it != raw.end());
    return it != raw.end() ? it->second->load() : 0.0f;
}

vlim::Settings VelvetLimitAudioProcessor::currentSettings() const
{
    vlim::Settings s;
    s.gainDb      = get ("gain");
    s.ceilingDb   = get ("ceiling");
    s.releaseMs   = get ("release");
    s.autoRelease = get ("autorel") > 0.5f;
    s.style       = juce::jlimit (0, vlim::kNumStyles - 1, (int) get ("style"));
    s.link        = get ("link") / 100.0f;
    s.clip        = get ("clip") / 100.0f;
    s.truePeak    = get ("truepeak") > 0.5f;
    s.levelMatch  = get ("match") > 0.5f;
    s.delta       = get ("delta") > 0.5f;
    s.releaseLink = get ("rellink") / 100.0f;
    s.dcFilter    = get ("dcfilter") > 0.5f;
    static const int bits[5] = { 0, 24, 20, 18, 16 };
    s.ditherBits  = bits[juce::jlimit (0, 4, (int) get ("dither"))];
    s.noiseShape  = juce::jlimit (0, 2, (int) get ("shaping"));
    return s;
}

//==============================================================================
int VelvetLimitAudioProcessor::getNumPrograms() { return (int) factoryPresets().size(); }

const juce::String VelvetLimitAudioProcessor::getProgramName (int index)
{
    const auto& p = factoryPresets();
    return juce::isPositiveAndBelow (index, (int) p.size()) ? juce::String (p[(size_t) index].name) : juce::String();
}

void VelvetLimitAudioProcessor::applyPreset (int index)
{
    const auto& presets = factoryPresets();
    if (! juce::isPositiveAndBelow (index, (int) presets.size()))
        return;

    for (auto* param : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (param))
        {
            if (rp->getParameterID() == "gain")
                continue;   // the song's gain stays
            float value = rp->convertFrom0to1 (rp->getDefaultValue());
            for (const auto& [id, v] : presets[(size_t) index].values)
                if (rp->getParameterID() == id) value = v;
            rp->beginChangeGesture();
            rp->setValueNotifyingHost (rp->convertTo0to1 (value));
            rp->endChangeGesture();
        }

    currentPreset.store (index);
    apvts.state.setProperty ("preset", index, nullptr);
    undo.clearUndoHistory();
}

//==============================================================================
bool VelvetLimitAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void VelvetLimitAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    bypassDelay.prepare (2, (int) std::ceil (sampleRate * 0.1) + 8192);   // more than any latency this plugin reports
    maxBlock = juce::jlimit (32, 4096, samplesPerBlock > 0 ? samplesPerBlock : 512);
    currentSr = sampleRate;
    engine.prepare (sampleRate, maxBlock);
    engine.setSettings (currentSettings());
    engine.reset();
    work.setSize (2, maxBlock);

    const int lat = engine.latency();
    if (lat != reportedLatency)
    {
        reportedLatency = lat;
        setLatencySamples (lat);
    }

    frameLen = juce::jmax (1, (int) (sampleRate / 100.0));
    frameCounter = 0; frameIn = frameOut = 0.0f; frameGr = 1.0f;
    prepared = true;
}

void VelvetLimitAudioProcessor::pushFrame (const Frame& f)
{
    int s1, n1, s2, n2;
    fifo.prepareToWrite (1, s1, n1, s2, n2);
    if (n1 > 0) frames[(size_t) s1] = f;
    else if (n2 > 0) frames[(size_t) s2] = f;
    fifo.finishedWrite (n1 + n2);
}

int VelvetLimitAudioProcessor::readFrames (Frame* dest, int maxFrames)
{
    int s1, n1, s2, n2;
    fifo.prepareToRead (maxFrames, s1, n1, s2, n2);
    for (int i = 0; i < n1; ++i) dest[i] = frames[(size_t) (s1 + i)];
    for (int i = 0; i < n2; ++i) dest[n1 + i] = frames[(size_t) (s2 + i)];
    fifo.finishedRead (n1 + n2);
    return n1 + n2;
}

void VelvetLimitAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numIn = getTotalNumInputChannels(), numOut = getTotalNumOutputChannels();
    const int numSamples = buffer.getNumSamples();
    for (int ch = numIn; ch < numOut; ++ch)
        buffer.clear (ch, 0, numSamples);

    const int numChannels = juce::jmin (buffer.getNumChannels(), 2);
    if (numChannels == 0 || numSamples == 0 || ! prepared)
        return;

    if (meterResetRequested.exchange (false))
    {
        engine.inMeter.reset();
        engine.outMeter.reset();
    }

    const auto settings = currentSettings();
    engine.setSettings (settings);
    const float gainLin = vlim::dbToGain (settings.gainDb);
    const bool listening = autoState.load() == (int) AutoState::listening;

    for (int pos = 0; pos < numSamples; pos += maxBlock)
    {
        const int n = juce::jmin (maxBlock, numSamples - pos);
        float* L = work.getWritePointer (0);
        float* R = work.getWritePointer (1);
        juce::FloatVectorOperations::copy (L, buffer.getReadPointer (0, pos), n);
        juce::FloatVectorOperations::copy (R, buffer.getReadPointer (numChannels > 1 ? 1 : 0, pos), n);

        // AUTO listens to the song as it comes in (before GAIN); silent stretches are skipped
        if (listening)
        {
            capturing = true;   // then re-check: the message thread changes the state before it waits on this flag
            const bool stillListening = autoState.load() == (int) AutoState::listening;
            const float pk = juce::jmax (juce::FloatVectorOperations::findMaximum (L, n), -juce::FloatVectorOperations::findMinimum (L, n),
                                         juce::FloatVectorOperations::findMaximum (R, n), -juce::FloatVectorOperations::findMinimum (R, n));
            const size_t have = capCount.load();
            if (stillListening && pk > 1.0e-4f && have < capMax)
            {
                const size_t m = juce::jmin ((size_t) n, capMax - have);
                std::copy (L, L + m, capL.begin() + (long) have);
                std::copy (R, R + m, capR.begin() + (long) have);
                capCount.store (have + m);
                if (have + m >= capMax)
                    triggerAsyncUpdate();
            }
            capturing = false;
        }

        float inPk = 0.0f;
        for (int i = 0; i < n; ++i) inPk = juce::jmax (inPk, std::abs (L[i]), std::abs (R[i]));
        inPk *= gainLin;

        engine.process (L, R, n);

        float outPk = 0.0f;
        for (int i = 0; i < n; ++i) outPk = juce::jmax (outPk, std::abs (L[i]), std::abs (R[i]));

        juce::FloatVectorOperations::copy (buffer.getWritePointer (0, pos), L, n);
        if (numChannels > 1) juce::FloatVectorOperations::copy (buffer.getWritePointer (1, pos), R, n);
        else juce::FloatVectorOperations::add (buffer.getWritePointer (0, pos), R, n), buffer.applyGain (0, pos, n, 0.5f);

        // history frames
        frameIn = juce::jmax (frameIn, inPk);
        frameOut = juce::jmax (frameOut, outPk);
        frameGr = juce::jmin (frameGr, engine.lastMinGain);
        frameCounter += n;
        while (frameCounter >= frameLen)
        {
            frameCounter -= frameLen;
            pushFrame ({ frameIn, frameOut, vlim::gainToDb (frameGr, -40.0f) });
            frameIn = frameOut = 0.0f; frameGr = 1.0f;
        }
        grNowDb.store (vlim::gainToDb (engine.lastMinGain, -40.0f));
        outPeakHold.store (juce::jmax (outPeakHold.load(), outPk));
    }

    const auto& ro = engine.outMeter.readings();
    const auto& ri = engine.inMeter.readings();
    meters.momentary.store (ro.momentary);
    meters.shortTerm.store (ro.shortTerm);
    meters.integrated.store (ro.integrated);
    meters.range.store (ro.range);
    meters.truePeak.store (ro.truePeakDb);
    meters.seconds.store (ro.seconds);
    meters.inIntegrated.store (ri.integrated);
    meters.inShortTerm.store (ri.shortTerm);
    meters.shortTruePeak.store (ro.shortTruePeakDb);
    meters.psr.store (ro.shortTerm > -40.0f ? ro.shortTruePeakDb - ro.shortTerm : 0.0f);
    meters.plr.store (ro.integrated > -70.0f ? ro.truePeakDb - ro.integrated : 0.0f);
}

//==============================================================================
float VelvetLimitAudioProcessor::autoListenSeconds() const
{
    return (float) ((double) capCount.load() / juce::jmax (1.0, capRate));
}

float VelvetLimitAudioProcessor::autoMaxSeconds() const
{
    return (float) ((double) capMax / juce::jmax (1.0, capRate));
}

void VelvetLimitAudioProcessor::autoButtonPressed()
{
    const auto state = getAutoState();
    if (state == AutoState::analysing)
        return;

    if (state == AutoState::listening)
    {
        if (autoListenSeconds() < 5.0f)
        {
            const juce::ScopedLock sl (resultLock);
            failMessage = "Play at least 5 seconds of the song first";
            return;
        }
        finishListening();
        return;
    }

    const int targetIdx = juce::jlimit (0, (int) vlim::targets().size() - 1, (int) get ("target"));
    if (targetIdx == 0)
    {
        const juce::ScopedLock sl (resultLock);
        failMessage = "Choose a target (Spotify, Apple Music...) for AUTO";
        autoState = (int) AutoState::failed;
        return;
    }

    analyser->stopThread (5000);
    capRate = currentSr.load();
    // up to 3 minutes (fewer at high sample rates: at most 8.64 million frames, about 70 MB)
    capMax = (size_t) (juce::jmin (kMaxListenSeconds, 8640000.0 / capRate) * capRate);
    try
    {
        capL.assign (capMax, 0.0f);
        capR.assign (capMax, 0.0f);
    }
    catch (...)
    {
        capL.clear(); capR.clear(); capMax = 0;
        const juce::ScopedLock sl (resultLock);
        failMessage = "Not enough memory to listen";
        autoState = (int) AutoState::failed;
        return;
    }
    capCount = 0;
    {
        const juce::ScopedLock sl (resultLock);
        failMessage.clear();
    }
    autoState = (int) AutoState::listening;
}

void VelvetLimitAudioProcessor::waitForCapture()
{
    // the audio thread may be copying its current block; the state has already left "listening"
    for (int i = 0; i < 2000 && capturing.load(); ++i)
        juce::Thread::sleep (1);
}

void VelvetLimitAudioProcessor::cancelAuto()
{
    cancelFlag = true;
    analyser->stopThread (5000);
    cancelFlag = false;
    autoState = (int) AutoState::idle;
    waitForCapture();
    capL.clear(); capL.shrink_to_fit();
    capR.clear(); capR.shrink_to_fit();
    capCount = 0;
}

void VelvetLimitAudioProcessor::finishListening()
{
    if (getAutoState() != AutoState::listening)
        return;
    autoState = (int) AutoState::analysing;
    waitForCapture();
    cancelFlag = false;
    analyser->startThread();
}

void VelvetLimitAudioProcessor::runAnalysis()
{
    const int targetIdx = juce::jlimit (1, (int) vlim::targets().size() - 1, (int) get ("target"));
    const auto& target = vlim::targets()[(size_t) targetIdx];

    auto s = currentSettings();
    s.ditherBits = 0;   // the analysis measures loudness: no dither noise in it
    bool lowered = false;
    if (target.ceilingDb < s.ceilingDb - 0.01f)
    {
        s.ceilingDb = target.ceilingDb;   // the platform suggests a lower ceiling
        lowered = true;
    }

    const size_t n = capCount.load();
    auto res = vlim::findGainForTarget (capL.data(), capR.data(), n, capRate, s, target.lufs, kMinGainDb, kMaxGainDb, &cancelFlag);

    if (analyser->threadShouldExit() || cancelFlag.load())
        return;

    {
        const juce::ScopedLock sl (resultLock);
        result = res;
        resultTarget = target.lufs;
        resultCeiling = s.ceilingDb;
        ceilingLowered = lowered;
        failMessage = res.ok ? juce::String() : juce::String ("The song was too quiet to measure");
    }
    applyPending = true;
    triggerAsyncUpdate();
}

void VelvetLimitAudioProcessor::handleAsyncUpdate()
{
    if (getAutoState() == AutoState::listening && capCount.load() >= capMax && capMax > 0)
        finishListening();

    if (applyPending.exchange (false))
    {
        vlim::AutoGainResult res;
        float ceilingDb;
        bool lowered;
        {
            const juce::ScopedLock sl (resultLock);
            res = result; ceilingDb = resultCeiling; lowered = ceilingLowered;
        }

        if (res.ok)
        {
            auto set = [this] (const char* id, float value)
            {
                if (auto* p = apvts.getParameter (id))
                {
                    p->beginChangeGesture();
                    p->setValueNotifyingHost (p->convertTo0to1 (value));
                    p->endChangeGesture();
                }
            };
            if (lowered) set ("ceiling", ceilingDb);
            set ("gain", res.gainDb);
            meterResetRequested = true;
            autoState = (int) AutoState::done;
        }
        else
        {
            autoState = (int) AutoState::failed;
        }

        waitForCapture();
        capL.clear(); capL.shrink_to_fit();
        capR.clear(); capR.shrink_to_fit();
    }
}

juce::String VelvetLimitAudioProcessor::autoMessage() const
{
    const juce::ScopedLock sl (resultLock);
    switch (getAutoState())
    {
        case AutoState::idle:
            return "AUTO: play the song (the loudest part, or all of it), press AUTO, then press it again";
        case AutoState::listening:
        {
            juce::String m = "Listening... " + juce::String ((int) autoListenSeconds()) + " s  (press AUTO again to finish)";
            if (failMessage.isNotEmpty()) m << "   " << failMessage;
            return m;
        }
        case AutoState::analysing:
            return "Finding the gain for the target...";
        case AutoState::done:
        {
            juce::String m;
            m << "GAIN set to " << (result.gainDb >= 0 ? "+" : "") << juce::String (result.gainDb, 1) << " dB: song at "
              << juce::String (result.achievedLufs, 1) << " LUFS (target " << juce::String (resultTarget, 0) << ")";
            if (! result.reached) m << ", the target could not be reached within the GAIN range";
            else if (result.maxReductionDb > 6.0f) m << ", limiting up to " << juce::String (result.maxReductionDb, 1) << " dB";
            if (ceilingLowered) m << ", ceiling lowered to " << juce::String (resultCeiling, 1) << " dBTP";
            return m;
        }
        case AutoState::failed:
            return failMessage.isNotEmpty() ? failMessage : juce::String ("AUTO could not measure the song");
    }
    return {};
}

//==============================================================================
juce::AudioProcessorEditor* VelvetLimitAudioProcessor::createEditor()
{
    return new VelvetLimitAudioProcessorEditor (*this);
}

void VelvetLimitAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("stateVersion", 2, nullptr);
    state.setProperty ("uiScale", (double) editorScale.load(), nullptr);
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void VelvetLimitAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
    {
        auto tree = juce::ValueTree::fromXml (*xml);

        // A 1.x project has no "rellink": the release stage was linked exactly like the transient stage.
        bool hasRelLink = false;
        float oldLink = 100.0f;
        for (const auto& child : tree)
        {
            if (child.getProperty ("id").toString() == "rellink") hasRelLink = true;
            if (child.getProperty ("id").toString() == "link") oldLink = (float) child.getProperty ("value", 100.0);
        }

        (void) apvts.copyState();   // flush pending parameter writes into the tree before replacing it
        apvts.replaceState (tree);

        // JUCE skips the host notification when a restored value equals the old one after snapping: set each one again
        for (auto* param : getParameters())
            if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (param))
            {
                const float v = rp->convertFrom0to1 (rp->getValue());
                rp->setValueNotifyingHost (rp->convertTo0to1 (rp->getNormalisableRange().snapToLegalValue (v)));
            }

        if (! hasRelLink)
            if (auto* p = apvts.getParameter ("rellink"))
                p->setValueNotifyingHost (p->convertTo0to1 (oldLink));

        currentPreset.store ((int) apvts.state.getProperty ("preset", 0));
        editorScale.store ((float) (double) apvts.state.getProperty ("uiScale", 0.0));
        undo.clearUndoHistory();
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VelvetLimitAudioProcessor();
}
