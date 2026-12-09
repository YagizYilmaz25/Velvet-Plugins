#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "ReverbEngine.h"

class VelvetReverbAudioProcessor : public juce::AudioProcessor
{
public:
    VelvetReverbAudioProcessor();
    ~VelvetReverbAudioProcessor() override = default;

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
    double getTailLengthSeconds() const override { return 20.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset.load(); }
    void setCurrentProgram (int index) override { applyPreset (index); }
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    // Factory presets
    void applyPreset (int index);
    static juce::StringArray presetNames();

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static const juce::StringArray modeNames;
    static const juce::StringArray colorNames;
    static const juce::StringArray syncNames;

    juce::AudioProcessorValueTreeState apvts;

    float get (const char* id) const;

    // Peak level of the wet signal, read by the UI for its animations
    std::atomic<float> wetLevel { 0.0f };

private:
    velvet::Params readParams() const;

    velvet::ReverbEngine engine;
    juce::AudioBuffer<float> wetBuffer;
    juce::SmoothedValue<float> mixSmoothed;

    std::map<juce::String, std::atomic<float>*> raw;
    std::atomic<int> currentPreset { 0 };
    double hostBpm = 120.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetReverbAudioProcessor)
};
