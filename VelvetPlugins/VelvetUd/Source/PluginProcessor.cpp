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
             juce::String::fromUTF8 ("\xc3\x87" "argah") };
}

VelvetUdAudioProcessor::VelvetUdAudioProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createLayout())
{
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

    params.push_back (std::make_unique<juce::AudioParameterBool>   (juce::ParameterID { "tremolo", 1 }, "Tremolo", false));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "mode", 1 }, "Play Mode",
                                                                    juce::StringArray { "Poly", "Legato", "Mono" }, 1));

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
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VelvetUdAudioProcessor();
}
