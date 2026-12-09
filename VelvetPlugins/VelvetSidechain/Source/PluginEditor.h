#pragma once

#include "PluginProcessor.h"
#include "UI.h"
#include "ScViews.h"

class VelvetSidechainAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VelvetSidechainAudioProcessorEditor (VelvetSidechainAudioProcessor&);
    ~VelvetSidechainAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void layoutForMode();

    using APVTS = juce::AudioProcessorValueTreeState;

    struct Knob
    {
        velvet::ui::AnimatedKnob slider;
        juce::Label label;
        std::unique_ptr<APVTS::SliderAttachment> attachment;
        float alpha = 1.0f;
    };
    struct Group { juce::String title; juce::Rectangle<int> bounds; int mode; };

    Knob& addKnob (const char* id, const char* name);
    static void showKnob (Knob* k, bool show) { k->slider.setVisible (show); k->label.setVisible (show); }

    velvet::ui::VelvetLookAndFeel lnf;   // must outlive the children

    VelvetSidechainAudioProcessor& processorRef;
    velvet::ui::SegmentedControl modeControl, triggerControl, rateControl, sourceControl, bandsControl;
    scv::PresetBar presetBar;
    scv::CurveEditor curveEditor;
    scv::ShapeStrip shapeStrip;
    scv::SpectralView spectralView;
    scv::GainMeter meter;

    std::vector<std::unique_ptr<Knob>> knobs;
    // shape mode
    Knob *depthK, *offsetK, *attackK, *smoothK, *threshK, *holdK, *scLowK, *scHighK;
    Knob *lowXK, *highXK, *lowDK, *midDK, *highDK, *mixK, *outK;
    // spectral mode
    Knob *amountK, *rangeK, *sAttK, *sRelK, *scLowK2, *scHighK2, *mixK2, *outK2;

    std::vector<Group> groups;
    int shownMode = -1;
    float modeFade = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetSidechainAudioProcessorEditor)
};
