#pragma once

#include "PluginProcessor.h"
#include "Common.h"
#include "AmpViews.h"

class VelvetAmpAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VelvetAmpAudioProcessorEditor (VelvetAmpAudioProcessor&);
    ~VelvetAmpAudioProcessorEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void showPanel (int i);
    using K = velvet::LabeledKnob;
    using APVTS = juce::AudioProcessorValueTreeState;
    using Seg = velvet::ui::SegmentedControl;

    velvet::ui::VelvetLookAndFeel lnf;
    VelvetAmpAudioProcessor& proc;
    velvet::PresetBar<VelvetAmpAudioProcessor> presetBar;
    vav::Browser browser;
    vav::AmpFace face;
    vav::ChainStrip chain;
    vav::TunerView tunerView;
    Seg inputSeg, qualitySeg, pedalSeg, ampSeg, cabSeg, micSeg, dlySeg, revSeg;
    K input, tight, gate, gateRel, pDrive, pTone, pLevel, pBias, gain, bass, mid, treble, presence, master, sag,
      micPos, micDist, dlyTime, dlyFb, dlyTone, dlyMix, revDecay, revMix, out;
    vav::PowerToggle gatePower, cabPower, dlyPower, revPower;
    juce::TextButton brightButton { "BRIGHT" }, cabAutoButton { "AUTO BYPASS" }, loadIrButton { "LOAD IR" }, tunerMuteButton { "MUTE WHILE TUNING" };
    std::vector<std::unique_ptr<APVTS::ButtonAttachment>> attachments;
    std::unique_ptr<juce::FileChooser> chooser;
    std::vector<std::vector<juce::Component*>> panels;
    int current = 2;
    juce::Rectangle<int> panelArea, headerArea;
    juce::String panelTitle, panelHint;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetAmpAudioProcessorEditor)
};
