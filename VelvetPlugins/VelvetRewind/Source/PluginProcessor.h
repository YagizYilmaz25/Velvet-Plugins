#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "RewindDsp.h"

class VelvetRewindAudioProcessor : public juce::AudioProcessor
{
public:
    VelvetRewindAudioProcessor();
    ~VelvetRewindAudioProcessor() override;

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
    double getTailLengthSeconds() const override { return 9.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset.load(); }
    void setCurrentProgram (int index) override { applyPreset (index); }
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void applyPreset (int index);
    static juce::StringArray presetNames();

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static const juce::StringArray modeNames, spaceNames, colorNames, syncNames;

    juce::AudioProcessorValueTreeState apvts;

    float get (const char* id) const;

    // Swell length in seconds for the current settings (tempo sync applied)
    float swellLengthSec() const;
    vrw::IrSettings currentIrSettings() const;

    // Read by the UI
    std::atomic<float> wetLevel { 0.0f }, dryLevel { 0.0f }, duckGain { 1.0f };
    std::atomic<double> hostBpm { 120.0 };
    std::atomic<int> activeSwellSamples { 0 };
    double getCurrentSampleRate() const { return currentSr.load(); }

    // Test hook: builds and activates the IR for the current settings right now
    void rebuildNow();

private:
    friend class IrBuilder;

    struct PendingIr
    {
        juce::AudioBuffer<float> buffer;
        int swellSamples = 0;
        double sampleRate = 44100.0;
        vrw::IrSettings settings;
    };

    std::unique_ptr<PendingIr> makeIr (const vrw::IrSettings&, double sr) const;
    void builderTick();
    void takePendingIr();
    void flushTrash();

    juce::dsp::Convolution convolution { juce::dsp::Convolution::NonUniform { 512 } };
    vrw::DryDelay dryDelay;
    vrw::WetStage wetStage;
    juce::AudioBuffer<float> wetBuffer, dryCopy;
    juce::SmoothedValue<float> mixSmoothed;
    juce::dsp::ProcessSpec spec { 44100.0, 512, 2 };

    // builder thread -> audio thread (one slot each way, no allocation on the audio thread)
    std::atomic<PendingIr*> pending { nullptr };
    std::atomic<PendingIr*> spent { nullptr };
    std::unique_ptr<juce::Thread> builder;
    vrw::IrSettings lastBuilt;          // builder thread only
    vrw::IrSettings candidate;          // builder thread only
    int stableTicks = 0, ticksSinceBuild = 0; // builder thread only
    PendingIr* trashLater = nullptr;       // audio thread only
    vrw::IrSettings activeSettings;     // audio thread only
    int offlineCheckSamples = 0;
    std::atomic<bool> forceRebuild { false };

    std::map<juce::String, std::atomic<float>*> raw;
    std::atomic<int> currentPreset { 0 };
    std::atomic<double> currentSr { 44100.0 };
    int reportedLatency = 0;
    bool prepared = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetRewindAudioProcessor)
};
