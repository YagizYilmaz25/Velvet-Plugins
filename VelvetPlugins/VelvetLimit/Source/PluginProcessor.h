#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "BypassDelay.h"
#include "LimitDsp.h"

class VelvetLimitAudioProcessor : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    VelvetLimitAudioProcessor();
    ~VelvetLimitAudioProcessor() override;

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

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static const juce::StringArray styleNames, ditherNames, shapeNames;
    static juce::StringArray targetNames();

    juce::UndoManager undo;
    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> editorScale { 0.0f };
    float get (const char* id) const;
    vlim::Settings currentSettings() const;

    //--------------------------------------------------------------------------
    // Read by the UI
    struct Meters
    {
        std::atomic<float> momentary { -100 }, shortTerm { -100 }, integrated { -100 }, range { 0 }, truePeak { -120 };
        std::atomic<float> inIntegrated { -100 }, inShortTerm { -100 };
        std::atomic<float> shortTruePeak { -120 }, psr { 0 }, plr { 0 };
        std::atomic<double> seconds { 0 };
    } meters;

    struct Frame { float inPeak, outPeak, grDb; };
    // one frame about every 1/100 s, read by the history display
    int readFrames (Frame* dest, int maxFrames);
    std::atomic<float> grNowDb { 0.0f }, outPeakHold { 0.0f };

    void resetMeters() { meterResetRequested = true; }

    //--------------------------------------------------------------------------
    // AUTO: listen to the song, then find the GAIN that lands it on the target
    enum class AutoState { idle, listening, analysing, done, failed };
    void autoButtonPressed();
    void cancelAuto();
    AutoState getAutoState() const { return (AutoState) autoState.load(); }
    float autoListenSeconds() const;
    float autoMaxSeconds() const;
    juce::String autoMessage() const;

    double getCurrentSampleRate() const { return currentSr.load(); }

private:
    void handleAsyncUpdate() override;
    void finishListening();
    void runAnalysis();
    void waitForCapture();
    void pushFrame (const Frame& f);

    vlim::Engine engine;
    juce::AudioBuffer<float> work;
    int maxBlock = 512;

    std::map<juce::String, std::atomic<float>*> raw;
    std::atomic<int> currentPreset { 0 };
    std::atomic<double> currentSr { 44100.0 };
    std::atomic<bool> meterResetRequested { false };
    int reportedLatency = -1;
    bool prepared = false;

    // history frames (single producer / single consumer)
    static constexpr int kFifo = 2048;
    juce::AbstractFifo fifo { kFifo };
    std::array<Frame, kFifo> frames {};
    int frameCounter = 0, frameLen = 441;
    float frameIn = 0.0f, frameOut = 0.0f, frameGr = 1.0f;

    // AUTO capture: written by the audio thread only while listening
    std::atomic<int> autoState { (int) AutoState::idle };
    std::vector<float> capL, capR;
    std::atomic<size_t> capCount { 0 };
    size_t capMax = 0;
    double capRate = 44100.0;
    std::atomic<bool> cancelFlag { false }, capturing { false };
    std::unique_ptr<juce::Thread> analyser;
    mutable juce::CriticalSection resultLock;
    vlim::AutoGainResult result;
    float resultTarget = -14.0f, resultCeiling = -1.0f;
    bool ceilingLowered = false;
    juce::String failMessage;
    std::atomic<bool> applyPending { false };

    friend class AnalyserThread;

    BypassDelay bypassDelay;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetLimitAudioProcessor)
};
