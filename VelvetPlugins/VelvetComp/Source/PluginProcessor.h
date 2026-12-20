#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "CompDsp.h"

class VelvetCompAudioProcessor : public juce::AudioProcessor
{
public:
    VelvetCompAudioProcessor();
    ~VelvetCompAudioProcessor() override = default;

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

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset.load(); }
    void setCurrentProgram (int index) override { applyPreset (index); }
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void applyPreset (int index);
    static juce::StringArray presetNames();
    static juce::String presetGroup (int index);

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static const juce::StringArray modeNames;

    juce::AudioProcessorValueTreeState apvts;

    float get (const char* id) const;
    vcomp::Settings currentSettings() const;

    // Read by the UI
    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f }, grDb { 0.0f };

private:
    void startFadeIfNeeded (const vcomp::Settings&);

    vcomp::Engine engines[2];
    int active = 0;
    int fadeLeft = 0, fadeLen = 1;
    int activeMode = -1;
    bool activeAll = false;

    juce::AudioBuffer<float> dry, alt;
    juce::SmoothedValue<float> mixS, outS, makeS;
    double sr = 44100.0;

    std::map<juce::String, std::atomic<float>*> raw;
    std::atomic<int> currentPreset { 0 };
    bool prepared = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetCompAudioProcessor)
};
