#pragma once

#include "PluginProcessor.h"
#include "Common.h"
#include "LayerViews.h"

// The whole interface at its design size; the editor scales it (resizable 60 % .. 200 %).
class LayerPanel : public juce::Component, private juce::Timer
{
public:
    static constexpr int kWidth = 1240, kHeight = 870;

    explicit LayerPanel (VelvetLayerAudioProcessor&);
    ~LayerPanel() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    using K = velvet::LabeledKnob;
    using APVTS = juce::AudioProcessorValueTreeState;
    using Seg = velvet::ui::SegmentedControl;

    struct Card
    {
        juce::String title; int module = -1; juce::Rectangle<int> bounds;
        std::unique_ptr<lyv::IconToggle> power, lock;
        std::unique_ptr<APVTS::ButtonAttachment> powerAtt;
    };
    Card& addCard (const juce::String& title, int module, const char* powerId, const char* tip);
    void knob (K& k, const char* id, const char* name, const char* tip);
    std::unique_ptr<Seg> seg (const char* id, const juce::StringArray& labels, const char* tip);

    VelvetLayerAudioProcessor& proc;
    velvet::PresetBar<VelvetLayerAudioProcessor> presetBar;
    lyv::RollButton rollButton;
    juce::TextButton undoButton { "UNDO" }, captureButton { "CAPTURE" }, monoButton { "MONO BASS" };
    std::unique_ptr<APVTS::ButtonAttachment> monoAtt;
    lyv::LayerView view;
    lyv::CaptureChip chip;
    std::unique_ptr<Seg> intervalControl, subToneControl, doubleModeControl, qualityControl, formantModeControl,
                         bloomModeControl, spaceControl, panControl, capBarsControl, capSrcControl;
    K sub, up, air, inter, dbl, detune, dblTime, octDelay, formant, attack,
      bloom, bloomSize, follow, decay, spaceAmt, wobble, wowRate, flutRate, lofi, lowCut, highCut, panDepth, width, layer, dry, output;
    std::vector<std::unique_ptr<Card>> cards;
    struct Caption { juce::String text; juce::Rectangle<int> r; };
    std::vector<Caption> captions;
    juce::Rectangle<int> latencyText;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LayerPanel)
};

class VelvetLayerAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit VelvetLayerAudioProcessorEditor (VelvetLayerAudioProcessor&);
    ~VelvetLayerAudioProcessorEditor() override;
    void paint (juce::Graphics&) override {}
    void resized() override;

private:
    velvet::ui::VelvetLookAndFeel lnf;
    VelvetLayerAudioProcessor& proc;
    LayerPanel panel;
    juce::TooltipWindow tooltips { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetLayerAudioProcessorEditor)
};
