#pragma once

#include "PluginProcessor.h"
#include "UI.h"
#include "SynthViews.h"

// The whole synth panel, laid out at a fixed design size; the editor scales it.
class SynthPanel : public juce::Component, private juce::Timer
{
public:
    static constexpr int kWidth = 1400, kHeight = 890;

    explicit SynthPanel (VelvetSynthAudioProcessor&);
    ~SynthPanel() override;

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

    struct Extra
    {
        juce::Component* comp = nullptr;
        int width = 100;      // column width
        int height = 30;      // component height
        juce::String caption; // optional small caption above
    };

    struct Group
    {
        juce::String title;
        std::vector<Knob*> knobs;
        std::vector<Extra> extras;     // stacked in a column left of the knobs
        int extraWidth = 0;
        juce::Rectangle<int> bounds;
    };

    struct OscRow
    {
        std::unique_ptr<WaveSelector> wave;
        std::unique_ptr<velvet::ui::SegmentedControl> range;
        Knob* tune = nullptr;
        Knob* level = nullptr;
    };

    Knob& addKnob (const juce::String& id, const juce::String& name, const juce::String& suffix, bool bipolar = false);
    PillToggle& addToggle (const juce::String& id, const juce::String& text);
    velvet::ui::SegmentedControl& addSegment (const juce::String& id, const juce::StringArray& items);
    void layoutGroup (Group& g);
    void layoutRow (juce::Rectangle<int> row, std::vector<Group*> gs);

    void timerCallback() override;
    void showPresetMenu();
    void stepPreset (int delta);
    void savePreset();
    void loadPreset();

    velvet::ui::VelvetLookAndFeel lnf;   // must outlive the children
    VelvetSynthAudioProcessor& processorRef;

    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<std::unique_ptr<PillToggle>> toggles;
    std::vector<std::unique_ptr<APVTS::ButtonAttachment>> toggleAttachments;
    std::vector<std::unique_ptr<velvet::ui::SegmentedControl>> segments;

    std::array<OscRow, 4> oscRows;
    juce::Rectangle<int> oscBounds;

    Group mixer, filter, fenv, aenv, lfo, play, character, fx, space, arpGroup, output;

    velvet::ui::SegmentedControl modeControl;
    juce::ComboBox lfoDivBox;
    std::unique_ptr<APVTS::ComboBoxAttachment> lfoDivAttachment;

    juce::TextButton prevButton { "<" }, nextButton { ">" }, presetButton, saveButton, loadButton;
    std::unique_ptr<juce::FileChooser> chooser;

    ScopeView scope;
    ModLeds leds;
    SynthKeyboard keyboard;

    juce::String shownPresetName;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SynthPanel)
};

//==============================================================================
class VelvetSynthAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit VelvetSynthAudioProcessorEditor (VelvetSynthAudioProcessor&);
    ~VelvetSynthAudioProcessorEditor() override;

    void paint (juce::Graphics&) override {}
    void resized() override;

private:
    VelvetSynthAudioProcessor& processorRef;
    velvet::ui::VelvetLookAndFeel lnf;
    SynthPanel panel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetSynthAudioProcessorEditor)
};
