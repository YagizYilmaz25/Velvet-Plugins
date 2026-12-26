#pragma once

#include "PluginProcessor.h"
#include "UI.h"
#include "SynthViews.h"

// The whole synth panel, laid out at a fixed design size; the editor scales it.
// Page 0 (ANA): the classic panel. Page 1 (MOD & UNISON): super unison, filter types, sync / FM, LFO 2,
// mod envelope, the 8-slot mod matrix, macros and quality. Header, scope and keyboard are on both pages.
class SynthPanel : public juce::Component, private juce::Timer
{
public:
    static constexpr int kWidth = 1400, kHeight = 890;

    explicit SynthPanel (VelvetSynthAudioProcessor&);
    ~SynthPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void showPage (int page);
    int  getPage() const { return page; }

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
        int page = 0;
        juce::Rectangle<int> bounds;
    };

    struct OscRow
    {
        std::unique_ptr<WaveSelector> wave;
        std::unique_ptr<velvet::ui::SegmentedControl> range;
        Knob* tune = nullptr;
        Knob* level = nullptr;
    };

    struct ModSlotRow
    {
        juce::ComboBox source, dest;
        juce::Slider amount;
        juce::Label number;
        std::unique_ptr<APVTS::ComboBoxAttachment> srcAtt, dstAtt;
        std::unique_ptr<APVTS::SliderAttachment> amtAtt;
    };

    Knob& addKnob (const juce::String& id, const juce::String& name, const juce::String& suffix, const char* tip, bool bipolar = false);
    PillToggle& addToggle (const juce::String& id, const juce::String& text, const char* tip);
    velvet::ui::SegmentedControl& addSegment (const juce::String& id, const juce::StringArray& items, const char* tip);
    juce::ComboBox& addCombo (const juce::String& id, const juce::StringArray& items, const char* tip);
    void layoutGroup (Group& g);
    void layoutRow (juce::Rectangle<int> row, std::vector<Group*> gs);
    std::vector<Group*> allGroups();

    void timerCallback() override;
    void showPresetMenu();
    void stepPreset (int delta);
    void savePreset();
    void loadPreset();

    velvet::ui::VelvetLookAndFeel lnf;   // must outlive the children
    VelvetSynthAudioProcessor& processorRef;
    int page = 0;

    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<std::unique_ptr<PillToggle>> toggles;
    std::vector<std::unique_ptr<APVTS::ButtonAttachment>> toggleAttachments;
    std::vector<std::unique_ptr<velvet::ui::SegmentedControl>> segments;
    std::vector<std::unique_ptr<juce::ComboBox>> combos;
    std::vector<std::unique_ptr<APVTS::ComboBoxAttachment>> comboAttachments;

    juce::ComboBox* lfoDivBox = nullptr;
    juce::ComboBox* lfo2DivBox = nullptr;
    std::array<OscRow, 4> oscRows;
    juce::Rectangle<int> oscBounds;

    // page 0
    Group mixer, filter, fenv, aenv, lfo, play, character, fx, space, arpGroup, output;
    // page 1
    Group unison, filterPlus, syncFm, lfo2, lfo1Plus, modEnv, macros, engineGroup;
    std::array<ModSlotRow, vsynth::kNumModSlots> modSlots;
    juce::Rectangle<int> matrixBounds;

    velvet::ui::SegmentedControl modeControl;
    juce::TextButton pageMain, pageMod;

    juce::TextButton prevButton { "<" }, nextButton { ">" }, presetButton, saveButton, loadButton;
    std::unique_ptr<juce::FileChooser> chooser;

    ScopeView scope;
    ModLeds leds;
    SynthKeyboard keyboard;

    juce::String shownPresetName;
    int shownFilterType = -1;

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
    void showPage (int p) { panel.showPage (p); }

private:
    VelvetSynthAudioProcessor& processorRef;
    velvet::ui::VelvetLookAndFeel lnf;
    SynthPanel panel;
    juce::TooltipWindow tooltips { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetSynthAudioProcessorEditor)
};
