#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "HalfTimeEngine.h"

class VelvetHalfTimeAudioProcessor : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    VelvetHalfTimeAudioProcessor();
    ~VelvetHalfTimeAudioProcessor() override { cancelPendingUpdate(); }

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

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static const juce::StringArray loopNames, speedNames, modeNames, splitNames;

    juce::AudioProcessorValueTreeState apvts;
    ht::Engine& getEngine() { return engine; }
    float getParam (const char* id) const;

private:
    void handleAsyncUpdate() override;   // reports latency changes on the message thread
    ht::Params readParams() const;

    ht::Engine engine;
    std::atomic<bool> keepPitchReported { false };
    double currentSampleRate = 44100.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetHalfTimeAudioProcessor)
};
