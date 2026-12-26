#pragma once

#include "PluginProcessor.h"
#include "UI.h"

// The whole UI at its design size (kWidth x kHeight); the editor scales it to the window.
class KubbePanel : public juce::Component, private juce::Timer
{
public:
    static constexpr int kWidth = 1180, kHeight = 860;

    KubbePanel (VelvetReverbAudioProcessor&, velvet::ui::VelvetLookAndFeel&);
    ~KubbePanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    using APVTS = juce::AudioProcessorValueTreeState;

    struct Knob
    {
        juce::String id;
        velvet::ui::AnimatedKnob slider;
        juce::Label label;
        std::unique_ptr<APVTS::SliderAttachment> attachment;
    };

    Knob* knob (const juce::String& id);
    void updateContextState();

    VelvetReverbAudioProcessor& processorRef;
    velvet::ui::VelvetLookAndFeel& lnf;
    velvet::ui::SpaceDisplay display;
    velvet::ui::SegmentedControl modeControl, colorControl, syncControl, modStyleControl, shimPitchControl;
    velvet::ui::PresetBar presetBar;
    velvet::ui::FreezeButton freezeButton;
    std::unique_ptr<APVTS::ButtonAttachment> freezeAttachment;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::array<int, 3> rowStart {}, rowCount {};
    int lastMode = -1, lastSync = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (KubbePanel)
};

class VelvetReverbAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit VelvetReverbAudioProcessorEditor (VelvetReverbAudioProcessor&);
    ~VelvetReverbAudioProcessorEditor() override;

    void paint (juce::Graphics&) override {}
    void resized() override;

private:
    // Look and feel first: it must outlive every child component.
    velvet::ui::VelvetLookAndFeel lnf;
    VelvetReverbAudioProcessor& processorRef;
    KubbePanel panel;
    juce::TooltipWindow tooltips { this, 650 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetReverbAudioProcessorEditor)
};
