#pragma once

#include "PluginProcessor.h"
#include "UI.h"
#include "HtViews.h"

class VelvetHalfTimeAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VelvetHalfTimeAudioProcessorEditor (VelvetHalfTimeAudioProcessor&);
    ~VelvetHalfTimeAudioProcessorEditor() override;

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
    struct Group { juce::String title; juce::Rectangle<int> bounds; };

    Knob& addKnob (const char* id, const char* name);

    velvet::ui::VelvetLookAndFeel lnf;   // must outlive the children

    VelvetHalfTimeAudioProcessor& processorRef;
    velvet::ui::SegmentedControl loopControl, speedControl, modeControl, splitControl;
    LoopView loopView;
    PowerOrb powerOrb;
    std::unique_ptr<APVTS::ButtonAttachment> powerAttachment;

    std::vector<std::unique_ptr<Knob>> knobs;
    Knob* smoothK = nullptr; Knob* grainK = nullptr; Knob* fadeK = nullptr; Knob* splitK = nullptr;
    Knob* lowK = nullptr; Knob* highK = nullptr; Knob* mixK = nullptr; Knob* outK = nullptr;
    std::array<Group, 4> groups;
    float grainAlpha = 1.0f, splitAlpha = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetHalfTimeAudioProcessorEditor)
};
