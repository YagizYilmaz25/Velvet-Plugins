#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include "Engine808.h"

class Velvet808AudioProcessor : public juce::AudioProcessor
{
public:
    Velvet808AudioProcessor();
    ~Velvet808AudioProcessor() override = default;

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
    int getCurrentProgram() override { return currentPreset.load(); }
    void setCurrentProgram (int index) override { applyPreset (index); }
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void applyPreset (int index);
    static juce::StringArray presetNames();

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static const juce::StringArray glideModeNames, driveTypeNames;

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;   // on-screen keyboard

    float get (const char* id) const;

    // Read by the UI
    std::atomic<float> uiPitch { 36.0f }, uiHz { 0.0f }, uiEnv { 0.0f }, uiOut { 0.0f };
    std::atomic<int> uiNote { -1 };
    static constexpr int kScopeSize = 4096;
    void copyScope (float* dest, int n) const;

    static constexpr float kOscAmp = 0.5f;   // sine peak before drive (-6 dBFS)

private:
    v808::Params readParams() const;
    void handleMidi (const juce::MidiMessage& m);

    v808::Voice voice;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
    juce::AudioBuffer<float> work;            // ch0: sine + click (to distort), ch1: clean sine (sub)
    juce::AudioBuffer<float> clickBuf;
    v808::DcBlocker dc;
    v808::SvfLowpass tone;
    float toneHz = 20000.0f;
    juce::SmoothedValue<float> outGain, subAmt;

    // drive state (oversampled domain)
    v808::DriveType activeType = v808::DriveType::Soft, prevType = v808::DriveType::Soft;
    float gainNow = 1.0f, makeupNow = 1.0f, mixNow = 0.0f;
    float prevGain = 1.0f, prevMakeup = 1.0f, prevMix = 0.0f;
    float lastDrive = -1.0f;
    int lastTypeIdx = -1;

    std::map<juce::String, std::atomic<float>*> raw;
    std::atomic<int> currentPreset { 0 };
    bool prepared = false;

    std::array<float, kScopeSize> scope {};
    std::atomic<int> scopeWrite { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Velvet808AudioProcessor)
};
