#include "PluginProcessor.h"
#include "PluginEditor.h"

// Choice lists only grow at the end (saved projects store the index)
const juce::StringArray VelvetEQAudioProcessor::typeNames      { "Bell", "Low Shelf", "High Shelf", "Low Cut", "High Cut", "Notch", "Band Pass", "Tilt Shelf" };
const juce::StringArray VelvetEQAudioProcessor::slopeNames     { "12 dB/oct", "24 dB/oct", "36 dB/oct", "48 dB/oct", "72 dB/oct", "96 dB/oct", "6 dB/oct" };
const juce::StringArray VelvetEQAudioProcessor::placementNames { "Stereo", "Mid", "Side" };
const juce::StringArray VelvetEQAudioProcessor::analyzerNames  { "Off", "Pre", "Post", "Pre+Post" };
const juce::StringArray VelvetEQAudioProcessor::rangeNames     { "6 dB", "12 dB", "24 dB", "30 dB" };

namespace
{
    juce::NormalisableRange<float> logRange (float lo, float hi)
    {
        return { lo, hi,
                 [] (float s, float e, float x) { return s * std::pow (e / s, x); },
                 [] (float s, float e, float v) { return std::log (v / s) / std::log (e / s); },
                 [] (float s, float e, float v) { return juce::jlimit (s, e, v); } };
    }

    juce::String freqText (float hz)
    {
        return hz >= 1000.0f ? juce::String (hz / 1000.0f, hz >= 10000.0f ? 1 : 2) + " kHz"
                             : juce::String (hz, hz >= 100.0f ? 0 : 1) + " Hz";
    }

    juce::String dbText (float db)
    {
        return (db > 0.0f ? "+" : "") + juce::String (db, 1) + " dB";
    }
}

VelvetEQAudioProcessor::VelvetEQAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, &undo, "PARAMETERS", createLayout())
{
    for (int b = 0; b < veq::kNumBands; ++b)
    {
        auto& r = bandRaw[(size_t) b];
        r.on    = apvts.getRawParameterValue (bandId (b, "on"));
        r.type  = apvts.getRawParameterValue (bandId (b, "type"));
        r.freq  = apvts.getRawParameterValue (bandId (b, "freq"));
        r.gain  = apvts.getRawParameterValue (bandId (b, "gain"));
        r.q     = apvts.getRawParameterValue (bandId (b, "q"));
        r.slope = apvts.getRawParameterValue (bandId (b, "slope"));
        r.place = apvts.getRawParameterValue (bandId (b, "place"));
        r.dyn   = apvts.getRawParameterValue (bandId (b, "dyn"));
        r.thr   = apvts.getRawParameterValue (bandId (b, "thr"));
        r.range = apvts.getRawParameterValue (bandId (b, "range"));
        r.atk   = apvts.getRawParameterValue (bandId (b, "atk"));
        r.rel   = apvts.getRawParameterValue (bandId (b, "rel"));
    }
    naturalRaw  = apvts.getRawParameterValue ("natural");
    autoGainRaw = apvts.getRawParameterValue ("autogain");
    for (auto& d : dynamicDb) d.store (0.0f);
    outputRaw   = apvts.getRawParameterValue ("output");
    scaleRaw    = apvts.getRawParameterValue ("scale");
    analyzerRaw = apvts.getRawParameterValue ("analyzer");

    preData.resize ((size_t) fifoSize);
    postData.resize ((size_t) fifoSize);
}

juce::AudioProcessorValueTreeState::ParameterLayout VelvetEQAudioProcessor::createLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    static const float defFreq[veq::kNumBands] = { 30, 100, 250, 600, 1500, 4000, 8000, 18000 };
    static const int   defType[veq::kNumBands] = { veq::LowCut, veq::LowShelf, veq::Bell, veq::Bell,
                                                   veq::Bell, veq::Bell, veq::HighShelf, veq::HighCut };

    const auto freqAttr = juce::AudioParameterFloatAttributes()
                              .withStringFromValueFunction ([] (float v, int) { return freqText (v); })
                              .withLabel ("Hz");
    const auto gainAttr = juce::AudioParameterFloatAttributes()
                              .withStringFromValueFunction ([] (float v, int) { return dbText (v); })
                              .withLabel ("dB");
    const auto qAttr    = juce::AudioParameterFloatAttributes()
                              .withStringFromValueFunction ([] (float v, int) { return juce::String (v, 2); });

    for (int b = 0; b < veq::kNumBands; ++b)
    {
        const juce::String n = "Band " + juce::String (b + 1) + " ";

        params.push_back (std::make_unique<juce::AudioParameterBool>   (juce::ParameterID { bandId (b, "on"), 1 },    n + "On", false));
        params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { bandId (b, "type"), 1 },  n + "Type", typeNames, defType[b]));
        params.push_back (std::make_unique<juce::AudioParameterFloat>  (juce::ParameterID { bandId (b, "freq"), 1 },  n + "Freq",
                                                                        logRange (10.0f, 22000.0f), defFreq[b], freqAttr));
        params.push_back (std::make_unique<juce::AudioParameterFloat>  (juce::ParameterID { bandId (b, "gain"), 1 },  n + "Gain",
                                                                        juce::NormalisableRange<float> (-30.0f, 30.0f, 0.01f), 0.0f, gainAttr));
        params.push_back (std::make_unique<juce::AudioParameterFloat>  (juce::ParameterID { bandId (b, "q"), 1 },     n + "Q",
                                                                        logRange (0.1f, 18.0f), 0.71f, qAttr));
        params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { bandId (b, "slope"), 1 }, n + "Slope", slopeNames, 1));
        params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { bandId (b, "place"), 1 }, n + "Placement", placementNames, 0));
    }

    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "output", 1 }, "Output",
                                                                   juce::NormalisableRange<float> (-24.0f, 24.0f, 0.01f), 0.0f, gainAttr));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "scale", 1 }, "Gain Scale",
                                                                   juce::NormalisableRange<float> (0.0f, 200.0f, 0.1f), 100.0f,
                                                                   juce::AudioParameterFloatAttributes()
                                                                       .withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; })));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "analyzer", 1 }, "Analyzer", analyzerNames, 2));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { "range", 1 }, "Display Range", rangeNames, 1));

    // ---- 2.0 (appended; IDs above never change) ----
    const auto msAttr = juce::AudioParameterFloatAttributes()
                            .withStringFromValueFunction ([] (float v, int) { return v < 10.0f ? juce::String (v, 1) + " ms" : juce::String (juce::roundToInt (v)) + " ms"; })
                            .withLabel ("ms");
    for (int b = 0; b < veq::kNumBands; ++b)
    {
        const juce::String n = "Band " + juce::String (b + 1) + " ";
        params.push_back (std::make_unique<juce::AudioParameterBool>  (juce::ParameterID { bandId (b, "dyn"), 2 },   n + "Dynamic", false));
        params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { bandId (b, "thr"), 2 },   n + "Dyn Threshold",
                                                                       juce::NormalisableRange<float> (-60.0f, 0.0f, 0.1f), -24.0f, gainAttr));
        params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { bandId (b, "range"), 2 }, n + "Dyn Range",
                                                                       juce::NormalisableRange<float> (-24.0f, 24.0f, 0.1f), -6.0f, gainAttr));
        params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { bandId (b, "atk"), 2 },   n + "Dyn Attack",
                                                                       logRange (0.1f, 200.0f), 5.0f, msAttr));
        params.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { bandId (b, "rel"), 2 },   n + "Dyn Release",
                                                                       logRange (5.0f, 2000.0f), 120.0f, msAttr));
    }
    // Natural (matched) response: on for new instances; projects saved before 2.0 load with it off (same sound as before)
    params.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "natural", 2 },  "Natural Response", true));
    params.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "autogain", 2 }, "Auto Gain", false));

    return { params.begin(), params.end() };
}

float VelvetEQAudioProcessor::getParam (const juce::String& id) const
{
    if (auto* v = apvts.getRawParameterValue (id))
        return v->load();
    jassertfalse;
    return 0.0f;
}

veq::BandParams VelvetEQAudioProcessor::getBand (int band) const
{
    const auto& r = bandRaw[(size_t) band];
    veq::BandParams p;
    p.on        = r.on->load() > 0.5f;
    p.type      = (int) r.type->load();
    p.freq      = r.freq->load();
    p.gain      = r.gain->load();
    p.q         = r.q->load();
    p.slope     = (int) r.slope->load();
    p.placement = (int) r.place->load();
    p.matched    = naturalRaw->load() > 0.5f;
    p.dynOn      = r.dyn->load() > 0.5f;
    p.dynThresh  = r.thr->load();
    p.dynRange   = r.range->load();
    p.dynAttack  = r.atk->load();
    p.dynRelease = r.rel->load();
    return p;
}

bool VelvetEQAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();

    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;

    return layouts.getMainInputChannelSet() == out;
}

void VelvetEQAudioProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate.store (sampleRate);
    engine.prepare (sampleRate);
    lastAutoScale = -1.0f;
    lastSolo = -2;

    std::array<veq::BandParams, veq::kNumBands> bands;
    for (int b = 0; b < veq::kNumBands; ++b) bands[(size_t) b] = getBand (b);
    const float scale = scaleRaw->load() / 100.0f;
    engine.setParams (bands, scale, outputRaw->load() + currentAutoGain (bands, scale));

    preFifo.reset();
    postFifo.reset();
}

void VelvetEQAudioProcessor::pushAnalyzer (bool post, const float* L, const float* R, int n)
{
    auto& fifo = post ? postFifo : preFifo;
    auto& data = post ? postData : preData;

    int s1, z1, s2, z2;
    fifo.prepareToWrite (n, s1, z1, s2, z2);

    for (int i = 0; i < z1; ++i) data[(size_t) (s1 + i)] = R != nullptr ? 0.5f * (L[i] + R[i]) : L[i];
    for (int i = 0; i < z2; ++i) data[(size_t) (s2 + i)] = R != nullptr ? 0.5f * (L[z1 + i] + R[z1 + i]) : L[z1 + i];

    fifo.finishedWrite (z1 + z2);
}

int VelvetEQAudioProcessor::pullAnalyzerSamples (bool post, float* dest, int maxSamples)
{
    auto& fifo = post ? postFifo : preFifo;
    auto& data = post ? postData : preData;

    int s1, z1, s2, z2;
    fifo.prepareToRead (juce::jmin (maxSamples, fifo.getNumReady()), s1, z1, s2, z2);

    for (int i = 0; i < z1; ++i) dest[i] = data[(size_t) (s1 + i)];
    for (int i = 0; i < z2; ++i) dest[z1 + i] = data[(size_t) (s2 + i)];

    fifo.finishedRead (z1 + z2);
    return z1 + z2;
}

bool VelvetEQAudioProcessor::sameShape (const veq::BandParams& a, const veq::BandParams& b)
{
    return a.on == b.on && a.type == b.type && a.freq == b.freq && a.gain == b.gain && a.q == b.q
        && a.slope == b.slope && a.matched == b.matched;
}

// Auto gain is recomputed only when the curve changes (it costs a few hundred filter evaluations)
float VelvetEQAudioProcessor::currentAutoGain (const std::array<veq::BandParams, veq::kNumBands>& bands, float scale)
{
    if (autoGainRaw->load() < 0.5f)
    {
        autoGainApplied.store (0.0f);
        return 0.0f;
    }
    bool changed = scale != lastAutoScale;
    for (int b = 0; b < veq::kNumBands && ! changed; ++b)
        changed = ! sameShape (bands[(size_t) b], lastAutoBands[(size_t) b]);
    if (changed)
    {
        lastAutoBands = bands;
        lastAutoScale = scale;
        autoGainDb = veq::autoGainDb (bands, scale, currentSampleRate.load());
    }
    autoGainApplied.store (autoGainDb);
    return autoGainDb;
}

void VelvetEQAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    const int numChannels = juce::jmin (buffer.getNumChannels(), 2);
    if (numChannels == 0 || numSamples == 0)
        return;

    std::array<veq::BandParams, veq::kNumBands> bands;
    for (int b = 0; b < veq::kNumBands; ++b) bands[(size_t) b] = getBand (b);
    const float scale = scaleRaw->load() / 100.0f;
    engine.setParams (bands, scale, outputRaw->load() + currentAutoGain (bands, scale));

    // band solo (listen)
    const int solo = soloBand.load();
    if (solo != lastSolo || (solo >= 0 && ! sameShape (bands[(size_t) solo], lastSoloBand)))
    {
        lastSolo = solo;
        if (solo >= 0) lastSoloBand = bands[(size_t) solo];
        engine.setSolo (solo >= 0 && bands[(size_t) solo].on ? solo : -1, solo >= 0 ? bands[(size_t) solo] : veq::BandParams());
    }

    float* L = buffer.getWritePointer (0);
    float* R = numChannels > 1 ? buffer.getWritePointer (1) : nullptr;

    const int analyzer = (int) analyzerRaw->load();   // 0 off, 1 pre, 2 post, 3 both
    if (analyzer == 1 || analyzer == 3) pushAnalyzer (false, L, R, numSamples);

    engine.process (L, R, numSamples);

    for (int b = 0; b < veq::kNumBands; ++b)
        dynamicDb[(size_t) b].store (engine.band (b).dynamicDb());

    if (analyzer >= 2) pushAnalyzer (true, L, R, numSamples);
}

juce::AudioProcessorEditor* VelvetEQAudioProcessor::createEditor()
{
    return new VelvetEQAudioProcessorEditor (*this);
}

void VelvetEQAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("stateVersion", 2, nullptr);
    state.setProperty ("uiScale", editorScale, nullptr);
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void VelvetEQAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
    {
        auto tree = juce::ValueTree::fromXml (*xml);
        // Saved before 2.0 (no Natural parameter in the state): keep the classic response, so old songs sound the same
        bool hasNatural = false;
        for (auto child : tree)
            if (child.getProperty ("id").toString() == "natural") hasNatural = true;
        (void) apvts.copyState();   // flush the live values into the tree first, so every saved value is applied
        apvts.replaceState (tree);
        // A host can leave a switch or menu at an in-between value (e.g. 0.4 for "off"); restoring "off"
        // then changes nothing inside JUCE. Snap every parameter to its legal value so getValue() matches.
        for (auto* prm : getParameters())
            if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
            {
                const float snapped = rp->convertTo0to1 (rp->convertFrom0to1 (rp->getValue()));
                if (std::abs (snapped - rp->getValue()) > 1.0e-6f)
                    rp->setValueNotifyingHost (snapped);
            }
        editorScale = (float) tree.getProperty ("uiScale", 0.0f);
        if (! hasNatural)
            if (auto* p = apvts.getParameter ("natural"))
                p->setValueNotifyingHost (0.0f);
        undo.clearUndoHistory();
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VelvetEQAudioProcessor();
}
