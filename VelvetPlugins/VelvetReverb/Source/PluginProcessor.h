#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "KubbeEngine.h"

// Velvet Kubbe (formerly Velvet Reverb). Class names, parameter IDs and the state tag stay as in 1.x
// so that old projects open with the same sound.
class VelvetReverbAudioProcessor : public juce::AudioProcessor
{
public:
    VelvetReverbAudioProcessor();
    ~VelvetReverbAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset.load(); }
    void setCurrentProgram (int index) override { applyPreset (index); }
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    // Factory presets (index = program number; 1.x presets keep their index)
    void applyPreset (int index);
    static juce::StringArray presetNames();
    static juce::String presetCategory (int index);

    // User presets: XML files in Documents/Velvet Kubbe/Presets
    static juce::File userPresetFolder();
    bool saveUserPreset (const juce::File& file);
    bool loadUserPreset (const juce::File& file);
    juce::String currentPresetName() const { return userPresetName.isNotEmpty() ? userPresetName : juce::String(); }

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static const juce::StringArray modeNames;
    static const juce::StringArray colorNames;
    static const juce::StringArray syncNames;
    static const juce::StringArray modStyleNames;
    static const juce::StringArray shimPitchNames;

    juce::AudioProcessorValueTreeState apvts;

    float get (const char* id) const;
    float getDefault (const char* id) const;

    // Peak level of the wet signal, read by the UI for its animations
    std::atomic<float> wetLevel { 0.0f };
    std::atomic<float> hostBpm { 120.0f };
    float editorScale = 0.0f;        // remembered editor size (0 = pick from the screen)
    juce::String userPresetName;     // shown in the preset bar after loading a user preset

private:
    kubbe::Params readParams() const;
    void render (juce::AudioBuffer<float>&, bool bypassed);

    kubbe::Engine engine;
    juce::AudioBuffer<float> wetBuffer;
    juce::SmoothedValue<float> mixSmoothed, bypassSmoothed;

    std::map<juce::String, std::atomic<float>*> raw;
    std::atomic<int> currentPreset { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetReverbAudioProcessor)
};
