#include "PluginProcessor.h"
#include "PluginEditor.h"

const juce::StringArray VelvetLofiAudioProcessor::crushModeNames { "Sampler", "Raw" };

namespace
{
    struct Preset { const char* name; std::vector<std::pair<const char*, float>> values; };

    // Values not listed fall back to the parameter's default (see createLayout)
    const std::vector<Preset>& factoryPresets()
    {
        static const std::vector<Preset> p = {
            { "Init", {} },
            { "Lofi Hip Hop Keys",  { { "saturation", 35 }, { "wow", 35 }, { "flutter", 20 }, { "age", 45 },
                                      { "crackle", 30 }, { "hiss", 18 }, { "rumble", 10 },
                                      { "crush_on", 1 }, { "bits", 12 }, { "rate", 26000 },
                                      { "lowcut", 90 }, { "highcut", 9000 }, { "width", 85 } } },
            { "Dusty Vinyl",        { { "saturation", 20 }, { "wow", 12 }, { "flutter", 8 }, { "age", 35 },
                                      { "crackle", 60 }, { "hiss", 25 }, { "rumble", 30 },
                                      { "lowcut", 50 }, { "highcut", 11000 } } },
            { "Old Cassette",       { { "saturation", 45 }, { "wow", 45 }, { "flutter", 40 }, { "age", 60 },
                                      { "vinyl_on", 1 }, { "crackle", 0 }, { "hiss", 40 }, { "rumble", 0 },
                                      { "lowcut", 60 }, { "highcut", 8500 }, { "width", 80 } } },
            { "Broken Walkman",     { { "saturation", 55 }, { "wow", 80 }, { "flutter", 70 }, { "age", 75 },
                                      { "crackle", 0 }, { "hiss", 45 }, { "rumble", 0 },
                                      { "lowcut", 120 }, { "highcut", 6000 }, { "width", 60 } } },
            { "Worn VHS",           { { "saturation", 40 }, { "wow", 60 }, { "flutter", 25 }, { "age", 70 },
                                      { "crackle", 5 }, { "hiss", 35 }, { "rumble", 5 },
                                      { "crush_on", 1 }, { "bits", 14 }, { "rate", 22050 },
                                      { "lowcut", 80 }, { "highcut", 7000 }, { "width", 70 } } },
            { "12-Bit Sampler Drums", { { "tape_on", 1 }, { "saturation", 30 }, { "wow", 0 }, { "flutter", 0 }, { "age", 15 },
                                      { "vinyl_on", 0 },
                                      { "crush_on", 1 }, { "crushmode", 0 }, { "bits", 12 }, { "rate", 26040 },
                                      { "lowcut", 30 }, { "highcut", 16000 } } },
            { "Gritty Sampler",     { { "saturation", 50 }, { "wow", 0 }, { "flutter", 0 }, { "age", 10 },
                                      { "vinyl_on", 0 },
                                      { "crush_on", 1 }, { "crushmode", 1 }, { "bits", 10 }, { "rate", 16000 },
                                      { "lowcut", 40 }, { "highcut", 14000 } } },
            { "8-Bit Console",      { { "tape_on", 0 }, { "vinyl_on", 0 },
                                      { "crush_on", 1 }, { "crushmode", 1 }, { "bits", 6 }, { "rate", 11025 },
                                      { "lowcut", 60 }, { "highcut", 20000 } } },
            { "Chillhop Guitar",    { { "saturation", 30 }, { "wow", 28 }, { "flutter", 15 }, { "age", 40 },
                                      { "crackle", 15 }, { "hiss", 12 }, { "rumble", 5 }, { "follow", 60 },
                                      { "lowcut", 100 }, { "highcut", 9500 } } },
            { "Lofi Master Bus",    { { "saturation", 20 }, { "wow", 10 }, { "flutter", 6 }, { "age", 20 },
                                      { "crackle", 12 }, { "hiss", 8 }, { "rumble", 4 }, { "follow", 30 },
                                      { "lowcut", 30 }, { "highcut", 14000 } } },
            { "1940s Radio",        { { "saturation", 55 }, { "wow", 15 }, { "flutter", 25 }, { "age", 50 },
                                      { "crackle", 45 }, { "hiss", 40 }, { "rumble", 20 },
                                      { "crush_on", 1 }, { "bits", 11 }, { "rate", 11025 },
                                      { "lowcut", 400 }, { "highcut", 3200 }, { "width", 0 }, { "output", 7 } } },
            { "Phone Call",         { { "saturation", 60 }, { "wow", 0 }, { "flutter", 0 }, { "age", 20 },
                                      { "vinyl_on", 0 },
                                      { "crush_on", 1 }, { "crushmode", 1 }, { "bits", 8 }, { "rate", 8000 },
                                      { "lowcut", 450 }, { "highcut", 3400 }, { "width", 0 }, { "output", 8 } } },
            { "Underwater Wobble",  { { "saturation", 25 }, { "wow", 100 }, { "flutter", 50 }, { "age", 85 },
                                      { "crackle", 0 }, { "hiss", 10 }, { "rumble", 15 },
                                      { "lowcut", 40 }, { "highcut", 2500 }, { "width", 120 } } },
            { "Nostalgia Fade",     { { "saturation", 30 }, { "wow", 50 }, { "flutter", 30 }, { "age", 65 },
                                      { "crackle", 35 }, { "hiss", 25 }, { "rumble", 15 },
                                      { "lowcut", 150 }, { "highcut", 6500 }, { "width", 75 }, { "mix", 80 }, { "output", 3 } } },
            { "Subtle Warmth",      { { "saturation", 25 }, { "wow", 6 }, { "flutter", 5 }, { "age", 15 },
                                      { "vinyl_on", 0 },
                                      { "lowcut", 20 }, { "highcut", 18000 } } },
        };
        return p;
    }
}

//==============================================================================
juce::StringArray VelvetLofiAudioProcessor::presetNames()
{
    juce::StringArray names;
    for (const auto& p : factoryPresets()) names.add (p.name);
    return names;
}

int VelvetLofiAudioProcessor::getNumPrograms() { return (int) factoryPresets().size(); }

const juce::String VelvetLofiAudioProcessor::getProgramName (int index)
{
    const auto& p = factoryPresets();
    return juce::isPositiveAndBelow (index, (int) p.size()) ? juce::String (p[(size_t) index].name) : juce::String();
}

void VelvetLofiAudioProcessor::applyPreset (int index)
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

VelvetLofiAudioProcessor::VelvetLofiAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createLayout())
{
    for (auto* param : getParameters())
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (param))
            raw[p->getParameterID()] = apvts.getRawParameterValue (p->getParameterID());

    engine.setScope (&scope);
}

juce::AudioProcessorValueTreeState::ParameterLayout VelvetLofiAudioProcessor::createLayout()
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
    auto addBool = [&params] (const char* id, const char* name, bool def)
    {
        params.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, def));
    };
    auto addChoice = [&params] (const char* id, const char* name, const juce::StringArray& items, int def)
    {
        params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, items, def));
    };

    const Range pct (0.0f, 100.0f, 0.1f);

    // TAPE
    addBool  ("tape_on",    "Tape On",    true);
    addFloat ("saturation", "Saturation", pct, 30.0f);
    addFloat ("wow",        "Wow",        pct, 25.0f);
    addFloat ("flutter",    "Flutter",    pct, 20.0f);
    addFloat ("age",        "Age",        pct, 30.0f);
    // VINYL
    addBool  ("vinyl_on",   "Vinyl On",   true);
    addFloat ("crackle",    "Crackle",    pct, 25.0f);
    addFloat ("hiss",       "Hiss",       pct, 15.0f);
    addFloat ("rumble",     "Rumble",     pct, 10.0f);
    addFloat ("follow",     "Noise Follow", pct, 0.0f);
    // CRUSH
    addBool  ("crush_on",   "Crush On",   false);
    addChoice ("crushmode", "Crush Mode", crushModeNames, 0);
    addFloat ("bits",       "Bits",       Range (2.0f, 16.0f, 0.1f), 12.0f);
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "rate", 1 }, "Sample Rate", skewed (1000.0f, 48000.0f, 1.0f, 12000.0f), 26000.0f,
        juce::AudioParameterFloatAttributes()
            .withStringFromValueFunction ([] (float v, int) { return juce::String (v / 1000.0f, 1) + " kHz"; })
            .withValueFromStringFunction ([] (const juce::String& t)
            {
                const float v = t.getFloatValue();
                return t.containsIgnoreCase ("k") || v < 100.0f ? v * 1000.0f : v;
            })));
    // TONE / OUTPUT
    addFloat ("lowcut",     "Low Cut",    skewed (20.0f, 2000.0f, 1.0f, 150.0f), 40.0f);
    addFloat ("highcut",    "High Cut",   skewed (500.0f, 20000.0f, 1.0f, 4000.0f), 12000.0f);
    addFloat ("width",      "Width",      Range (0.0f, 150.0f, 0.1f), 100.0f);
    addFloat ("mix",        "Mix",        pct, 100.0f);
    addFloat ("output",     "Output",     Range (-24.0f, 12.0f, 0.1f), 0.0f);

    return { params.begin(), params.end() };
}

float VelvetLofiAudioProcessor::get (const char* id) const
{
    auto it = raw.find (id);
    jassert (it != raw.end());
    return it != raw.end() ? it->second->load() : 0.0f;
}

vlofi::Params VelvetLofiAudioProcessor::currentParams() const
{
    vlofi::Params p;
    p.tapeOn     = get ("tape_on") > 0.5f;
    p.saturation = get ("saturation") / 100.0f;
    p.wow        = get ("wow") / 100.0f;
    p.flutter    = get ("flutter") / 100.0f;
    p.age        = get ("age") / 100.0f;
    p.vinylOn    = get ("vinyl_on") > 0.5f;
    p.crackle    = get ("crackle") / 100.0f;
    p.hiss       = get ("hiss") / 100.0f;
    p.rumble     = get ("rumble") / 100.0f;
    p.follow     = get ("follow") / 100.0f;
    p.crushOn    = get ("crush_on") > 0.5f;
    p.crushMode  = (int) get ("crushmode");
    p.bits       = get ("bits");
    p.rateHz     = get ("rate");
    p.lowCutHz   = get ("lowcut");
    p.highCutHz  = get ("highcut");
    p.width      = get ("width") / 100.0f;
    p.mix        = get ("mix") / 100.0f;
    p.outputDb   = get ("output");
    return p;
}

bool VelvetLofiAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void VelvetLofiAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
    engine.setParams (currentParams());
    setLatencySamples (engine.latencySamples());
    prepared = true;
}

void VelvetLofiAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numIn  = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    const int n      = buffer.getNumSamples();

    for (int ch = numIn; ch < numOut; ++ch)
        buffer.clear (ch, 0, n);

    const int numCh = juce::jmin (buffer.getNumChannels(), 2);
    if (numCh == 0 || n == 0 || ! prepared)
        return;

    engine.setParams (currentParams());

    vlofi::Meters m;
    engine.process (buffer.getWritePointer (0), numCh > 1 ? buffer.getWritePointer (1) : nullptr, numCh, n, m);

    inLevel.store (m.inPeak);
    outLevel.store (m.outPeak);
    wowCents.store (m.cents);
    if (m.clicks > 0) crackleEvents.fetch_add (m.clicks);
}

juce::AudioProcessorEditor* VelvetLofiAudioProcessor::createEditor()
{
    return new VelvetLofiAudioProcessorEditor (*this);
}

void VelvetLofiAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void VelvetLofiAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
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
    return new VelvetLofiAudioProcessor();
}
