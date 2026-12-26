#pragma once

#include "PluginProcessor.h"
#include "UI.h"
#include "ScViews.h"

// The whole interface at its design size; the editor below scales it.
class TidePanel : public juce::Component, private juce::Timer
{
public:
    static constexpr int kWidth = 1120, kHeight = 860;

    explicit TidePanel (VelvetSidechainAudioProcessor&);
    ~TidePanel() override;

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

    Knob& addKnob (const char* id, const char* name, const char* tip);
    static void showKnob (Knob* k, bool show) { k->slider.setVisible (show); k->label.setVisible (show); }

    velvet::ui::VelvetLookAndFeel lnf;   // must outlive the children

    VelvetSidechainAudioProcessor& processorRef;
    velvet::ui::SegmentedControl modeControl, triggerControl, sourceControl, bandsControl;
    velvet::ui::MappedSegmented rateControl;
    scv::PresetBar presetBar;
    scv::CurveEditor curveEditor;
    scv::ShapeStrip shapeStrip;
    scv::SpectralView spectralView;
    scv::GainMeter meter;
    velvet::ui::PowerButton listenButton;
    std::unique_ptr<APVTS::ButtonAttachment> listenAtt;
    juce::TextButton undoButton { "UNDO" }, redoButton { "REDO" };

    std::vector<std::unique_ptr<Knob>> knobs;
    // shape mode
    Knob *depthK, *offsetK, *swingK, *attackK, *smoothK, *threshK, *holdK, *scLowK, *scHighK, *nudgeK, *velK, *noteK;
    Knob *lowXK, *highXK, *lowDK, *midDK, *highDK, *mixK, *outK;
    // spectral mode
    Knob *amountK, *rangeK, *sAttK, *sRelK, *sensK, *scLowK2, *scHighK2, *mixK2, *outK2;

    std::vector<Group> groups;
    int shownMode = -1;
    float modeFade = 1.0f;
};

class VelvetSidechainAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit VelvetSidechainAudioProcessorEditor (VelvetSidechainAudioProcessor&);
    ~VelvetSidechainAudioProcessorEditor() override = default;

    void resized() override;

private:
    VelvetSidechainAudioProcessor& processorRef;
    TidePanel panel;
    juce::TooltipWindow tooltips { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetSidechainAudioProcessorEditor)
};
