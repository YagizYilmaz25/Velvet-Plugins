#pragma once

#include "PluginProcessor.h"
#include "UI.h"

// The whole interface at its design size; the editor below scales it.
class LimitPanel : public juce::Component, private juce::Timer
{
public:
    static constexpr int kWidth = 1100, kHeight = 820;

    LimitPanel (VelvetLimitAudioProcessor&, velvet::ui::VelvetLookAndFeel&);
    ~LimitPanel() override;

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

    velvet::ui::VelvetLookAndFeel& lnf;
    VelvetLimitAudioProcessor& processorRef;
    velvet::ui::HistoryDisplay history;
    velvet::ui::LoudnessPanel loudness;
    velvet::ui::SegmentedControl styleControl, ditherControl, shapeControl;
    velvet::ui::PresetBar presetBar;
    velvet::ui::ToggleChip autoRelChip, truePeakChip, dcChip, matchChip, deltaChip;
    std::vector<std::unique_ptr<Knob>> knobs;
    juce::TextButton undoButton { "UNDO" }, redoButton { "REDO" };
    juce::Rectangle<int> knobPanel, exportPanel;
};

class VelvetLimitAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit VelvetLimitAudioProcessorEditor (VelvetLimitAudioProcessor&);
    ~VelvetLimitAudioProcessorEditor() override;

    void resized() override;

private:
    // Look and feel first: it must outlive every child component.
    velvet::ui::VelvetLookAndFeel lnf;
    VelvetLimitAudioProcessor& processorRef;
    LimitPanel panel;
    juce::TooltipWindow tooltips { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetLimitAudioProcessorEditor)
};
