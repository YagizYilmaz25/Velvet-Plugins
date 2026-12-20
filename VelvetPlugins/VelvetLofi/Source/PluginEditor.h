#pragma once

#include "PluginProcessor.h"
#include "UI.h"

class VelvetLofiAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VelvetLofiAudioProcessorEditor (VelvetLofiAudioProcessor&);
    ~VelvetLofiAudioProcessorEditor() override;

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
        int panel = 0;
        std::unique_ptr<APVTS::SliderAttachment> attachment;
    };

    struct Panel
    {
        juce::String title;
        juce::Rectangle<int> bounds;
        velvet::ui::PowerToggle* power = nullptr;   // null = always on
    };

    // Look and feel first: it must outlive every child component.
    velvet::ui::VelvetLookAndFeel lnf;

    VelvetLofiAudioProcessor& processorRef;
    velvet::ui::LofiDisplay display;
    velvet::ui::PresetBar presetBar;
    velvet::ui::PowerToggle tapePower, vinylPower, crushPower;
    velvet::ui::SegmentedControl crushMode;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::array<Panel, 5> panels;
    int lastPowerState = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetLofiAudioProcessorEditor)
};
