#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Common.h"

const juce::StringArray VelvetDriveAudioProcessor::pedalNames     { "Off", "Overdrive", "Distortion", "Fuzz" };
const juce::StringArray VelvetDriveAudioProcessor::ampNames       { "Clean", "Crunch", "Lead", "Modern" };
const juce::StringArray VelvetDriveAudioProcessor::cabChoiceNames { "1x12 Open", "2x12 Blue", "4x12 Green", "4x12 V-Type", "User IR" };
const juce::StringArray VelvetDriveAudioProcessor::micChoiceNames { "Dynamic", "Ribbon", "Condenser" };
const juce::StringArray VelvetDriveAudioProcessor::qualityNames   { "4x", "8x", "16x" };

namespace
{
    const std::vector<velvet::FactoryPreset>& presets()
    {
        static const std::vector<velvet::FactoryPreset> list {
            { "Default Crunch",     {} },
            { "Glass Clean",        { { "amp", 0 }, { "gain", 3.5f }, { "bright", 1 }, { "treble", 6.5f }, { "cab", 0 }, { "mic", 2 }, { "gate", -72 } } },
            { "Edge of Breakup",    { { "amp", 0 }, { "gain", 7 }, { "master", 7 }, { "sag", 70 }, { "cab", 1 } } },
            { "Blues Screamer",     { { "pedal", 1 }, { "pdrive", 35 }, { "ptone", 50 }, { "plevel", 4 }, { "amp", 1 }, { "gain", 4 }, { "cab", 0 } } },
            { "Plexi Crunch",       { { "amp", 1 }, { "gain", 6 }, { "master", 6 }, { "mid", 7 }, { "treble", 6 }, { "cab", 2 } } },
            { "Classic Rock Lead",  { { "amp", 2 }, { "gain", 6 }, { "pedal", 1 }, { "pdrive", 20 }, { "plevel", 6 }, { "mid", 6.5f }, { "cab", 2 } } },
            { "80s Hair Lead",      { { "amp", 2 }, { "gain", 8 }, { "presence", 7 }, { "treble", 7 }, { "cab", 3 }, { "micpos", 20 } } },
            { "Modern Metal",       { { "amp", 3 }, { "gain", 6.5f }, { "tight", 110 }, { "pedal", 1 }, { "pdrive", 0 }, { "plevel", 6 }, { "bass", 6 }, { "mid", 4 }, { "treble", 6.5f }, { "presence", 6 }, { "cab", 3 }, { "gate", -55 } } },
            { "Djent Tight",        { { "amp", 3 }, { "gain", 7.5f }, { "tight", 160 }, { "pedal", 1 }, { "pdrive", 0 }, { "plevel", 8 }, { "mid", 6 }, { "cab", 3 }, { "micpos", 15 }, { "gate", -50 }, { "gaterel", 60 } } },
            { "Thrash Scoop",       { { "amp", 3 }, { "gain", 7 }, { "mid", 2 }, { "bass", 7 }, { "treble", 7 }, { "tight", 90 }, { "cab", 3 }, { "gate", -55 } } },
            { "Grunge Rat",         { { "pedal", 2 }, { "pdrive", 70 }, { "ptone", 40 }, { "plevel", -3 }, { "amp", 1 }, { "gain", 3.5f }, { "cab", 2 } } },
            { "Fuzz Wall",          { { "pedal", 3 }, { "pdrive", 80 }, { "ptone", 45 }, { "plevel", -4 }, { "amp", 0 }, { "gain", 4 }, { "cab", 2 }, { "mic", 1 } } },
            { "Sputter Fuzz",       { { "pedal", 3 }, { "pdrive", 90 }, { "pbias", 70 }, { "ptone", 60 }, { "amp", 1 }, { "gain", 3 }, { "cab", 1 } } },
            { "Synth Grit",         { { "pedal", 2 }, { "pdrive", 40 }, { "ampon", 0 }, { "cabon", 0 }, { "mix", 60 }, { "gateon", 0 } } },
            { "Bass Drive",         { { "amp", 1 }, { "gain", 4 }, { "bass", 7 }, { "mix", 60 }, { "cab", 2 }, { "mic", 1 } } },
            { "Lo-Fi Room Crunch",  { { "amp", 1 }, { "gain", 5 }, { "cab", 0 }, { "micdist", 90 }, { "mic", 1 }, { "treble", 4 } } },
        };
        return list;
    }
}

VelvetDriveAudioProcessor::VelvetDriveAudioProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createLayout())
{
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
    return { params.begin(), params.end() };
}

float VelvetDriveAudioProcessor::getParam (const char* id) const
{
    if (auto* p = apvts.getRawParameterValue (id)) return p->load();
    return 0.0f;
}

dv::Params VelvetDriveAudioProcessor::readParams() const
{
    dv::Params p;
    p.inputDb = getParam ("input"); p.tightHz = getParam ("tight");
    p.gateOn = getParam ("gateon") > 0.5f; p.gateDb = getParam ("gate"); p.gateReleaseMs = getParam ("gaterel");
    p.pedal = (int) getParam ("pedal"); p.pDrive = getParam ("pdrive") / 100.0f; p.pTone = getParam ("ptone") / 100.0f;
    p.pLevelDb = getParam ("plevel"); p.pBias = getParam ("pbias") / 100.0f;
    p.ampOn = getParam ("ampon") > 0.5f; p.amp = (int) getParam ("amp");
    p.gain = getParam ("gain"); p.bass = getParam ("bass"); p.mid = getParam ("mid"); p.treble = getParam ("treble");
    p.presence = getParam ("presence"); p.master = getParam ("master"); p.sag = getParam ("sag") / 100.0f; p.bright = getParam ("bright") > 0.5f ? 1.0f : 0.0f;
    p.mix = getParam ("mix") / 100.0f; p.outDb = getParam ("out");
    return p;
}

void VelvetDriveAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate; maxBlock = juce::jmax (16, samplesPerBlock);
    for (int q = 0; q < 3; ++q) engines[(size_t) q].prepare (sr, maxBlock, q + 2);
    activeQuality = juce::jlimit (0, 2, (int) getParam ("quality"));
    cab.prepare ({ sr, (juce::uint32) maxBlock, 2 });
    cab.reset();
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

    const int q = juce::jlimit (0, 2, (int) getParam ("quality"));
    if (q != activeQuality)
    {
        activeQuality = q;
        engines[(size_t) q].reset();
        setLatencySamples (juce::roundToInt (getEngine().latencySamples() + (float) cab.getLatency()));
    }
    auto& e = getEngine();
    e.setParams (readParams());

    // process in chunks no larger than the prepared block size
    for (int s = 0; s < n; s += maxBlock)
    {
        const int m = juce::jmin (maxBlock, n - s);
        juce::AudioBuffer<float> sub (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), s, m);
        e.process (sub);
        if (getParam ("cabon") > 0.5f && cabReady.load())
        {
            juce::dsp::AudioBlock<float> blk (sub);
            juce::dsp::ProcessContextReplacing<float> ctx (blk);
            cab.process (ctx);
        }
    }
}

void VelvetDriveAudioProcessor::updateCab (bool force)
{
    if (! prepared) return;
    const int c = (int) getParam ("cab");
    const int mic = (int) getParam ("mic");
    const float pos = getParam ("micpos") / 100.0f, dist = getParam ("micdist") / 100.0f;
    const juce::String key = c == 4 ? "user:" + userIR.getFullPathName()
                                    : juce::String (c) + "/" + juce::String (mic) + "/" + juce::String (pos, 2) + "/" + juce::String (dist, 2) + "/" + juce::String (sr);
    if (! force && key == lastCabKey) return;
    lastCabKey = key;
    if (c == 4)
    {
        if (userIR.existsAsFile())
            cab.loadImpulseResponse (userIR, juce::dsp::Convolution::Stereo::no, juce::dsp::Convolution::Trim::yes, 0, juce::dsp::Convolution::Normalise::yes);
    }
    else
        cab.loadImpulseResponse (dv::designCab (c, mic, pos, dist, sr), sr, juce::dsp::Convolution::Stereo::no, juce::dsp::Convolution::Trim::no, juce::dsp::Convolution::Normalise::no);
    cabReady.store (true);
}

void VelvetDriveAudioProcessor::timerCallback() { updateCab (false); }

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
    currentPreset = juce::jlimit (0, getNumPrograms() - 1, i);
    const float quality = getParam ("quality");   // presets keep the chosen quality
    velvet::applyFactoryPreset (*this, apvts, presets()[(size_t) currentPreset]);
    if (auto* p = apvts.getParameter ("quality")) p->setValueNotifyingHost (p->convertTo0to1 (quality));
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
    currentPreset = (int) apvts.state.getProperty ("preset", 0);
    const juce::String path = apvts.state.getProperty ("userIR", "").toString();
    userIR = path.isNotEmpty() ? juce::File (path) : juce::File();
    lastCabKey.clear();
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VelvetDriveAudioProcessor(); }
