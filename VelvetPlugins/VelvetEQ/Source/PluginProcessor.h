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
    static constexpr float rangeDb[4] = { 6.0f, 12.0f, 24.0f, 30.0f };

    juce::AudioProcessorValueTreeState apvts;

    float getParam (const juce::String& id) const;
    veq::BandParams getBand (int band) const;
    double getCurrentSampleRate() const { return currentSampleRate.load(); }

    // Spectrum analyser: the UI pulls mono samples from these FIFOs
    int pullAnalyzerSamples (bool post, float* dest, int maxSamples);

private:
    void pushAnalyzer (bool post, const float* L, const float* R, int n);

    struct BandRaw { std::atomic<float>* on; std::atomic<float>* type; std::atomic<float>* freq; std::atomic<float>* gain;
                     std::atomic<float>* q; std::atomic<float>* slope; std::atomic<float>* place; };
    std::array<BandRaw, veq::kNumBands> bandRaw {};
    std::atomic<float>* outputRaw   = nullptr;
    std::atomic<float>* scaleRaw    = nullptr;
    std::atomic<float>* analyzerRaw = nullptr;

    veq::EqEngine engine;
    std::atomic<double> currentSampleRate { 44100.0 };

    static constexpr int fifoSize = 1 << 15;
    juce::AbstractFifo preFifo { fifoSize }, postFifo { fifoSize };
    std::vector<float> preData, postData;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetEQAudioProcessor)
};
