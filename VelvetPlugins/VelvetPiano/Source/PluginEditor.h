#pragma once

#include "PluginProcessor.h"
#include "Common.h"
#include "PianoViews.h"

class VelvetPianoAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VelvetPianoAudioProcessorEditor (VelvetPianoAudioProcessor&);
    ~VelvetPianoAudioProcessorEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    using K = velvet::LabeledKnob;

    velvet::ui::VelvetLookAndFeel lnf;
    VelvetPianoAudioProcessor& proc;
    velvet::PresetBar<VelvetPianoAudioProcessor> presetBar;
    pv::ModeCards cards;
    pv::Keyboard keyboard;
    K tone, dynamics, release, mechanics, width, reverb, felt, age, tune, out, resonance, stretch, lid;
    std::unique_ptr<velvet::ui::SegmentedControl> velCurve, perspective;
    juce::Label velLabel, perspLabel;
    juce::TooltipWindow tooltips { this, 600 };
    std::vector<std::pair<juce::String, juce::Rectangle<int>>> groups;
    int lastMode = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetPianoAudioProcessorEditor)
};
