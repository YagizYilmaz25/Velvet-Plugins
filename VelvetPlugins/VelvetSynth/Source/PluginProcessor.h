#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "SynthEngine.h"
#include "Arp.h"
#include "Presets.h"
#include "SpaceFx.h"
#include <string>
#include <unordered_map>

class VelvetSynthAudioProcessor : public juce::AudioProcessor
{
public:
    VelvetSynthAudioProcessor();
    ~VelvetSynthAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }

    int getNumPrograms() override { return vsynth::factoryPresetCount(); }
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==========================================================================
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;   // on-screen keyboard

    float getParam (const char* id) const;

    // preset handling (factory + user files)
    void applyPresetValues (const vsynth::PresetValues& values);
    void resetToDefaults();
    juce::String getPresetName() const;
    void setPresetName (const juce::String& n);
    bool saveUserPreset (const juce::File& file, const juce::String& name);
    bool loadUserPreset (const juce::File& file);
    static juce::File userPresetFolder();

    // UI feeds
    float getNoteLevel (int note) const { return noteLevels[(size_t) juce::jlimit (0, 127, note)].load(); }
    float getOutputLevel() const { return outputLevel.load(); }
    float getLfoValue() const { return lfoValue.load(); }
    float getFilterEnvValue() const { return fenvValue.load(); }
    float getAmpEnvValue() const { return aenvValue.load(); }
    float getModEnvValue() const { return menvValue.load(); }
    float getLfo2Value() const { return lfo2Value.load(); }
    int   getActiveVoices() const { return activeVoices.load(); }
    // copies the most recent 'n' output samples (mono) into dest
    void  copyScope (float* dest, int n) const;
    static constexpr int kScopeSize = 4096;

    float editorScale = 0.0f;   // remembered editor size (0 = choose from the screen)
    int   editorPage = 0;       // 0 = main page, 1 = MOD & UNISON page (remembered with the project)

    // display names: old stored preset names (1.x) -> current names
    static juce::String currentPresetName (const juce::String& storedName);

    // read-only view of the voice engine (developer tests)
    const vsynth::Engine& getEngine() const { return engine; }

private:
    vsynth::Params readParams (double bpm) const;
    vsynth::SpaceParams readSpace() const;
    vsynth::Arpeggiator::Settings readArp() const;
    void handleMidi (const juce::MidiMessage& m);
    void setupOversampling (double sampleRate, int blockSize);
    void applyQuality (bool hq);
    void updateLatency();

    vsynth::Engine engine;
    vsynth::Arpeggiator arp;
    vsynth::SpaceFx space;
    // normal quality runs the voices at 176-192 kHz, HQ at twice that; both are prepared so the switch never allocates
    std::unique_ptr<juce::dsp::Oversampling<float>> osNormal, osHQ;
    juce::dsp::Oversampling<float>* oversampler = nullptr;
    int osFactor = 1, osFactorNormal = 1, osFactorHQ = 2;
    bool hqActive = false, hqPending = false;
    juce::AudioBuffer<float> directBuffer;     // used when no oversampling is needed (host at 176.4 kHz and above)

    std::unordered_map<std::string, std::atomic<float>*> paramCache;
    int currentProgram = 0;
    juce::String presetName;
    mutable juce::CriticalSection presetLock;

    std::array<std::atomic<float>, 128> noteLevels {};
    std::atomic<float> outputLevel { 0.0f }, lfoValue { 0.0f }, fenvValue { 0.0f }, aenvValue { 0.0f }, menvValue { 0.0f }, lfo2Value { 0.0f };
    std::atomic<int> activeVoices { 0 };
    int uiCountdown = 0;
    std::array<float, kScopeSize> scope {};
    std::atomic<int> scopeWrite { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetSynthAudioProcessor)
};
