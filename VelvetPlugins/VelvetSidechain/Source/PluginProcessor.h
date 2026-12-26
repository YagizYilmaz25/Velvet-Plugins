#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "SidechainEngine.h"

class VelvetSidechainAudioProcessor : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    VelvetSidechainAudioProcessor();
    ~VelvetSidechainAudioProcessor() override { cancelPendingUpdate(); }

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int index) override { applyPreset (index); }
    const juce::String getProgramName (int index) override;
    juce::String getProgramCategory (int index) const;
    void changeProgramName (int, const juce::String&) override {}
    void applyPreset (int index);

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static const juce::StringArray modeNames, triggerNames, rateNames, sourceNames, bandNames, noteNames;

    juce::UndoManager undo;
    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> editorScale { 0.0f };
    sc::Engine& getEngine() { return engine; }
    float getParam (const char* id) const;

    // ---- curve (message thread) ----
    const std::vector<sc::CurvePoint>& getCurvePoints() const { return curvePoints; }
    void setCurvePoints (std::vector<sc::CurvePoint> pts, int presetIndex);
    void loadCurvePreset (int index);
    int getCurvePresetIndex() const { return curvePreset; }
    int getCurveVersion() const { return curveVersion.load(); }

private:
    void handleAsyncUpdate() override;
    sc::Params readParams() const;
    void publishCurve();

    sc::Engine engine;
    double currentSampleRate = 44100.0;
    std::atomic<int> reportedMode { 0 }, reportedTrigger { 1 };
    int currentPreset = 0;

    std::vector<sc::CurvePoint> curvePoints;
    int curvePreset = 0;
    std::atomic<int> curveVersion { 0 };
    juce::SpinLock tableLock;
    std::array<float, sc::kTableSize> sharedTable {};
    int engineCurveVersion = -1;
    std::vector<int> noteOns;
    std::vector<float> noteVel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetSidechainAudioProcessor)
};
