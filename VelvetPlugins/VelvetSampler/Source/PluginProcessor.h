#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "SamplerEngine.h"

class VelvetSamplerAudioProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    VelvetSamplerAudioProcessor();
    ~VelvetSamplerAudioProcessor() override { stopTimer(); }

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
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static const juce::StringArray modeNames, loopNames, voiceNames, filterNames, lfoShapeNames, lfoDestNames, sliceNames;

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;
    smp::Engine& getEngine() { return engine; }
    float getParam (const char* id) const;
    void setParam (const char* id, float plainValue);

    // ---- sample management (message thread) ----
    bool loadFile (const juce::File& f, juce::String* error = nullptr);
    smp::SampleData::Ptr getSample() const { return currentSample; }
    juce::String getLastError() const { return lastError; }
    void detectRoot();
    void refreshSlices();
    bool isSupportedFile (const juce::String& path) const;
    int getSampleVersion() const { return sampleVersion.load(); }

private:
    void timerCallback() override;     // releases old samples, keeps slices in sync with params
    smp::Params readParams() const;

    smp::Engine engine;
    juce::AudioFormatManager formats;
    smp::SampleData::Ptr currentSample;
    std::vector<smp::SampleData::Ptr> retired;
    juce::SpinLock swapLock;
    smp::SampleData::Ptr pendingForAudio;
    std::atomic<bool> hasPending { false };
    std::atomic<int> sampleVersion { 0 };
    juce::String lastError;
    float lastSens = -1, lastStart = -1, lastEnd = -1; int lastSlices = -1, lastSampleVersion = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetSamplerAudioProcessor)
};
