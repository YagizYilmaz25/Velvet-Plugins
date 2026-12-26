#pragma once

#include <string>
#include <string_view>
#include <unordered_map>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "DriveEngine.h"
#include "CabDesigner.h"

class VelvetDriveAudioProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    VelvetDriveAudioProcessor();
    ~VelvetDriveAudioProcessor() override { stopTimer(); }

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
    double getTailLengthSeconds() const override { return 0.1; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int) override;
    void selectFactoryPreset (int i);   // from the preset bar: always applies, even if already selected
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static const juce::StringArray pedalNames, ampNames, cabChoiceNames, micChoiceNames, qualityNames;

    juce::AudioProcessorValueTreeState apvts;
    float getParam (const char* id) const;
    dv::Engine& getEngine() { return engines[(size_t) activeQuality]; }

    // user impulse response (cab = "User IR")
    void loadUserIR (const juce::File& f);
    juce::String getUserIRName() const { return userIR.existsAsFile() ? userIR.getFileNameWithoutExtension() : juce::String(); }

private:
    void timerCallback() override;   // rebuilds the cab IR on the message thread when cab settings change
    dv::Params readParams() const;
    void updateCab (bool force);

    std::array<dv::Engine, 3> engines;   // 4x, 8x, 16x
    std::array<dv::SVF, 6> post;         // per channel: low cut (2 x 12 dB) + high cut
    int appliedAmp = -1, appliedPedal = -1;
    bool switching = false; float switchGain = 1.0f;
    std::atomic<bool> latencyDirty { false };
    int activeQuality = 1;
    juce::dsp::Convolution cab;
    double sr = 48000.0;
    int maxBlock = 512;
    bool prepared = false;
    juce::String lastCabKey;
    juce::File userIR;
    std::atomic<bool> cabReady { false };
    int currentPreset = 0;

    std::vector<std::string> paramIds;                                     // owns the strings the cache keys point to
    std::unordered_map<std::string_view, std::atomic<float>*> paramCache;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetDriveAudioProcessor)
};
