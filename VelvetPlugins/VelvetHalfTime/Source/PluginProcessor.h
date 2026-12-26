#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "SyrupEngine.h"

// Velvet Syrup (bundle and class name keep the old "HalfTime" so old projects open)
class VelvetHalfTimeAudioProcessor : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    VelvetHalfTimeAudioProcessor();
    ~VelvetHalfTimeAudioProcessor() override { cancelPendingUpdate(); }

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return engine.tailSeconds(); }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    // factory preset sections (menu headers) and the section of each program
    static juce::StringArray presetSections();
    int getPresetSection (int program) const;

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static const juce::StringArray loopNames, speedNames, modeNames, splitNames, latNames;

    juce::AudioProcessorValueTreeState apvts;
    syrup::Engine& getEngine() { return engine; }
    float getParam (const char* id) const;
    int getReportedLatency() const { return reportedLatency.load(); }

    float editorScale = 0.0f;   // remembered editor size (0 = pick from the screen)

private:
    void handleAsyncUpdate() override;   // reports latency changes on the message thread
    syrup::Params readParams() const;
    void run (juce::AudioBuffer<float>&, bool bypassed);

    syrup::Engine engine;
    std::atomic<int> wantedLatency { 0 }, reportedLatency { 0 };
    double currentSampleRate = 44100.0;
    int currentPreset = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetHalfTimeAudioProcessor)
};
