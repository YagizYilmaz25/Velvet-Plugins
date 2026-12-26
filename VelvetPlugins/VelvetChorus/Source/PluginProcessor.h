#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "ChorusEngine.h"

class VelvetChorusAudioProcessor : public juce::AudioProcessor
{
public:
    VelvetChorusAudioProcessor();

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
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    juce::String getProgramCategory (int index) const;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorParameter* getBypassParameter() const override { return bypassParam; }

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static const juce::StringArray modeNames, syncNames, shapeNames, stageNames, rotorNames;
    static double syncBeatsFor (int index);

    juce::AudioProcessorValueTreeState apvts;
    ch::Engine& getEngine() { return engine; }
    float getParam (const char* id) const;

    float editorScale = 0.0f;   // remembered editor size (0 = choose automatically)

private:
    ch::Params readParams() const;
    void updateLatency (bool tz);
    ch::Engine engine;
    int currentPreset = 0;
    int reportedLatency = -1;
    juce::AudioProcessorParameter* bypassParam = nullptr;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetChorusAudioProcessor)
};
