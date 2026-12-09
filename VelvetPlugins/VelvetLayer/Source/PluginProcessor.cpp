#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Common.h"

using velvet::logRange;
using velvet::hzText;

const juce::StringArray VelvetLayerAudioProcessor::octaveNames { "-1", "0", "+1", "+2" };
const juce::StringArray VelvetLayerAudioProcessor::speedNames  { "1x", "1/2", "1/4", "Freeze" };
const juce::StringArray VelvetLayerAudioProcessor::spaceNames  { "Hall", "Plate", "Room", "Shimmer" };
const juce::StringArray VelvetLayerAudioProcessor::panNames    { "1/16", "1/8", "1/4", "1/2", "1 Bar", "2 Bars" };
const juce::StringArray VelvetLayerAudioProcessor::capBarNames { "1 Bar", "2 Bars", "4 Bars", "8 Bars" };
const juce::StringArray VelvetLayerAudioProcessor::capSrcNames { "Layer", "Full Mix" };
const juce::StringArray VelvetLayerAudioProcessor::moduleNames { "Pitch", "Grain", "Space", "Texture", "Motion" };

namespace
{
    // parameter ids of each module (used by roll + locks)
    const std::array<std::vector<const char*>, 5>& moduleParams()
    {
        static const std::array<std::vector<const char*>, 5> m { {
            { "octave", "semis", "detune" },
            { "size", "density", "spray", "jitter", "reverse", "speed" },
            { "spacemode", "decay", "spaceamt" },
            { "wobble", "lofi", "lowcut", "highcut" },
            { "panrate", "pandepth", "width" } } };
        return m;
    }

    const std::vector<velvet::FactoryPreset>& presets()
    {
        static const std::vector<velvet::FactoryPreset> p {
            { "Init - Octave Cloud",   {} },
            { "Glass Halo",            { { "octave", 3 }, { "size", 90 }, { "density", 22 }, { "jitter", 35 }, { "spacemode", 3 }, { "decay", 9 }, { "spaceamt", 60 }, { "lowcut", 450 } } },
            { "Halftime Smear",        { { "octave", 1 }, { "speed", 1 }, { "size", 260 }, { "density", 10 }, { "spray", 400 }, { "spaceamt", 45 }, { "wobble", 35 } } },
            { "Frozen Pad",            { { "octave", 1 }, { "speed", 3 }, { "size", 320 }, { "density", 18 }, { "spray", 700 }, { "spacemode", 0 }, { "decay", 12 }, { "spaceamt", 65 } } },
            { "Lo-Fi Dust",            { { "octave", 1 }, { "lofi", 55 }, { "wobble", 50 }, { "highcut", 4200 }, { "spacemode", 2 }, { "spaceamt", 35 } } },
            { "Deep Under",            { { "octave", 0 }, { "size", 200 }, { "density", 12 }, { "highcut", 2500 }, { "spaceamt", 55 }, { "decay", 8 }, { "layer", -2 } } },
            { "Reverse Haze",          { { "octave", 2 }, { "reverse", 85 }, { "size", 180 }, { "spray", 500 }, { "spaceamt", 55 }, { "pandepth", 50 } } },
            { "Fifth Sparkle",         { { "octave", 2 }, { "semis", 7 }, { "jitter", 25 }, { "spacemode", 1 }, { "decay", 4 }, { "spaceamt", 50 }, { "panrate", 1 }, { "pandepth", 45 } } },
            { "Tape Ghost",            { { "octave", 1 }, { "speed", 2 }, { "wobble", 70 }, { "lofi", 20 }, { "highcut", 6000 }, { "spaceamt", 40 } } },
            { "Wide Shimmer Rise",     { { "octave", 2 }, { "spacemode", 3 }, { "decay", 14 }, { "spaceamt", 75 }, { "width", 160 }, { "density", 26 } } },
        };
        return p;
    }
}

VelvetLayerAudioProcessor::VelvetLayerAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout VelvetLayerAudioProcessor::createLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    using Range = juce::NormalisableRange<float>;
    using Attr = juce::AudioParameterFloatAttributes;
    auto pct = Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; });
    auto ms  = Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " ms"; });
    auto add = [&] (auto p) { params.push_back (std::move (p)); };
    auto onOff = [&] (const char* id, const char* name) { add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, true)); };

    onOff ("pitchon", "Pitch On");
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "octave", 1 }, "Octave", octaveNames, 2));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "semis", 1 }, "Semitones", Range (-12.0f, 12.0f, 1.0f), 0.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + juce::String (juce::roundToInt (v)) + " st"; })));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "detune", 1 }, "Detune", Range (0.0f, 30.0f, 0.1f), 6.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " ct"; })));

    onOff ("grainon", "Grain On");
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "size", 1 }, "Grain Size", logRange (10.0f, 500.0f), 120.0f, ms));
    Range dens (1.0f, 60.0f, 0.1f); dens.setSkewForCentre (14.0f);
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "density", 1 }, "Density", dens, 14.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " /s"; })));
    Range spr (0.0f, 1000.0f, 1.0f); spr.setSkewForCentre (180.0f);
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "spray", 1 }, "Spray", spr, 180.0f, ms));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "jitter", 1 }, "Jitter", Range (0.0f, 100.0f, 0.1f), 20.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "reverse", 1 }, "Reverse", Range (0.0f, 100.0f, 0.1f), 20.0f, pct));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "speed", 1 }, "Speed", speedNames, 0));

    onOff ("spaceon", "Space On");
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "spacemode", 1 }, "Space Mode", spaceNames, 0));
    Range dec (0.5f, 20.0f, 0.01f); dec.setSkewForCentre (5.0f);
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "decay", 1 }, "Decay", dec, 6.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " s"; })));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "spaceamt", 1 }, "Space Amount", Range (0.0f, 100.0f, 0.1f), 50.0f, pct));

    onOff ("textureon", "Texture On");
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "wobble", 1 }, "Wobble", Range (0.0f, 100.0f, 0.1f), 25.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "lofi", 1 }, "Lo-Fi", Range (0.0f, 100.0f, 0.1f), 0.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "lowcut", 1 }, "Low Cut", logRange (20.0f, 2000.0f), 200.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return v <= 20.5f ? juce::String ("Off") : hzText (v); })));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "highcut", 1 }, "High Cut", logRange (1000.0f, 20000.0f), 9000.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return v >= 19900.0f ? juce::String ("Off") : hzText (v); })));

    onOff ("motionon", "Motion On");
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "panrate", 1 }, "Pan Rate", panNames, 2));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "pandepth", 1 }, "Pan Depth", Range (0.0f, 100.0f, 0.1f), 30.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "width", 1 }, "Width", Range (0.0f, 200.0f, 0.1f), 120.0f, pct));

    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "layer", 1 }, "Layer Level", Range (-36.0f, 12.0f, 0.1f), 0.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + juce::String (v, 1) + " dB"; })));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "dry", 1 }, "Dry", Range (0.0f, 100.0f, 0.1f), 100.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "output", 1 }, "Output", Range (-24.0f, 12.0f, 0.1f), 0.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + juce::String (v, 1) + " dB"; })));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "capbars", 1 }, "Capture Length", capBarNames, 2));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "capsrc", 1 }, "Capture Source", capSrcNames, 0));
    return { params.begin(), params.end() };
}

float VelvetLayerAudioProcessor::getParam (const char* id) const
{
    if (auto* v = apvts.getRawParameterValue (id)) return v->load();
    jassertfalse;
    return 0.0f;
}

ly::Params VelvetLayerAudioProcessor::readParams() const
{
    ly::Params p;
    p.pitchOn = getParam ("pitchon") > 0.5f; p.octave = (int) getParam ("octave") - 1; p.semis = getParam ("semis"); p.detuneCents = getParam ("detune");
    p.grainOn = getParam ("grainon") > 0.5f; p.sizeMs = getParam ("size"); p.density = getParam ("density"); p.sprayMs = getParam ("spray");
    p.jitter = getParam ("jitter") / 100.0f; p.reverse = getParam ("reverse") / 100.0f; p.speed = (int) getParam ("speed");
    p.spaceOn = getParam ("spaceon") > 0.5f; p.spaceMode = (int) getParam ("spacemode"); p.decay = getParam ("decay"); p.spaceAmt = getParam ("spaceamt") / 100.0f;
    p.textureOn = getParam ("textureon") > 0.5f; p.wobble = getParam ("wobble") / 100.0f; p.lofi = getParam ("lofi") / 100.0f;
    p.lowCutHz = getParam ("lowcut"); p.highCutHz = getParam ("highcut");
    p.motionOn = getParam ("motionon") > 0.5f; p.panRate = (int) getParam ("panrate"); p.panDepth = getParam ("pandepth") / 100.0f; p.width = getParam ("width") / 100.0f;
    p.layerDb = getParam ("layer"); p.dry = getParam ("dry") / 100.0f; p.outDb = getParam ("output");
    return p;
}

//==============================================================================
VelvetLayerAudioProcessor::Snapshot VelvetLayerAudioProcessor::snapshot() const
{
    Snapshot s;
    for (const auto& list : moduleParams())
        for (auto* id : list) s.push_back ({ id, getParam (id) });
    return s;
}

void VelvetLayerAudioProcessor::setPlain (const juce::String& id, float v)
{
    if (auto* p = apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (v));
        p->endChangeGesture();
    }
}

// "Smart" roll: musical ranges, biased by the input's brightness (bright input -> lower,
// darker layers; dull input -> higher, airier layers). Locked modules are left alone.
void VelvetLayerAudioProcessor::roll()
{
    undoStack.push_back (snapshot());
    if (undoStack.size() > 32) undoStack.erase (undoStack.begin());
    ++rollCount;
    auto& r = random;
    const float bright = engine.uiBrightness.load();
    auto between = [&] (float a, float b) { return a + (b - a) * r.nextFloat(); };
    auto pick = [&] (std::initializer_list<float> weights)
    {
        float total = 0; for (float w : weights) total += w;
        float x = r.nextFloat() * total; int i = 0;
        for (float w : weights) { if ((x -= w) <= 0.0f) return i; ++i; }
        return i - 1;
    };

    if (! locks[0])
    {
        const int oct = bright > 0.55f ? pick ({ 3, 3, 3, 1 }) : pick ({ 1, 2, 4, 3 });   // index: -1,0,+1,+2
        setPlain ("octave", (float) oct);
        const int s = pick ({ 6, 2, 1, 1, 1 });
        setPlain ("semis", (float) (s == 0 ? 0 : (s == 1 ? 7 : (s == 2 ? 5 : (s == 3 ? -5 : 12 * (oct >= 3 ? 0 : 1))))));
        setPlain ("detune", between (0.0f, 14.0f));
    }
    if (! locks[1])
    {
        setPlain ("size", std::exp (between (std::log (40.0f), std::log (320.0f))));
        setPlain ("density", between (6.0f, 30.0f));
        setPlain ("spray", between (20.0f, 600.0f));
        setPlain ("jitter", between (0.0f, 60.0f));
        setPlain ("reverse", r.nextFloat() < 0.35f ? between (40.0f, 90.0f) : between (0.0f, 25.0f));
        setPlain ("speed", (float) pick ({ 3, 3, 2, 1 }));
    }
    if (! locks[2])
    {
        setPlain ("spacemode", (float) (bright > 0.55f ? pick ({ 3, 1, 2, 2 }) : pick ({ 2, 2, 1, 4 })));
        setPlain ("decay", std::exp (between (std::log (2.0f), std::log (12.0f))));
        setPlain ("spaceamt", between (25.0f, 70.0f));
    }
    if (! locks[3])
    {
        setPlain ("wobble", between (0.0f, 60.0f));
        setPlain ("lofi", r.nextFloat() < 0.3f ? between (15.0f, 55.0f) : 0.0f);
        setPlain ("lowcut", std::exp (between (std::log (150.0f), std::log (600.0f))));
        setPlain ("highcut", std::exp (between (std::log (bright > 0.55f ? 2500.0f : 4500.0f), std::log (bright > 0.55f ? 7000.0f : 13000.0f))));
    }
    if (! locks[4])
    {
        setPlain ("panrate", (float) pick ({ 1, 2, 3, 3, 2, 1 }));
        setPlain ("pandepth", between (0.0f, 70.0f));
        setPlain ("width", between (90.0f, 150.0f));
    }
}

bool VelvetLayerAudioProcessor::undo()
{
    if (undoStack.empty()) return false;
    for (const auto& [id, v] : undoStack.back()) setPlain (id, v);
    undoStack.pop_back();
    return true;
}

juce::File VelvetLayerAudioProcessor::capture()
{
    static const int bars[4] = { 1, 2, 4, 8 };
    const int nb = bars[juce::jlimit (0, 3, (int) getParam ("capbars"))];
    const bool full = (int) getParam ("capsrc") == 1;
    auto& e = engine;
    const int64_t written = e.capWritten.load (std::memory_order_acquire);
    int64_t want = (int64_t) (nb * 4.0 * 60.0 / juce::jlimit (20.0, 999.0, bpm.load()) * sampleRate);
    want = juce::jmin (want, (int64_t) e.capLen - (int64_t) sampleRate, written);
    if (want < 64) return {};

    juce::AudioBuffer<float> out (2, (int) want);
    for (int c = 0; c < 2; ++c)
    {
        const auto& ring = full ? e.capFull[c] : e.capWet[c];
        float* d = out.getWritePointer (c);
        for (int64_t i = 0; i < want; ++i) d[i] = ring[(size_t) ((written - want + i) % e.capLen)];
    }
    // 5 ms fades so the clip drops in click-free
    const int f = juce::jmin ((int) want / 4, (int) (0.005 * sampleRate));
    out.applyGainRamp (0, f, 0.0f, 1.0f);
    out.applyGainRamp ((int) want - f, f, 1.0f, 0.0f);

    auto dir = juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("Velvet Layer Captures");
    dir.createDirectory();
    auto file = dir.getChildFile ("Layer " + juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H-%M-%S") + (full ? " full" : "") + ".wav");
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> os (file.createOutputStream());
    if (os == nullptr) return {};
    std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (os.get(), sampleRate, 2, 24, {}, 0));
    if (writer == nullptr) return {};
    os.release();
    writer->writeFromAudioSampleBuffer (out, 0, out.getNumSamples());
    return file;
}

//==============================================================================
int VelvetLayerAudioProcessor::getNumPrograms() { return (int) presets().size(); }
const juce::String VelvetLayerAudioProcessor::getProgramName (int i)
{
    return i >= 0 && i < (int) presets().size() ? juce::String (presets()[(size_t) i].name) : juce::String();
}
void VelvetLayerAudioProcessor::setCurrentProgram (int i)
{
    if (i < 0 || i >= (int) presets().size()) return;
    currentPreset = i;
    velvet::applyFactoryPreset (*this, apvts, presets()[(size_t) i]);
}

bool VelvetLayerAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono()) return false;
    const auto& in = layouts.getMainInputChannelSet();
    return in == out || (in == juce::AudioChannelSet::mono() && out == juce::AudioChannelSet::stereo());
}

void VelvetLayerAudioProcessor::prepareToPlay (double sr, int)
{
    sampleRate = sr;
    engine.prepare (sr);
    engine.setParams (readParams());
}

void VelvetLayerAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() == 0) return;
    if (getTotalNumInputChannels() == 1 && buffer.getNumChannels() > 1) buffer.copyFrom (1, 0, buffer, 0, 0, n);

    ly::BlockInfo info;
    if (auto* ph = getPlayHead())
        if (const auto pos = ph->getPosition())
        {
            info.playing = pos->getIsPlaying();
            if (const auto b = pos->getBpm()) info.bpm = *b;
            if (const auto q = pos->getPpqPosition()) info.ppq = *q; else info.playing = false;
        }
    bpm.store (info.bpm);
    engine.setParams (readParams());
    engine.process (buffer.getWritePointer (0), buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr, n, info);
}

juce::AudioProcessorEditor* VelvetLayerAudioProcessor::createEditor() { return new VelvetLayerAudioProcessorEditor (*this); }

void VelvetLayerAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    xml->setAttribute ("program", currentPreset);
    juce::String l; for (bool b : locks) l << (b ? "1" : "0");
    xml->setAttribute ("locks", l);
    copyXmlToBinary (*xml, destData);
}

void VelvetLayerAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    currentPreset = xml->getIntAttribute ("program", 0);
    const auto l = xml->getStringAttribute ("locks");
    for (int i = 0; i < 5 && i < l.length(); ++i) locks[(size_t) i] = l[i] == '1';
    apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VelvetLayerAudioProcessor(); }
