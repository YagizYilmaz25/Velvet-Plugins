#include "PluginProcessor.h"
#include "PluginEditor.h"

const juce::StringArray VelvetReverbAudioProcessor::modeNames  { "Room", "Chamber", "Hall", "Plate" };
const juce::StringArray VelvetReverbAudioProcessor::colorNames { "Modern", "1970s", "1980s", "Lo-Fi" };
const juce::StringArray VelvetReverbAudioProcessor::syncNames  { "Free", "1/64", "1/32", "1/16", "1/8", "1/4" };

namespace
{
    struct Preset { const char* name; std::vector<std::pair<const char*, float>> values; };

    // Values not listed fall back to the parameter's default
    const std::vector<Preset>& factoryPresets()
    {
        static const std::vector<Preset> p = {
            { "Init", {} },
            { "Vocal Plate",      { { "mode", 3 }, { "decay", 1.8f }, { "size", 50 }, { "predelay", 40 }, { "diffusion", 85 }, { "earlylate", 90 },
                                    { "moddepth", 35 }, { "bassmult", 0.9f }, { "hidamp", 9000 }, { "lowcut", 200 }, { "highcut", 11000 }, { "mix", 25 }, { "duck", 30 } } },
            { "Drum Room",        { { "mode", 0 }, { "decay", 0.9f }, { "size", 35 }, { "predelay", 5 }, { "diffusion", 70 }, { "earlylate", 40 },
                                    { "moddepth", 20 }, { "bassmult", 1.0f }, { "hidamp", 7000 }, { "lowcut", 150 }, { "highcut", 9000 }, { "mix", 20 } } },
            { "Tight Ambience",   { { "mode", 0 }, { "decay", 0.5f }, { "size", 25 }, { "predelay", 0 }, { "earlylate", 30 }, { "moddepth", 15 },
                                    { "lowcut", 200 }, { "highcut", 10000 }, { "mix", 15 } } },
            { "Big Hall",         { { "mode", 2 }, { "decay", 3.5f }, { "size", 85 }, { "predelay", 25 }, { "diffusion", 80 }, { "earlylate", 70 },
                                    { "moddepth", 40 }, { "bassmult", 1.3f }, { "hidamp", 6000 }, { "lowcut", 100 }, { "highcut", 10000 }, { "mix", 30 } } },
            { "Cathedral",        { { "mode", 2 }, { "decay", 8.0f }, { "size", 100 }, { "predelay", 60 }, { "diffusion", 90 }, { "earlylate", 85 },
                                    { "moddepth", 50 }, { "bassmult", 1.4f }, { "hidamp", 4500 }, { "lowcut", 80 }, { "highcut", 8000 }, { "mix", 35 } } },
            { "70s Chamber",      { { "mode", 1 }, { "color", 1 }, { "decay", 1.6f }, { "size", 55 }, { "predelay", 15 }, { "moddepth", 25 },
                                    { "hidamp", 5000 }, { "lowcut", 120 }, { "highcut", 7000 }, { "mix", 25 } } },
            { "80s Snare Plate",  { { "mode", 3 }, { "color", 2 }, { "decay", 2.2f }, { "size", 60 }, { "predelay", 10 }, { "moddepth", 60 },
                                    { "hidamp", 12000 }, { "lowcut", 250 }, { "highcut", 14000 }, { "mix", 30 } } },
            { "Ducked Vocal Hall",{ { "mode", 2 }, { "decay", 2.8f }, { "size", 70 }, { "pdsync", 3 }, { "earlylate", 75 }, { "moddepth", 40 },
                                    { "duck", 60 }, { "duckrel", 350 }, { "lowcut", 200 }, { "highcut", 10000 }, { "mix", 30 } } },
            { "Ambient Wash",     { { "mode", 2 }, { "decay", 12.0f }, { "size", 100 }, { "predelay", 80 }, { "diffusion", 100 }, { "earlylate", 100 },
                                    { "moddepth", 80 }, { "modrate", 0.4f }, { "bassmult", 1.2f }, { "hidamp", 5000 }, { "lowcut", 150 }, { "highcut", 9000 }, { "mix", 45 } } },
            { "Infinite Pad",     { { "mode", 2 }, { "decay", 20.0f }, { "size", 100 }, { "predelay", 30 }, { "diffusion", 100 }, { "earlylate", 100 },
                                    { "moddepth", 70 }, { "hidamp", 6000 }, { "lowcut", 120 }, { "mix", 50 } } },
            { "Lo-Fi Room",       { { "mode", 0 }, { "color", 3 }, { "decay", 1.2f }, { "size", 40 }, { "predelay", 10 }, { "mix", 30 } } },
        };
        return p;
    }
}

juce::StringArray VelvetReverbAudioProcessor::presetNames()
{
    juce::StringArray names;
    for (const auto& p : factoryPresets()) names.add (p.name);
    return names;
}

int VelvetReverbAudioProcessor::getNumPrograms() { return (int) factoryPresets().size(); }

const juce::String VelvetReverbAudioProcessor::getProgramName (int index)
{
    const auto& p = factoryPresets();
    return juce::isPositiveAndBelow (index, (int) p.size()) ? juce::String (p[(size_t) index].name) : juce::String();
}

void VelvetReverbAudioProcessor::applyPreset (int index)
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

VelvetReverbAudioProcessor::VelvetReverbAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createLayout())
{
    for (auto* param : getParameters())
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (param))
            raw[p->getParameterID()] = apvts.getRawParameterValue (p->getParameterID());
}

juce::AudioProcessorValueTreeState::ParameterLayout VelvetReverbAudioProcessor::createLayout()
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

    params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "mode", 1 },  "Mode",  modeNames, 2));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "color", 1 }, "Color", colorNames, 0));

    addFloat ("decay",     "Decay",      skewed (0.2f, 20.0f, 0.01f, 2.5f),      2.5f);
    addFloat ("size",      "Size",       Range (0.0f, 100.0f, 0.1f),             60.0f);
    addFloat ("predelay",  "Pre-Delay",  Range (0.0f, 250.0f, 0.1f),             15.0f);
    addFloat ("diffusion", "Diffusion",  Range (0.0f, 100.0f, 0.1f),             75.0f);
    addFloat ("earlylate", "Early/Late", Range (0.0f, 100.0f, 0.1f),             70.0f);
    addFloat ("moddepth",  "Mod Depth",  Range (0.0f, 100.0f, 0.1f),             40.0f);
    addFloat ("modrate",   "Mod Rate",   skewed (0.05f, 5.0f, 0.01f, 0.8f),      0.6f);
    addFloat ("bassmult",  "Bass Mult",  skewed (0.25f, 2.5f, 0.01f, 1.0f),      1.2f);
    addFloat ("hidamp",    "High Damp",  skewed (1000.0f, 18000.0f, 1.0f, 6000.0f), 7000.0f);
    addFloat ("bassx",     "Bass X",     skewed (50.0f, 1000.0f, 1.0f, 250.0f),  250.0f);
    addFloat ("duck",      "Ducking",    Range (0.0f, 100.0f, 0.1f),              0.0f);
    addFloat ("duckrel",   "Duck Release", skewed (50.0f, 1500.0f, 1.0f, 300.0f), 300.0f);
    addFloat ("lowcut",    "Low Cut",    skewed (20.0f, 1000.0f, 1.0f, 150.0f),  100.0f);
    addFloat ("highcut",   "High Cut",   skewed (1000.0f, 20000.0f, 1.0f, 5000.0f), 12000.0f);
    addFloat ("width",     "Width",      Range (0.0f, 100.0f, 0.1f),            100.0f);
    addFloat ("mix",       "Mix",        Range (0.0f, 100.0f, 0.1f),             30.0f);

    params.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "freeze", 1 }, "Freeze", false));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "pdsync", 1 }, "Pre-Delay Sync", syncNames, 0));

    return { params.begin(), params.end() };
}

float VelvetReverbAudioProcessor::get (const char* id) const
{
    auto it = raw.find (id);
    jassert (it != raw.end());
    return it != raw.end() ? it->second->load() : 0.0f;
}

velvet::Params VelvetReverbAudioProcessor::readParams() const
{
    velvet::Params p;
    p.mode       = (int) get ("mode");
    p.color      = (int) get ("color");
    p.decaySec   = get ("decay");
    p.size       = get ("size") / 100.0f;
    // Pre-delay: free (ms) or a note value at the host tempo
    static const float syncNotes[6] = { 0.0f, 1.0f / 64.0f, 1.0f / 32.0f, 1.0f / 16.0f, 1.0f / 8.0f, 1.0f / 4.0f };
    const int sync = juce::jlimit (0, 5, (int) get ("pdsync"));
    p.predelayMs = sync == 0 ? get ("predelay")
                             : juce::jmin (250.0f, (float) (4.0 * syncNotes[sync] * 60000.0 / juce::jmax (20.0, hostBpm)));
    p.diffusion  = get ("diffusion") / 100.0f;
    p.earlyLate  = get ("earlylate") / 100.0f;
    p.modDepth   = get ("moddepth") / 100.0f;
    p.modRate    = get ("modrate");
    p.bassMult   = get ("bassmult");
    p.hiDampHz   = get ("hidamp");
    p.bassXHz    = get ("bassx");
    p.duck       = get ("duck") / 100.0f;
    p.duckRelMs  = get ("duckrel");
    p.lowCutHz   = get ("lowcut");
    p.highCutHz  = get ("highcut");
    p.width      = get ("width") / 100.0f;
    p.freeze     = get ("freeze") > 0.5f;
    return p;
}

bool VelvetReverbAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();

    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;

    return layouts.getMainInputChannelSet() == out;
}

void VelvetReverbAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate);
    engine.setParams (readParams());

    wetBuffer.setSize (2, samplesPerBlock);

    mixSmoothed.reset (sampleRate, 0.05);
    mixSmoothed.setCurrentAndTargetValue (get ("mix") / 100.0f);
}

void VelvetReverbAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numIn      = getTotalNumInputChannels();
    const int numOut     = getTotalNumOutputChannels();
    const int numSamples = buffer.getNumSamples();

    for (int ch = numIn; ch < numOut; ++ch)
        buffer.clear (ch, 0, numSamples);

    const int numChannels = juce::jmin (buffer.getNumChannels(), 2);
    if (numChannels == 0 || numSamples == 0)
        return;

    if (auto* ph = getPlayHead())
        if (const auto pos = ph->getPosition())
            if (const auto bpm = pos->getBpm())
                hostBpm = *bpm;

    engine.setParams (readParams());

    wetBuffer.setSize (2, numSamples, false, false, true);

    const float* inL = buffer.getReadPointer (0);
    const float* inR = numChannels > 1 ? buffer.getReadPointer (1) : inL;
    engine.process (inL, inR, wetBuffer.getWritePointer (0), wetBuffer.getWritePointer (1), numSamples);

    wetLevel.store (juce::jmax (wetBuffer.getMagnitude (0, 0, numSamples),
                                wetBuffer.getMagnitude (1, 0, numSamples)));

    // Equal-power dry/wet mix
    mixSmoothed.setTargetValue (get ("mix") / 100.0f);

    float* outL = buffer.getWritePointer (0);
    float* outR = numChannels > 1 ? buffer.getWritePointer (1) : nullptr;
    const float* wetL = wetBuffer.getReadPointer (0);
    const float* wetR = wetBuffer.getReadPointer (1);

    for (int i = 0; i < numSamples; ++i)
    {
        const float m       = mixSmoothed.getNextValue();
        const float dryGain = std::cos (m * juce::MathConstants<float>::halfPi);
        const float wetGain = std::sin (m * juce::MathConstants<float>::halfPi);

        if (outR != nullptr)
        {
            outL[i] = outL[i] * dryGain + wetL[i] * wetGain;
            outR[i] = outR[i] * dryGain + wetR[i] * wetGain;
        }
        else
        {
            outL[i] = outL[i] * dryGain + 0.5f * (wetL[i] + wetR[i]) * wetGain;
        }
    }
}

juce::AudioProcessorEditor* VelvetReverbAudioProcessor::createEditor()
{
    return new VelvetReverbAudioProcessorEditor (*this);
}

void VelvetReverbAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void VelvetReverbAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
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
    return new VelvetReverbAudioProcessor();
}
