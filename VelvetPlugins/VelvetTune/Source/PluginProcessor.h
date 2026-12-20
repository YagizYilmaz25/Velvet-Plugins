#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "TuneEngine.h"

class VelvetTuneAudioProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    VelvetTuneAudioProcessor();
    ~VelvetTuneAudioProcessor() override;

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
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static juce::StringArray keyNames();
    static juce::StringArray scaleNames();
    static const juce::StringArray rangeNames, modeNames;

    juce::AudioProcessorValueTreeState apvts;
    vtune::Engine& getEngine() { return engine; }
    float getParam (const char* id) const;
    void lockDetectedKey();                 // message thread: writes the key the plugin hears into Key / Scale
    uint16_t heldMidiMask() const { return midiMask.load(); }

private:
    void timerCallback() override;
    vtune::Settings readSettings() const;

    vtune::Engine engine;
    double sr = 44100.0;
    int currentProgram = 0;
    std::array<int, 128> held {};
    std::atomic<uint16_t> midiMask { 0 };
    std::atomic<int> reportedLatency { -1 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetTuneAudioProcessor)
};
