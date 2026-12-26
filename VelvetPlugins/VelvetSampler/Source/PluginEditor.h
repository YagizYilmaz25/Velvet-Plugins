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
    velvet::ui::SegmentedControl modeControl, loopControl, voiceControl, sliceControl, filterControl, shapeControl, destControl,
                                 warpControl, stretchControl, characterControl;
    smv::PillButton loadButton { "LOAD" }, detectButton { "DETECT ROOT" }, reverseButton { "REVERSE" }, chokeButton { "CHOKE" }, hostBpmButton { "= HOST BPM" };
    smv::MidiDragButton midiButton;
    velvet::PresetBar<VelvetSamplerAudioProcessor> presetBar;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> reverseAttachment, chokeAttachment;
    juce::TooltipWindow tooltips { this, 600 };
    smv::WaveView wave;
    smv::KeyStrip keys;
    smv::EnvView ampEnv, fltEnv;
    std::unique_ptr<juce::FileChooser> chooser;

    K root, transpose, fine, xfade, gain, attack, decay, sustain, release, velamp, glide, bend, sens;
    K cutoff, reso, fenv, keytrack, fvel, fattack, fdecay, fsustain, frelease, lforate, lfoamt, srcbpm, drive, velstart;
    std::vector<std::pair<juce::String, juce::Rectangle<int>>> groups;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetSamplerAudioProcessorEditor)
};
