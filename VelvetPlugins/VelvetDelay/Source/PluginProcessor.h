#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "CanyonEngine.h"

class VelvetDelayAudioProcessor : public juce::AudioProcessor
{
public:
    VelvetDelayAudioProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override { engine.reset(); }
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return (double) engine.tailSeconds.load(); }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}
    static juce::String getProgramCategory (int index);

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // user presets (files with the plugin state)
    static juce::File userPresetFolder();
    bool saveUserPreset (const juce::File& f);
    bool loadUserPreset (const juce::File& f);
    juce::String getUserPresetName() const { return userPresetName; }

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static const juce::StringArray modeNames, stereoNames, syncNames, linkNames, divisionNames,
                                   headNames, timeChangeNames, filterPosNames;

    juce::AudioProcessorValueTreeState apvts;
    cy::Engine& getEngine() { return engine; }
    float getParam (const char* id) const;
    double getBpm() const { return lastBpm.load(); }

private:
    cy::Params readParams() const;
    cy::Engine engine;
    int currentPreset = 0;
    juce::String userPresetName;
    std::atomic<double> lastBpm { 120.0 };
    std::vector<std::atomic<float>*> rawParams;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetDelayAudioProcessor)
};
