#include "PluginProcessor.h"
#include "PluginEditor.h"

const juce::StringArray VelvetRewindAudioProcessor::modeNames  { "Pre-Verb", "Reverse" };
const juce::StringArray VelvetRewindAudioProcessor::spaceNames { "Room", "Chamber", "Hall", "Plate" };
const juce::StringArray VelvetRewindAudioProcessor::colorNames { "Modern", "1970s", "1980s", "Lo-Fi" };
const juce::StringArray VelvetRewindAudioProcessor::syncNames  { "Free", "1/16", "1/8", "1/4", "1/2", "1 Bar", "2 Bars" };

namespace
{
    constexpr float kMinLengthSec = 0.05f;
    constexpr float kMaxLengthSec = 4.0f;

    struct Preset { const char* name; std::vector<std::pair<const char*, float>> values; };

    // Values not listed fall back to the parameter's default
    const std::vector<Preset>& factoryPresets()
    {
        static const std::vector<Preset> p = {
            { "Init", {} },
            { "Vocal Pre-Verb",     { { "mode", 0 }, { "space", 2 }, { "sync", 3 }, { "shape", 55 }, { "size", 70 }, { "diffusion", 90 },
                                      { "tail", 20 }, { "duck", 30 }, { "lowcut", 250 }, { "highcut", 10000 }, { "mix", 35 } } },
            { "Ghost Vocal",        { { "mode", 0 }, { "space", 3 }, { "sync", 4 }, { "shape", 70 }, { "size", 60 }, { "tail", 0 },
                                      { "lowcut", 350 }, { "highcut", 9000 }, { "mix", 55 } } },
            { "Whisper Intro",      { { "mode", 0 }, { "space", 2 }, { "sync", 5 }, { "shape", 80 }, { "size", 80 }, { "tail", 30 },
                                      { "damp", 7000 }, { "lowcut", 300 }, { "highcut", 8000 }, { "mix", 45 } } },
            { "Guitar Swell",       { { "mode", 0 }, { "space", 2 }, { "sync", 4 }, { "shape", 50 }, { "size", 75 }, { "tail", 35 },
                                      { "duck", 20 }, { "lowcut", 180 }, { "highcut", 9000 }, { "mix", 35 } } },
            { "Ambient Guitar Bloom", { { "mode", 1 }, { "space", 2 }, { "sync", 5 }, { "shape", 40 }, { "size", 90 }, { "motion", 60 },
                                      { "damp", 6000 }, { "tail", 50 }, { "lowcut", 150 }, { "highcut", 8000 }, { "mix", 40 } } },
            { "Piano Swell",        { { "mode", 0 }, { "space", 1 }, { "sync", 3 }, { "shape", 45 }, { "size", 65 }, { "tail", 30 },
                                      { "lowcut", 120 }, { "highcut", 9000 }, { "mix", 30 } } },
            { "Snare Pre-Swell",    { { "mode", 0 }, { "space", 3 }, { "sync", 2 }, { "shape", 65 }, { "size", 50 }, { "tail", 25 },
                                      { "lowcut", 200 }, { "highcut", 12000 }, { "mix", 40 } } },
            { "80s Reverse Snare",  { { "mode", 1 }, { "space", 0 }, { "color", 2 }, { "sync", 2 }, { "shape", 30 }, { "size", 45 },
                                      { "tail", 0 }, { "lowcut", 200 }, { "highcut", 14000 }, { "mix", 35 } } },
            { "70s Reverse Gate",   { { "mode", 1 }, { "space", 1 }, { "color", 1 }, { "sync", 2 }, { "shape", 35 }, { "size", 50 },
                                      { "tail", 0 }, { "lowcut", 150 }, { "mix", 35 } } },
            { "Transition Riser",   { { "mode", 0 }, { "space", 2 }, { "sync", 5 }, { "shape", 85 }, { "size", 100 }, { "diffusion", 100 },
                                      { "motion", 50 }, { "tail", 40 }, { "lowcut", 200 }, { "highcut", 14000 }, { "mix", 60 } } },
            { "Drop Build 2 Bars",  { { "mode", 0 }, { "space", 2 }, { "sync", 6 }, { "shape", 90 }, { "size", 100 }, { "diffusion", 100 },
                                      { "tail", 30 }, { "lowcut", 250 }, { "highcut", 15000 }, { "mix", 70 } } },
            { "Tape Rewind",        { { "mode", 0 }, { "space", 1 }, { "color", 3 }, { "sync", 3 }, { "shape", 60 }, { "size", 55 },
                                      { "tail", 15 }, { "mix", 40 } } },
        };
        return p;
    }

    float syncBars (int idx)
    {
        static const float bars[7] = { 0.0f, 1.0f / 16.0f, 1.0f / 8.0f, 1.0f / 4.0f, 1.0f / 2.0f, 1.0f, 2.0f };
        return bars[juce::jlimit (0, 6, idx)];
    }
}

//==============================================================================
class IrBuilder : public juce::Thread
{
public:
    explicit IrBuilder (VelvetRewindAudioProcessor& p) : juce::Thread ("Velvet Rewind IR"), proc (p) {}
    void run() override
    {
        while (! threadShouldExit())
        {
            proc.builderTick();
            wait (25);
        }
    }
private:
    VelvetRewindAudioProcessor& proc;
};

//==============================================================================
juce::StringArray VelvetRewindAudioProcessor::presetNames()
{
    juce::StringArray names;
    for (const auto& p : factoryPresets()) names.add (p.name);
    return names;
}

int VelvetRewindAudioProcessor::getNumPrograms() { return (int) factoryPresets().size(); }

const juce::String VelvetRewindAudioProcessor::getProgramName (int index)
{
    const auto& p = factoryPresets();
    return juce::isPositiveAndBelow (index, (int) p.size()) ? juce::String (p[(size_t) index].name) : juce::String();
}

void VelvetRewindAudioProcessor::applyPreset (int index)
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

VelvetRewindAudioProcessor::VelvetRewindAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createLayout())
{
    for (auto* param : getParameters())
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (param))
            raw[p->getParameterID()] = apvts.getRawParameterValue (p->getParameterID());

    builder = std::make_unique<IrBuilder> (*this);
}

VelvetRewindAudioProcessor::~VelvetRewindAudioProcessor()
{
    builder->stopThread (3000);
    delete pending.exchange (nullptr);
    delete spent.exchange (nullptr);
    delete trashLater;
}

juce::AudioProcessorValueTreeState::ParameterLayout VelvetRewindAudioProcessor::createLayout()
{
    using Range = juce::NormalisableRange<float>;
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    auto skewed = [] (float lo, float hi, float interval, float centre)
    {
        Range r (lo, hi, interval);
        r.setSkewForCentre (centre);
        return r;
    };

    auto addFloat = [&params] (const char* id, const char* name, Range range, float def)
    {
        params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name, range, def));
    };
    auto addChoice = [&params] (const char* id, const char* name, const juce::StringArray& items, int def)
    {
        params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, items, def));
    };

    addChoice ("mode",  "Mode",  modeNames,  0);
    addChoice ("space", "Space", spaceNames, 2);
    addChoice ("color", "Color", colorNames, 0);
    addChoice ("sync",  "Length Sync", syncNames, 4);

    addFloat ("length",    "Length",    skewed (50.0f, 4000.0f, 1.0f, 600.0f),   800.0f);
    addFloat ("shape",     "Shape",     Range (0.0f, 100.0f, 0.1f),              50.0f);
    addFloat ("size",      "Size",      Range (0.0f, 100.0f, 0.1f),              65.0f);
    addFloat ("diffusion", "Diffusion", Range (0.0f, 100.0f, 0.1f),              85.0f);
    addFloat ("motion",    "Motion",    Range (0.0f, 100.0f, 0.1f),              35.0f);
    addFloat ("damp",      "Damp",      skewed (1000.0f, 18000.0f, 1.0f, 6000.0f), 9000.0f);
    addFloat ("tail",      "Tail",      Range (0.0f, 100.0f, 0.1f),              15.0f);
    addFloat ("duck",      "Ducking",   Range (0.0f, 100.0f, 0.1f),               0.0f);
    addFloat ("lowcut",    "Low Cut",   skewed (20.0f, 1000.0f, 1.0f, 150.0f),  150.0f);
    addFloat ("highcut",   "High Cut",  skewed (1000.0f, 20000.0f, 1.0f, 5000.0f), 12000.0f);
    addFloat ("width",     "Width",     Range (0.0f, 100.0f, 0.1f),             100.0f);
    addFloat ("mix",       "Mix",       Range (0.0f, 100.0f, 0.1f),              35.0f);

    return { params.begin(), params.end() };
}

float VelvetRewindAudioProcessor::get (const char* id) const
{
    auto it = raw.find (id);
    jassert (it != raw.end());
    return it != raw.end() ? it->second->load() : 0.0f;
}

float VelvetRewindAudioProcessor::swellLengthSec() const
{
    const int sync = juce::jlimit (0, 6, (int) get ("sync"));
    const float sec = sync == 0 ? get ("length") * 0.001f
                                : (float) (4.0 * syncBars (sync) * 60.0 / juce::jlimit (20.0, 999.0, hostBpm.load()));
    return juce::jlimit (kMinLengthSec, kMaxLengthSec, sec);
}

vrw::IrSettings VelvetRewindAudioProcessor::currentIrSettings() const
{
    vrw::IrSettings s;
    s.space     = (int) get ("space");
    s.color     = (int) get ("color");
    // quantised to 1 ms so tiny tempo jitter does not rebuild the IR
    s.lengthSec = std::round (swellLengthSec() * 1000.0f) * 0.001f;
    s.shape     = get ("shape");
    s.size      = get ("size") / 100.0f;
    s.diffusion = get ("diffusion") / 100.0f;
    s.motion    = get ("motion") / 100.0f;
    s.dampHz    = get ("damp");
    s.tail      = get ("tail") / 100.0f;
    return s;
}

std::unique_ptr<VelvetRewindAudioProcessor::PendingIr> VelvetRewindAudioProcessor::makeIr (const vrw::IrSettings& s, double sr) const
{
    auto ir = vrw::buildImpulseResponse (s, sr);
    auto p = std::make_unique<PendingIr>();
    p->buffer.setSize (2, (int) ir.left.size());
    p->buffer.copyFrom (0, 0, ir.left.data(),  (int) ir.left.size());
    p->buffer.copyFrom (1, 0, ir.right.data(), (int) ir.right.size());
    p->swellSamples = ir.swellSamples;
    p->sampleRate = sr;
    p->settings = s;
    return p;
}

void VelvetRewindAudioProcessor::builderTick()
{
    delete spent.exchange (nullptr);

    const auto s = currentIrSettings();
    const double sr = currentSr.load();

    if (s != candidate) { candidate = s; stableTicks = 0; }
    else ++stableTicks;

    const bool force = forceRebuild.exchange (false);
    if (! force && s == lastBuilt)
        return;

    // Wait until a knob rests for one tick, but keep up (about every 150 ms) while it is being turned
    ++ticksSinceBuild;
    if (! force && stableTicks < 1 && ticksSinceBuild < 6)
        return;

    auto ir = makeIr (s, sr);
    lastBuilt = s;
    ticksSinceBuild = 0;
    delete pending.exchange (ir.release());
}

void VelvetRewindAudioProcessor::takePendingIr()
{
    auto* p = pending.exchange (nullptr);
    if (p == nullptr)
        return;

    if (std::abs (p->sampleRate - spec.sampleRate) > 0.5)
    {
        forceRebuild = true;
    }
    else
    {
        convolution.loadImpulseResponse (std::move (p->buffer), p->sampleRate,
                                         juce::dsp::Convolution::Stereo::yes,
                                         juce::dsp::Convolution::Trim::no,
                                         juce::dsp::Convolution::Normalise::no);
        activeSwellSamples.store (p->swellSamples);
        activeSettings = p->settings;
    }

    // hand the (now empty) holder back to the builder thread for deletion (no free() on the audio thread)
    trashLater = p;
}

void VelvetRewindAudioProcessor::flushTrash()
{
    if (trashLater != nullptr)
    {
        PendingIr* expected = nullptr;
        if (spent.compare_exchange_strong (expected, trashLater))
            trashLater = nullptr;
    }
}

void VelvetRewindAudioProcessor::rebuildNow()
{
    auto ir = makeIr (currentIrSettings(), spec.sampleRate);
    activeSwellSamples.store (ir->swellSamples);
    activeSettings = ir->settings;
    convolution.loadImpulseResponse (std::move (ir->buffer), ir->sampleRate,
                                     juce::dsp::Convolution::Stereo::yes,
                                     juce::dsp::Convolution::Trim::no,
                                     juce::dsp::Convolution::Normalise::no);
    convolution.prepare (spec);
}

bool VelvetRewindAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();

    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;

    return layouts.getMainInputChannelSet() == out;
}

void VelvetRewindAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    builder->stopThread (3000);
    delete pending.exchange (nullptr);
    delete spent.exchange (nullptr);

    currentSr = sampleRate;
    spec = { sampleRate, (juce::uint32) juce::jmax (1, samplesPerBlock), 2 };

    // Build the IR now, so the very first block (also in an offline render) already swells
    const auto s = currentIrSettings();
    auto ir = makeIr (s, sampleRate);
    activeSwellSamples.store (ir->swellSamples);
    activeSettings = s;
    convolution.loadImpulseResponse (std::move (ir->buffer), sampleRate,
                                     juce::dsp::Convolution::Stereo::yes,
                                     juce::dsp::Convolution::Trim::no,
                                     juce::dsp::Convolution::Normalise::no);
    convolution.prepare (spec);
    convolution.reset();

    dryDelay.prepare (sampleRate, (int) std::ceil (kMaxLengthSec * sampleRate) + 8);
    const int lat = (int) get ("mode") == 0 ? activeSwellSamples.load() : 0;
    dryDelay.setDelay (lat);
    reportedLatency = lat;
    setLatencySamples (lat);

    wetStage.prepare (sampleRate);
    wetBuffer.setSize (2, samplesPerBlock);
    dryCopy.setSize (2, samplesPerBlock);

    mixSmoothed.reset (sampleRate, 0.05);
    mixSmoothed.setCurrentAndTargetValue (get ("mix") / 100.0f);

    lastBuilt = s;
    candidate = s;
    stableTicks = 0;
    ticksSinceBuild = 0;
    delete trashLater; trashLater = nullptr;
    offlineCheckSamples = (int) sampleRate;
    prepared = true;
    builder->startThread();
}

void VelvetRewindAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numIn      = getTotalNumInputChannels();
    const int numOut     = getTotalNumOutputChannels();
    const int numSamples = buffer.getNumSamples();

    for (int ch = numIn; ch < numOut; ++ch)
        buffer.clear (ch, 0, numSamples);

    const int numChannels = juce::jmin (buffer.getNumChannels(), 2);
    if (numChannels == 0 || numSamples == 0 || ! prepared)
        return;

    if (auto* ph = getPlayHead())
        if (const auto pos = ph->getPosition())
            if (const auto bpm = pos->getBpm())
                hostBpm = *bpm;

    flushTrash();
    if (trashLater == nullptr)
        takePendingIr();

    // Offline render (export): settings that differ from the active IR at the very start (e.g. the
    // song tempo is only known from the first block) are built right here, so the first swell is right.
    if (isNonRealtime() && offlineCheckSamples > 0)
    {
        offlineCheckSamples -= numSamples;
        if (currentIrSettings() != activeSettings)
        {
            delete pending.exchange (nullptr);
            rebuildNow();
        }
    }

    // Pre-Verb: the dry signal waits for the swell (latency = swell length, compensated by the host)
    const int lat = (int) get ("mode") == 0 ? activeSwellSamples.load() : 0;
    if (lat != reportedLatency)
    {
        reportedLatency = lat;
        setLatencySamples (lat);
    }
    dryDelay.setDelay (lat);

    wetBuffer.setSize (2, numSamples, false, false, true);
    dryCopy.setSize (2, numSamples, false, false, true);

    const float* inL = buffer.getReadPointer (0);
    const float* inR = numChannels > 1 ? buffer.getReadPointer (1) : inL;
    wetBuffer.copyFrom (0, 0, inL, numSamples);
    wetBuffer.copyFrom (1, 0, inR, numSamples);
    dryCopy.copyFrom (0, 0, inL, numSamples);
    dryCopy.copyFrom (1, 0, inR, numSamples);

    {
        juce::dsp::AudioBlock<float> block (wetBuffer);
        convolution.process (juce::dsp::ProcessContextReplacing<float> (block));
    }

    dryDelay.process (dryCopy.getWritePointer (0), dryCopy.getWritePointer (1), numSamples);

    wetStage.setParams (get ("lowcut"), get ("highcut"), get ("width") / 100.0f, get ("duck") / 100.0f);
    wetStage.process (wetBuffer.getWritePointer (0), wetBuffer.getWritePointer (1),
                      dryCopy.getReadPointer (0), dryCopy.getReadPointer (1), numSamples);

    wetLevel.store (juce::jmax (wetBuffer.getMagnitude (0, 0, numSamples), wetBuffer.getMagnitude (1, 0, numSamples)));
    dryLevel.store (juce::jmax (dryCopy.getMagnitude (0, 0, numSamples), dryCopy.getMagnitude (1, 0, numSamples)));
    duckGain.store (wetStage.getDuckGain());

    // Equal-power dry/wet mix
    mixSmoothed.setTargetValue (get ("mix") / 100.0f);

    float* outL = buffer.getWritePointer (0);
    float* outR = numChannels > 1 ? buffer.getWritePointer (1) : nullptr;
    const float* dL = dryCopy.getReadPointer (0);
    const float* dR = dryCopy.getReadPointer (1);
    const float* wL = wetBuffer.getReadPointer (0);
    const float* wR = wetBuffer.getReadPointer (1);

    for (int i = 0; i < numSamples; ++i)
    {
        const float m       = mixSmoothed.getNextValue();
        const float dryGain = std::cos (m * juce::MathConstants<float>::halfPi);
        const float wetGain = std::sin (m * juce::MathConstants<float>::halfPi);

        if (outR != nullptr)
        {
            outL[i] = dL[i] * dryGain + wL[i] * wetGain;
            outR[i] = dR[i] * dryGain + wR[i] * wetGain;
        }
        else
        {
            outL[i] = dL[i] * dryGain + 0.5f * (wL[i] + wR[i]) * wetGain;
        }
    }
}

juce::AudioProcessorEditor* VelvetRewindAudioProcessor::createEditor()
{
    return new VelvetRewindAudioProcessorEditor (*this);
}

void VelvetRewindAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void VelvetRewindAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
    {
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
        currentPreset.store ((int) apvts.state.getProperty ("preset", 0));
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VelvetRewindAudioProcessor();
}
