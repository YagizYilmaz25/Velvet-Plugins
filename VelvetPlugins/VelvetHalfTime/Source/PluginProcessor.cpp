#include "PluginProcessor.h"
#include "PluginEditor.h"

const juce::StringArray VelvetHalfTimeAudioProcessor::loopNames  { "1/16", "1/8T", "1/8", "1/4", "1/2", "1 Bar", "2 Bars", "4 Bars", "8 Bars" };
const juce::StringArray VelvetHalfTimeAudioProcessor::speedNames { "2x", "1.5x", "4x" };
const juce::StringArray VelvetHalfTimeAudioProcessor::modeNames  { "Tape", "Keep Pitch" };
const juce::StringArray VelvetHalfTimeAudioProcessor::splitNames { "Full", "Low", "High" };

namespace
{
    juce::NormalisableRange<float> logRange (float lo, float hi)
    {
        return { lo, hi,
                 [] (float s, float e, float x) { return s * std::pow (e / s, x); },
                 [] (float s, float e, float v) { return std::log (v / s) / std::log (e / s); },
                 [] (float s, float e, float v) { return juce::jlimit (s, e, v); } };
    }

    juce::String hzText (float hz)
    {
        return hz >= 1000.0f ? juce::String (hz / 1000.0f, 2) + " kHz" : juce::String (juce::roundToInt (hz)) + " Hz";
    }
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
                         Attr().withStringFromValueFunction ([] (float v, int) { return v <= 0.0f ? juce::String ("Off") : juce::String (v, 2) + " bar"; })));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "splitfreq", 1 }, "Split Freq", logRange (40.0f, 8000.0f), 250.0f,
                         Attr().withStringFromValueFunction ([] (float v, int) { return hzText (v); })));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "lowcut", 1 }, "Low Cut", logRange (20.0f, 1000.0f), 20.0f,
                         Attr().withStringFromValueFunction ([] (float v, int) { return v <= 20.5f ? juce::String ("Off") : hzText (v); })));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "highcut", 1 }, "High Cut", logRange (1000.0f, 20000.0f), 20000.0f,
                         Attr().withStringFromValueFunction ([] (float v, int) { return v >= 19900.0f ? juce::String ("Off") : hzText (v); })));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "mix", 1 }, "Mix", Range (0.0f, 100.0f, 0.1f), 100.0f,
                         Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; })));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "output", 1 }, "Output", Range (-24.0f, 12.0f, 0.1f), 0.0f,
                         Attr().withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + juce::String (v, 1) + " dB"; })));

    return { params.begin(), params.end() };
}

float VelvetHalfTimeAudioProcessor::getParam (const char* id) const
{
    if (auto* v = apvts.getRawParameterValue (id)) return v->load();
    jassertfalse;
    return 0.0f;
}

ht::Params VelvetHalfTimeAudioProcessor::readParams() const
{
    ht::Params p;
    p.power     = getParam ("power") > 0.5f;
    p.loop      = (int) getParam ("loop");
    p.speed     = (int) getParam ("speed");
    p.keepPitch = (int) getParam ("mode") == 1;
    p.split     = (int) getParam ("split");
    p.smoothMs  = getParam ("smooth");
    p.grainMs   = getParam ("grain");
    p.fadeBeats = getParam ("fade") * 4.0f;   // refined with the real bar length in processBlock
    p.splitHz   = getParam ("splitfreq");
    p.lowCutHz  = getParam ("lowcut");
    p.highCutHz = getParam ("highcut");
    p.mix       = getParam ("mix") / 100.0f;
    p.outDb     = getParam ("output");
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
    const auto p = readParams();
    engine.setParams (p);
    keepPitchReported.store (p.keepPitch);
    setLatencySamples (ht::Engine::latencyFor (p.keepPitch, sampleRate));
}

void VelvetHalfTimeAudioProcessor::handleAsyncUpdate()
{
    setLatencySamples (ht::Engine::latencyFor (keepPitchReported.load(), currentSampleRate));
}

void VelvetHalfTimeAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);
    if (buffer.getNumChannels() == 0 || numSamples == 0)
        return;

    ht::Transport t;
    if (auto* ph = getPlayHead())
    {
        if (const auto pos = ph->getPosition())
        {
            t.playing = pos->getIsPlaying();
            if (const auto bpm = pos->getBpm()) t.bpm = *bpm;
            if (const auto ppq = pos->getPpqPosition()) t.ppq = *ppq; else t.playing = false;
            if (const auto sig = pos->getTimeSignature())
                if (sig->denominator > 0) t.barBeats = 4.0 * sig->numerator / sig->denominator;
        }
    }

    auto p = readParams();
    p.fadeBeats = getParam ("fade") * (float) t.barBeats;
    engine.setParams (p);

    if (p.keepPitch != keepPitchReported.load())
    {
        keepPitchReported.store (p.keepPitch);
        triggerAsyncUpdate();
    }

    float* L = buffer.getWritePointer (0);
    float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    engine.process (L, R, numSamples, t);
}

juce::AudioProcessorEditor* VelvetHalfTimeAudioProcessor::createEditor()
{
    return new VelvetHalfTimeAudioProcessorEditor (*this);
}

void VelvetHalfTimeAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void VelvetHalfTimeAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VelvetHalfTimeAudioProcessor();
}
