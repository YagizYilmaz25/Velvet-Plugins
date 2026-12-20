#include "PluginProcessor.h"
#include "PluginEditor.h"

const juce::StringArray VelvetCompAudioProcessor::modeNames { "Bus", "FET", "Opto", "Clean" };

namespace
{
    struct Preset
    {
        const char* group;
        const char* name;
        std::vector<std::pair<const char*, float>> values;
    };

    // Values not listed fall back to the parameter's default.
    // MAKEUP values were measured so the preset comes out at about the input level on typical material.
    const std::vector<Preset>& factoryPresets()
    {
        static const std::vector<Preset> p = {
            { "", "Init", {} },

            // ---- Drums ----
            { "DRUMS", "Drum Bus Glue",      { { "mode", 0 }, { "threshold", -20 }, { "ratio", 4 }, { "attack", 10 }, { "release", 100 }, { "autorel", 1 },
                                               { "knee", 4 }, { "schpf", 60 }, { "color", 30 }, { "makeup", 6.0f } } },
            { "DRUMS", "Drum Bus Punch",     { { "mode", 0 }, { "threshold", -22 }, { "ratio", 4 }, { "attack", 30 }, { "release", 100 },
                                               { "knee", 3 }, { "schpf", 90 }, { "color", 35 }, { "makeup", 5.5f } } },
            { "DRUMS", "Drum Smash (All)",   { { "mode", 1 }, { "all", 1 }, { "threshold", -32 }, { "attack", 0.8f }, { "release", 60 },
                                               { "knee", 2 }, { "color", 65 }, { "mix", 35 }, { "makeup", 18.5f } } },
            { "DRUMS", "NY Parallel Drums",  { { "mode", 1 }, { "threshold", -30 }, { "ratio", 8 }, { "attack", 0.2f }, { "release", 80 },
                                               { "knee", 2 }, { "color", 45 }, { "mix", 40 }, { "makeup", 16.5f } } },
            { "DRUMS", "Kick Punch",         { { "mode", 1 }, { "threshold", -18 }, { "ratio", 4 }, { "attack", 3 }, { "release", 80 },
                                               { "knee", 3 }, { "color", 30 }, { "makeup", 6.0f } } },
            { "DRUMS", "Snare Snap",         { { "mode", 0 }, { "threshold", -20 }, { "ratio", 4 }, { "attack", 3 }, { "release", 120 },
                                               { "knee", 3 }, { "schpf", 120 }, { "color", 25 }, { "makeup", 6.5f } } },
            { "DRUMS", "Room Crush",         { { "mode", 1 }, { "all", 1 }, { "threshold", -30 }, { "attack", 0.02f }, { "release", 120 },
                                               { "knee", 2 }, { "color", 70 }, { "makeup", 22.5f } } },
            { "DRUMS", "Trap Drum Bus",      { { "mode", 0 }, { "threshold", -18 }, { "ratio", 4 }, { "attack", 10 }, { "release", 50 },
                                               { "knee", 4 }, { "schpf", 120 }, { "color", 30 }, { "makeup", 3.5f } } },
            { "DRUMS", "Hi-Hat Tame",        { { "mode", 3 }, { "threshold", -24 }, { "ratio", 3 }, { "attack", 1 }, { "release", 50 },
                                               { "knee", 6 }, { "makeup", 6.0f } } },

            // ---- Mix bus ----
            { "MIX BUS", "Mix Bus Glue 2:1",     { { "mode", 0 }, { "threshold", -14 }, { "ratio", 2 }, { "attack", 30 }, { "release", 300 },
                                                   { "autorel", 1 }, { "knee", 6 }, { "schpf", 60 }, { "color", 20 }, { "makeup", 2.5f } } },
            { "MIX BUS", "Mix Bus Gentle 1.5:1", { { "mode", 0 }, { "threshold", -16 }, { "ratio", 1.5f }, { "attack", 30 }, { "release", 300 },
                                                   { "knee", 8 }, { "schpf", 40 }, { "color", 10 }, { "makeup", 3.0f } } },
            { "MIX BUS", "Master Glue 4:1",      { { "mode", 0 }, { "threshold", -10 }, { "ratio", 4 }, { "attack", 10 }, { "release", 100 },
                                                   { "autorel", 1 }, { "knee", 4 }, { "schpf", 80 }, { "color", 15 }, { "makeup", 1.0f } } },
            { "MIX BUS", "Bus Transparent",      { { "mode", 3 }, { "threshold", -16 }, { "ratio", 2 }, { "attack", 20 }, { "release", 250 },
                                                   { "knee", 8 }, { "schpf", 40 }, { "makeup", 1.5f } } },

            // ---- Vocals & instruments ----
            { "VOCALS & INSTRUMENTS", "Vocal FET Forward",    { { "mode", 1 }, { "threshold", -24 }, { "ratio", 4 }, { "attack", 0.5f }, { "release", 100 },
                                                                { "knee", 3 }, { "schpf", 80 }, { "color", 40 }, { "makeup", 8.5f } } },
            { "VOCALS & INSTRUMENTS", "Vocal Opto Smooth",    { { "mode", 2 }, { "threshold", -24 }, { "ratio", 3 }, { "release", 300 },
                                                                { "knee", 6 }, { "schpf", 80 }, { "color", 25 }, { "makeup", 4.5f } } },
            { "VOCALS & INSTRUMENTS", "Rap Vocal Aggressive", { { "mode", 1 }, { "threshold", -28 }, { "ratio", 8 }, { "attack", 0.2f }, { "release", 60 },
                                                                { "knee", 2 }, { "schpf", 100 }, { "color", 55 }, { "makeup", 13.0f } } },
            { "VOCALS & INSTRUMENTS", "Bass Even",            { { "mode", 2 }, { "threshold", -22 }, { "ratio", 4 }, { "release", 250 },
                                                                { "knee", 6 }, { "color", 25 }, { "makeup", 3.5f } } },
            { "VOCALS & INSTRUMENTS", "808 Control",          { { "mode", 0 }, { "threshold", -16 }, { "ratio", 3 }, { "attack", 20 }, { "release", 150 },
                                                                { "knee", 6 }, { "color", 15 }, { "makeup", 2.0f } } },
            { "VOCALS & INSTRUMENTS", "Acoustic Guitar",      { { "mode", 2 }, { "threshold", -20 }, { "ratio", 2.5f }, { "release", 400 },
                                                                { "knee", 8 }, { "schpf", 80 }, { "color", 15 }, { "makeup", 2.0f } } },
            { "VOCALS & INSTRUMENTS", "Piano Smooth",         { { "mode", 3 }, { "threshold", -22 }, { "ratio", 2 }, { "attack", 25 }, { "release", 300 },
                                                                { "knee", 8 }, { "makeup", 2.5f } } },
        };
        return p;
    }
}

// Meters keep the largest value until the UI reads (and resets) them
static void holdMax (std::atomic<float>& a, float v)
{
    float cur = a.load();
    while (v > cur && ! a.compare_exchange_weak (cur, v)) {}
}

//==============================================================================
juce::StringArray VelvetCompAudioProcessor::presetNames()
{
    juce::StringArray names;
    for (const auto& p : factoryPresets()) names.add (p.name);
    return names;
}

juce::String VelvetCompAudioProcessor::presetGroup (int index)
{
    const auto& p = factoryPresets();
    return juce::isPositiveAndBelow (index, (int) p.size()) ? juce::String (p[(size_t) index].group) : juce::String();
}

int VelvetCompAudioProcessor::getNumPrograms() { return (int) factoryPresets().size(); }

const juce::String VelvetCompAudioProcessor::getProgramName (int index)
{
    const auto& p = factoryPresets();
    return juce::isPositiveAndBelow (index, (int) p.size()) ? juce::String (p[(size_t) index].name) : juce::String();
}

void VelvetCompAudioProcessor::applyPreset (int index)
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

VelvetCompAudioProcessor::VelvetCompAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createLayout())
{
    for (auto* param : getParameters())
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (param))
            raw[p->getParameterID()] = apvts.getRawParameterValue (p->getParameterID());
}

juce::AudioProcessorValueTreeState::ParameterLayout VelvetCompAudioProcessor::createLayout()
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

    params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "mode", 1 }, "Mode", modeNames, 0));

    addFloat ("threshold", "Threshold", Range (-48.0f, 0.0f, 0.1f),            -18.0f);
    addFloat ("ratio",     "Ratio",     skewed (1.0f, 20.0f, 0.1f, 4.0f),        4.0f);
    addFloat ("attack",    "Attack",    skewed (0.02f, 100.0f, 0.01f, 5.0f),    10.0f);
    addFloat ("release",   "Release",   skewed (20.0f, 2000.0f, 1.0f, 250.0f), 200.0f);
    addFloat ("knee",      "Knee",      Range (0.0f, 18.0f, 0.1f),               6.0f);
    addFloat ("schpf",     "SC High-Pass", skewed (20.0f, 500.0f, 1.0f, 100.0f), 20.0f);
    addFloat ("color",     "Color",     Range (0.0f, 100.0f, 0.1f),             30.0f);
    addFloat ("makeup",    "Makeup",    Range (-12.0f, 24.0f, 0.1f),             0.0f);
    addFloat ("mix",       "Mix",       Range (0.0f, 100.0f, 0.1f),            100.0f);
    addFloat ("link",      "Stereo Link", Range (0.0f, 100.0f, 0.1f),          100.0f);
    addFloat ("output",    "Output",    Range (-24.0f, 12.0f, 0.1f),             0.0f);
    addBool  ("autorel",   "Auto Release", false);
    addBool  ("autogain",  "Auto Gain",    false);
    addBool  ("all",       "All Buttons",  false);

    return { params.begin(), params.end() };
}

float VelvetCompAudioProcessor::get (const char* id) const
{
    auto it = raw.find (id);
    jassert (it != raw.end());
    return it != raw.end() ? it->second->load() : 0.0f;
}

vcomp::Settings VelvetCompAudioProcessor::currentSettings() const
{
    vcomp::Settings s;
    s.mode        = juce::jlimit (0, 3, (int) get ("mode"));
    s.threshold   = get ("threshold");
    s.ratio       = get ("ratio");
    s.kneeDb      = get ("knee");
    s.attackMs    = get ("attack");
    s.releaseMs   = get ("release");
    s.autoRelease = get ("autorel") > 0.5f;
    s.allButtons  = s.mode == vcomp::fet && get ("all") > 0.5f;
    s.scHpfHz     = get ("schpf");
    s.link        = get ("link") / 100.0f;
    s.color       = s.mode == vcomp::clean ? 0.0f : get ("color") / 100.0f;
    s.makeupDb    = get ("makeup") + (get ("autogain") > 0.5f ? vcomp::autoMakeupDb (s) : 0.0f);
    return s;
}

bool VelvetCompAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void VelvetCompAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    const auto s = currentSettings();
    for (auto& e : engines)
    {
        e.prepare (sampleRate);
        e.setSettings (s);
    }
    active = 0;
    fadeLeft = 0;
    fadeLen = juce::jmax (1, (int) (0.03 * sampleRate));
    activeMode = s.mode;
    activeAll = s.allButtons;

    dry.setSize (2, juce::jmax (1, samplesPerBlock));
    alt.setSize (2, juce::jmax (1, samplesPerBlock));

    mixS.reset (sampleRate, 0.05);  mixS.setCurrentAndTargetValue (get ("mix") / 100.0f);
    outS.reset (sampleRate, 0.05);  outS.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (get ("output")));
    makeS.reset (sampleRate, 0.05); makeS.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (s.makeupDb));
    prepared = true;
}

// A change of character (mode or ALL) crossfades from the old engine to a copy running the new one,
// so the switch never clicks. The copy starts from the old engine's state (same gain reduction).
void VelvetCompAudioProcessor::startFadeIfNeeded (const vcomp::Settings& s)
{
    if (s.mode == activeMode && s.allButtons == activeAll)
        return;

    const int next = 1 - active;
    engines[next] = engines[active];
    engines[next].setSettings (s);
    active = next;
    fadeLeft = fadeLen;
    activeMode = s.mode;
    activeAll = s.allButtons;
}

void VelvetCompAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numIn = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    const int n = buffer.getNumSamples();
    for (int ch = numIn; ch < numOut; ++ch)
        buffer.clear (ch, 0, n);

    const int numCh = juce::jmin (buffer.getNumChannels(), 2);
    if (numCh == 0 || n == 0 || ! prepared)
        return;

    const auto s = currentSettings();
    startFadeIfNeeded (s);
    engines[active].setSettings (s);

    dry.setSize (2, n, false, false, true);
    alt.setSize (2, n, false, false, true);
    for (int c = 0; c < numCh; ++c)
        dry.copyFrom (c, 0, buffer, c, 0, n);

    float inPk = 0.0f;
    for (int c = 0; c < numCh; ++c) inPk = juce::jmax (inPk, buffer.getMagnitude (c, 0, n));
    holdMax (inLevel, inPk);

    float* L = buffer.getWritePointer (0);
    float* R = numCh > 1 ? buffer.getWritePointer (1) : nullptr;

    float gr = 0.0f;
    if (fadeLeft > 0)
    {
        // old engine on a copy, new engine in place, then crossfade
        for (int c = 0; c < numCh; ++c) alt.copyFrom (c, 0, dry, c, 0, n);
        float grOld = 0.0f;
        engines[1 - active].process (alt.getWritePointer (0), numCh > 1 ? alt.getWritePointer (1) : nullptr, n, grOld);
        engines[active].process (L, R, n, gr);

        for (int i = 0; i < n; ++i)
        {
            const float t = fadeLeft > 0 ? (float) fadeLeft / (float) fadeLen : 0.0f; // weight of the old engine
            const float gOld = std::sin (t * juce::MathConstants<float>::halfPi);
            const float gNew = std::cos (t * juce::MathConstants<float>::halfPi);
            L[i] = L[i] * gNew + alt.getSample (0, i) * gOld;
            if (R != nullptr) R[i] = R[i] * gNew + alt.getSample (1, i) * gOld;
            if (fadeLeft > 0) --fadeLeft;
        }
        gr = juce::jmax (gr, grOld);
    }
    else
    {
        engines[active].process (L, R, n, gr);
    }
    holdMax (grDb, gr);

    mixS.setTargetValue (get ("mix") / 100.0f);
    outS.setTargetValue (juce::Decibels::decibelsToGain (get ("output")));
    makeS.setTargetValue (juce::Decibels::decibelsToGain (s.makeupDb));

    const float* dL = dry.getReadPointer (0);
    const float* dR = dry.getReadPointer (numCh > 1 ? 1 : 0);
    for (int i = 0; i < n; ++i)
    {
        const float m = mixS.getNextValue();
        const float o = outS.getNextValue();
        const float mk = makeS.getNextValue();
        L[i] = (dL[i] * (1.0f - m) + L[i] * mk * m) * o;
        if (R != nullptr) R[i] = (dR[i] * (1.0f - m) + R[i] * mk * m) * o;
    }

    float outPk = 0.0f;
    for (int c = 0; c < numCh; ++c) outPk = juce::jmax (outPk, buffer.getMagnitude (c, 0, n));
    holdMax (outLevel, outPk);
}

juce::AudioProcessorEditor* VelvetCompAudioProcessor::createEditor()
{
    return new VelvetCompAudioProcessorEditor (*this);
}

void VelvetCompAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void VelvetCompAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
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
    return new VelvetCompAudioProcessor();
}
