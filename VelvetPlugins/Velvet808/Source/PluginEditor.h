#pragma once

#include "PluginProcessor.h"
#include "UI.h"

class Velvet808AudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Velvet808AudioProcessorEditor (Velvet808AudioProcessor&);
    ~Velvet808AudioProcessorEditor() override;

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

    Velvet808AudioProcessor& processorRef;
    velvet::ui::BassDisplay display;
    velvet::ui::SegmentedControl driveTypeControl, glideModeControl;
    velvet::ui::PresetBar presetBar;
    velvet::ui::BassKeyboard keyboard;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::array<juce::Rectangle<int>, 3> rowAreas;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Velvet808AudioProcessorEditor)
};
