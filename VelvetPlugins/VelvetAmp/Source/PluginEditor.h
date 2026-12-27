#pragma once

#include "PluginProcessor.h"
#include "Common.h"
#include "AmpViews.h"
#include "SetupBar.h"

class VelvetAmpAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VelvetAmpAudioProcessorEditor (VelvetAmpAudioProcessor&);
    ~VelvetAmpAudioProcessorEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void showPanel (int i);

private:
    void timerCallback() override;
    using K = velvet::LabeledKnob;
    using APVTS = juce::AudioProcessorValueTreeState;
    using Seg = velvet::ui::SegmentedControl;

    velvet::ui::VelvetLookAndFeel lnf;
    VelvetAmpAudioProcessor& proc;
    vav::SetupBar presetBar;
    vav::SetupNameDialog setupDialog;
    vav::Browser browser;
    vav::AmpFace face;
    vav::ChainStrip chain;
    vav::TunerView tunerView;
    Seg inputSeg, pickupSeg, qualitySeg, ampSeg, cabSeg, micSeg, mic2Seg, bassVoiceSeg, bassMidSeg;
    bool bassShown = false, acousticShown = false;
    K input, tight, gate, gateRel, gain, bass, mid, treble, presence, master, sag, depth, micPos, micDist, mic2Blend, lowCut, highCut, out, bassBlend, bodyAmt;
    vav::PowerToggle gatePower, cabPower;
    vav::Stompbox drivePedal, eqPedal, chorusPedal, delayPedal, reverbPedal, compPedal, germPedal, vibePedal, tremPedal, wahPedal, rotaryPedal;
    void paintCables (juce::Graphics&, std::initializer_list<juce::Component*> pedals);
    juce::TextButton brightButton { "BRIGHT" }, cabAutoButton { "AUTO BYPASS" }, loadIrButton { "LOAD IR" }, tunerMuteButton { "MUTE WHILE TUNING" };
    std::vector<std::unique_ptr<APVTS::ButtonAttachment>> attachments;
    std::unique_ptr<juce::FileChooser> chooser;
    std::vector<std::vector<juce::Component*>> panels;
    int current = 2;
    juce::Rectangle<int> panelArea, headerArea;
    juce::String panelTitle, panelHint;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetAmpAudioProcessorEditor)
};
