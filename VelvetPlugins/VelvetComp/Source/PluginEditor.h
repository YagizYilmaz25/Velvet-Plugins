#pragma once

#include "PluginProcessor.h"
#include "UI.h"

class VelvetCompAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VelvetCompAudioProcessorEditor (VelvetCompAudioProcessor&);
    ~VelvetCompAudioProcessorEditor() override;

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

    VelvetCompAudioProcessor& processorRef;
    velvet::ui::CompDisplay display;
    velvet::ui::SegmentedControl modeControl;
    velvet::ui::PresetBar presetBar;
    velvet::ui::PillToggle autoRelButton, autoGainButton, allButton;
    std::unique_ptr<APVTS::ButtonAttachment> autoRelAtt, autoGainAtt, allAtt;
    std::vector<std::unique_ptr<Knob>> knobs;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetCompAudioProcessorEditor)
};
