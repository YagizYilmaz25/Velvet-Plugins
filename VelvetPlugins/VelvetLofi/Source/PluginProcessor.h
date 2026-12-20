#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "LofiDsp.h"

class VelvetLofiAudioProcessor : public juce::AudioProcessor
{
public:
    VelvetLofiAudioProcessor();
    ~VelvetLofiAudioProcessor() override = default;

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
    double getTailLengthSeconds() const override { return 0.05; }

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
    static const juce::StringArray crushModeNames;

    juce::AudioProcessorValueTreeState apvts;

    float get (const char* id) const;
    vlofi::Params currentParams() const;

    // Read by the UI
    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f }, wowCents { 0.0f };
    std::atomic<int> crackleEvents { 0 };
    vlofi::Engine::Scope scope;

private:
    vlofi::Engine engine;
    std::map<juce::String, std::atomic<float>*> raw;
    std::atomic<int> currentPreset { 0 };
    bool prepared = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetLofiAudioProcessor)
};
