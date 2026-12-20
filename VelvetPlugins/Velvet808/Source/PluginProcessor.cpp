#include "PluginProcessor.h"
#include "PluginEditor.h"

const juce::StringArray Velvet808AudioProcessor::glideModeNames { "Legato", "Always", "Off" };
const juce::StringArray Velvet808AudioProcessor::driveTypeNames { "Soft", "Tape", "Hard", "Fold", "Tube" };

namespace
{
    struct Preset { const char* name; std::vector<std::pair<const char*, float>> values; };

    // Values not listed fall back to the parameter's default.
    // drivetype: 0 Soft, 1 Tape, 2 Hard, 3 Fold, 4 Tube   glidemode: 0 Legato, 1 Always, 2 Off
    const std::vector<Preset>& factoryPresets()
    {
        static const std::vector<Preset> p = {
            { "Init 808", {} },
            { "Trap Slide",         { { "glidemode", 0 }, { "glide", 140 }, { "punch", 5 }, { "punchtime", 40 }, { "click", 10 },
                                      { "decay", 4000 }, { "sustain", 70 }, { "release", 300 },
                                      { "drivetype", 0 }, { "drive", 30 }, { "tone", 9000 }, { "sub", 40 }, { "output", -1 } } },
            { "Long Trap 808",      { { "glidemode", 0 }, { "glide", 120 }, { "punch", 6 }, { "punchtime", 45 }, { "click", 12 },
                                      { "decay", 6000 }, { "sustain", 0 }, { "release", 400 },
                                      { "drivetype", 0 }, { "drive", 20 }, { "tone", 12000 }, { "sub", 35 } } },
            { "Drill Slide",        { { "glidemode", 0 }, { "glide", 220 }, { "punch", 3 }, { "punchtime", 35 }, { "click", 8 },
                                      { "decay", 5000 }, { "sustain", 85 }, { "release", 250 },
                                      { "drivetype", 1 }, { "drive", 45 }, { "tone", 6500 }, { "sub", 45 }, { "output", -1 } } },
            { "Hard Clipped 808",   { { "glidemode", 0 }, { "glide", 110 }, { "punch", 9 }, { "punchtime", 35 }, { "click", 20 },
                                      { "decay", 2500 }, { "sustain", 0 }, { "release", 250 },
                                      { "drivetype", 2 }, { "drive", 55 }, { "tone", 8000 }, { "sub", 35 } } },
            { "Rage Distorted 808", { { "glidemode", 0 }, { "glide", 100 }, { "punch", 7 }, { "punchtime", 40 }, { "click", 15 },
                                      { "decay", 3500 }, { "sustain", 40 }, { "release", 300 },
                                      { "drivetype", 3 }, { "drive", 60 }, { "tone", 7000 }, { "sub", 50 }, { "output", -1.5 } } },
            { "Clean Sub",          { { "glidemode", 0 }, { "glide", 90 }, { "punch", 2 }, { "punchtime", 30 }, { "click", 0 },
                                      { "decay", 3000 }, { "sustain", 80 }, { "release", 200 },
                                      { "drive", 0 }, { "tone", 20000 }, { "sub", 0 }, { "output", 1 } } },
            { "Classic 808 Short",  { { "glidemode", 2 }, { "punch", 4 }, { "punchtime", 30 }, { "click", 25 },
                                      { "decay", 900 }, { "sustain", 0 }, { "release", 150 },
                                      { "drivetype", 0 }, { "drive", 10 }, { "tone", 14000 }, { "sub", 20 }, { "output", 4 } } },
            { "Boom Bap 808",       { { "glidemode", 2 }, { "punch", 5 }, { "punchtime", 40 }, { "click", 30 },
                                      { "decay", 1500 }, { "sustain", 0 }, { "release", 200 },
                                      { "drivetype", 1 }, { "drive", 25 }, { "tone", 5000 }, { "sub", 30 }, { "output", 2 } } },
            { "Punchy Kick 808",    { { "glidemode", 2 }, { "punch", 24 }, { "punchtime", 25 }, { "click", 45 },
                                      { "decay", 1200 }, { "sustain", 0 }, { "release", 150 },
                                      { "drivetype", 2 }, { "drive", 35 }, { "tone", 12000 }, { "sub", 30 }, { "output", 1.5 } } },
            { "Phonk 808",          { { "glidemode", 1 }, { "glide", 80 }, { "punch", 8 }, { "punchtime", 40 }, { "click", 20 },
                                      { "decay", 2500 }, { "sustain", 0 }, { "release", 250 },
                                      { "drivetype", 4 }, { "drive", 70 }, { "tone", 5500 }, { "sub", 40 } } },
            { "Tape 808",           { { "glidemode", 0 }, { "glide", 120 }, { "punch", 5 }, { "punchtime", 45 }, { "click", 12 },
                                      { "decay", 5000 }, { "sustain", 30 }, { "release", 350 },
                                      { "drivetype", 1 }, { "drive", 40 }, { "tone", 6000 }, { "sub", 35 }, { "output", -0.5 } } },
            { "808 Tail Drop",      { { "glidemode", 0 }, { "glide", 120 }, { "punch", 6 }, { "punchtime", 40 }, { "click", 12 },
                                      { "decay", 3000 }, { "sustain", 0 }, { "release", 300 }, { "drop", 5 },
                                      { "drivetype", 0 }, { "drive", 25 }, { "tone", 10000 }, { "sub", 35 }, { "output", 0.5 } } },
            { "Detroit 808",        { { "glidemode", 1 }, { "glide", 60 }, { "punch", 7 }, { "punchtime", 35 }, { "click", 15 },
                                      { "decay", 2200 }, { "sustain", 0 }, { "release", 200 },
                                      { "drivetype", 0 }, { "drive", 40 }, { "tone", 9000 }, { "sub", 30 }, { "output", 0.5 } } },
        };
        return p;
    }
}

//==============================================================================
juce::StringArray Velvet808AudioProcessor::presetNames()
{
    juce::StringArray names;
    for (const auto& p : factoryPresets()) names.add (p.name);
    return names;
}

int Velvet808AudioProcessor::getNumPrograms() { return (int) factoryPresets().size(); }

const juce::String Velvet808AudioProcessor::getProgramName (int index)
{
    const auto& p = factoryPresets();
    return juce::isPositiveAndBelow (index, (int) p.size()) ? juce::String (p[(size_t) index].name) : juce::String();
}

void Velvet808AudioProcessor::applyPreset (int index)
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

Velvet808AudioProcessor::Velvet808AudioProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createLayout())
{
    for (auto* param : getParameters())
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (param))
            raw[p->getParameterID()] = apvts.getRawParameterValue (p->getParameterID());
}

juce::AudioProcessorValueTreeState::ParameterLayout Velvet808AudioProcessor::createLayout()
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
    auto addChoice = [&params] (const char* id, const char* name, const juce::StringArray& items, int def)
    {
        params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, items, def));
    };

    // Body
    addFloat ("tune",      "Tune",       Range (-24.0f, 24.0f, 1.0f),              0.0f);
    addFloat ("fine",      "Fine",       Range (-100.0f, 100.0f, 1.0f),            0.0f);
    addFloat ("punch",     "Punch",      Range (0.0f, 24.0f, 0.1f),                6.0f);
    addFloat ("punchtime", "Punch Time", skewed (5.0f, 300.0f, 1.0f, 50.0f),      45.0f);
    addFloat ("click",     "Click",      Range (0.0f, 100.0f, 0.1f),              12.0f);
    addFloat ("drop",      "Tail Drop",  Range (0.0f, 12.0f, 0.1f),                0.0f);
    // Envelope & glide
    addFloat ("attack",    "Attack",     skewed (0.0f, 200.0f, 0.1f, 10.0f),       1.0f);
    addFloat ("decay",     "Decay",      skewed (50.0f, 10000.0f, 1.0f, 1500.0f), 3000.0f);
    addFloat ("sustain",   "Sustain",    Range (0.0f, 100.0f, 0.1f),               0.0f);
    addFloat ("release",   "Release",    skewed (5.0f, 3000.0f, 1.0f, 300.0f),   250.0f);
    addChoice ("glidemode", "Glide Mode", glideModeNames, 0);
    addFloat ("glide",     "Glide",      skewed (0.0f, 1500.0f, 1.0f, 150.0f),   120.0f);
    addFloat ("bend",      "Bend Range", Range (0.0f, 24.0f, 1.0f),               12.0f);
    // Dirt & output
    addChoice ("drivetype", "Drive Type", driveTypeNames, 0);
    addFloat ("drive",     "Drive",      Range (0.0f, 100.0f, 0.1f),              25.0f);
    addFloat ("tone",      "Tone",       skewed (200.0f, 20000.0f, 1.0f, 3000.0f), 12000.0f);
    addFloat ("sub",       "Sub",        Range (0.0f, 100.0f, 0.1f),              30.0f);
    addFloat ("velocity",  "Velocity",   Range (0.0f, 100.0f, 0.1f),              30.0f);
    addFloat ("output",    "Output",     Range (-24.0f, 12.0f, 0.1f),              0.0f);

    return { params.begin(), params.end() };
}

float Velvet808AudioProcessor::get (const char* id) const
{
    auto it = raw.find (id);
    jassert (it != raw.end());
    return it != raw.end() ? it->second->load() : 0.0f;
}

v808::Params Velvet808AudioProcessor::readParams() const
{
    v808::Params p;
    p.tune      = get ("tune");
    p.fine      = get ("fine");
    p.glideMs   = get ("glide");
    p.glideMode = (v808::GlideMode) juce::jlimit (0, 2, (int) get ("glidemode"));
    p.bendRange = get ("bend");
    p.punch     = get ("punch");
    p.punchMs   = get ("punchtime");
    p.click     = get ("click") / 100.0f;
    p.attackMs  = get ("attack");
    p.decayMs   = get ("decay");
    p.sustain   = get ("sustain") / 100.0f;
    p.releaseMs = get ("release");
    p.drop      = get ("drop");
    p.velocity  = get ("velocity") / 100.0f;
    return p;
}

bool Velvet808AudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void Velvet808AudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const int block = juce::jmax (1, samplesPerBlock);

    // 4x oversampling for the distortion (2 channels: the signal to distort and the clean sub, filtered identically)
    oversampler = std::make_unique<juce::dsp::Oversampling<float>> (2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
    oversampler->initProcessing ((size_t) block);
    setLatencySamples ((int) std::round (oversampler->getLatencyInSamples()));

    work.setSize (2, block);
    clickBuf.setSize (1, block);

    voice.prepare (sampleRate);
    voice.setParams (readParams());
    dc.prepare (sampleRate, 5.0f);
    tone.prepare (sampleRate);
    toneHz = get ("tone");
    tone.setCutoff (toneHz);

    outGain.reset (sampleRate, 0.03);
    outGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (get ("output")));
    subAmt.reset (sampleRate, 0.03);
    subAmt.setCurrentAndTargetValue (get ("sub") / 100.0f);

    lastDrive = -1.0f;
    lastTypeIdx = -1;
    prepared = true;
}

void Velvet808AudioProcessor::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn())
        voice.noteOn (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff())
        voice.noteOff (m.getNoteNumber());
    else if (m.isPitchWheel())
        voice.setPitchBend ((float) (m.getPitchWheelValue() - 8192) / 8192.0f);
    else if (m.isSustainPedalOn())
        voice.setSustainPedal (true);
    else if (m.isSustainPedalOff())
        voice.setSustainPedal (false);
    else if (m.isAllNotesOff() || m.isAllSoundOff())
        voice.allNotesOff();
}

void Velvet808AudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numOut = juce::jmin (buffer.getNumChannels(), getTotalNumOutputChannels());
    buffer.clear();

    if (! prepared || numSamples == 0 || numOut == 0)
        return;

    keyboardState.processNextMidiBuffer (midi, 0, numSamples, true);

    // Oversampler was prepared for the host's block size; split larger blocks
    const int maxBlock = work.getNumSamples();
    if (numSamples > maxBlock)
    {
        for (int start = 0; start < numSamples; start += maxBlock)
        {
            const int n = juce::jmin (maxBlock, numSamples - start);
            juce::AudioBuffer<float> sub (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), start, n);
            juce::MidiBuffer part;
            part.addEvents (midi, start, n, -start);
            processBlock (sub, part);
        }
        return;
    }

    voice.setParams (readParams());

    // 1) render the voice, sample-accurate MIDI
    float* sig = work.getWritePointer (0);
    float* cln = work.getWritePointer (1);
    float* clk = clickBuf.getWritePointer (0);
    int pos = 0;
    for (const auto meta : midi)
    {
        const int at = juce::jlimit (0, numSamples, meta.samplePosition);
        if (at > pos)
        {
            voice.render (cln + pos, clk + pos, at - pos, kOscAmp);
            pos = at;
        }
        handleMidi (meta.getMessage());
    }
    if (pos < numSamples)
        voice.render (cln + pos, clk + pos, numSamples - pos, kOscAmp);

    for (int i = 0; i < numSamples; ++i)
        sig[i] = cln[i] + clk[i];

    // 2) drive settings (ramped over the block; crossfade when the type changes)
    const int typeIdx = juce::jlimit (0, 4, (int) get ("drivetype"));
    const float drive = get ("drive") / 100.0f;
    const auto type = (v808::DriveType) typeIdx;
    if (lastTypeIdx < 0) { lastTypeIdx = typeIdx; activeType = prevType = type; }
    const bool typeChanged = typeIdx != lastTypeIdx;

    if (drive != lastDrive || typeChanged)
    {
        prevGain = gainNow; prevMakeup = makeupNow; prevMix = mixNow;
        gainNow = v808::driveGain (drive);
        makeupNow = v808::makeupGain (type, drive, kOscAmp);
        mixNow = juce::jmin (1.0f, drive * 8.0f);
        if (lastDrive < 0.0f) { prevGain = gainNow; prevMakeup = makeupNow; prevMix = mixNow; }
        lastDrive = drive;
    }
    else
    {
        prevGain = gainNow; prevMakeup = makeupNow; prevMix = mixNow;
    }
    prevType = typeChanged ? activeType : type;
    activeType = type;
    lastTypeIdx = typeIdx;

    // 3) oversampled distortion
    {
        juce::dsp::AudioBlock<float> block (work.getArrayOfWritePointers(), 2, (size_t) numSamples);
        auto up = oversampler->processSamplesUp (block);
        float* u = up.getChannelPointer (0);
        const int n = (int) up.getNumSamples();
        const float inv = 1.0f / (float) n;

        const bool crossfade = prevType != activeType;
        for (int i = 0; i < n; ++i)
        {
            const float t = (float) (i + 1) * inv;
            const float x = u[i];

            if (! crossfade)
            {
                const float g  = prevGain   + (gainNow   - prevGain)   * t;
                const float mk = prevMakeup + (makeupNow - prevMakeup) * t;
                const float mx = prevMix    + (mixNow    - prevMix)    * t;
                u[i] = x + (v808::shape (activeType, x, g) * mk - x) * mx;
            }
            else
            {
                // drive type switched: crossfade the old and the new shaper over this block
                const float oldY = x + (v808::shape (prevType, x, prevGain) * prevMakeup - x) * prevMix;
                const float newY = x + (v808::shape (activeType, x, gainNow) * makeupNow - x) * mixNow;
                u[i] = oldY + (newY - oldY) * t;
            }
        }

        oversampler->processSamplesDown (block);
    }

    // 4) DC block, sub blend, tone, output
    subAmt.setTargetValue (get ("sub") / 100.0f);
    outGain.setTargetValue (juce::Decibels::decibelsToGain (get ("output")));
    const float toneTarget = get ("tone");

    float* out0 = buffer.getWritePointer (0);
    float peak = 0.0f;
    const float toneCoef = 0.02f;

    for (int i = 0; i < numSamples; ++i)
    {
        const float d = dc.process (sig[i]);
        const float s = subAmt.getNextValue();
        float y = (d + s * cln[i]) / (1.0f + 0.5f * s);

        toneHz += (toneTarget - toneHz) * toneCoef;
        if (toneHz < 19000.0f)
        {
            tone.setCutoff (toneHz);
            y = tone.process (y);
        }
        else
        {
            tone.setCutoff (toneHz);
            const float lp = tone.process (y);   // keep the filter state warm
            const float b = juce::jlimit (0.0f, 1.0f, (toneHz - 19000.0f) / 1000.0f);
            y = lp + (y - lp) * b;
        }

        y *= outGain.getNextValue();
        out0[i] = y;
        peak = juce::jmax (peak, std::abs (y));
    }

    for (int ch = 1; ch < numOut; ++ch)
        buffer.copyFrom (ch, 0, out0, numSamples);

    // UI feeds
    uiPitch.store (voice.getPitch());
    uiHz.store (voice.getHz());
    uiEnv.store (voice.getLevel());
    uiOut.store (peak);
    uiNote.store (voice.isActive() ? voice.getHeldNote() : -1);

    int w = scopeWrite.load();
    for (int i = 0; i < numSamples; ++i)
    {
        scope[(size_t) w] = out0[i];
        w = (w + 1) % kScopeSize;
    }
    scopeWrite.store (w);
}

void Velvet808AudioProcessor::copyScope (float* dest, int n) const
{
    n = juce::jmin (n, kScopeSize);
    int r = (scopeWrite.load() - n + kScopeSize) % kScopeSize;
    for (int i = 0; i < n; ++i)
    {
        dest[i] = scope[(size_t) r];
        r = (r + 1) % kScopeSize;
    }
}

juce::AudioProcessorEditor* Velvet808AudioProcessor::createEditor()
{
    return new Velvet808AudioProcessorEditor (*this);
}

void Velvet808AudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void Velvet808AudioProcessor::setStateInformation (const void* data, int sizeInBytes)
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
    return new Velvet808AudioProcessor();
}
