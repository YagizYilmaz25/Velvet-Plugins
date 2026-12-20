#pragma once

#include "PluginProcessor.h"
#include "UI.h"

class VelvetLimitAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit VelvetLimitAudioProcessorEditor (VelvetLimitAudioProcessor&);
    ~VelvetLimitAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using APVTS = juce::AudioProcessorValueTreeState;

    struct Knob
    {
        velvet::ui::AnimatedKnob slider;
        juce::Label label;
        std::unique_ptr<APVTS::SliderAttachment> attachment;
    };

    // Look and feel first: it must outlive every child component.
    velvet::ui::VelvetLookAndFeel lnf;

    VelvetLimitAudioProcessor& processorRef;
    velvet::ui::HistoryDisplay history;
    velvet::ui::LoudnessPanel loudness;
    velvet::ui::SegmentedControl styleControl;
    velvet::ui::PresetBar presetBar;
    velvet::ui::ToggleChip autoRelChip, truePeakChip, matchChip, deltaChip;
    std::vector<std::unique_ptr<Knob>> knobs;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetLimitAudioProcessorEditor)
};
