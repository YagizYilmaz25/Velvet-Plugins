#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "SepiaDsp.h"

class VelvetLofiAudioProcessor : public juce::AudioProcessor
{
public:
    VelvetLofiAudioProcessor();
    ~VelvetLofiAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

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

    void applyPreset (int index);
    static juce::StringArray presetNames();
    // section header shown above a preset in the preset menu (empty = none)
    static juce::String presetSection (int index);

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static const juce::StringArray crushModeNames, tapeTypeNames, rpmNames, humNames, spaceTypeNames, slopeNames;

    juce::AudioProcessorValueTreeState apvts;

    float get (const char* id) const;
    vlofi::Params currentParams() const;

    // Read by the UI
    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f }, wowCents { 0.0f };
    std::atomic<int> crackleEvents { 0 };
    std::atomic<bool> transportStopped { false };
    vlofi::Engine::Scope scope;

    float editorScale = 1.0f;   // remembered window size (not a parameter)

private:
    enum P
    {
        pTapeOn, pSaturation, pWow, pFlutter, pAge, pVinylOn, pCrackle, pHiss, pRumble, pFollow,
        pCrushOn, pCrushMode, pBits, pRate, pLowCut, pHighCut, pWidth, pMix, pOutput,
        pTapeType, pWowRate, pFlutterRate, pDropouts, pAzimuth, pRpm, pWear, pWarp, pCrackleSize,
        pHum, pHumFreq, pDuck, pNoiseStop, pJitter, pSpaceOn, pSpaceType, pSpaceDecay, pSpaceTone,
        pSpaceMix, pMagnitude, pInput, pTilt, pCutSlope, pFlux, pCount
    };
    static const char* const paramIds[pCount];

    vlofi::Engine engine;
    std::array<std::atomic<float>*, pCount> rawParams {};
    std::atomic<int> currentPreset { 0 };
    bool prepared = false, seenPlaying = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetLofiAudioProcessor)
};
