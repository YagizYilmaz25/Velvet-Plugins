#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "BypassDelay.h"
#include <juce_dsp/juce_dsp.h>
#include "CompDsp.h"

class VelvetCompAudioProcessor : public juce::AudioProcessor
{
public:
    VelvetCompAudioProcessor();
    ~VelvetCompAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    // host bypass keeps the latency, so the track stays in time with the others
    void processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override
    {
        const int mainCh = getMainBusNumOutputChannels();
        bypassDelay.process (buffer, mainCh, getLatencySamples());
        for (int c = mainCh; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, buffer.getNumSamples());
    }
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset.load(); }
    void setCurrentProgram (int index) override { applyPreset (index); }
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void applyPreset (int index);
    static juce::StringArray presetNames();
    static juce::String presetGroup (int index);

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static const juce::StringArray modeNames, hqNames, channelNames;

    juce::UndoManager undo;   // before apvts (it is constructed with it)
    juce::AudioProcessorValueTreeState apvts;

    float get (const char* id) const;
    vcomp::Settings currentSettings() const;
    bool sidechainConnected() const { return scConnected.load(); }

    // Read by the UI
    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f }, grDb { 0.0f };
    std::atomic<bool> scConnected { false };
    float editorScale = 0.0f;   // 0 = choose on first open; saved with the state

private:
    void startFadeIfNeeded (const vcomp::Settings&);
    void updateLatency (const vcomp::Settings&);

    vcomp::Engine engines[2];
    int active = 0;
    int fadeLeft = 0, fadeLen = 1;
    int activeMode = -1;
    bool activeAll = false;
    float activeLook = -1.0f;
    int activeHq = -1;

    juce::AudioBuffer<float> work, dry, alt, altDry, sc;
    juce::SmoothedValue<float> mixS, outS, makeS;
    double sr = 44100.0;
    int maxBlock = 512;

    // oversampling for HQ (2x / 4x, linear-phase FIR halfbands), main path and side-chain
    std::unique_ptr<juce::dsp::Oversampling<float>> os[2], osSc[2];
    int lastLatency = -1;

    std::map<juce::String, std::atomic<float>*> raw;
    std::atomic<int> currentPreset { 0 };
    bool prepared = false;

    BypassDelay bypassDelay;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetCompAudioProcessor)
};
