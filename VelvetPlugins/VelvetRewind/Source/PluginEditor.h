#pragma once

#include "PluginProcessor.h"
#include "UI.h"

class VelvetRewindAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VelvetRewindAudioProcessorEditor (VelvetRewindAudioProcessor&);
    ~VelvetRewindAudioProcessorEditor() override;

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

    // Look and feel first: it must outlive every child component.
    velvet::ui::VelvetLookAndFeel lnf;

    VelvetRewindAudioProcessor& processorRef;
    velvet::ui::SwellDisplay display;
    velvet::ui::SegmentedControl modeControl, spaceControl, colorControl, syncControl;
    velvet::ui::PresetBar presetBar;
    std::vector<std::unique_ptr<Knob>> knobs;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetRewindAudioProcessorEditor)
};
