#pragma once

#include "PluginProcessor.h"
#include "Common.h"
#include "SmpViews.h"

class VelvetSamplerAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VelvetSamplerAudioProcessorEditor (VelvetSamplerAudioProcessor&);
    ~VelvetSamplerAudioProcessorEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void browse();
    using K = velvet::LabeledKnob;

    velvet::ui::VelvetLookAndFeel lnf;
    VelvetSamplerAudioProcessor& proc;
    velvet::ui::SegmentedControl modeControl, loopControl, voiceControl, sliceControl, filterControl, shapeControl, destControl;
    smv::PillButton loadButton { "LOAD" }, detectButton { "DETECT ROOT" }, reverseButton { "REVERSE" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> reverseAttachment;
    smv::WaveView wave;
    smv::KeyStrip keys;
    smv::EnvView ampEnv, fltEnv;
    std::unique_ptr<juce::FileChooser> chooser;

    K root, transpose, fine, xfade, gain, attack, decay, sustain, release, velamp, glide, bend, sens;
    K cutoff, reso, fenv, keytrack, fvel, fattack, fdecay, fsustain, frelease, lforate, lfoamt;
    std::vector<std::pair<juce::String, juce::Rectangle<int>>> groups;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetSamplerAudioProcessorEditor)
};
