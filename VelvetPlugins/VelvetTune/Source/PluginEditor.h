#pragma once

#include "PluginProcessor.h"
#include "Common.h"
#include "TuneViews.h"

class VelvetTuneAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VelvetTuneAudioProcessorEditor (VelvetTuneAudioProcessor&);
    ~VelvetTuneAudioProcessorEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    using K = velvet::LabeledKnob;

    velvet::ui::VelvetLookAndFeel lnf;
    VelvetTuneAudioProcessor& proc;
    velvet::PresetBar<VelvetTuneAudioProcessor> presetBar;
    velvet::ui::SegmentedControl modeControl, rangeControl;
    tuneui::PitchGraph graph;
    tuneui::NoteDisplay note;
    tuneui::PillToggle formantKeep, midiToggle;
    juce::ComboBox keyBox, scaleBox;
    std::unique_ptr<juce::ComboBoxParameterAttachment> keyAttach, scaleAttach;
    juce::TextButton lockButton;

    K speed, humanize, amount, transpose, fine, formant, ref, flex, vibrato, tracking;

    juce::TooltipWindow tooltips { this, 700 };
    juce::Rectangle<int> keyArea, voiceArea, correctArea, pitchArea, formantArea, refArea;
    juce::String heardText, usedText, latencyText;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetTuneAudioProcessorEditor)
};
