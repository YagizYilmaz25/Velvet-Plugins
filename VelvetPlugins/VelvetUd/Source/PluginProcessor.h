#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "UdEngine.h"
#include "libMTSClient.h"

class VelvetUdAudioProcessor : public juce::AudioProcessor
{
public:
    VelvetUdAudioProcessor();
    ~VelvetUdAudioProcessor() override;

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
    double getTailLengthSeconds() const override { return 3.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==========================================================================
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static juce::StringArray makamNames();
    static const juce::StringArray kararNames;

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;   // on-screen keyboard

    float getParam (const char* id) const;
    float getNoteLevel (int note) const { return noteLevels[(size_t) juce::jlimit (0, 127, note)].load(); }
    float getOutputLevel() const { return outputLevel.load(); }

    // tuning as the UI shows it (makam / custom); MTS-ESP status
    void getTuning (std::array<float, 12>& offsets, std::array<bool, 12>& inScale) const;
    void setCustomCents (int pitchClass, float cents);
    void nudgeCustomCents (int pitchClass, float delta);
    bool isMtsActive() const { return mtsActive.load(); }
    juce::String getMtsScaleName() const;

private:
    ud::UdParams readParams() const;
    void handleMidi (const juce::MidiMessage& m);
    void updateMtsTable();

    ud::UdEngine engine;
    MTSClient* mts = nullptr;
    std::atomic<bool> mtsActive { false };
    std::array<float, 128> mtsCents {};
    int currentPreset = 0;
    std::array<std::atomic<float>, 128> noteLevels {};
    std::atomic<float> outputLevel { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetUdAudioProcessor)
};
