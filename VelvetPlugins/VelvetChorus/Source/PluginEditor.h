#pragma once

#include "PluginProcessor.h"
#include "Common.h"
#include "ChorusViews.h"

class VelvetChorusAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VelvetChorusAudioProcessorEditor (VelvetChorusAudioProcessor&);
    ~VelvetChorusAudioProcessorEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    using K = velvet::LabeledKnob;

    velvet::ui::VelvetLookAndFeel lnf;
    VelvetChorusAudioProcessor& proc;
    velvet::ui::SegmentedControl modeControl;
    velvet::PresetBar<VelvetChorusAudioProcessor> presetBar;
    chv::ChorusView view;
    K rate, depth, feedback, tone, bassKeep, vintage, width, detune, mix, output;
    std::vector<std::pair<juce::String, juce::Rectangle<int>>> groups;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetChorusAudioProcessorEditor)
};
