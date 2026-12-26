#pragma once

#include "PluginProcessor.h"
#include "Common.h"
#include "ChorusViews.h"

// All controls live on a fixed-size panel (kWidth x kHeight); the editor scales it (60 % .. 200 %).
class LagoonPanel : public juce::Component, private juce::Timer
{
public:
    static constexpr int kWidth = 1100, kHeight = 640;
    explicit LagoonPanel (VelvetChorusAudioProcessor&);
    ~LagoonPanel() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    using K = velvet::LabeledKnob;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAtt = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    struct Toggle
    {
        juce::ToggleButton button;
        std::unique_ptr<ButtonAtt> att;
    };
    struct Combo
    {
        juce::ComboBox box;
        std::unique_ptr<ComboAtt> att;
    };

    void initToggle (Toggle&, const char* id, const char* text, const char* tip);
    void initCombo (Combo&, const char* id, const juce::StringArray& items, const char* tip);

    VelvetChorusAudioProcessor& proc;
    velvet::ui::SegmentedControl modeControl, stagesControl, rotorControl;
    velvet::PresetBar<VelvetChorusAudioProcessor> presetBar;
    chv::ChorusView view;
    velvet::ui::PowerButton power;
    std::unique_ptr<juce::ParameterAttachment> powerAtt;
    K rate, depth, manual, feedback, spread, tone, bassKeep, vintage, hiss, width, detune, mix, output;
    Toggle sync, tzf, compander;
    Combo syncDiv, shape;
    std::vector<std::pair<juce::String, juce::Rectangle<int>>> groups;
    std::vector<std::pair<juce::String, juce::Rectangle<int>>> captions;
    float alphaSyncDiv = 1.0f, alphaShape = 1.0f, alphaTz = 1.0f, alphaStages = 1.0f, alphaRotor = 1.0f, alphaComp = 1.0f, alphaSync = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LagoonPanel)
};

class VelvetChorusAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit VelvetChorusAudioProcessorEditor (VelvetChorusAudioProcessor&);
    ~VelvetChorusAudioProcessorEditor() override;
    void paint (juce::Graphics&) override {}
    void resized() override;

private:
    velvet::ui::VelvetLookAndFeel lnf;
    VelvetChorusAudioProcessor& proc;
    LagoonPanel panel;
    juce::TooltipWindow tooltips { this, 700 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetChorusAudioProcessorEditor)
};
