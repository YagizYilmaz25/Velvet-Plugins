#include "PluginEditor.h"

using P = VelvetDelayAudioProcessor;

VelvetDelayAudioProcessorEditor::VelvetDelayAudioProcessorEditor (P& p)
    : AudioProcessorEditor (&p), proc (p),
      modeControl   (*p.apvts.getParameter ("mode"),   P::modeNames),
      stereoControl (*p.apvts.getParameter ("stereo"), P::stereoNames),
      syncControl   (*p.apvts.getParameter ("sync"),   P::syncNames),
      linkControl   (*p.apvts.getParameter ("link"),   P::linkNames),
      presetBar (p), echoView (p)
{
    setLookAndFeel (&lnf);
    for (juce::Component* c : { (juce::Component*) &modeControl, (juce::Component*) &stereoControl, (juce::Component*) &syncControl,
                                (juce::Component*) &linkControl, (juce::Component*) &presetBar, (juce::Component*) &echoView,
                                (juce::Component*) &freezeButton })
        addAndMakeVisible (*c);
    freezeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "freeze", freezeButton);

    auto& s = p.apvts;
    divL.init (*this, s, "divl", "TIME L");     divR.init (*this, s, "divr", "TIME R");
    msL.init (*this, s, "msl", "TIME L");       msR.init (*this, s, "msr", "TIME R");
    feedback.init (*this, s, "feedback", "FEEDBACK");
    lowCut.init (*this, s, "lowcut", "LOW CUT"); highCut.init (*this, s, "highcut", "HIGH CUT");
    drive.init (*this, s, "drive", "DRIVE");     mod.init (*this, s, "mod", "WOW / MOD");
    diffusion.init (*this, s, "diffusion", "DIFFUSION");
    duck.init (*this, s, "duck", "DUCKING");     duckRel.init (*this, s, "duckrel", "RELEASE");
    width.init (*this, s, "width", "WIDTH");     mix.init (*this, s, "mix", "MIX");
    output.init (*this, s, "output", "OUTPUT");
    feedback.slider.setAccent (velvet::ui::accentB, velvet::ui::accentA);

    setSize (1120, 680);
    startTimerHz (30);
}

VelvetDelayAudioProcessorEditor::~VelvetDelayAudioProcessorEditor() { stopTimer(); setLookAndFeel (nullptr); }

void VelvetDelayAudioProcessorEditor::timerCallback()
{
    const int sync = (int) proc.getParam ("sync");
    if (sync != shownSync)
    {
        shownSync = sync;
        divL.setVisible (sync == 0); divR.setVisible (sync == 0);
        msL.setVisible (sync == 1);  msR.setVisible (sync == 1);
    }
    const bool link = (int) proc.getParam ("link") == 1;
    const int stereo = (int) proc.getParam ("stereo");
    const int mode = (int) proc.getParam ("mode");
    const bool freeze = proc.getParam ("freeze") > 0.5f;
    for (auto* k : { &divL, &msL, &mix, &output, &width }) k->dim (true);
    for (auto* k : { &divR, &msR }) k->dim (! link && stereo != 1);
    linkControl.setAlpha (stereo == 1 ? 0.35f : 1.0f);
    for (auto* k : { &feedback, &lowCut, &highCut }) k->dim (! freeze);
    drive.dim (mode != 0);
    mod.dim (mode != 0);
    diffusion.dim (mode == 3);
    duck.dim (true);
    duckRel.dim (proc.getParam ("duck") > 0.5f);
}

void VelvetDelayAudioProcessorEditor::paint (juce::Graphics& g)
{
    velvet::paintBackground (g, getLocalBounds().toFloat(), "DELAY");
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.setColour (juce::Colours::white.withAlpha (0.45f));
    g.drawText ("STEREO", stereoControl.getBounds().translated (0, -18).withHeight (16), juce::Justification::centredLeft);
    g.drawText ("TIME", syncControl.getBounds().translated (0, -18).withHeight (16), juce::Justification::centredLeft);
    g.drawText ("L / R", linkControl.getBounds().translated (0, -18).withHeight (16), juce::Justification::centredLeft);
    for (const auto& [t, r] : groups) velvet::paintGroup (g, r, t);
}

void VelvetDelayAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (18, 0);
    auto header = area.removeFromTop (60).reduced (0, 14);
    modeControl.setBounds (header.removeFromRight (400));
    presetBar.setBounds (header.withSizeKeepingCentre (290, 32).translated (40, 0));

    area.removeFromTop (18);
    auto row = area.removeFromTop (34);
    freezeButton.setBounds (row.removeFromRight (140));
    stereoControl.setBounds (row.removeFromLeft (330));
    row.removeFromLeft (24);
    syncControl.setBounds (row.removeFromLeft (160));
    row.removeFromLeft (24);
    linkControl.setBounds (row.removeFromLeft (160));

    area.removeFromTop (14);
    echoView.setBounds (area.removeFromTop (290));
    area.removeFromTop (14);
    auto bottom = area.removeFromTop (getHeight() - area.getY() - 16);

    auto r = velvet::splitGroups (bottom, { 2, 3, 3, 2, 3 });
    groups = { { "TIME", r[0] }, { "FEEDBACK", r[1] }, { "CHARACTER", r[2] }, { "DUCKING", r[3] }, { "OUTPUT", r[4] } };
    auto inner = [] (juce::Rectangle<int> g) { return g.reduced (6, 6).withTrimmedTop (24); };
    velvet::placeRow (inner (r[0]), { &divL, &divR });
    velvet::placeRow (inner (r[0]), { &msL, &msR });
    velvet::placeRow (inner (r[1]), { &feedback, &lowCut, &highCut });
    velvet::placeRow (inner (r[2]), { &drive, &mod, &diffusion });
    velvet::placeRow (inner (r[3]), { &duck, &duckRel });
    velvet::placeRow (inner (r[4]), { &width, &mix, &output });
}
