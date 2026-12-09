#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Common.h"

using velvet::logRange;
using velvet::hzText;

const juce::StringArray VelvetDelayAudioProcessor::modeNames   { "Digital", "Tape", "Analog", "Diffuse" };
const juce::StringArray VelvetDelayAudioProcessor::stereoNames { "Stereo", "Ping-Pong", "Wide" };
const juce::StringArray VelvetDelayAudioProcessor::syncNames   { "Sync", "ms" };
const juce::StringArray VelvetDelayAudioProcessor::linkNames   { "Free", "Link" };
const juce::StringArray VelvetDelayAudioProcessor::divisionNames { "1/64", "1/32", "1/16T", "1/16", "1/8T", "1/16.", "1/8", "1/4T",
                                                                   "1/8.", "1/4", "1/2T", "1/4.", "1/2", "1/2.", "1 Bar" };

namespace
{
    const std::vector<velvet::FactoryPreset>& presets()
    {
        static const std::vector<velvet::FactoryPreset> p {
            { "Init - Tape 1/8",          { { "mode", 1 } } },
            { "Vocal Slap",               { { "mode", 1 }, { "sync", 1 }, { "msl", 110 }, { "feedback", 8 }, { "mix", 18 }, { "highcut", 6500 }, { "drive", 30 } } },
            { "Quarter Tape Echo",        { { "mode", 1 }, { "divl", 9 }, { "feedback", 42 }, { "mix", 25 }, { "highcut", 5500 }, { "mod", 40 } } },
            { "Dotted 1/8 Ping-Pong",     { { "mode", 0 }, { "stereo", 1 }, { "divl", 8 }, { "feedback", 45 }, { "mix", 25 }, { "lowcut", 200 } } },
            { "Dub Echo",                 { { "mode", 1 }, { "divl", 11 }, { "feedback", 78 }, { "drive", 60 }, { "lowcut", 220 }, { "highcut", 2800 },
                                            { "mod", 55 }, { "mix", 35 } } },
            { "Analog Bucket",            { { "mode", 2 }, { "divl", 6 }, { "feedback", 50 }, { "mix", 28 }, { "mod", 35 } } },
            { "Ambient Wash",             { { "mode", 3 }, { "divl", 9 }, { "feedback", 72 }, { "diffusion", 85 }, { "mix", 40 }, { "width", 130 } } },
            { "Ducked Vocal Throw",       { { "mode", 0 }, { "divl", 9 }, { "feedback", 40 }, { "duck", 75 }, { "duckrel", 220 }, { "mix", 35 }, { "lowcut", 250 } } },
            { "Wide Doubler",             { { "mode", 0 }, { "stereo", 2 }, { "sync", 1 }, { "msl", 12 }, { "feedback", 0 }, { "mix", 35 } } },
            { "Lo-Fi Space",              { { "mode", 2 }, { "divl", 9 }, { "feedback", 60 }, { "highcut", 2400 }, { "drive", 70 }, { "mod", 75 }, { "mix", 35 } } },
            { "Runaway (Careful!)",       { { "mode", 1 }, { "divl", 6 }, { "feedback", 104 }, { "drive", 50 }, { "highcut", 4000 }, { "mix", 35 } } },
            { "Rhythmic 1/16 Stereo",     { { "mode", 0 }, { "link", 0 }, { "divl", 3 }, { "divr", 5 }, { "feedback", 35 }, { "mix", 22 } } },
        };
        return p;
    }
}

VelvetDelayAudioProcessor::VelvetDelayAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout VelvetDelayAudioProcessor::createLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    using Range = juce::NormalisableRange<float>;
    using Attr = juce::AudioParameterFloatAttributes;
    auto pct = Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; });
    auto add = [&] (auto p) { params.push_back (std::move (p)); };

    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "mode", 1 },   "Mode",   modeNames, 1));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "stereo", 1 }, "Stereo", stereoNames, 0));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "sync", 1 },   "Time Mode", syncNames, 0));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "link", 1 },   "Link", linkNames, 1));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "divl", 1 },   "Time L (Sync)", divisionNames, 6));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "divr", 1 },   "Time R (Sync)", divisionNames, 8));
    auto msAttr = Attr().withStringFromValueFunction ([] (float v, int) { return v >= 1000.0f ? juce::String (v / 1000.0f, 2) + " s" : (v < 100.0f ? juce::String (v, 1) : juce::String (juce::roundToInt (v))) + " ms"; });
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "msl", 1 }, "Time L (ms)", logRange (1.0f, 3900.0f), 375.0f, msAttr));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "msr", 1 }, "Time R (ms)", logRange (1.0f, 3900.0f), 500.0f, msAttr));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "feedback", 1 }, "Feedback", Range (0.0f, 110.0f, 0.1f), 45.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "lowcut", 1 }, "Low Cut", logRange (20.0f, 2000.0f), 120.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return v <= 20.5f ? juce::String ("Off") : hzText (v); })));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "highcut", 1 }, "High Cut", logRange (800.0f, 20000.0f), 9000.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return v >= 19900.0f ? juce::String ("Off") : hzText (v); })));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "drive", 1 }, "Drive", Range (0.0f, 100.0f, 0.1f), 25.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "mod", 1 }, "Modulation", Range (0.0f, 100.0f, 0.1f), 30.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "diffusion", 1 }, "Diffusion", Range (0.0f, 100.0f, 0.1f), 60.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "duck", 1 }, "Ducking", Range (0.0f, 100.0f, 0.1f), 0.0f, pct));
    Range rel (20.0f, 1500.0f, 1.0f); rel.setSkewForCentre (250.0f);
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "duckrel", 1 }, "Duck Release", rel, 250.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " ms"; })));
    add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "freeze", 1 }, "Freeze", false));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "width", 1 }, "Width", Range (0.0f, 150.0f, 0.1f), 100.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "mix", 1 }, "Mix", Range (0.0f, 100.0f, 0.1f), 30.0f, pct));
    add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "output", 1 }, "Output", Range (-24.0f, 12.0f, 0.1f), 0.0f,
            Attr().withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + juce::String (v, 1) + " dB"; })));
    return { params.begin(), params.end() };
}

float VelvetDelayAudioProcessor::getParam (const char* id) const
{
    if (auto* v = apvts.getRawParameterValue (id)) return v->load();
    jassertfalse;
    return 0.0f;
}

dl::Params VelvetDelayAudioProcessor::readParams() const
{
    dl::Params p;
    p.mode = (int) getParam ("mode");
    p.stereo = (int) getParam ("stereo");
    p.sync = (int) getParam ("sync") == 0;
    p.link = (int) getParam ("link") == 1;
    p.divL = (int) getParam ("divl");
    p.divR = (int) getParam ("divr");
    p.msL = getParam ("msl");
    p.msR = getParam ("msr");
    p.feedback = getParam ("feedback") / 100.0f;
    p.lowCutHz = getParam ("lowcut");
    p.highCutHz = getParam ("highcut");
    p.drive = getParam ("drive") / 100.0f;
    p.mod = getParam ("mod") / 100.0f;
    p.diffusion = getParam ("diffusion") / 100.0f;
    p.duck = getParam ("duck") / 100.0f;
    p.duckReleaseMs = getParam ("duckrel");
    p.freeze = getParam ("freeze") > 0.5f;
    p.width = getParam ("width") / 100.0f;
    p.mix = getParam ("mix") / 100.0f;
    p.outDb = getParam ("output");
    return p;
}

int VelvetDelayAudioProcessor::getNumPrograms() { return (int) presets().size(); }
const juce::String VelvetDelayAudioProcessor::getProgramName (int i)
{
    return i >= 0 && i < (int) presets().size() ? juce::String (presets()[(size_t) i].name) : juce::String();
}
void VelvetDelayAudioProcessor::setCurrentProgram (int i)
{
    if (i < 0 || i >= (int) presets().size()) return;
    currentPreset = i;
    velvet::applyFactoryPreset (*this, apvts, presets()[(size_t) i]);
}

bool VelvetDelayAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    const auto& in = layouts.getMainInputChannelSet();
    return in == out || (in == juce::AudioChannelSet::mono() && out == juce::AudioChannelSet::stereo());
}

void VelvetDelayAudioProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate);
    engine.setParams (readParams());
}

void VelvetDelayAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() == 0) return;
    if (getTotalNumInputChannels() == 1 && buffer.getNumChannels() > 1)
        buffer.copyFrom (1, 0, buffer, 0, 0, n);   // mono in -> stereo out

    dl::BlockInfo info;
    info.bpm = lastBpm.load();   // keep the last known tempo if the host skips it for a block
    if (auto* ph = getPlayHead())
        if (const auto pos = ph->getPosition())
            if (const auto bpm = pos->getBpm()) if (*bpm > 1.0) info.bpm = *bpm;
    lastBpm.store (info.bpm);

    engine.setParams (readParams());
    engine.process (buffer.getWritePointer (0), buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr, n, info);
}

juce::AudioProcessorEditor* VelvetDelayAudioProcessor::createEditor() { return new VelvetDelayAudioProcessorEditor (*this); }

void VelvetDelayAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    xml->setAttribute ("program", currentPreset);
    copyXmlToBinary (*xml, destData);
}

void VelvetDelayAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
    {
        currentPreset = xml->getIntAttribute ("program", 0);
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VelvetDelayAudioProcessor(); }
