#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "DelayEngine.h"

class VelvetDelayAudioProcessor : public juce::AudioProcessor
{
public:
    VelvetDelayAudioProcessor();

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
    double getTailLengthSeconds() const override { return 8.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static const juce::StringArray modeNames, stereoNames, syncNames, linkNames, divisionNames;

    juce::AudioProcessorValueTreeState apvts;
    dl::Engine& getEngine() { return engine; }
    float getParam (const char* id) const;
    double getBpm() const { return lastBpm.load(); }

private:
    dl::Params readParams() const;
    dl::Engine engine;
    int currentPreset = 0;
    std::atomic<double> lastBpm { 120.0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetDelayAudioProcessor)
};
