#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include "Engine808.h"

// Velvet Magma (formerly Velvet 808): the bundle, plugin code and parameter IDs stay those of Velvet 808.
class Velvet808AudioProcessor : public juce::AudioProcessor
{
public:
    Velvet808AudioProcessor();
    ~Velvet808AudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void reset() override;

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
    static juce::String presetCategory (int index);

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static const juce::StringArray glideModeNames, driveTypeNames, waveNames, glideCurveNames,
                                   glideTimingNames, driveModeNames, lowCutNames;

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;   // on-screen keyboard

    float get (const char* id) const;

    // Read by the UI
    std::atomic<float> uiPitch { 36.0f }, uiHz { 0.0f }, uiEnv { 0.0f }, uiOut { 0.0f }, uiGr { 0.0f };
    std::atomic<int> uiNote { -1 };
    static constexpr int kScopeSize = 4096;
    void copyScope (float* dest, int n) const;

    static constexpr float kOscAmp = v808::Engine::kOscAmp;   // sine peak before drive (-6 dBFS)
    float editorScale = 0.0f;                                   // last editor size (UI only)

private:
    v808::Params readParams() const;
    v808::FxParams readFxParams() const;
    void handleMidi (const juce::MidiMessage& m);
    void renderRange (juce::AudioBuffer<float>& buffer, int numOut, int start, int len);

    v808::Engine engine;
    static constexpr int kScratch = 256;
    std::array<float, kScratch> scratchL {}, scratchR {};

    std::map<juce::String, std::atomic<float>*> raw;
    std::atomic<int> currentPreset { 0 };
    bool prepared = false;

    std::array<float, kScopeSize> scope {};
    std::atomic<int> scopeWrite { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Velvet808AudioProcessor)
};
