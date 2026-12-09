#pragma once

#include "PluginProcessor.h"
#include "Common.h"
#include "DelayViews.h"

class VelvetDelayAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VelvetDelayAudioProcessorEditor (VelvetDelayAudioProcessor&);
    ~VelvetDelayAudioProcessorEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    using K = velvet::LabeledKnob;

    velvet::ui::VelvetLookAndFeel lnf;
    VelvetDelayAudioProcessor& proc;
    velvet::ui::SegmentedControl modeControl, stereoControl, syncControl, linkControl;
    velvet::PresetBar<VelvetDelayAudioProcessor> presetBar;
    dlv::EchoView echoView;
    dlv::FreezeButton freezeButton;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> freezeAttachment;

    K divL, divR, msL, msR, feedback, lowCut, highCut, drive, mod, diffusion, duck, duckRel, width, mix, output;
    std::vector<std::pair<juce::String, juce::Rectangle<int>>> groups;
    int shownSync = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetDelayAudioProcessorEditor)
};
