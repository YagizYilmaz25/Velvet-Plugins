#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PianoEngine.h"

class VelvetPianoAudioProcessor : public juce::AudioProcessor
{
public:
    VelvetPianoAudioProcessor();
    ~VelvetPianoAudioProcessor() override = default;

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
    double getTailLengthSeconds() const override { return 6.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static const juce::StringArray modeNames, velCurveNames, perspectiveNames;

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;
    pn::Engine& getEngine() { return engine; }
    pn::Library& getLibrary() { return *library; }
    float getParam (const char* id) const;

private:
    pn::Params readParams() const;
    juce::SharedResourcePointer<pn::Library> library;
    pn::Engine engine;
    int currentPreset = 0;
    std::vector<float> monoScratch;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetPianoAudioProcessor)
};
