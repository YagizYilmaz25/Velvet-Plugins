#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Common.h"

const juce::StringArray VelvetPianoAudioProcessor::modeNames { "Grand", "Upright", "Soft", "Lo-Fi" };
const juce::StringArray VelvetPianoAudioProcessor::velCurveNames { "Normal", "Light", "Heavy", "Fixed" };
const juce::StringArray VelvetPianoAudioProcessor::perspectiveNames { "Player", "Audience" };

namespace
{
    const std::vector<velvet::FactoryPreset>& presets()
    {
        static const std::vector<velvet::FactoryPreset> list {
            { "Concert Grand",      { { "mode", 0 }, { "reverb", 28 } } },
            { "Studio Grand Dry",   { { "mode", 0 }, { "reverb", 6 }, { "tone", 10 }, { "mechanics", 70 }, { "out", 0.6 } } },
            { "Pop Ballad Grand",   { { "mode", 0 }, { "reverb", 38 }, { "tone", 25 }, { "dynamics", 60 }, { "width", 115 } } },
            { "Dark Cinematic",     { { "mode", 0 }, { "reverb", 60 }, { "tone", -45 }, { "release", 160 }, { "out", -1.8 } } },
            { "Parlour Upright",    { { "mode", 1 }, { "reverb", 18 }, { "out", -0.9 } } },
            { "Honky Room",         { { "mode", 1 }, { "reverb", 12 }, { "tone", 30 }, { "mechanics", 140 }, { "width", 80 } } },
            { "Felt Night",         { { "mode", 2 }, { "felt", 70 }, { "reverb", 30 }, { "out", 2.3 } } },
            { "Whisper Felt",       { { "mode", 2 }, { "felt", 95 }, { "reverb", 45 }, { "mechanics", 150 }, { "release", 140 }, { "out", 3.0 } } },
            { "Warm Soft Keys",     { { "mode", 2 }, { "felt", 40 }, { "reverb", 22 }, { "tone", 10 }, { "out", 1.2 } } },
            { "Lo-Fi Bedroom",      { { "mode", 3 }, { "age", 50 }, { "reverb", 20 }, { "out", -1.8 } } },
            { "Dusty Cassette",     { { "mode", 3 }, { "age", 85 }, { "reverb", 15 }, { "tone", -20 } } },
            { "Rainy Window",       { { "mode", 3 }, { "age", 35 }, { "reverb", 40 }, { "release", 150 }, { "out", -2.7 } } },
            // 2.0
            { "Pedal Bloom Grand",  { { "mode", 0 }, { "resonance", 75 }, { "reverb", 34 }, { "stretch", 70 } } },
            { "Pop Bright Grand",   { { "mode", 0 }, { "tone", 40 }, { "dynamics", 45 }, { "lid", 80 }, { "reverb", 18 }, { "velcurve", 1 }, { "out", -2.0 } } },
            { "Gospel Grand",       { { "mode", 0 }, { "tone", 20 }, { "dynamics", 85 }, { "reverb", 30 }, { "velcurve", 1 }, { "resonance", 45 }, { "out", -2.5 } } },
            { "Jazz Club Grand",    { { "mode", 0 }, { "reverb", 14 }, { "tone", -10 }, { "lid", 40 }, { "width", 85 }, { "out", 0.8 } } },
            { "Audience Concert",   { { "mode", 0 }, { "reverb", 42 }, { "perspective", 1 }, { "width", 90 }, { "stretch", 80 }, { "out", 0.5 } } },
            { "Neo-Soul Upright",   { { "mode", 1 }, { "tone", -10 }, { "reverb", 22 }, { "release", 120 }, { "velcurve", 1 }, { "out", -2.3 } } },
            { "Close Upright Ballad", { { "mode", 1 }, { "reverb", 8 }, { "mechanics", 120 }, { "resonance", 50 }, { "out", -0.7 } } },
            { "Lullaby Felt",       { { "mode", 2 }, { "felt", 85 }, { "reverb", 50 }, { "lid", 20 }, { "out", 2.7 } } },
            { "Cinematic Felt Hall", { { "mode", 2 }, { "felt", 60 }, { "reverb", 70 }, { "resonance", 60 }, { "release", 180 }, { "out", 1.3 } } },
            { "Ambient Wash",       { { "mode", 2 }, { "felt", 50 }, { "reverb", 100 }, { "release", 250 }, { "resonance", 80 }, { "width", 130 }, { "out", -0.9 } } },
            { "Lo-Fi Study Keys",   { { "mode", 3 }, { "age", 60 }, { "reverb", 25 }, { "tone", -15 }, { "out", -1.6 } } },
            { "Vinyl Sunday",       { { "mode", 3 }, { "age", 95 }, { "reverb", 30 } } },
        };
        return list;
    }
}

VelvetPianoAudioProcessor::VelvetPianoAudioProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createLayout())
{
    engine.setLibrary (&library.get());
    library->request (pn::setForMode ((int) getParam ("mode")));
}

juce::AudioProcessorValueTreeState::ParameterLayout VelvetPianoAudioProcessor::createLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    using Range = juce::NormalisableRange<float>;
    using Attr = juce::AudioParameterFloatAttributes;
    auto pct = Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; });
    auto bip = Attr().withStringFromValueFunction ([] (float v, int) { return v == 0.0f ? juce::String ("0") : (v > 0 ? "+" : "") + juce::String (juce::roundToInt (v)); });
    auto add = [&] (auto p) { params.push_back (std::move (p)); };

    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "mode", 1 }, "Piano", modeNames, 0));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "tone", 1 }, "Tone", Range (-100.0f, 100.0f, 1.0f), 0.0f, bip));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "dynamics", 1 }, "Dynamics", Range (0.0f, 100.0f, 1.0f), 75.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "release", 1 }, "Release", Range (40.0f, 300.0f, 1.0f), 100.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "mechanics", 1 }, "Mechanics", Range (0.0f, 200.0f, 1.0f), 100.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "width", 1 }, "Width", Range (0.0f, 150.0f, 1.0f), 100.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "reverb", 1 }, "Room", Range (0.0f, 100.0f, 1.0f), 25.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "felt", 1 }, "Felt", Range (0.0f, 100.0f, 1.0f), 60.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "age", 1 }, "Age", Range (0.0f, 100.0f, 1.0f), 50.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "tune", 1 }, "Tuning A4", Range (415.0f, 466.0f, 0.1f), 440.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " Hz"; })));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "out", 1 }, "Output", Range (-24.0f, 12.0f, 0.1f), 0.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + juce::String (v, 1) + " dB"; })));
    // 2.0 (appended: older projects keep their parameter order)
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "velcurve", 1 }, "Velocity Curve", velCurveNames, 0));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "stretch", 1 }, "Stretch Tuning", Range (0.0f, 100.0f, 1.0f), 50.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "resonance", 1 }, "String Resonance", Range (0.0f, 100.0f, 1.0f), 35.0f, pct));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "perspective", 1 }, "Perspective", perspectiveNames, 0));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "lid", 1 }, "Lid", Range (0.0f, 100.0f, 1.0f), 50.0f, pct));
    return { params.begin(), params.end() };
}

float VelvetPianoAudioProcessor::getParam (const char* id) const
{
    if (auto* p = apvts.getRawParameterValue (id)) return p->load();
    return 0.0f;
}

pn::Params VelvetPianoAudioProcessor::readParams() const
{
    pn::Params p;
    p.mode = juce::jlimit (0, 3, (int) getParam ("mode"));
    p.tone = getParam ("tone") / 100.0f;
    p.dynamics = getParam ("dynamics") / 100.0f;
    p.release = getParam ("release") / 100.0f;
    p.mechanics = getParam ("mechanics") / 100.0f;
    p.width = getParam ("width") / 100.0f;
    p.reverb = getParam ("reverb") / 100.0f;
    p.felt = getParam ("felt") / 100.0f;
    p.age = getParam ("age") / 100.0f;
    p.a4 = getParam ("tune");
    p.outDb = getParam ("out");
    p.velCurve = juce::jlimit (0, 3, (int) getParam ("velcurve"));
    p.stretch = getParam ("stretch") / 100.0f;
    p.resonance = getParam ("resonance") / 100.0f;
    p.perspective = juce::jlimit (0, 1, (int) getParam ("perspective"));
    p.lid = getParam ("lid") / 100.0f;
    return p;
}

int VelvetPianoAudioProcessor::getNumPrograms() { return (int) presets().size(); }
const juce::String VelvetPianoAudioProcessor::getProgramName (int i) { return presets()[(size_t) juce::jlimit (0, getNumPrograms() - 1, i)].name; }
void VelvetPianoAudioProcessor::setCurrentProgram (int i)
{
    currentPreset = juce::jlimit (0, getNumPrograms() - 1, i);
    velvet::applyFactoryPreset (*this, apvts, presets()[(size_t) currentPreset]);
}

void VelvetPianoAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    monoScratch.assign ((size_t) juce::jmax (1, samplesPerBlock), 0.0f);
    engine.prepare (sampleRate);
    engine.setParams (readParams());
}

bool VelvetPianoAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void VelvetPianoAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();
    if (n == 0 || buffer.getNumChannels() == 0) return;
    keyboardState.processNextMidiBuffer (midi, 0, n, true);
    engine.setParams (readParams());
    float* L = buffer.getWritePointer (0);
    float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    const bool mono = R == nullptr;
    if (mono)
    {
        if (monoScratch.size() < (size_t) n) monoScratch.resize ((size_t) n);   // only if the host exceeds the prepared block size
        std::fill (monoScratch.begin(), monoScratch.begin() + n, 0.0f);
        R = monoScratch.data();
    }
    int pos = 0;
    for (const auto meta : midi)
    {
        const int at = juce::jlimit (0, n, meta.samplePosition);
        if (at > pos) { engine.render (L, R, pos, at - pos); pos = at; }
        engine.handleMidi (meta.getMessage());
    }
    if (pos < n) engine.render (L, R, pos, n - pos);
    if (mono) for (int i = 0; i < n; ++i) L[i] = 0.5f * (L[i] + R[i]);
}

juce::AudioProcessorEditor* VelvetPianoAudioProcessor::createEditor() { return new VelvetPianoAudioProcessorEditor (*this); }

void VelvetPianoAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("preset", currentPreset, nullptr);
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void VelvetPianoAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    apvts.replaceState (juce::ValueTree::fromXml (*xml));
    currentPreset = juce::jlimit (0, getNumPrograms() - 1, (int) apvts.state.getProperty ("preset", 0));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VelvetPianoAudioProcessor(); }
