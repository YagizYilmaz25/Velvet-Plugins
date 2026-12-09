#pragma once

#include "PluginProcessor.h"
#include "Common.h"
#include "LayerViews.h"

class VelvetLayerAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VelvetLayerAudioProcessorEditor (VelvetLayerAudioProcessor&);
    ~VelvetLayerAudioProcessorEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    using K = velvet::LabeledKnob;
    using APVTS = juce::AudioProcessorValueTreeState;

    struct Card
    {
        juce::String title; int module = -1; juce::Rectangle<int> bounds;
        std::unique_ptr<lyv::IconToggle> power, lock;
        std::unique_ptr<APVTS::ButtonAttachment> powerAtt;
    };
    Card& addCard (const juce::String& title, int module, const char* powerId);

    velvet::ui::VelvetLookAndFeel lnf;
    VelvetLayerAudioProcessor& proc;
    velvet::PresetBar<VelvetLayerAudioProcessor> presetBar;
    lyv::RollButton rollButton;
    juce::TextButton undoButton { "UNDO" }, captureButton { "CAPTURE" };
    lyv::LayerView view;
    lyv::CaptureChip chip;
    velvet::ui::SegmentedControl intervalControl, bloomModeControl, spaceControl, panControl, capBarsControl, capSrcControl;
    K sub, up, air, inter, dbl, detune, bloom, bloomSize, follow, decay, spaceAmt, wobble, lofi, lowCut, highCut, panDepth, width, layer, dry, output;
    std::vector<std::unique_ptr<Card>> cards;
    juce::Rectangle<int> capturePanel, intervalLabel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetLayerAudioProcessorEditor)
};
