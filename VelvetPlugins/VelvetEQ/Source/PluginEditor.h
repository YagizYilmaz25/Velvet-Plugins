#pragma once

#include "PluginProcessor.h"
#include "UI.h"
#include "EqDisplay.h"

//==============================================================================
// Row of eight band buttons (select with a click, toggle with a double-click)
class BandChips : public juce::Component, private juce::Timer
{
public:
    explicit BandChips (VelvetEQAudioProcessor& p) : proc (p) { startTimerHz (30); }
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
// Hold-to-listen button: solos the band's region while the mouse is down
class SoloButton : public juce::Component, public juce::SettableTooltipClient
{
public:
    SoloButton (VelvetEQAudioProcessor& p, int b, juce::Colour c) : proc (p), band (b), colour (c)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setTooltip (juce::String::fromUTF8 ("Basılı tut: sadece bu bandın bölgesini dinle (neyi kestiğini ya da yükselttiğini duyarsın)."));
    }
    ~SoloButton() override { if (down) proc.soloBand.store (-1); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (down ? colour : juce::Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
        g.setColour (colour.withAlpha (down ? 1.0f : 0.6f));
        g.drawRoundedRectangle (b, b.getHeight() * 0.5f, 1.2f);
        g.setFont (velvet::design::font (11.0f, velvet::design::Weight::bold, 0.08f));
        g.setColour (down ? velvet::design::ink::onAccent() : juce::Colours::white.withAlpha (0.8f));
        g.drawText ("SOLO", b, juce::Justification::centred);
    }
    void mouseDown (const juce::MouseEvent&) override { down = true; proc.soloBand.store (band); repaint(); }
    void mouseUp (const juce::MouseEvent&) override   { down = false; proc.soloBand.store (-1); repaint(); }

private:
    VelvetEQAudioProcessor& proc;
    const int band;
    const juce::Colour colour;
    bool down = false;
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

    velvet::ui::PowerButton power, dynPower;
    std::unique_ptr<APVTS::ButtonAttachment> powerAttachment, dynAttachment;

    std::unique_ptr<velvet::ui::SegmentedControl> typeControl, placeControl;
    std::unique_ptr<velvet::ui::MappedSegmented> slopeControl;
    SoloButton solo;

    velvet::ui::AnimatedKnob freqKnob, gainKnob, qKnob, thrKnob, rangeKnob, atkKnob, relKnob;
    juce::Label freqLabel, gainLabel, qLabel, thrLabel, rangeLabel, atkLabel, relLabel;
    std::unique_ptr<APVTS::SliderAttachment> freqAtt, gainAtt, qAtt, thrAtt, rangeAtt, atkAtt, relAtt;

    float fade = 0.0f, gainAlpha = 1.0f, slopeAlpha = 1.0f, qAlpha = 1.0f, dynAlpha = 1.0f, dynMeter = 0.0f;
};

//==============================================================================
// The whole interface at its design size; the editor scales it.
class EqPanel : public juce::Component
{
public:
    static constexpr int kWidth = 1060, kHeight = 880;

    EqPanel (VelvetEQAudioProcessor&, velvet::ui::VelvetLookAndFeel&);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void selectBand (int b);

    using APVTS = juce::AudioProcessorValueTreeState;

    velvet::ui::VelvetLookAndFeel& lnf;
    VelvetEQAudioProcessor& processorRef;
    EqDisplay display;
    BandChips chips;
    std::unique_ptr<BandPanel> bandPanel;

    velvet::ui::SegmentedControl analyzerControl, rangeControl;

    velvet::ui::AnimatedKnob outputKnob, scaleKnob;
    juce::Label outputLabel, scaleLabel;
    std::unique_ptr<APVTS::SliderAttachment> outputAtt, scaleAtt;

    velvet::ui::PowerButton naturalButton, autoGainButton;
    std::unique_ptr<APVTS::ButtonAttachment> naturalAtt, autoGainAtt;
    juce::TextButton undoButton { "UNDO" }, redoButton { "REDO" };

    int selectedBand = 2;
};

//==============================================================================
class VelvetEQAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit VelvetEQAudioProcessorEditor (VelvetEQAudioProcessor&);
    ~VelvetEQAudioProcessorEditor() override;

    void resized() override;

private:
    velvet::ui::VelvetLookAndFeel lnf;   // must outlive the children
    VelvetEQAudioProcessor& processorRef;
    EqPanel panel;
    juce::TooltipWindow tooltips { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetEQAudioProcessorEditor)
};
