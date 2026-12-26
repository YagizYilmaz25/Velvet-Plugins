#pragma once

#include "PluginProcessor.h"
#include "UI.h"

// The whole interface at its design size (1000 x 820); the editor scales it (resizable 60 % .. 200 %).
class Velvet808Panel : public juce::Component, private juce::Timer
{
public:
    static constexpr int kWidth = 1000, kHeight = 820;

    Velvet808Panel (Velvet808AudioProcessor&, velvet::ui::VelvetLookAndFeel&);
    ~Velvet808Panel() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void showPage (int page);

private:
    void timerCallback() override;

    using APVTS = juce::AudioProcessorValueTreeState;

    struct Knob
    {
        velvet::ui::AnimatedKnob slider;
        juce::Label label;
        juce::String id;
        std::unique_ptr<APVTS::SliderAttachment> attachment;
    };

    struct Selector
    {
        std::unique_ptr<velvet::ui::SegmentedControl> control;
        std::unique_ptr<juce::Label> label;
        juce::String id;
    };

    // one cell in a knob row: a knob or a selector, spanning one or more columns
    struct Cell { int knob = -1, selector = -1, span = 1; };
    struct Row { juce::String name; std::vector<Cell> cells; juce::Rectangle<int> area; };

    Knob& addKnob (const char* id, const char* name, const char* tip);
    int addSelector (const char* id, const char* caption, const juce::StringArray& items, const char* tip);

    Velvet808AudioProcessor& processorRef;
    velvet::ui::VelvetLookAndFeel& lnf;
    velvet::ui::BassDisplay display;
    velvet::ui::PresetBar presetBar;
    velvet::ui::BassKeyboard keyboard;
    juce::TextButton pageMain { "MAIN" }, pageShape { "SHAPE  &  MIX" };
    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<Selector> selectors;
    std::array<std::vector<Row>, 2> pages;
    std::array<std::vector<int>, 2> topSelectors;     // selectors in the bar above the display
    int page = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Velvet808Panel)
};

class Velvet808AudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit Velvet808AudioProcessorEditor (Velvet808AudioProcessor&);
    ~Velvet808AudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void showPage (int page);   // 0: MAIN, 1: SHAPE & MIX

private:
    // Look and feel first: it must outlive every child component.
    velvet::ui::VelvetLookAndFeel lnf;
    Velvet808AudioProcessor& processorRef;
    Velvet808Panel panel;
    juce::TooltipWindow tooltips { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Velvet808AudioProcessorEditor)
};
