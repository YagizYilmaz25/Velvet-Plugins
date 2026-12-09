#include "PluginProcessor.h"
#include "PluginEditor.h"

const juce::StringArray VelvetEQAudioProcessor::typeNames      { "Bell", "Low Shelf", "High Shelf", "Low Cut", "High Cut", "Notch", "Band Pass" };
const juce::StringArray VelvetEQAudioProcessor::slopeNames     { "12 dB/oct", "24 dB/oct", "36 dB/oct", "48 dB/oct" };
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
      apvts (*this, nullptr, "PARAMETERS", createLayout())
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
    }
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

    std::array<veq::BandParams, veq::kNumBands> bands;
    for (int b = 0; b < veq::kNumBands; ++b) bands[(size_t) b] = getBand (b);
    engine.setParams (bands, scaleRaw->load() / 100.0f, outputRaw->load());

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
    engine.setParams (bands, scaleRaw->load() / 100.0f, outputRaw->load());

    float* L = buffer.getWritePointer (0);
    float* R = numChannels > 1 ? buffer.getWritePointer (1) : nullptr;

    const int analyzer = (int) analyzerRaw->load();   // 0 off, 1 pre, 2 post, 3 both
    if (analyzer == 1 || analyzer == 3) pushAnalyzer (false, L, R, numSamples);

    engine.process (L, R, numSamples);

    if (analyzer >= 2) pushAnalyzer (true, L, R, numSamples);
}

juce::AudioProcessorEditor* VelvetEQAudioProcessor::createEditor()
{
    return new VelvetEQAudioProcessorEditor (*this);
}

void VelvetEQAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void VelvetEQAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VelvetEQAudioProcessor();
}
