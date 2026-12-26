#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <mutex>
#include "VoxAnalysis.h"
#include "../../VelvetTune/Source/TuneEngine.h"

class VelvetVoxAudioProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    VelvetVoxAudioProcessor();
    ~VelvetVoxAudioProcessor() override;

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
    double getTailLengthSeconds() const override { return 6.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static const juce::StringArray styleNames, verbNames, delayNames, compStyleNames, satTypeNames, dsModeNames;
    static juce::StringArray artistNames();

    juce::AudioProcessorValueTreeState apvts;
    vox::Chain& getChain() { return chain; }
    vtune::Engine& getTune() { return tune; }
    static juce::StringArray tuneKeyNames();
    float getParam (const char* id) const;

    // ---- learn ----
    enum class LearnState { idle = 0, listening, analysing };
    void toggleLearn();                         // message thread
    LearnState getLearnState() const { return (LearnState) learnState.load(); }
    float getLearnProgress() const;             // 0..1 of the singing time we want
    float getLearnSeconds() const;
    static constexpr float kLearnTarget = 8.0f; // seconds of singing to collect
    bool hasProfile() const { return profile.learned; }
    const vox::Profile& getProfile() const { return profile; }   // message thread
    juce::StringArray getNotes() const { return notes; }        // message thread
    juce::String getStatus() const { return status; }           // message thread
    int getProfileVersion() const { return profileVersion; }

private:
    void timerCallback() override;
    vox::Settings readSettings() const;
    void applyToParameters (const vox::BuildResult& br, bool includeSwitches);
    void requestRebuild();
    void setParamGesture (const char* id, float plain);
    void finishCapture (bool userStopped);

    struct Worker : juce::Thread
    {
        explicit Worker (VelvetVoxAudioProcessor& o) : juce::Thread ("Velvet Vox analysis"), owner (o) {}
        void run() override;
        VelvetVoxAudioProcessor& owner;
    };

    vox::Chain chain;
    vtune::Engine tune;
    std::atomic<int> tuneWanted { 0 };      // message thread -> audio thread (with the latency change)
    int tuneRunning = 0;                    // audio thread
    int baseLatency = 0;
    void updateTuneLatency();
    double sr = 44100.0;
    int maxBlock = 4096;

    // capture (audio thread writes, worker reads once learnState == analysing)
    std::vector<float> capture;
    std::atomic<int> capturePos { 0 }, captureActive { 0 };
    std::atomic<int> learnState { 0 };

    // jobs for the worker
    std::atomic<int> jobLearn { 0 }, jobRebuild { 0 };
    Worker worker { *this };
    std::mutex resultLock;
    bool resultReady = false, resultIsLearn = false;
    vox::Profile resultProfile;
    vox::BuildResult resultBuild;
    std::vector<float> resultClip;
    juce::String resultMessage;

    // learned state (message thread)
    vox::Profile profile;
    std::vector<float> clip;                    // the learned audio, kept to re-fit on style changes
    std::mutex clipLock;
    juce::StringArray notes;
    juce::String status;
    int profileVersion = 0;
    std::atomic<int> appliedStyle { -1 };
    std::atomic<float> appliedIntensity { -1.0f };
    std::atomic<int> appliedArtist { 0 };
    vox::Profile rebuildProfile, pendingProfile;
    juce::String pendingNotes;
    bool pendingProfileLoad = false;               // copy for the worker (guarded by resultLock)
    int rebuildStyle = 0, rebuildArtist = 0; float rebuildIntensity = 1.0f; bool rebuildSwitches = false;
    std::atomic<double> lastBpm { 120.0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetVoxAudioProcessor)
};
