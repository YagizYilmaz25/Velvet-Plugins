#pragma once

#include "PluginProcessor.h"
#include "UI.h"
#include "Common.h"
#include "HtViews.h"

// The whole interface at its design size; the editor scales it (resizable 60 % .. 200 %).
class SyrupPanel : public juce::Component, private juce::Timer
{
public:
    static constexpr int kWidth = 1120, kHeight = 724;

    explicit SyrupPanel (VelvetHalfTimeAudioProcessor&);
    ~SyrupPanel() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    using K = velvet::LabeledKnob;
    using APVTS = juce::AudioProcessorValueTreeState;
    using Seg = velvet::ui::SegmentedControl;

    void knob (K& k, const char* id, const char* name, const char* tip);
    std::unique_ptr<Seg> seg (const char* id, const juce::StringArray& labels, const char* tip);

    VelvetHalfTimeAudioProcessor& proc;
    velvet::PresetBar<VelvetHalfTimeAudioProcessor> presetBar;
    std::unique_ptr<Seg> loopControl, modeControl, splitControl, latControl;
    velvet::ui::ChoiceGrid speedGrid;
    LoopView loopView;
    PowerOrb powerOrb;
    std::unique_ptr<APVTS::ButtonAttachment> powerAttachment;

    K smoothK, grainK, fadeK, transientK, textureK, rampK, curveK, wobbleK, splitK, lowK, highK, mixK, outK;
    struct Group { juce::String title; juce::Rectangle<int> bounds; };
    std::vector<Group> groups;
    struct Caption { juce::String text; juce::Rectangle<int> r; };
    std::vector<Caption> captions;
    juce::Rectangle<int> latencyText;
    int lastLatency = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SyrupPanel)
};

class VelvetHalfTimeAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit VelvetHalfTimeAudioProcessorEditor (VelvetHalfTimeAudioProcessor&);
    ~VelvetHalfTimeAudioProcessorEditor() override;
    void paint (juce::Graphics&) override {}
    void resized() override;

private:
    velvet::ui::VelvetLookAndFeel lnf;   // must outlive the children
    VelvetHalfTimeAudioProcessor& proc;
    SyrupPanel panel;
    juce::TooltipWindow tooltips { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetHalfTimeAudioProcessorEditor)
};
