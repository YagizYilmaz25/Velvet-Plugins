#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "LayerEngine.h"

class VelvetLayerAudioProcessor : public juce::AudioProcessor
{
public:
    VelvetLayerAudioProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 12.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static const juce::StringArray intervalNames, bloomModeNames, spaceNames, panNames, capBarNames, capSrcNames;
    static const juce::StringArray moduleNames;   // Harmony, Bloom, Space, Texture, Motion

    juce::AudioProcessorValueTreeState apvts;
    ly::Engine& getEngine() { return engine; }
    float getParam (const char* id) const;

    // ---- roll / locks / undo (message thread) ----
    void roll();
    bool undo();
    bool canUndo() const { return ! undoStack.empty(); }
    bool isLocked (int module) const { return locks[(size_t) module]; }
    void setLocked (int module, bool l) { locks[(size_t) module] = l; }
    int getRollCount() const { return rollCount; }

    // ---- capture ----
    juce::File capture();          // writes the last N bars to a WAV and returns it
    double getBpm() const { return bpm.load(); }

private:
    ly::Params readParams() const;
    using Snapshot = std::vector<std::pair<juce::String, float>>;
    Snapshot snapshot() const;
    void setPlain (const juce::String& id, float v);

    ly::Engine engine;
    int currentPreset = 0, rollCount = 0;
    std::array<bool, 5> locks {};
    std::vector<Snapshot> undoStack;
    std::atomic<double> bpm { 120.0 };
    double sampleRate = 48000.0;
    juce::Random random;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetLayerAudioProcessor)
};
