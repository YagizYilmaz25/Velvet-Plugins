#pragma once

#include "PluginProcessor.h"
#include "UI.h"
#include "EqDisplay.h"

//==============================================================================
// Row of eight band buttons (select with a click, toggle with a double-click)
class BandChips : public juce::Component, private juce::Timer
{
public:
    explicit BandChips (VelvetEQAudioProcessor& p) : proc (p) { startTimerHz (60); }
    ~BandChips() override { stopTimer(); }

    std::function<void (int)> onSelect;
    void setSelected (int b) { selected = b; }

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override { hover = indexAt (e.position.x); }
    void mouseExit (const juce::MouseEvent&) override { hover = -1; }

private:
    int indexAt (float x) const;
    void timerCallback() override;

    VelvetEQAudioProcessor& proc;
    int selected = 0, hover = -1;
    std::array<float, veq::kNumBands> onAnim {}, selAnim {}, hoverAnim {};
};

//==============================================================================
// Controls for the selected band; rebuilt whenever the selection changes.
class BandPanel : public juce::Component, private juce::Timer
{
public:
    BandPanel (VelvetEQAudioProcessor& p, int bandIndex);
    ~BandPanel() override { stopTimer(); }

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    void timerCallback() override;

    using APVTS = juce::AudioProcessorValueTreeState;

    VelvetEQAudioProcessor& proc;
    const int band;
    const juce::Colour colour;

    velvet::ui::PowerButton power;
    std::unique_ptr<APVTS::ButtonAttachment> powerAttachment;

    std::unique_ptr<velvet::ui::SegmentedControl> typeControl, slopeControl, placeControl;

    velvet::ui::AnimatedKnob freqKnob, gainKnob, qKnob;
    juce::Label freqLabel, gainLabel, qLabel;
    std::unique_ptr<APVTS::SliderAttachment> freqAtt, gainAtt, qAtt;

    float fade = 0.0f, gainAlpha = 1.0f, slopeAlpha = 1.0f;
};

//==============================================================================
class VelvetEQAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit VelvetEQAudioProcessorEditor (VelvetEQAudioProcessor&);
    ~VelvetEQAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void selectBand (int b);

    using APVTS = juce::AudioProcessorValueTreeState;

    velvet::ui::VelvetLookAndFeel lnf;   // must outlive the children

    VelvetEQAudioProcessor& processorRef;
    EqDisplay display;
    BandChips chips;
    std::unique_ptr<BandPanel> bandPanel;

    velvet::ui::SegmentedControl analyzerControl, rangeControl;

    velvet::ui::AnimatedKnob outputKnob, scaleKnob;
    juce::Label outputLabel, scaleLabel;
    std::unique_ptr<APVTS::SliderAttachment> outputAtt, scaleAtt;

    int selectedBand = 2;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetEQAudioProcessorEditor)
};
