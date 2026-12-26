#pragma once

#include "PluginProcessor.h"
#include "UI.h"

// Everything of the editor at its design size; the editor scales this panel (75 % .. 200 %).
class SepiaPanel : public juce::Component, private juce::Timer
{
public:
    static constexpr int kWidth = 1180, kHeight = 800;

    SepiaPanel (VelvetLofiAudioProcessor&, velvet::ui::VelvetLookAndFeel&);
    ~SepiaPanel() override;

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
        int panel = 0;
        std::unique_ptr<APVTS::SliderAttachment> attachment;
    };

    struct Panel
    {
        juce::String title;
        juce::Rectangle<int> bounds;
        velvet::ui::PowerToggle* power = nullptr;   // null = always on
    };

    struct Combo
    {
        juce::ComboBox box;
        std::unique_ptr<APVTS::ComboBoxAttachment> attachment;
    };

    VelvetLofiAudioProcessor& processorRef;
    velvet::ui::VelvetLookAndFeel& lnf;
    velvet::ui::LofiDisplay display;
    velvet::ui::PresetBar presetBar;
    velvet::ui::PowerToggle tapePower, vinylPower, crushPower, spacePower;
    velvet::ui::SegmentedControl rpmSel, humSel, spaceSel, slopeSel;
    Combo tapeType, crushMode;
    juce::ToggleButton noiseStop;
    std::unique_ptr<APVTS::ButtonAttachment> noiseStopAttachment;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::array<Panel, 7> panels;
    int lastPowerState = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SepiaPanel)
};

class VelvetLofiAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit VelvetLofiAudioProcessorEditor (VelvetLofiAudioProcessor&);
    ~VelvetLofiAudioProcessorEditor() override;

    void paint (juce::Graphics&) override {}
    void resized() override;

private:
    // Look and feel first: it must outlive every child component.
    velvet::ui::VelvetLookAndFeel lnf;
    VelvetLofiAudioProcessor& processorRef;
    SepiaPanel panel;
    juce::TooltipWindow tooltips { this, 650 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetLofiAudioProcessorEditor)
};
