#include "PluginProcessor.h"
#include "PluginEditor.h"

const juce::StringArray VelvetUdAudioProcessor::kararNames { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };

juce::StringArray VelvetUdAudioProcessor::makamNames()
{
    return { "12-TET",
             juce::String::fromUTF8 ("Rast"),
             juce::String::fromUTF8 ("U\xc5\x9f\xc5\x9f" "ak"),
             juce::String::fromUTF8 ("H\xc3\xbc" "seyni"),
             juce::String::fromUTF8 ("Hicaz"),
             juce::String::fromUTF8 ("Hicazk\xc3\xa2r"),
             juce::String::fromUTF8 ("Saba"),
             juce::String::fromUTF8 ("Nihavend"),
             juce::String::fromUTF8 ("K\xc3\xbcrdi"),
             juce::String::fromUTF8 ("Buselik"),
             juce::String::fromUTF8 ("\xc3\x87" "argah"),
             // 2.0 (appended)
             juce::String::fromUTF8 ("Segah"),
             juce::String::fromUTF8 ("H\xc3\xbczzam"),
             juce::String::fromUTF8 ("Karc\xc4\xb1\xc4\x9f" "ar"),
             juce::String::fromUTF8 ("Suzinak"),
             juce::String::fromUTF8 ("K\xc3\xbcrdilihicazk\xc3\xa2r"),
             juce::String::fromUTF8 ("Rast (Arap)"),
             juce::String::fromUTF8 ("Bayati"),
             juce::String::fromUTF8 ("Sikah"),
             juce::String::fromUTF8 ("H\xc3\xbczam (Arap)"),
             juce::String::fromUTF8 ("Saba (Arap)"),
             juce::String::fromUTF8 ("\xc3\x96zel") };
}

namespace
{
    // Factory sounds. Names are styles, never people.
    const std::vector<std::pair<const char*, std::vector<std::pair<const char*, float>>>>& udPresets()
    {
        static const std::vector<std::pair<const char*, std::vector<std::pair<const char*, float>>>> list {
            { "Init (Hicaz D)", { { "volume", -1 } } },
            { "Classical Taksim",   { { "makam", 1 }, { "karar", 7 }, { "hardness", 40 }, { "room", 30 }, { "vibdepth", 15 }, { "humanize", 55 } } },
            { "Arabesque Lament",   { { "makam", 4 }, { "karar", 9 }, { "vibdepth", 28 }, { "glide", 110 }, { "room", 35 }, { "finger", 55 } } },
            { "Folk Storyteller",   { { "makam", 3 }, { "karar", 9 }, { "hardness", 60 }, { "pickpos", 14 }, { "room", 14 }, { "body", 85 } } },
            { "Tremolo Risha",      { { "makam", 2 }, { "karar", 9 }, { "tremolo", 1 }, { "tremrate", 13 }, { "hardness", 55 }, { "room", 28 }, { "volume", -8.7f } } },
            { "Soft Fingers",       { { "hardness", 15 }, { "finger", 75 }, { "velsens", 60 }, { "room", 30 }, { "volume", -4 } } },
            { "Bright Concert",     { { "hardness", 80 }, { "pickpos", 10 }, { "decay", 5.0f }, { "room", 40 }, { "width", 80 }, { "volume", -3.7f } } },
            { "Late Night Room",    { { "makam", 12 }, { "karar", 11 }, { "hardness", 30 }, { "room", 55 }, { "symp", 70 }, { "decay", 4.5f }, { "volume", -5.3f } } },
            { "Ensemble Fasil",     { { "makam", 11 }, { "karar", 11 }, { "detune", 6 }, { "width", 90 }, { "room", 38 }, { "humanize", 70 } } },
            { "Cinematic Oud",      { { "makam", 8 }, { "karar", 2 }, { "room", 80 }, { "width", 100 }, { "decay", 6.5f }, { "symp", 75 }, { "volume", -5.5f } } },
            { "Lo-Fi Oud",          { { "makam", 9 }, { "karar", 9 }, { "hardness", 25 }, { "damping", 60 }, { "room", 20 }, { "compress", 60 }, { "volume", -4.9f } } },
            { "Dry Studio",         { { "room", 0 }, { "symp", 25 }, { "width", 40 }, { "volume", -4.7f } } },
            { "Maqam Bayati",       { { "makam", 17 }, { "karar", 2 }, { "room", 30 }, { "vibdepth", 22 } } },
            { "Maqam Rast Arabic",  { { "makam", 16 }, { "karar", 0 }, { "room", 30 } } },
            { "Sikah Night",        { { "makam", 18 }, { "karar", 4 }, { "room", 45 }, { "symp", 60 } } },
            { "Saba Sorrow",        { { "makam", 6 }, { "karar", 2 }, { "vibdepth", 30 }, { "room", 40 }, { "hardness", 30 } } },
        };
        return list;
    }
}

VelvetUdAudioProcessor::VelvetUdAudioProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createLayout())
{
    mts = MTS_RegisterClient();
}

VelvetUdAudioProcessor::~VelvetUdAudioProcessor()
{
    if (mts != nullptr) MTS_DeregisterClient (mts);
}

int VelvetUdAudioProcessor::getNumPrograms() { return (int) udPresets().size(); }
const juce::String VelvetUdAudioProcessor::getProgramName (int i) { return udPresets()[(size_t) juce::jlimit (0, getNumPrograms() - 1, i)].first; }
void VelvetUdAudioProcessor::setCurrentProgram (int i)
{
    currentPreset = juce::jlimit (0, getNumPrograms() - 1, i);
    for (auto* prm : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
            if (! rp->getParameterID().startsWith ("pc")) rp->setValueNotifyingHost (rp->getDefaultValue());   // keep the Custom tuning
    for (const auto& [id, value] : udPresets()[(size_t) currentPreset].second)
        if (auto* rp = apvts.getParameter (id)) rp->setValueNotifyingHost (rp->convertTo0to1 (value));
    apvts.state.setProperty ("preset", currentPreset, nullptr);
}

void VelvetUdAudioProcessor::getTuning (std::array<float, 12>& offsets, std::array<bool, 12>& inScale) const
{
    std::array<float, 12> custom {};
    for (int i = 0; i < 12; ++i) custom[(size_t) i] = getParam (("pc" + juce::String (i)).toRawUTF8());
    ud::makamOffsets ((int) getParam ("makam"), (int) getParam ("karar"), offsets, inScale, &custom);
}

void VelvetUdAudioProcessor::setCustomCents (int pc, float cents)
{
    if (auto* prm = apvts.getParameter ("pc" + juce::String (juce::jlimit (0, 11, pc))))
    {
        prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 (juce::jlimit (-100.0f, 100.0f, cents))); prm->endChangeGesture();
    }
}

void VelvetUdAudioProcessor::nudgeCustomCents (int pc, float delta)
{
    setCustomCents (pc, getParam (("pc" + juce::String (juce::jlimit (0, 11, pc))).toRawUTF8()) + delta);
}

juce::String VelvetUdAudioProcessor::getMtsScaleName() const
{
    if (mts == nullptr || ! mtsActive.load()) return {};
    if (MTS_HasMaster (mts)) return juce::String::fromUTF8 (MTS_GetScaleName (mts));
    return "MIDI Tuning";
}

juce::AudioProcessorValueTreeState::ParameterLayout VelvetUdAudioProcessor::createLayout()
{
    using Range = juce::NormalisableRange<float>;
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    auto skewed = [] (float lo, float hi, float interval, float centre)
    {
        Range r (lo, hi, interval);
        r.setSkewForCentre (centre);
        return r;
    };
    auto addFloat = [&params] (const char* id, const char* name, Range r, float def)
    {
        params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name, r, def));
    };

    params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "makam", 1 }, "Makam", makamNames(), 4));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "karar", 1 }, "Karar", kararNames, 2));
    params.push_back (std::make_unique<juce::AudioParameterInt>    (juce::ParameterID { "transpose", 1 }, "Transpose", -12, 12, 0));

    addFloat ("fine",      "Fine Tune",     Range (-50.0f, 50.0f, 0.1f),            0.0f);
    addFloat ("hardness",  "Risha Hardness", Range (0.0f, 100.0f, 0.1f),           45.0f);
    addFloat ("finger",    "Finger Softness", Range (0.0f, 100.0f, 0.1f),          40.0f);
    addFloat ("humanize",  "Humanize",      Range (0.0f, 100.0f, 0.1f),            50.0f);
    addFloat ("pickpos",   "Pick Position", Range (5.0f, 45.0f, 0.1f),             18.0f);
    addFloat ("velsens",   "Velocity",      Range (0.0f, 100.0f, 0.1f),            80.0f);
    addFloat ("decay",     "Decay",         skewed (0.4f, 10.0f, 0.01f, 3.0f),      3.2f);
    addFloat ("damping",   "Damping",       Range (0.0f, 100.0f, 0.1f),            35.0f);
    addFloat ("detune",    "Course Detune", Range (0.0f, 15.0f, 0.1f),              2.5f);
    addFloat ("release",   "Release",       skewed (0.03f, 2.0f, 0.001f, 0.3f),     0.3f);
    addFloat ("body",      "Body",          Range (0.0f, 100.0f, 0.1f),            75.0f);
    addFloat ("symp",      "Sympathetic",   Range (0.0f, 100.0f, 0.1f),            40.0f);
    addFloat ("room",      "Room",          Range (0.0f, 100.0f, 0.1f),            25.0f);
    addFloat ("width",     "Width",         Range (0.0f, 100.0f, 0.1f),            60.0f);
    addFloat ("tremrate",  "Tremolo Rate",  Range (4.0f, 20.0f, 0.1f),             11.0f);
    addFloat ("glide",     "Glide",         skewed (0.0f, 600.0f, 1.0f, 120.0f),   70.0f);
    addFloat ("bend",      "Bend Range",    Range (1.0f, 12.0f, 1.0f),              2.0f);
    addFloat ("vibdepth",  "Vibrato Depth", Range (0.0f, 50.0f, 0.1f),             18.0f);
    addFloat ("vibrate",   "Vibrato Rate",  Range (3.0f, 9.0f, 0.01f),              6.0f);
    addFloat ("compress",  "Compression",   Range (0.0f, 100.0f, 0.1f),            35.0f);
    addFloat ("volume",    "Volume",        Range (-24.0f, 6.0f, 0.1f),            -4.0f);

    params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "tremolo", 1 }, "Tremolo", juce::StringArray { "Off", "On" }, 0));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "mode", 1 }, "Play Mode",
                                                                    juce::StringArray { "Poly", "Legato", "Mono" }, 1));

    // 2.0: the Custom makam's 12 pitch classes (cents from 12-TET)
    static const char* pcNames[12] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
    for (int i = 0; i < 12; ++i)
        params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "pc" + juce::String (i), 1 },
                                                                       juce::String ("Custom ") + pcNames[i], Range (-100.0f, 100.0f, 0.1f), 0.0f));

    return { params.begin(), params.end() };
}

float VelvetUdAudioProcessor::getParam (const char* id) const
{
    if (auto* v = apvts.getRawParameterValue (id)) return v->load();
    jassertfalse;
    return 0.0f;
}

ud::UdParams VelvetUdAudioProcessor::readParams() const
{
    ud::UdParams p;
    p.makam       = (int) getParam ("makam");
    p.karar       = (int) getParam ("karar");
    p.transpose   = (int) getParam ("transpose");
    p.fineCents   = getParam ("fine");
    p.hardness    = getParam ("hardness") / 100.0f;
    p.finger      = getParam ("finger") / 100.0f;
    p.humanize    = getParam ("humanize") / 100.0f;
    p.pickPos     = getParam ("pickpos") / 100.0f;
    p.velSens     = getParam ("velsens") / 100.0f;
    p.decaySec    = getParam ("decay");
    p.damping     = getParam ("damping") / 100.0f;
    p.detuneCents = getParam ("detune");
    p.releaseSec  = getParam ("release");
    p.body        = getParam ("body") / 100.0f;
    p.sympathetic = getParam ("symp") / 100.0f;
    p.room        = getParam ("room") / 100.0f;
    p.width       = getParam ("width") / 100.0f;
    p.tremolo     = getParam ("tremolo") > 0.5f;
    p.tremRate    = getParam ("tremrate");
    p.mode        = (int) getParam ("mode");
    p.glideMs     = getParam ("glide");
    p.bendRange   = getParam ("bend");
    p.vibratoCents = getParam ("vibdepth");
    p.vibratoRate  = getParam ("vibrate");
    p.compress     = getParam ("compress") / 100.0f;
    p.volumeDb    = getParam ("volume");
    for (int i = 0; i < 12; ++i) p.custom[(size_t) i] = getParam (("pc" + juce::String (i)).toRawUTF8());
    return p;
}

bool VelvetUdAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void VelvetUdAudioProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate);
    engine.setParams (readParams());
    keyboardState.reset();
}

void VelvetUdAudioProcessor::handleMidi (const juce::MidiMessage& m)
{
    if (m.isSysEx() && mts != nullptr)
    {
        MTS_ParseMIDIDataU (mts, m.getRawData(), m.getRawDataSize());   // MIDI Tuning Standard
        updateMtsTable();
        return;
    }
    if (m.isNoteOn() && mts != nullptr && mtsActive.load() && MTS_ShouldFilterNote (mts, (char) m.getNoteNumber(), (signed char) (m.getChannel() - 1)))
        return;   // the tuning master leaves this key unmapped
    if (m.isNoteOn())                     engine.noteOn (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff())               engine.noteOff (m.getNoteNumber());
    else if (m.isPitchWheel())            engine.pitchBend ((float) (m.getPitchWheelValue() - 8192) / 8192.0f);
    else if (m.isSustainPedalOn())        engine.setSustain (true);
    else if (m.isSustainPedalOff())       engine.setSustain (false);
    else if (m.isController() && m.getControllerNumber() == 1)
                                          engine.modWheel ((float) m.getControllerValue() / 127.0f);
    else if (m.isChannelPressure())       engine.setPressure ((float) m.getChannelPressureValue() / 127.0f);
    else if (m.isAllNotesOff() || m.isAllSoundOff())
                                          engine.allNotesOff();
}

void VelvetUdAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    keyboardState.processNextMidiBuffer (midi, 0, numSamples, true);

    engine.setParams (readParams());
    updateMtsTable();

    float* L = buffer.getWritePointer (0);
    float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;

    // Mono output: render stereo into a scratch buffer, then fold down
    juce::HeapBlock<float> scratch;
    if (R == nullptr) { scratch.calloc ((size_t) numSamples); R = scratch.get(); }

    int pos = 0;
    for (const auto meta : midi)
    {
        const int when = juce::jlimit (0, numSamples, meta.samplePosition);
        if (when > pos)
        {
            engine.process (L + pos, R + pos, when - pos);
            pos = when;
        }
        handleMidi (meta.getMessage());
    }
    if (pos < numSamples)
        engine.process (L + pos, R + pos, numSamples - pos);

    if (buffer.getNumChannels() == 1)
        for (int i = 0; i < numSamples; ++i) L[i] = 0.5f * (L[i] + R[i]);

    for (int n = 0; n < 128; ++n)
        noteLevels[(size_t) n].store (engine.getNoteLevel (n));
    outputLevel.store (buffer.getMagnitude (0, numSamples));
}

// MTS-ESP master (or MTS SysEx received): every note gets its tuning from there; otherwise the makam.
void VelvetUdAudioProcessor::updateMtsTable()
{
    const bool active = mts != nullptr && (MTS_HasMaster (mts) || MTS_HasReceivedMTSSysEx (mts));
    mtsActive.store (active);
    if (! active) { engine.setNoteTable (nullptr); return; }
    for (int n = 0; n < 128; ++n) mtsCents[(size_t) n] = (float) (100.0 * MTS_RetuningInSemitones (mts, (char) n, -1));
    engine.setNoteTable (mtsCents.data());
}

juce::AudioProcessorEditor* VelvetUdAudioProcessor::createEditor()
{
    return new VelvetUdAudioProcessorEditor (*this);
}

void VelvetUdAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void VelvetUdAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
    {
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
        currentPreset = juce::jlimit (0, getNumPrograms() - 1, (int) apvts.state.getProperty ("preset", 0));
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VelvetUdAudioProcessor();
}
