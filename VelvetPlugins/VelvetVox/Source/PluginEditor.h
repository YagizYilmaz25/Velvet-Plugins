#pragma once

#include "PluginProcessor.h"
#include "Common.h"
#include "VoxViews.h"

class VelvetVoxAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VelvetVoxAudioProcessorEditor (VelvetVoxAudioProcessor&);
    ~VelvetVoxAudioProcessorEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void select (int module);
    using K = velvet::LabeledKnob;

    velvet::ui::VelvetLookAndFeel lnf;
    VelvetVoxAudioProcessor& proc;
    velvet::ui::SegmentedControl styleControl, verbType, delayTime, compStyle, satType, dsMode, dsListen;
    voxui::LearnButton learn;
    voxui::ArtistButton artistButton;
    voxui::CurveView curve;
    voxui::LevelMeter inMeter, outMeter;
    velvet::ui::PowerButton limitButton;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> limitAttachment;
    std::vector<std::unique_ptr<voxui::ModuleCard>> cards;

    K intensity, input, output;
    K gateThr, gateRange;
    K hpf, mudF, mudG, nasalF, nasalG, harshF, harshG;
    K dsF, dsThr, dsRange;
    K compThr, compRatio, compAtt, compRel, leveler;
    K satDrive;
    K body, presF, presG, air;
    K verbMix, verbDecay, verbPre;
    K dlyMix, dlyFb;
    K tuneSpeed, tuneHumanize, tuneAmount, tuneFlex, tuneVibrato;
    K compMix, harshDyn, dblMix, dblWidth;
    juce::TooltipWindow tooltips { this, 700 };
    juce::ComboBox tuneKey, tuneScale;
    std::unique_ptr<juce::ComboBoxParameterAttachment> tuneKeyAttach, tuneScaleAttach;
    std::vector<std::vector<K*>> moduleKnobs;

    int selected = 4;
    static constexpr int kModules = 10;
    juce::Rectangle<int> detailArea, outputArea, notesArea;
    juce::StringArray shownNotes;
    juce::String shownStatus;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VelvetVoxAudioProcessorEditor)
};
