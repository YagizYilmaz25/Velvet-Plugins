#pragma once

#include "PluginProcessor.h"
#include "UI.h"

class VelvetReverbAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VelvetReverbAudioProcessorEditor (VelvetReverbAudioProcessor&);
    ~VelvetReverbAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    using APVTS = juce::AudioProcessorValueTreeState;

    struct Knob
    {
        velvet::ui::AnimatedKnob slider;
        juce::Label label;
        std::unique_ptr<APVTS::SliderAttachment> attachment;
    };

    // Look and feel first: it must outlive every child component.
    velvet::ui::VelvetLookAndFeel lnf;

    VelvetReverbAudioProcessor& processorRef;
    velvet::ui::SpaceDisplay display;
    velvet::ui::SegmentedControl modeControl, colorControl, syncControl;
    velvet::ui::PresetBar presetBar;
    velvet::ui::FreezeButton freezeButton;
    std::unique_ptr<APVTS::ButtonAttachment> freezeAttachment;
    std::vector<std::unique_ptr<Knob>> knobs;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetReverbAudioProcessorEditor)
};
