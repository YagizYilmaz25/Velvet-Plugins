#pragma once

#include <string>
#include <string_view>
#include <unordered_map>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "DriveEngine.h"
#include "ExtraPedals.h"
#include "CabDesigner.h"
#include "AcousticAmp.h"
#include "DelayEngine.h"
#include "ChorusEngine.h"
#include "BassPick.h"
#include "ReverbEngine.h"
#include "NamSlot.h"
#include "CaptureLibrary.h"
#include "Tuner.h"
#include "UserSetups.h"

class VelvetAmpAudioProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    VelvetAmpAudioProcessor();
    ~VelvetAmpAudioProcessor() override { stopTimer(); }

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
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- the user's own setups (Documents/Velvet Amp/Setups), same in the standalone app and in a DAW ----
    void selectFactoryPreset (int i);                   // from the preset bar: always applies, even if already selected
    bool saveUserSetup (const juce::String& name);
    bool loadUserSetup (const juce::File& file);         // .vasetup, or a file saved with the standalone app's "Save current state..."
    bool importStandaloneSetup();
    int importOldSetups (bool force) { return va::UserSetups::importOldSetups (apvts.state.getType(), force); }                        // the standalone app's last session
    static bool hasStandaloneSetup();
    juce::String getUserSetupName() const { return userSetupName; }

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static const juce::StringArray pickupNames;
    static const juce::StringArray pedalNames, ampNames, cabNames, micNames, delayModes, reverbModes, qualityNames, inputNames, chorusModes, bassVoices, bassMidFreqs, vibeModes, wahModes, rotarySpeeds;
    static constexpr int kBassPick = 4, kCapture = 5, kUserCab = 6;
    // added later, so they sit after the older choices (saved setups keep their indices)
    static constexpr int kTweed = 6, kTweedCab = 7;
    static constexpr int kCustom100 = 7, kBlueLead = 8, kGermanLead = 9, kHiPowerCab = 8;   // added in 1.5.0
    static constexpr int kIronDual = 10, kRedThrash = 11, kSteelModern = 12, kOversizeCab = 9; // added in 2.0.0
    static constexpr int kAcClear = 13, kAcWood = 14, kAcTube = 15, kAcCab1x8 = 10, kAcCab2x8 = 11; // added in 2.1.0
    static bool isAcoustic (int amp) { return amp >= kAcClear && amp <= kAcTube; }
    static bool isAcousticCab (int cab) { return cab == kAcCab1x8 || cab == kAcCab2x8; }
    static bool isBassCab (int cab) { return cab == 4 || cab == 5; }

    juce::AudioProcessorValueTreeState apvts;
    float getParam (const char* id) const;
    void setParam (const char* id, float plainValue);

    // ---- captures ----
    va::CaptureLibrary& library() { return lib; }
    void loadAmpCapture (const juce::String& id);     // also switches the amp to "Capture"
    void loadPedalCapture (const juce::String& id);   // also switches the pedal to "Capture"
    va::NamSlot& ampSlot() { return ampNam; }
    va::NamSlot& pedalSlot() { return pedalNam; }
    // Captures this project asks for that are not on this computer (the optional pack is not installed, or a
    // file was moved). The ids stay in the project, so installing the pack later brings the sound back.
    juce::String missingAmpCapture() const { return missingAmp; }
    juce::String missingPedalCapture() const { return missingPedal; }
    bool captureIsMissing() const;                    // one of them is in use right now
    void rescanCaptures();                            // looks again, and loads what was missing
    void loadUserIR (const juce::File& f);
    juce::String getUserIRName() const { return userIR.existsAsFile() ? userIR.getFileNameWithoutExtension() : juce::String(); }
    bool cabIsBypassedByCapture() const;

    // ---- UI feedback ----
    va::Tuner tuner;
    std::array<std::atomic<float>, dv::kScope> uiScopeIn {}, uiScopeOut {};
    std::atomic<float> uiInPeak { 0 }, uiOutPeak { 0 }, uiGate { 1 }, uiHeat { 0 }, uiCpu { 0 };
    std::atomic<int> uiScopePos { 0 };   // oldest sample of the scope ring

private:
    void timerCallback() override;    // cab IR rebuilds + latency updates (message thread)
    void updateCab (bool force);
    void updateBody (bool force);
    void updateLatency();
    void applySwitch();
    int appliedAmp = -1, appliedPedal = -1;
    float switchGain = 1.0f; bool switching = false;
    int lastAmpSeen = -1;

    va::CaptureLibrary lib;
    va::NamSlot ampNam, pedalNam;
    juce::String missingAmp, missingPedal;             // message thread
    void restoreCaptures (const juce::String& ampId, const juce::String& pedalId);
    std::array<dv::Engine, 3> drivePedal, driveAmp;   // Velvet drive pedal and Velvet amp, each at 4x / 8x / 16x
    int activeQuality = 1;
    juce::dsp::Convolution cab;
    juce::dsp::Convolution body;                      // pickup / body correction (2.1.0), before the pedals
    ac::Amp acAmp;
    juce::String lastBodyKey;
    std::atomic<int> bodyLoaded { -1 };               // pickup type whose IR has been handed to the convolution
    float bodyMix = 0.0f; bool bodyActive = false;
    juce::AudioBuffer<float> bodyWet;
    dl::Engine delay;
    ch::Engine chorus;
    bp::Engine bassAmp;
    xp::Compressor comp;
    xp::GermaniumOD germ;
    xp::Vibe vibe;
    xp::Tremolo trem;
    xp::Wah wah;
    xp::Rotary rotary;
    std::array<dv::SVF, 7> geq;
    vrev::ReverbEngine reverb;
    dv::SVF eqBass, eqMid, eqTreble, eqPresence, tightHp, lowCut1, lowCut2, highCut;
    juce::AudioBuffer<float> mono, stereo, wet;
    std::vector<float> gateGains, cleanCopy;
    float gateEnv = 0.0f, gateGain = 0.0f; bool gateOpen = false; int gateHold = 0;
    double sr = 48000.0; int maxBlock = 512; bool prepared = false;
    juce::String lastCabKey;
    juce::File userIR;
    std::atomic<bool> cabReady { false };
    std::unique_ptr<juce::XmlElement> createStateXml();
    void applyStateXml (const juce::XmlElement&);
    juce::String userSetupName;   // name of the loaded user setup (empty: a factory preset)
    int currentPreset = 0, lastLatency = -1;
    float smoothedOut = 1.0f, smoothedIn = 1.0f, chorusFade = 0.0f;

    std::vector<std::string> paramIds;                                     // owns the strings the cache keys point to
    std::unordered_map<std::string_view, std::atomic<float>*> paramCache;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetAmpAudioProcessor)
};
