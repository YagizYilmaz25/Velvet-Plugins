#pragma once

#include "PluginProcessor.h"
#include "UI.h"

// The whole interface at its design size; the editor below scales it.
class CompPanel : public juce::Component, private juce::Timer
{
public:
    static constexpr int kWidth = 1100, kHeight = 780;

    CompPanel (VelvetCompAudioProcessor&, velvet::ui::VelvetLookAndFeel&);
    ~CompPanel() override;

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
    VelvetCompAudioProcessor& processorRef;
    velvet::ui::CompDisplay display;
    velvet::ui::SegmentedControl modeControl, hqControl, chanControl;
    velvet::ui::PresetBar presetBar;
    velvet::ui::PillToggle autoRelButton, autoGainButton, allButton, listenButton, extScButton;
    std::unique_ptr<APVTS::ButtonAttachment> autoRelAtt, autoGainAtt, allAtt, listenAtt, extScAtt;
    std::vector<std::unique_ptr<Knob>> knobs;
    juce::TextButton undoButton { "UNDO" }, redoButton { "REDO" };
};

class VelvetCompAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit VelvetCompAudioProcessorEditor (VelvetCompAudioProcessor&);
    ~VelvetCompAudioProcessorEditor() override;

    void resized() override;

private:
    // Look and feel first: it must outlive every child component.
    velvet::ui::VelvetLookAndFeel lnf;
    VelvetCompAudioProcessor& processorRef;
    CompPanel panel;
    juce::TooltipWindow tooltips { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetCompAudioProcessorEditor)
};
