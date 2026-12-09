#pragma once

#include "PluginProcessor.h"
#include "UI.h"
#include "UdViews.h"

class VelvetUdAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit VelvetUdAudioProcessorEditor (VelvetUdAudioProcessor&);
    ~VelvetUdAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using APVTS = juce::AudioProcessorValueTreeState;

    struct Knob
    {
        velvet::ui::AnimatedKnob slider;
        juce::Label label;
        std::unique_ptr<APVTS::SliderAttachment> attachment;
    };

    struct Group
    {
        juce::String title;
        std::vector<Knob*> knobs;
        juce::Rectangle<int> bounds;
        int extraWidth = 0;   // room for non-knob controls
    };

    Knob& addKnob (const char* id, const juce::String& name, const juce::String& suffix);

    velvet::ui::VelvetLookAndFeel lnf;   // must outlive the children

    VelvetUdAudioProcessor& processorRef;
    GridSelector makamSelector, kararSelector;
    StringsView stringsView;
    MakamKeyboard keyboard;

    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<Group> groups;

    PillToggle tremoloButton { "TREMOLO" };
    std::unique_ptr<APVTS::ButtonAttachment> tremoloAttachment;
    velvet::ui::SegmentedControl modeControl;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetUdAudioProcessorEditor)
};
