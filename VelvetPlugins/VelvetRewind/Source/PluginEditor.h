#pragma once

#include "PluginProcessor.h"
#include "UI.h"

// The whole interface lives in RewindPanel, drawn at a fixed design size (kWidth x kHeight).
// The editor scales it with a transform, so the window can be resized from 60 % to 200 %
// and everything stays sharp and in proportion.
class RewindPanel : public juce::Component, private juce::Timer
{
public:
    static constexpr int kWidth = 1000, kHeight = 690;

    RewindPanel (VelvetRewindAudioProcessor&, velvet::ui::VelvetLookAndFeel&);
    ~RewindPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    using APVTS = juce::AudioProcessorValueTreeState;

    struct Knob
    {
        velvet::ui::AnimatedKnob slider;
        juce::Label label;
        juce::String id;
        std::unique_ptr<APVTS::SliderAttachment> attachment;
    };

    VelvetRewindAudioProcessor& processorRef;
    velvet::ui::VelvetLookAndFeel& lnf;
    velvet::ui::SwellDisplay display;
    velvet::ui::SegmentedControl modeControl, colorControl, syncControl;
    juce::ComboBox spaceBox;
    std::unique_ptr<APVTS::ComboBoxAttachment> spaceAttachment;
    juce::Label spaceLabel, colorLabel, syncLabel;
    velvet::ui::PresetBar presetBar;
    std::vector<std::unique_ptr<Knob>> knobs;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RewindPanel)
};

class VelvetRewindAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit VelvetRewindAudioProcessorEditor (VelvetRewindAudioProcessor&);
    ~VelvetRewindAudioProcessorEditor() override;

    void paint (juce::Graphics&) override {}
    void resized() override;

private:
    // Look and feel first: it must outlive every child component.
    velvet::ui::VelvetLookAndFeel lnf;
    VelvetRewindAudioProcessor& processorRef;
    RewindPanel panel;
    juce::TooltipWindow tooltips { this, 700 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetRewindAudioProcessorEditor)
};
