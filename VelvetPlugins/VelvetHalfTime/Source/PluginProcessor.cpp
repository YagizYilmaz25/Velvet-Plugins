#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Common.h"

// Choice item order is fixed forever (old projects store indices); only text may change and new items go at the end.
const juce::StringArray VelvetHalfTimeAudioProcessor::loopNames  { "1/16", "1/8T", "1/8", "1/4", "1/2", "1 Bar", "2 Bars", "4 Bars", "8 Bars" };
const juce::StringArray VelvetHalfTimeAudioProcessor::speedNames { "1/2", "2/3", "1/4",
                                                                   "1/8", "Double", "Reverse", "Reverse 1/2", "Tape Stop", "Tape Start",
                                                                   "Repeat x2", "Repeat x4", "Repeat x8" };
const juce::StringArray VelvetHalfTimeAudioProcessor::modeNames  { "Tape", "Keep Pitch", "Granular", "Spectral" };
const juce::StringArray VelvetHalfTimeAudioProcessor::splitNames { "Full", "Low", "High" };
const juce::StringArray VelvetHalfTimeAudioProcessor::latNames   { "Fixed", "Low in Tape" };

namespace
{
    using velvet::logRange;
    using velvet::hzText;

    // plain-unit value from typed text: accepts "Off" and unit suffixes
    std::function<float (const juce::String&)> parseWithOff (float offValue)
    {
        return [offValue] (const juce::String& s)
        {
            const auto t = s.trim();
            if (t.equalsIgnoreCase ("off")) return offValue;
            float v = t.getFloatValue();
            if (t.containsIgnoreCase ("k")) v *= 1000.0f;
            return v;
        };
    }

    struct Program { int section; velvet::FactoryPreset preset; };

    // Levels are matched with "output" (RMS on a drum + tonal test loop, +-1.5 dB).
    const std::vector<Program>& programs()
    {
        static const std::vector<Program> p {
            // ---- BASICS
            { 0, { "Init - Half Time",              {} } },
            { 0, { "Half Time Keep Pitch",          { { "mode", 1 } } } },
            { 0, { "Quarter Time Ambient",          { { "speed", 2 }, { "loop", 6 }, { "mode", 3 }, { "smooth", 30 }, { "highcut", 9000 } } } },
            { 0, { "Triplet Feel",                  { { "speed", 1 }, { "mode", 1 } } } },
            // ---- SLOWED & VOCALS
            { 1, { "Slowed Vocal Tape",             { { "speed", 1 }, { "loop", 7 }, { "smooth", 20 }, { "highcut", 9000 }, { "wobble", 10 } } } },
            { 1, { "Slowed Vocal Keep Pitch",       { { "mode", 3 }, { "loop", 6 }, { "smooth", 25 }, { "transient", 40 }, { "highcut", 12000 } } } },
            { 1, { "Dreamy Vocal Cloud",            { { "speed", 2 }, { "mode", 2 }, { "loop", 6 }, { "texture", 70 }, { "grain", 60 }, { "smooth", 40 }, { "highcut", 8000 }, { "mix", 60 }, { "output", 3.0f } } } },
            { 1, { "Half Speed Hook",               { { "mode", 1 }, { "loop", 6 }, { "transient", 60 } } } },
            { 1, { "Chopped Vocal Slow",            { { "loop", 3 }, { "smooth", 4 }, { "output", -1.5f } } } },
            // ---- HIP-HOP & TRAP
            { 2, { "Trap Half Time Drums",          { { "mode", 1 }, { "transient", 70 }, { "smooth", 3 }, { "grain", 40 } } } },
            { 2, { "Boom Bap Slow Tape",            { { "highcut", 7000 }, { "wobble", 15 }, { "smooth", 5 } } } },
            { 2, { "Drill Drums Half",              { { "mode", 1 }, { "loop", 4 }, { "transient", 80 }, { "smooth", 2 }, { "grain", 35 }, { "output", -1.0f } } } },
            { 2, { "Double Time Hats",              { { "speed", 4 }, { "mode", 1 }, { "loop", 3 }, { "split", 2 }, { "splitfreq", 5000 }, { "transient", 70 }, { "smooth", 2 }, { "grain", 30 } } } },
            { 2, { "Sub Drop Slow",                 { { "split", 1 }, { "splitfreq", 150 }, { "smooth", 12 } } } },
            // ---- BASS MUSIC & EDM
            { 3, { "Dubstep Drop Half Time",        { { "mode", 1 }, { "transient", 75 }, { "smooth", 3 }, { "grain", 45 } } } },
            { 3, { "Future Bass Half Keep Pitch",   { { "mode", 3 }, { "loop", 6 }, { "transient", 50 }, { "smooth", 12 } } } },
            { 3, { "DnB Half Time Switch",          { { "mode", 1 }, { "loop", 4 }, { "transient", 80 }, { "smooth", 2 }, { "grain", 30 } } } },
            { 3, { "House Groove Half Highs",       { { "split", 2 }, { "splitfreq", 2500 }, { "mode", 1 }, { "loop", 4 }, { "transient", 60 } } } },
            { 3, { "Low End Half Time",             { { "split", 1 }, { "splitfreq", 200 }, { "mode", 3 } } } },
            // ---- LO-FI & PHONK
            { 4, { "Lo-Fi Slow Tape",               { { "speed", 1 }, { "highcut", 5000 }, { "lowcut", 80 }, { "wobble", 35 }, { "smooth", 10 }, { "output", 3.0f } } } },
            { 4, { "Phonk Slowed Tape",             { { "highcut", 7500 }, { "lowcut", 40 }, { "wobble", 20 }, { "output", 1.5f } } } },
            { 4, { "Wobbly Cassette",               { { "loop", 6 }, { "wobble", 60 }, { "highcut", 6000 } } } },
            { 4, { "Underwater Slow",               { { "speed", 2 }, { "highcut", 2500 }, { "smooth", 30 } } } },
            // ---- TRANSITIONS & FX
            { 5, { "Tape Stop End",                 { { "speed", 7 }, { "ramp", 100 } } } },
            { 5, { "Vinyl Brake Fast",              { { "speed", 7 }, { "loop", 3 }, { "ramp", 100 }, { "curve", 50 } } } },
            { 5, { "Tape Stop Half Bar",            { { "speed", 7 }, { "loop", 4 }, { "ramp", 100 }, { "curve", -30 } } } },
            { 5, { "Tape Start Spin Up",            { { "speed", 8 }, { "ramp", 50 } } } },
            { 5, { "Reverse Build",                 { { "speed", 5 }, { "smooth", 10 } } } },
            { 5, { "Reverse Slow Swell",            { { "speed", 6 }, { "mode", 1 }, { "loop", 6 }, { "smooth", 30 }, { "highcut", 9000 } } } },
            // ---- RHYTHM TRICKS
            { 6, { "Stutter 1/16",                  { { "speed", 10 }, { "loop", 3 }, { "smooth", 2 }, { "output", -5.5f } } } },
            { 6, { "Beat Repeat 1/8",               { { "speed", 9 }, { "loop", 3 }, { "smooth", 2 }, { "output", -3.0f } } } },
            { 6, { "Glitch Repeat 1/32",            { { "speed", 11 }, { "loop", 3 }, { "smooth", 1 }, { "output", -7.5f } } } },
            { 6, { "Half Bar Repeat",               { { "speed", 9 }, { "smooth", 4 } } } },
            // ---- AMBIENT
            { 7, { "Eighth Speed Drone",            { { "speed", 3 }, { "mode", 2 }, { "loop", 6 }, { "texture", 80 }, { "grain", 70 }, { "smooth", 60 }, { "highcut", 6000 } } } },
            { 7, { "Spectral Slow Pad",             { { "speed", 3 }, { "mode", 3 }, { "loop", 7 }, { "smooth", 60 }, { "output", 1.5f } } } },
        };
        return p;
    }
}

juce::StringArray VelvetHalfTimeAudioProcessor::presetSections()
{
    return { "BASICS", "SLOWED & VOCALS", "HIP-HOP & TRAP", "BASS MUSIC & EDM", "LO-FI & PHONK", "TRANSITIONS & FX", "RHYTHM TRICKS", "AMBIENT" };
}

int VelvetHalfTimeAudioProcessor::getPresetSection (int program) const
{
    return program >= 0 && program < (int) programs().size() ? programs()[(size_t) program].section : 0;
}

int VelvetHalfTimeAudioProcessor::getNumPrograms() { return (int) programs().size(); }

const juce::String VelvetHalfTimeAudioProcessor::getProgramName (int i)
{
    return i >= 0 && i < (int) programs().size() ? juce::String (programs()[(size_t) i].preset.name) : juce::String();
}

void VelvetHalfTimeAudioProcessor::setCurrentProgram (int i)
{
    if (i < 0 || i >= (int) programs().size()) return;
    currentPreset = i;
    velvet::applyFactoryPreset (*this, apvts, programs()[(size_t) i].preset);
}

VelvetHalfTimeAudioProcessor::VelvetHalfTimeAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout VelvetHalfTimeAudioProcessor::createLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    using Range = juce::NormalisableRange<float>;
    using Attr = juce::AudioParameterFloatAttributes;
    auto pct = [] (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; };

    // ---- v1 parameters (order, IDs and ranges never change)
    params.push_back (std::make_unique<juce::AudioParameterBool>   (juce::ParameterID { "power", 1 }, "Power", true));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "loop", 1 },  "Loop", loopNames, 5));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "speed", 1 }, "Speed", speedNames, 0));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "mode", 1 },  "Mode", modeNames, 0));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "split", 1 }, "Band Split", splitNames, 0));

    Range smooth (1.0f, 80.0f, 0.1f); smooth.setSkewForCentre (12.0f);
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "smooth", 1 }, "Smooth", smooth, 8.0f,
                         Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " ms"; })));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "grain", 1 }, "Grain", Range (20.0f, 80.0f, 0.1f), 50.0f,
                         Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " ms"; })));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "fade", 1 }, "Fade", Range (0.0f, 4.0f, 0.25f), 0.0f,
                         Attr().withStringFromValueFunction ([] (float v, int) { return v <= 0.0f ? juce::String ("Off") : juce::String (v, 2) + (std::abs (v - 1.0f) < 0.01f ? " bar" : " bars"); })
                               .withValueFromStringFunction (parseWithOff (0.0f))));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "splitfreq", 1 }, "Split Freq", logRange (40.0f, 8000.0f), 250.0f,
                         Attr().withStringFromValueFunction ([] (float v, int) { return hzText (v); })
                               .withValueFromStringFunction (parseWithOff (250.0f))));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "lowcut", 1 }, "Low Cut", logRange (20.0f, 1000.0f), 20.0f,
                         Attr().withStringFromValueFunction ([] (float v, int) { return v <= 20.5f ? juce::String ("Off") : hzText (v); })
                               .withValueFromStringFunction (parseWithOff (20.0f))));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "highcut", 1 }, "High Cut", logRange (1000.0f, 20000.0f), 20000.0f,
                         Attr().withStringFromValueFunction ([] (float v, int) { return v >= 19900.0f ? juce::String ("Off") : hzText (v); })
                               .withValueFromStringFunction (parseWithOff (20000.0f))));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "mix", 1 }, "Mix", Range (0.0f, 100.0f, 0.1f), 100.0f,
                         Attr().withStringFromValueFunction (pct)));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "output", 1 }, "Output", Range (-24.0f, 12.0f, 0.1f), 0.0f,
                         Attr().withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + juce::String (v, 1) + " dB"; })));

    // ---- v2 parameters (appended)
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "transient", 2 }, "Transient", Range (0.0f, 100.0f, 1.0f), 50.0f,
                         Attr().withStringFromValueFunction ([] (float v, int) { return v <= 0.0f ? juce::String ("Off") : juce::String (juce::roundToInt (v)) + " %"; })
                               .withValueFromStringFunction (parseWithOff (0.0f))));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "ramp", 2 }, "Ramp", Range (5.0f, 100.0f, 1.0f), 100.0f,
                         Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " % loop"; })));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "curve", 2 }, "Curve", Range (-100.0f, 100.0f, 1.0f), 0.0f,
                         Attr().withStringFromValueFunction ([] (float v, int)
                         {
                             const int i = juce::roundToInt (v);
                             return i == 0 ? juce::String ("Linear") : (i < 0 ? "Early " + juce::String (-i) + " %" : "Late " + juce::String (i) + " %");
                         })));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "wobble", 2 }, "Wobble", Range (0.0f, 100.0f, 1.0f), 0.0f,
                         Attr().withStringFromValueFunction ([] (float v, int) { return v <= 0.0f ? juce::String ("Off") : juce::String (juce::roundToInt (v)) + " %"; })
                               .withValueFromStringFunction (parseWithOff (0.0f))));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "texture", 2 }, "Texture", Range (0.0f, 100.0f, 1.0f), 50.0f,
                         Attr().withStringFromValueFunction (pct)));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "latmode", 2 }, "Latency", latNames, 0));

    return { params.begin(), params.end() };
}

float VelvetHalfTimeAudioProcessor::getParam (const char* id) const
{
    if (auto* v = apvts.getRawParameterValue (id)) return v->load();
    jassertfalse;
    return 0.0f;
}

syrup::Params VelvetHalfTimeAudioProcessor::readParams() const
{
    syrup::Params p;
    p.power     = getParam ("power") > 0.5f;
    p.loop      = (int) getParam ("loop");
    p.speed     = (int) getParam ("speed");
    p.mode      = (int) getParam ("mode");
    p.split     = (int) getParam ("split");
    p.smoothMs  = getParam ("smooth");
    p.grainMs   = getParam ("grain");
    p.fadeBeats = getParam ("fade") * 4.0f;   // refined with the real bar length in processBlock
    p.splitHz   = getParam ("splitfreq");
    p.lowCutHz  = getParam ("lowcut");
    p.highCutHz = getParam ("highcut");
    p.mix       = getParam ("mix") / 100.0f;
    p.outDb     = getParam ("output");
    p.transient = getParam ("transient") / 100.0f;
    p.ramp      = getParam ("ramp") / 100.0f;
    p.curve     = getParam ("curve") / 100.0f;
    p.wobble    = getParam ("wobble") / 100.0f;
    p.texture   = getParam ("texture") / 100.0f;
    p.latMode   = (int) getParam ("latmode");
    return p;
}

bool VelvetHalfTimeAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void VelvetHalfTimeAudioProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate = sampleRate;
    engine.prepare (sampleRate);
    engine.setParams (readParams());
    const int lat = engine.getLatency();
    wantedLatency.store (lat);
    reportedLatency.store (lat);
    setLatencySamples (lat);
}

void VelvetHalfTimeAudioProcessor::reset()
{
    engine.reset();
}

void VelvetHalfTimeAudioProcessor::handleAsyncUpdate()
{
    const int lat = wantedLatency.load();
    reportedLatency.store (lat);
    setLatencySamples (lat);
}

void VelvetHalfTimeAudioProcessor::run (juce::AudioBuffer<float>& buffer, bool bypassed)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);
    if (buffer.getNumChannels() == 0 || numSamples == 0)
        return;

    syrup::Transport t;
    if (auto* ph = getPlayHead())
    {
        if (const auto pos = ph->getPosition())
        {
            t.playing = pos->getIsPlaying();
            if (const auto bpm = pos->getBpm()) if (*bpm > 1.0 && *bpm < 2000.0) t.bpm = *bpm;
            if (const auto ppq = pos->getPpqPosition()) t.ppq = *ppq; else t.playing = false;
            if (const auto sig = pos->getTimeSignature())
                if (sig->denominator > 0 && sig->numerator > 0) t.barBeats = 4.0 * sig->numerator / sig->denominator;
            if (const auto bar = pos->getPpqPositionOfLastBarStart()) { t.hasBarStart = true; t.barStart = *bar; }
        }
    }

    auto p = readParams();
    p.fadeBeats = getParam ("fade") * (float) t.barBeats;
    p.bypass = bypassed;
    engine.setParams (p);

    const int lat = engine.getLatency();
    if (lat != wantedLatency.load())
    {
        wantedLatency.store (lat);
        triggerAsyncUpdate();
    }

    float* L = buffer.getWritePointer (0);
    float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    engine.process (L, R, numSamples, t);
}

void VelvetHalfTimeAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    run (buffer, false);
}

// Host bypass: fade the effect out and keep the latency, so bypassing never shifts the timing.
void VelvetHalfTimeAudioProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    run (buffer, true);
}

juce::AudioProcessorEditor* VelvetHalfTimeAudioProcessor::createEditor()
{
    return new VelvetHalfTimeAudioProcessorEditor (*this);
}

void VelvetHalfTimeAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    xml->setAttribute ("stateVersion", 2);
    xml->setAttribute ("program", currentPreset);
    if (editorScale > 0.0f) xml->setAttribute ("editorScale", (double) editorScale);
    copyXmlToBinary (*xml, destData);
}

void VelvetHalfTimeAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;

    const bool legacy = ! xml->hasAttribute ("stateVersion");   // saved by Velvet HalfTime 1.x
    currentPreset = juce::jlimit (0, getNumPrograms() - 1, xml->getIntAttribute ("program", 0));
    editorScale = (float) xml->getDoubleAttribute ("editorScale", editorScale);

    apvts.replaceState (juce::ValueTree::fromXml (*xml));

    // Push every stored value into its parameter. replaceState skips a parameter whose stored value equals the
    // tree's cached one, which leaves e.g. a bool parameter at a raw in-between value the host set earlier.
    juce::StringArray present;
    for (auto* child : xml->getChildIterator())
        if (child->hasAttribute ("id"))
        {
            const auto id = child->getStringAttribute ("id");
            present.add (id);
            if (auto* rp = apvts.getParameter (id))
                rp->setValueNotifyingHost (rp->convertTo0to1 ((float) child->getDoubleAttribute ("value", rp->convertFrom0to1 (rp->getDefaultValue()))));
        }

    // Parameters missing from the blob get their default, or for a 1.x project the value
    // that keeps the 1.x sound: no transient handling, low latency in Tape mode.
    for (auto* prm : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
        {
            if (present.contains (rp->getParameterID())) continue;
            float v = rp->getDefaultValue();
            if (legacy && rp->getParameterID() == "transient") v = rp->convertTo0to1 (0.0f);
            if (legacy && rp->getParameterID() == "latmode")   v = rp->convertTo0to1 (1.0f);
            rp->setValueNotifyingHost (v);
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VelvetHalfTimeAudioProcessor();
}
