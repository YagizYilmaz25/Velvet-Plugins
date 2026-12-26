#pragma once

#include "PluginProcessor.h"
#include "Common.h"
#include "DriveViews.h"

class VelvetDriveAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VelvetDriveAudioProcessorEditor (VelvetDriveAudioProcessor&);
    ~VelvetDriveAudioProcessorEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    using K = velvet::LabeledKnob;
    using APVTS = juce::AudioProcessorValueTreeState;

    velvet::ui::VelvetLookAndFeel lnf;
    VelvetDriveAudioProcessor& proc;
    velvet::PresetBar<VelvetDriveAudioProcessor> presetBar;
    dvv::AmpDisplay display;
    velvet::ui::SegmentedControl qualityControl, pedalControl, ampControl, cabControl, micControl, mic2Control;
    K pDrive, pTone, pLevel, pBias, gain, bass, mid, treble, presence, master, sag, depth, input, tight, gate, gateRel, micPos, micDist, mic2Blend, lowCut, highCut, mix, out;
    dvv::PowerToggle ampPower, gatePower, cabPower;
    juce::TextButton brightButton { "BRIGHT" }, loadIrButton { "LOAD IR" };
    std::unique_ptr<APVTS::ButtonAttachment> ampAtt, gateAtt, cabAtt, brightAtt;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<int> gPedal, gAmp, gInput, gCab, gOut, qualityLabel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetDriveAudioProcessorEditor)
};
