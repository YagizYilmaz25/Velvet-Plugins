#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "EqDsp.h"

class VelvetEQAudioProcessor : public juce::AudioProcessor
{
public:
    VelvetEQAudioProcessor();
    ~VelvetEQAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==========================================================================
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static juce::String bandId (int band, const char* name) { return "b" + juce::String (band + 1) + "_" + name; }

    static const juce::StringArray typeNames, slopeNames, placementNames, analyzerNames, rangeNames;
    // slope choices in display order (6, 12, ... 96) -> parameter index
    static constexpr int slopeDisplayOrder[veq::kNumSlopes] = { 6, 0, 1, 2, 3, 4, 5 };
    static constexpr float rangeDb[4] = { 6.0f, 12.0f, 24.0f, 30.0f };

    juce::UndoManager undo;   // before apvts (it is constructed with it)
    juce::AudioProcessorValueTreeState apvts;

    float getParam (const juce::String& id) const;
    veq::BandParams getBand (int band) const;
    double getCurrentSampleRate() const { return currentSampleRate.load(); }

    // Spectrum analyser: the UI pulls mono samples from these FIFOs
    int pullAnalyzerSamples (bool post, float* dest, int maxSamples);

    // Band solo ("listen"), set by the UI while a band's SOLO button is held (-1 = off). Not saved.
    std::atomic<int> soloBand { -1 };
    // Live gain change of each dynamic band (dB), read by the display
    std::array<std::atomic<float>, veq::kNumBands> dynamicDb {};
    // Auto gain currently applied (dB), for the UI
    std::atomic<float> autoGainApplied { 0.0f };
    float editorScale = 0.0f;   // 0 = choose on first open; saved with the state


private:
    static bool sameShape (const veq::BandParams&, const veq::BandParams&);
    float currentAutoGain (const std::array<veq::BandParams, veq::kNumBands>&, float scale);
    void pushAnalyzer (bool post, const float* L, const float* R, int n);

    struct BandRaw { std::atomic<float>* on; std::atomic<float>* type; std::atomic<float>* freq; std::atomic<float>* gain;
                     std::atomic<float>* q; std::atomic<float>* slope; std::atomic<float>* place;
                     std::atomic<float>* dyn; std::atomic<float>* thr; std::atomic<float>* range; std::atomic<float>* atk; std::atomic<float>* rel; };
    std::array<BandRaw, veq::kNumBands> bandRaw {};
    std::atomic<float>* outputRaw   = nullptr;
    std::atomic<float>* scaleRaw    = nullptr;
    std::atomic<float>* analyzerRaw = nullptr;
    std::atomic<float>* naturalRaw  = nullptr;
    std::atomic<float>* autoGainRaw = nullptr;

    std::array<veq::BandParams, veq::kNumBands> lastAutoBands {};
    float lastAutoScale = -1.0f, autoGainDb = 0.0f;
    int lastSolo = -2;
    veq::BandParams lastSoloBand;

    veq::EqEngine engine;
    std::atomic<double> currentSampleRate { 44100.0 };

    static constexpr int fifoSize = 1 << 15;
    juce::AbstractFifo preFifo { fifoSize }, postFifo { fifoSize };
    std::vector<float> preData, postData;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetEQAudioProcessor)
};
