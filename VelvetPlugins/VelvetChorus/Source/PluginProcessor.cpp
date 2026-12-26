#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Common.h"

using velvet::logRange;
using velvet::hzText;

// Order is stored in projects: never reorder, only append.
const juce::StringArray VelvetChorusAudioProcessor::modeNames { "Classic I", "Classic II", "Classic I+II", "Dimensional", "Ensemble", "Wide",
                                                                "Flanger", "Phaser", "Vibrato", "Tri-Chorus", "Rotary" };
const juce::StringArray VelvetChorusAudioProcessor::syncNames { "4 Bars", "2 Bars", "1 Bar", "1/2", "1/2 D", "1/2 T", "1/4", "1/4 D", "1/4 T",
                                                                "1/8", "1/8 D", "1/8 T", "1/16", "1/16 D", "1/16 T", "1/32" };
const juce::StringArray VelvetChorusAudioProcessor::shapeNames { "Auto", "Triangle", "Sine", "Rounded" };
const juce::StringArray VelvetChorusAudioProcessor::stageNames { "4", "6", "8", "12" };
const juce::StringArray VelvetChorusAudioProcessor::rotorNames { "Slow", "Fast" };

double VelvetChorusAudioProcessor::syncBeatsFor (int i)
{
    static const double beats[] { 16.0, 8.0, 4.0, 2.0, 3.0, 4.0 / 3.0, 1.0, 1.5, 2.0 / 3.0,
                                  0.5, 0.75, 1.0 / 3.0, 0.25, 0.375, 1.0 / 6.0, 0.125 };
    return beats[juce::jlimit (0, 15, i)];
}

namespace
{
    // Mode indices: 0 Classic I, 1 Classic II, 2 Classic I+II, 3 Dimensional, 4 Ensemble, 5 Wide,
    //               6 Flanger, 7 Phaser, 8 Vibrato, 9 Tri-Chorus, 10 Rotary
    // Presets 0-10 are the 1.x presets (same index, same settings, new names). New ones are appended.
    const std::vector<velvet::FactoryPreset>& presets()
    {
        static const std::vector<velvet::FactoryPreset> p {
            { "Classic Chorus I",          { { "mode", 0 } }, "Chorus" },
            { "Classic Chorus II",         { { "mode", 1 } }, "Chorus" },
            { "Classic I+II Shimmer",      { { "mode", 2 }, { "mix", 55 } }, "Chorus" },
            { "Dimensional Subtle",        { { "mode", 3 }, { "rate", 0.8f }, { "depth", 60 }, { "mix", 50 }, { "vintage", 15 } }, "Spatial" },
            { "Dimensional Wide",          { { "mode", 3 }, { "rate", 1.6f }, { "depth", 140 }, { "mix", 55 }, { "width", 120 } }, "Spatial" },
            { "String Ensemble",           { { "mode", 4 }, { "mix", 60 }, { "vintage", 45 }, { "tone", 9000 } }, "Ensemble" },
            { "Lush Pad",                  { { "mode", 4 }, { "depth", 140 }, { "width", 135 }, { "mix", 60 }, { "rate", 0.8f } }, "Ensemble" },
            { "Wide Vocal Doubler",        { { "mode", 5 }, { "detune", 7 }, { "mix", 35 }, { "vintage", 0 }, { "bassmono", 200 } }, "Vocal" },
            { "Clean Guitar Shimmer",      { { "mode", 1 }, { "tone", 9500 }, { "vintage", 10 }, { "mix", 45 }, { "depth", 85 } }, "Guitar" },
            { "Jet Flange",                { { "mode", 1 }, { "depth", 45 }, { "feedback", 72 }, { "rate", 0.5f }, { "mix", 50 }, { "vintage", 20 } }, "Flanger" },
            { "80s Synth Chorus",          { { "mode", 1 }, { "depth", 120 }, { "vintage", 55 }, { "mix", 55 }, { "width", 125 } }, "Chorus" },

            // ---- 2.0
            { "Synthwave Pad Chorus",      { { "mode", 0 }, { "depth", 125 }, { "vintage", 60 }, { "mix", 55 }, { "width", 125 }, { "bassmono", 150 }, { "compander", 1 } }, "Synth" },
            { "Night Drive Strings",       { { "mode", 4 }, { "rate", 0.9f }, { "depth", 125 }, { "vintage", 55 }, { "tone", 8500 }, { "mix", 62 }, { "width", 130 } }, "Ensemble" },
            { "Analog Poly Wide",          { { "mode", 1 }, { "vintage", 75 }, { "compander", 1 }, { "hiss", 150 }, { "mix", 50 }, { "width", 140 } }, "Synth" },
            { "Bell Tri-Chorus",           { { "mode", 9 }, { "depth", 80 }, { "mix", 45 }, { "width", 120 }, { "vintage", 20 } }, "Chorus" },
            { "Lush Rack Tri-Chorus",      { { "mode", 9 }, { "rate", 0.8f }, { "depth", 120 }, { "mix", 55 }, { "width", 130 }, { "vintage", 35 } }, "Chorus" },
            { "80s Clean Guitar Chorus",   { { "mode", 1 }, { "manual", 62 }, { "rate", 1.6f }, { "depth", 110 }, { "mix", 50 }, { "tone", 9000 }, { "vintage", 40 }, { "bassmono", 150 } }, "Guitar" },
            { "Liquid Lead Chorus",        { { "mode", 0 }, { "rate", 2.0f }, { "depth", 140 }, { "feedback", 20 }, { "mix", 45 }, { "vintage", 30 } }, "Guitar" },
            { "Slow Jet Flanger",          { { "mode", 6 }, { "rate", 0.5f }, { "depth", 100 }, { "feedback", 70 }, { "mix", 50 }, { "vintage", 20 } }, "Flanger" },
            { "Through-Zero Tape Flange",  { { "mode", 6 }, { "tzf", 1 }, { "rate", 0.6f }, { "depth", 90 }, { "mix", 50 }, { "vintage", 0 }, { "bassmono", 20 } }, "Flanger" },
            { "Metallic Flanger",          { { "mode", 6 }, { "rate", 1.5f }, { "depth", 60 }, { "manual", 30 }, { "feedback", -75 }, { "mix", 50 }, { "vintage", 10 } }, "Flanger" },
            { "Vintage Phase 4",           { { "mode", 7 }, { "stages", 0 }, { "rate", 1.0f }, { "depth", 90 }, { "mix", 50 }, { "vintage", 30 }, { "bassmono", 20 }, { "output", -0.8f } }, "Phaser" },
            { "Slow Phaser Keys",          { { "mode", 7 }, { "stages", 1 }, { "rate", 0.35f }, { "depth", 100 }, { "feedback", 25 }, { "mix", 50 }, { "spread", 50 } }, "Phaser" },
            { "Psychedelic Phaser",        { { "mode", 7 }, { "stages", 3 }, { "rate", 0.5f }, { "depth", 130 }, { "feedback", 65 }, { "mix", 50 } }, "Phaser" },
            { "Funk Phaser Fast",          { { "mode", 7 }, { "stages", 0 }, { "rate", 4.0f }, { "depth", 70 }, { "feedback", 40 }, { "mix", 50 }, { "spread", 0 } }, "Phaser" },
            { "Organ Rotary Slow",         { { "mode", 10 }, { "rotor", 0 }, { "mix", 100 }, { "vintage", 30 }, { "bassmono", 20 } }, "Rotary" },
            { "Organ Rotary Fast",         { { "mode", 10 }, { "rotor", 1 }, { "mix", 100 }, { "vintage", 30 }, { "bassmono", 20 } }, "Rotary" },
            { "Rotary Guitar",             { { "mode", 10 }, { "rotor", 1 }, { "mix", 70 }, { "vintage", 50 }, { "depth", 80 } }, "Rotary" },
            { "Subtle Vocal Doubler Chorus", { { "mode", 3 }, { "depth", 70 }, { "mix", 35 }, { "vintage", 0 }, { "bassmono", 250 }, { "tone", 14000 } }, "Vocal" },
            { "Wide Vocal Tri-Chorus",     { { "mode", 9 }, { "depth", 50 }, { "rate", 0.8f }, { "mix", 30 }, { "vintage", 0 }, { "bassmono", 200 } }, "Vocal" },
            { "Backing Vocal Ensemble",    { { "mode", 4 }, { "depth", 70 }, { "mix", 35 }, { "vintage", 10 }, { "bassmono", 200 } }, "Vocal" },
            { "Bass Chorus Mono Lows",     { { "mode", 1 }, { "bassmono", 250 }, { "depth", 90 }, { "mix", 50 }, { "vintage", 30 }, { "tone", 8000 } }, "Bass" },
            { "Fretless Bass Shimmer",     { { "mode", 4 }, { "bassmono", 180 }, { "depth", 80 }, { "mix", 45 }, { "vintage", 25 } }, "Bass" },
            { "Classic Vibrato",           { { "mode", 8 }, { "mix", 100 }, { "spread", 0 }, { "vintage", 15 } }, "Vibrato" },
            { "Seasick Vibrato",           { { "mode", 8 }, { "rate", 0.3f }, { "depth", 180 }, { "mix", 100 }, { "spread", 0 }, { "vintage", 25 } }, "Vibrato" },
            { "Lo-Fi Wobble",              { { "mode", 8 }, { "rate", 0.15f }, { "depth", 130 }, { "mix", 100 }, { "spread", 0 }, { "vintage", 70 }, { "tone", 7000 }, { "hiss", 150 }, { "compander", 1 }, { "output", 1.8f } }, "Vibrato" },
            { "Synced Chorus 1 Bar",       { { "mode", 0 }, { "sync", 1 }, { "syncdiv", 2 }, { "depth", 110 } }, "Synced" },
            { "Synced Flanger 2 Bars",     { { "mode", 6 }, { "sync", 1 }, { "syncdiv", 1 }, { "feedback", 60 }, { "mix", 50 }, { "vintage", 15 } }, "Synced" },
            { "Synced Phaser 1/2",         { { "mode", 7 }, { "sync", 1 }, { "syncdiv", 3 }, { "stages", 2 }, { "feedback", 50 }, { "mix", 50 } }, "Synced" },
            { "Mono-Safe Widener",         { { "mode", 3 }, { "mix", 50 }, { "width", 120 }, { "bassmono", 200 }, { "vintage", 10 } }, "Spatial" },
            { "Shimmer Detune Wide",       { { "mode", 5 }, { "detune", 15 }, { "mix", 45 }, { "feedback", 30 }, { "vintage", 0 }, { "bassmono", 200 } }, "Spatial" },
        };
        return p;
    }
}

VelvetChorusAudioProcessor::VelvetChorusAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createLayout())
{
    bypassParam = apvts.getParameter ("bypass");
}

juce::AudioProcessorValueTreeState::ParameterLayout VelvetChorusAudioProcessor::createLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    using Range = juce::NormalisableRange<float>;
    using Attr = juce::AudioParameterFloatAttributes;
    auto pct = Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; })
                     .withValueFromStringFunction ([] (const juce::String& t) { return t.retainCharacters ("-0123456789.").getFloatValue(); });
    auto factor = [] { return Attr().withStringFromValueFunction ([] (float v, int) { return "x" + juce::String (v, 2); })
                                    .withValueFromStringFunction ([] (const juce::String& t) { return t.retainCharacters ("0123456789.").getFloatValue(); }); };
    auto hzParse = [] (const juce::String& t)
    {
        const auto lower = t.toLowerCase();
        if (lower.contains ("open")) return 20000.0f;
        if (lower.contains ("off")) return 20.0f;
        float v = t.retainCharacters ("0123456789.").getFloatValue();
        if (lower.contains ("k")) v *= 1000.0f;
        return v;
    };
    auto add = [&] (auto p) { params.push_back (std::move (p)); };

    // ---- 1.x parameters (IDs, ranges and order unchanged)
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "mode", 1 }, "Mode", modeNames, 0));
    Range rate (0.25f, 4.0f, 0.01f); rate.setSkewForCentre (1.0f);
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "rate", 1 }, "Rate", rate, 1.0f, factor()));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "depth", 1 }, "Depth", Range (0.0f, 200.0f, 0.1f), 100.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "feedback", 1 }, "Feedback", Range (-90.0f, 90.0f, 0.1f), 0.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + juce::String (juce::roundToInt (v)) + " %"; })
                  .withValueFromStringFunction ([] (const juce::String& t) { return t.retainCharacters ("-0123456789.").getFloatValue(); })));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "tone", 1 }, "Tone", logRange (1000.0f, 20000.0f), 20000.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return v >= 19900.0f ? juce::String ("Open") : hzText (v); })
                  .withValueFromStringFunction (hzParse)));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "bassmono", 1 }, "Bass Keep", logRange (20.0f, 500.0f), 120.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return v <= 20.5f ? juce::String ("Off") : hzText (v); })
                  .withValueFromStringFunction (hzParse)));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "vintage", 1 }, "Vintage", Range (0.0f, 100.0f, 0.1f), 35.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "width", 1 }, "Width", Range (0.0f, 150.0f, 0.1f), 100.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "detune", 1 }, "Detune", Range (1.0f, 30.0f, 0.1f), 9.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " ct"; })
                  .withValueFromStringFunction ([] (const juce::String& t) { return t.retainCharacters ("0123456789.").getFloatValue(); })));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "mix", 1 }, "Mix", Range (0.0f, 100.0f, 0.1f), 50.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "output", 1 }, "Output", Range (-24.0f, 12.0f, 0.1f), 0.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + juce::String (v, 1) + " dB"; })
                  .withValueFromStringFunction ([] (const juce::String& t) { return t.retainCharacters ("-0123456789.").getFloatValue(); })));

    // ---- 2.0 parameters (appended; defaults keep the 1.x sound)
    add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "sync", 2 }, "LFO Sync", false));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "syncdiv", 2 }, "Sync Rate", syncNames, 2));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "spread", 2 }, "Stereo Spread", Range (0.0f, 100.0f, 0.1f), 100.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "manual", 2 }, "Manual", Range (0.0f, 100.0f, 0.1f), 50.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return "x" + juce::String (std::exp2 ((v / 100.0f - 0.5f) * 4.0f), 2); })
                  .withValueFromStringFunction ([] (const juce::String& t)
                  {
                      const float f = juce::jlimit (0.25f, 4.0f, t.retainCharacters ("0123456789.").getFloatValue());
                      return (std::log2 (f) / 4.0f + 0.5f) * 100.0f;
                  })));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "lfoshape", 2 }, "LFO Shape", shapeNames, 0));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "hiss", 2 }, "Hiss", Range (0.0f, 200.0f, 0.1f), 100.0f, pct));
    add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "compander", 2 }, "Compander", false));
    add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "tzf", 2 }, "Through-Zero", false));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "stages", 2 }, "Phaser Stages", stageNames, 0));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "rotor", 2 }, "Rotor Speed", rotorNames, 0));
    add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "bypass", 2 }, "Bypass", false));
    return { params.begin(), params.end() };
}

float VelvetChorusAudioProcessor::getParam (const char* id) const
{
    if (auto* v = apvts.getRawParameterValue (id)) return v->load();
    jassertfalse;
    return 0.0f;
}

ch::Params VelvetChorusAudioProcessor::readParams() const
{
    ch::Params p;
    p.mode = (int) getParam ("mode");
    p.rate = getParam ("rate");
    p.depth = getParam ("depth") / 100.0f;
    p.feedback = getParam ("feedback") / 100.0f;
    p.toneHz = getParam ("tone");
    p.bassMonoHz = getParam ("bassmono");
    p.vintage = getParam ("vintage") / 100.0f;
    p.width = getParam ("width") / 100.0f;
    p.detuneCents = getParam ("detune");
    p.mix = getParam ("mix") / 100.0f;
    p.outDb = getParam ("output");
    p.sync = getParam ("sync") > 0.5f;
    p.syncBeats = syncBeatsFor ((int) getParam ("syncdiv"));
    p.spread = getParam ("spread") / 100.0f;
    p.manual = getParam ("manual") / 100.0f;
    p.shape = (int) getParam ("lfoshape");
    p.hiss = getParam ("hiss") / 100.0f;
    p.compander = getParam ("compander") > 0.5f;
    p.throughZero = getParam ("tzf") > 0.5f;
    p.stages = (int) getParam ("stages");
    p.rotorFast = getParam ("rotor") > 0.5f;
    p.bypass = getParam ("bypass") > 0.5f;
    return p;
}

double VelvetChorusAudioProcessor::getTailLengthSeconds() const
{
    // longest wet path ~40 ms; with feedback the repeats need N loops to fall 60 dB
    const float fb = std::abs (getParam ("feedback")) / 100.0f;
    double t = 0.1;
    if (fb > 0.05f) t += 0.04 * 6.9 / -std::log ((double) fb);
    if ((int) getParam ("mode") == ch::Phaser) t = juce::jmax (t, 0.25);
    return juce::jmin (3.0, t);
}

int VelvetChorusAudioProcessor::getNumPrograms() { return (int) presets().size(); }
const juce::String VelvetChorusAudioProcessor::getProgramName (int i)
{
    return i >= 0 && i < (int) presets().size() ? juce::String (presets()[(size_t) i].name) : juce::String();
}
juce::String VelvetChorusAudioProcessor::getProgramCategory (int i) const
{
    return i >= 0 && i < (int) presets().size() ? juce::String (presets()[(size_t) i].category) : juce::String();
}
void VelvetChorusAudioProcessor::setCurrentProgram (int i)
{
    if (i < 0 || i >= (int) presets().size()) return;
    currentPreset = i;
    velvet::applyFactoryPreset (*this, apvts, presets()[(size_t) i]);
}

bool VelvetChorusAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono()) return false;
    const auto& in = layouts.getMainInputChannelSet();
    return in == out || (in == juce::AudioChannelSet::mono() && out == juce::AudioChannelSet::stereo());
}

void VelvetChorusAudioProcessor::updateLatency (bool tz)
{
    const int lat = engine.latencyFor (tz);
    if (lat != reportedLatency)
    {
        reportedLatency = lat;
        setLatencySamples (lat);
    }
}

void VelvetChorusAudioProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate);
    engine.setParams (readParams());
    reportedLatency = -1;
    updateLatency (getParam ("tzf") > 0.5f);
}

void VelvetChorusAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels(), numOut = getTotalNumOutputChannels();
    for (int c = numIn; c < numOut && c < buffer.getNumChannels(); ++c)
        buffer.clear (c, 0, n);
    if (n == 0 || buffer.getNumChannels() == 0) return;
    if (numIn == 1 && numOut > 1 && buffer.getNumChannels() > 1)
        buffer.copyFrom (1, 0, buffer, 0, 0, n);

    auto p = readParams();
    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            if (auto bpm = pos->getBpm()) p.bpm = *bpm;
            if (auto ppq = pos->getPpqPosition()) { p.ppq = *ppq; p.ppqValid = true; }
            p.playing = pos->getIsPlaying();
        }
    }
    updateLatency (p.throughZero);
    engine.setParams (p);
    const bool stereoOut = numOut > 1 && buffer.getNumChannels() > 1;
    engine.process (buffer.getWritePointer (0), stereoOut ? buffer.getWritePointer (1) : nullptr, n);
}

juce::AudioProcessorEditor* VelvetChorusAudioProcessor::createEditor() { return new VelvetChorusAudioProcessorEditor (*this); }

void VelvetChorusAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    xml->setAttribute ("program", currentPreset);
    xml->setAttribute ("lagoonVersion", 2);
    if (editorScale > 0.0f) xml->setAttribute ("uiScale", (double) editorScale);
    copyXmlToBinary (*xml, destData);
}

void VelvetChorusAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
    {
        currentPreset = juce::jlimit (0, getNumPrograms() - 1, xml->getIntAttribute ("program", 0));
        const double sc = xml->getDoubleAttribute ("uiScale", 0.0);
        if (sc > 0.0) editorScale = (float) sc;
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
        // APVTS skips parameters whose stored (snapped) value equals the tree value, so a toggle that
        // was set to an in-between normalised value by a host would not be restored: force them.
        for (auto* ap : getParameters())
            if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (ap))
            {
                const auto child = apvts.state.getChildWithProperty ("id", rp->getParameterID());
                if (! child.isValid() || ! child.hasProperty ("value")) continue;
                const float norm = rp->convertTo0to1 ((float) child.getProperty ("value"));
                if (std::abs (rp->getValue() - norm) > 1.0e-6f) rp->setValueNotifyingHost (norm);
            }
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VelvetChorusAudioProcessor(); }
