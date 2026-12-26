#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Common.h"

const juce::StringArray VelvetTuneAudioProcessor::rangeNames { juce::String::fromUTF8 ("İnce ses"), "Orta", juce::String::fromUTF8 ("Kalın ses") };
const juce::StringArray VelvetTuneAudioProcessor::modeNames  { juce::String::fromUTF8 ("Stüdyo"), juce::String::fromUTF8 ("Canlı") };

juce::StringArray VelvetTuneAudioProcessor::keyNames()
{
    juce::StringArray k { "Oto" };
    for (int i = 0; i < 12; ++i) k.add (vtune::noteName (i));
    return k;
}

juce::StringArray VelvetTuneAudioProcessor::scaleNames()
{
    juce::StringArray s;
    for (const auto& d : vtune::scales()) s.add (juce::String::fromUTF8 (d.name));
    return s;
}

namespace
{
    juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }

    // factory presets (plain values; choices by index)
    const std::vector<velvet::FactoryPreset>& presets()
    {
        static const std::vector<velvet::FactoryPreset> p {
            { "Varsayılan",            {} },
            { "Doğal",                 { { "speed", 45.0f }, { "humanize", 45.0f } } },
            { "Pop parlatma",          { { "speed", 18.0f }, { "humanize", 25.0f } } },
            { "Melodik rap / trap",    { { "speed", 4.0f },  { "humanize", 8.0f } } },
            { "Robot (sert tune)",     { { "speed", 0.0f },  { "humanize", 0.0f } } },
            { "R&B yumuşak",           { { "speed", 60.0f }, { "humanize", 55.0f }, { "amount", 90.0f } } },
            { "Canlı sahne",           { { "speed", 15.0f }, { "humanize", 25.0f }, { "mode", 1.0f } } },
            { "Bir oktav kalın",       { { "speed", 25.0f }, { "humanize", 30.0f }, { "transpose", -12.0f } } },
            { "Çizgi film sesi",       { { "speed", 10.0f }, { "transpose", 7.0f }, { "formant_keep", 0.0f } } },
            { "Kalın tını (formant)",  { { "speed", 30.0f }, { "humanize", 35.0f }, { "formant", -3.0f } } },
            // added in 1.2 (appended so saved program numbers keep their preset)
            { "Görünmez düzeltme",     { { "speed", 35.0f }, { "humanize", 50.0f }, { "flex", 45.0f } } },
            { "Kaymalar serbest",      { { "speed", 15.0f }, { "humanize", 30.0f }, { "flex", 70.0f } } },
            { "Sert tune, vibrato kalsın", { { "speed", 0.0f }, { "humanize", 0.0f }, { "vibrato", 80.0f } } },
            { "Düz notalar (vibratosuz)",  { { "speed", 25.0f }, { "humanize", 20.0f }, { "vibrato", -100.0f } } },
            { "Nefesli ses",           { { "speed", 25.0f }, { "humanize", 35.0f }, { "tracking", 80.0f } } },
            { "Balad (yavaş, doğal)",  { { "speed", 80.0f }, { "humanize", 60.0f }, { "flex", 30.0f }, { "amount", 85.0f } } },
            { "Trap melodi",           { { "speed", 2.0f },  { "humanize", 5.0f },  { "tracking", 60.0f } } },
        };
        return p;
    }
}

//==============================================================================
VelvetTuneAudioProcessor::VelvetTuneAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createLayout())
{
    engine.prepare (44100.0, 2);
    startTimerHz (10);
}

VelvetTuneAudioProcessor::~VelvetTuneAudioProcessor() { stopTimer(); }

juce::AudioProcessorValueTreeState::ParameterLayout VelvetTuneAudioProcessor::createLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    using Range = juce::NormalisableRange<float>;
    using Attr = juce::AudioParameterFloatAttributes;
    auto add = [&] (auto p) { params.push_back (std::move (p)); };
    auto fl = [&] (const char* id, const char* name, Range r, float def, Attr a)
    { add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name, r, def, a)); };
    auto pct = Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; });

    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "key", 1 }, "Key", keyNames(), 0));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "scale", 1 }, "Scale", scaleNames(), vtune::kScaleMajor));

    Range speed (0.0f, 400.0f, 0.1f); speed.setSkewForCentre (40.0f);
    fl ("speed", "Retune Speed", speed, 20.0f, Attr().withStringFromValueFunction ([] (float v, int)
        { return v < 0.5f ? juce::String ("0 ms (sert)") : (v < 10.0f ? juce::String (v, 1) : juce::String (juce::roundToInt (v))) + " ms"; }));
    fl ("humanize", "Humanize", Range (0.0f, 100.0f, 0.1f), 25.0f, pct);
    fl ("amount", "Amount", Range (0.0f, 100.0f, 0.1f), 100.0f, pct);
    fl ("transpose", "Transpose", Range (-12.0f, 12.0f, 1.0f), 0.0f, Attr().withStringFromValueFunction ([] (float v, int)
        { const int s = juce::roundToInt (v); return (s > 0 ? "+" : "") + juce::String (s) + " st"; }));
    fl ("fine", "Fine Tune", Range (-100.0f, 100.0f, 1.0f), 0.0f, Attr().withStringFromValueFunction ([] (float v, int)
        { const int s = juce::roundToInt (v); return (s > 0 ? "+" : "") + juce::String (s) + " cent"; }));
    fl ("formant", "Formant", Range (-12.0f, 12.0f, 0.1f), 0.0f, Attr().withStringFromValueFunction ([] (float v, int)
        { return (v > 0.05f ? "+" : "") + juce::String (v, 1) + " st"; }));
    add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "formant_keep", 1 }, "Keep Formants", true));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "range", 1 }, "Voice Range", rangeNames, 1));
    add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "mode", 1 }, "Mode", modeNames, 0));
    fl ("ref", "A4 Reference", Range (430.0f, 450.0f, 0.1f), 440.0f, Attr().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " Hz"; }));
    add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "midi", 1 }, "MIDI Notes", true));
    // added in 1.2 (appended, defaults keep the 1.1 sound)
    fl ("flex", "Flex Tune", Range (0.0f, 100.0f, 0.1f), 0.0f, Attr().withStringFromValueFunction ([] (float v, int)
        { return v < 0.5f ? juce::String::fromUTF8 ("kapalı (her nota)") : juce::String (juce::roundToInt (v)) + " %"; }));
    fl ("vibrato", "Natural Vibrato", Range (-100.0f, 100.0f, 0.1f), 0.0f, Attr().withStringFromValueFunction ([] (float v, int)
        { const int s = juce::roundToInt (v); return s == 0 ? juce::String::fromUTF8 ("doğal") : (s > 0 ? "+" : "") + juce::String (s) + " %"; }));
    fl ("tracking", "Tracking", Range (0.0f, 100.0f, 0.1f), 50.0f, Attr().withStringFromValueFunction ([] (float v, int)
        { const int s = juce::roundToInt (v); return juce::String (s) + (s < 35 ? juce::String::fromUTF8 (" (seçici)") : s > 65 ? juce::String::fromUTF8 (" (rahat)") : juce::String()); }));
    return { params.begin(), params.end() };
}

float VelvetTuneAudioProcessor::getParam (const char* id) const
{
    if (auto* v = apvts.getRawParameterValue (id)) return v->load();
    jassertfalse;
    return 0.0f;
}

vtune::Settings VelvetTuneAudioProcessor::readSettings() const
{
    vtune::Settings s;
    s.key = (int) getParam ("key") - 1;
    s.scale = (int) getParam ("scale");
    s.speedMs = getParam ("speed");
    s.humanize = getParam ("humanize") / 100.0f;
    s.amount = getParam ("amount") / 100.0f;
    s.transposeSt = getParam ("transpose");
    s.fineCents = getParam ("fine");
    s.formantSt = getParam ("formant");
    s.formantPreserve = getParam ("formant_keep") > 0.5f;
    s.range = (int) getParam ("range");
    s.lowLatency = (int) getParam ("mode") == 1;
    s.refHz = getParam ("ref");
    s.useMidi = getParam ("midi") > 0.5f;
    s.midiMask = midiMask.load();
    s.flex = getParam ("flex") / 100.0f;
    s.vibrato = getParam ("vibrato") / 100.0f;
    s.tracking = getParam ("tracking") / 100.0f;
    return s;
}

//==============================================================================
bool VelvetTuneAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    const auto& in = layouts.getMainInputChannelSet();
    return in == out || (in == juce::AudioChannelSet::mono() && out == juce::AudioChannelSet::stereo());
}

void VelvetTuneAudioProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    engine.prepare (sr, 2);
    const auto s = readSettings();
    engine.setSettings (s);
    engine.reset();
    const int lat = vtune::Engine::latencyFor (sr, s.lowLatency);
    setLatencySamples (lat);
    reportedLatency.store (lat);
    held.fill (0);
    midiMask.store (0);
}

void VelvetTuneAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (n == 0 || buffer.getNumChannels() == 0) return;

    // held MIDI notes become the only allowed notes
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (m.isNoteOn()) held[(size_t) m.getNoteNumber()] = 1;
        else if (m.isNoteOff()) held[(size_t) m.getNoteNumber()] = 0;
        else if (m.isAllNotesOff() || m.isAllSoundOff()) held.fill (0);
    }
    uint16_t mask = 0;
    for (int i = 0; i < 128; ++i) if (held[(size_t) i]) mask = (uint16_t) (mask | (1u << (i % 12)));
    midiMask.store (mask);

    const bool monoIn = getTotalNumInputChannels() == 1;
    const int nc = (monoIn || buffer.getNumChannels() < 2) ? 1 : 2;
    engine.setSettings (readSettings());
    float* ch[2] = { buffer.getWritePointer (0), nc > 1 ? buffer.getWritePointer (1) : nullptr };
    engine.process (ch, nc, n);
    if (nc == 1 && buffer.getNumChannels() > 1) buffer.copyFrom (1, 0, buffer, 0, 0, n);
}

void VelvetTuneAudioProcessor::timerCallback()
{
    // the Studio / Live switch changes the delay: tell the host so it can line the track up again
    const int lat = vtune::Engine::latencyFor (sr, (int) getParam ("mode") == 1);
    if (lat != reportedLatency.load())
    {
        reportedLatency.store (lat);
        setLatencySamples (lat);
    }
}

void VelvetTuneAudioProcessor::lockDetectedKey()
{
    auto& e = engine;
    if (e.foundKey() < 0) return;
    const int scale = (int) getParam ("scale");
    const auto& sc = vtune::scales();
    int key = e.foundKey();
    int newScale = scale;
    const bool minor = e.foundMinor();
    if (scale == vtune::kScaleMajor || scale == vtune::kScaleMinor || scale == 0) newScale = minor ? vtune::kScaleMinor : vtune::kScaleMajor;
    else if (sc[(size_t) scale].family == 2 && ! minor) key = (key + 9) % 12;
    else if (sc[(size_t) scale].family == 1 && minor) key = (key + 3) % 12;
    auto set = [this] (const char* id, float plain)
    {
        if (auto* p = apvts.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (plain));
            p->endChangeGesture();
        }
    };
    set ("key", (float) (key + 1));
    set ("scale", (float) newScale);
}

//==============================================================================
int VelvetTuneAudioProcessor::getNumPrograms() { return (int) presets().size(); }
const juce::String VelvetTuneAudioProcessor::getProgramName (int i) { return juce::isPositiveAndBelow (i, (int) presets().size()) ? u8 (presets()[(size_t) i].name) : juce::String(); }
void VelvetTuneAudioProcessor::setCurrentProgram (int i)
{
    if (! juce::isPositiveAndBelow (i, (int) presets().size())) return;
    // keep the key, scale and voice range the user chose: presets are about the sound
    const float key = getParam ("key"), scale = getParam ("scale"), range = getParam ("range"), ref = getParam ("ref"), midiOn = getParam ("midi");
    currentProgram = i;
    velvet::applyFactoryPreset (*this, apvts, presets()[(size_t) i]);
    for (auto [id, v] : { std::pair<const char*, float> { "key", key }, { "scale", scale }, { "range", range }, { "ref", ref }, { "midi", midiOn } })
        if (auto* p = apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v));
}

juce::AudioProcessorEditor* VelvetTuneAudioProcessor::createEditor() { return new VelvetTuneAudioProcessorEditor (*this); }

void VelvetTuneAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void VelvetTuneAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    auto tree = juce::ValueTree::fromXml (*xml);
    currentProgram = juce::jlimit (0, getNumPrograms() - 1, (int) tree.getProperty ("program", 0));
    apvts.replaceState (tree);
    // a bool / choice parameter can hold an in-between normalised value (hosts send e.g. 0.86); the
    // state load then leaves it as it is because the plain value did not change: snap it
    for (auto* prm : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
        {
            const float v = rp->getValue(), snapped = rp->convertTo0to1 (rp->convertFrom0to1 (v));
            if (std::abs (snapped - v) > 1.0e-6f) rp->setValueNotifyingHost (snapped);
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VelvetTuneAudioProcessor(); }
