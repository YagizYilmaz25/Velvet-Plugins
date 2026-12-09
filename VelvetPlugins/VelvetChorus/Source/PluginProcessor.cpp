#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Common.h"

using velvet::logRange;
using velvet::hzText;

const juce::StringArray VelvetChorusAudioProcessor::modeNames { "Juno I", "Juno II", "Juno I+II", "Dimension", "Ensemble", "Wide" };

namespace
{
    const std::vector<velvet::FactoryPreset>& presets()
    {
        static const std::vector<velvet::FactoryPreset> p {
            { "Juno I",                { { "mode", 0 } } },
            { "Juno II",               { { "mode", 1 } } },
            { "Juno I+II Vibrato",     { { "mode", 2 }, { "mix", 55 } } },
            { "Dimension 1 (Subtle)",  { { "mode", 3 }, { "rate", 0.8f }, { "depth", 60 }, { "mix", 50 }, { "vintage", 15 } } },
            { "Dimension 4 (Wide)",    { { "mode", 3 }, { "rate", 1.6f }, { "depth", 140 }, { "mix", 55 }, { "width", 120 } } },
            { "String Ensemble",       { { "mode", 4 }, { "mix", 60 }, { "vintage", 45 }, { "tone", 9000 } } },
            { "Lush Pad",              { { "mode", 4 }, { "depth", 140 }, { "width", 135 }, { "mix", 60 }, { "rate", 0.8f } } },
            { "Wide Vocal Doubler",    { { "mode", 5 }, { "detune", 7 }, { "mix", 35 }, { "vintage", 0 }, { "bassmono", 200 } } },
            { "Clean Guitar Shimmer",  { { "mode", 1 }, { "tone", 9500 }, { "vintage", 10 }, { "mix", 45 }, { "depth", 85 } } },
            { "Jet Flange",            { { "mode", 1 }, { "depth", 45 }, { "feedback", 72 }, { "rate", 0.5f }, { "mix", 50 }, { "vintage", 20 } } },
            { "80s Synth Chorus",      { { "mode", 1 }, { "depth", 120 }, { "vintage", 55 }, { "mix", 55 }, { "width", 125 } } },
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
}

juce::AudioProcessorValueTreeState::ParameterLayout VelvetChorusAudioProcessor::createLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    using Range = juce::NormalisableRange<float>;
    using Attr = juce::AudioParameterFloatAttributes;
    auto pct = Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; });
    auto add = [&] (auto p) { params.push_back (std::move (p)); };

    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "mode", 1 }, "Mode", modeNames, 0));
    Range rate (0.25f, 4.0f, 0.01f); rate.setSkewForCentre (1.0f);
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "rate", 1 }, "Rate", rate, 1.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return "x" + juce::String (v, 2); })));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "depth", 1 }, "Depth", Range (0.0f, 200.0f, 0.1f), 100.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "feedback", 1 }, "Feedback", Range (-90.0f, 90.0f, 0.1f), 0.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + juce::String (juce::roundToInt (v)) + " %"; })));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "tone", 1 }, "Tone", logRange (1000.0f, 20000.0f), 20000.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return v >= 19900.0f ? juce::String ("Open") : hzText (v); })));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "bassmono", 1 }, "Bass Keep", logRange (20.0f, 500.0f), 120.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return v <= 20.5f ? juce::String ("Off") : hzText (v); })));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "vintage", 1 }, "Vintage", Range (0.0f, 100.0f, 0.1f), 35.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "width", 1 }, "Width", Range (0.0f, 150.0f, 0.1f), 100.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "detune", 1 }, "Detune", Range (1.0f, 30.0f, 0.1f), 9.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " ct"; })));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "mix", 1 }, "Mix", Range (0.0f, 100.0f, 0.1f), 50.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "output", 1 }, "Output", Range (-24.0f, 12.0f, 0.1f), 0.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + juce::String (v, 1) + " dB"; })));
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
    return p;
}

int VelvetChorusAudioProcessor::getNumPrograms() { return (int) presets().size(); }
const juce::String VelvetChorusAudioProcessor::getProgramName (int i)
{
    return i >= 0 && i < (int) presets().size() ? juce::String (presets()[(size_t) i].name) : juce::String();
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

void VelvetChorusAudioProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate);
    engine.setParams (readParams());
}

void VelvetChorusAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() == 0) return;
    if (getTotalNumInputChannels() == 1 && buffer.getNumChannels() > 1)
        buffer.copyFrom (1, 0, buffer, 0, 0, n);
    engine.setParams (readParams());
    engine.process (buffer.getWritePointer (0), buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr, n);
}

juce::AudioProcessorEditor* VelvetChorusAudioProcessor::createEditor() { return new VelvetChorusAudioProcessorEditor (*this); }

void VelvetChorusAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    xml->setAttribute ("program", currentPreset);
    copyXmlToBinary (*xml, destData);
}

void VelvetChorusAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
    {
        currentPreset = xml->getIntAttribute ("program", 0);
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VelvetChorusAudioProcessor(); }
