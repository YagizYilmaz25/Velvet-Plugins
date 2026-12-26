#pragma once

#include "PluginProcessor.h"
#include "Common.h"
#include "DelayViews.h"

// All controls live in a fixed-size panel (design size kWidth x kHeight); the editor scales it.
class CanyonPanel : public juce::Component, private juce::Timer
{
public:
    static constexpr int kWidth = 1180, kHeight = 790;
    explicit CanyonPanel (VelvetDelayAudioProcessor&);
    ~CanyonPanel() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void tap();
    using K = velvet::LabeledKnob;

    VelvetDelayAudioProcessor& proc;
    velvet::ui::SegmentedControl modeControl, stereoControl, syncControl, linkControl, timeChgControl, filtPosControl;
    velvet::PresetBar<VelvetDelayAudioProcessor> presetBar;
    dlv::EchoView echoView;
    dlv::FreezeButton freezeButton;
    juce::TextButton tapButton { "TAP" }, dryKillButton { "DRY KILL" };
    juce::ComboBox headsBox;
    juce::Label headsLabel, filtPosLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> freezeAttachment, dryKillAttachment;
    std::unique_ptr<juce::ComboBoxParameterAttachment> headsAttachment;

    K divL, divR, msL, msR, ratio, feel, groove, glide,
      feedback, lowCut, highCut, diffusion,
      drive, mod, modRate, noise,
      duck, duckAtt, duckRel,
      width, mix, output;
    std::vector<std::pair<juce::String, juce::Rectangle<int>>> groups;
    int shownSync = -1;
    std::vector<double> tapTimes;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CanyonPanel)
};

class VelvetDelayAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit VelvetDelayAudioProcessorEditor (VelvetDelayAudioProcessor&);
    ~VelvetDelayAudioProcessorEditor() override;
    void paint (juce::Graphics&) override {}
    void resized() override;

private:
    velvet::ui::VelvetLookAndFeel lnf;
    VelvetDelayAudioProcessor& proc;
    CanyonPanel panel;
    juce::TooltipWindow tooltips { this, 700 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetDelayAudioProcessorEditor)
};
