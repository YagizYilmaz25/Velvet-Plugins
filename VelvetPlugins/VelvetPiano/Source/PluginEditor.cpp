#include "PluginEditor.h"

using P = VelvetPianoAudioProcessor;

VelvetPianoAudioProcessorEditor::VelvetPianoAudioProcessorEditor (P& p)
    : AudioProcessorEditor (&p), proc (p), presetBar (p), cards (p), keyboard (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (presetBar);
    addAndMakeVisible (cards);
    addAndMakeVisible (keyboard);
    auto& s = p.apvts;
    tone.init (*this, s, "tone", "TONE");                 dynamics.init (*this, s, "dynamics", "DYNAMICS");
    release.init (*this, s, "release", "RELEASE");        mechanics.init (*this, s, "mechanics", "MECHANICS");
    width.init (*this, s, "width", "WIDTH");              reverb.init (*this, s, "reverb", "ROOM");
    felt.init (*this, s, "felt", "FELT");                 age.init (*this, s, "age", "AGE");
    tune.init (*this, s, "tune", "A4 TUNING");            out.init (*this, s, "out", "OUTPUT");
    tone.slider.getProperties().set ("bipolar", true);
    setSize (1120, 670);
    startTimerHz (30);
}

VelvetPianoAudioProcessorEditor::~VelvetPianoAudioProcessorEditor() { stopTimer(); setLookAndFeel (nullptr); }

void VelvetPianoAudioProcessorEditor::timerCallback()
{
    const int mode = (int) proc.getParam ("mode");
    felt.dim (mode == 2);
    age.dim (mode == 3);
    for (auto* k : { &tone, &dynamics, &release, &mechanics, &width, &reverb, &tune, &out }) k->dim (true);
    if (mode != lastMode)
    {
        lastMode = mode;
        const auto c = pv::modeColour (mode);
        for (auto* k : { &tone, &dynamics, &release, &mechanics, &width, &reverb, &felt, &age, &tune, &out })
            k->slider.setAccent (c, velvet::ui::accentB);
        repaint();
    }
}

void VelvetPianoAudioProcessorEditor::paint (juce::Graphics& g)
{
    velvet::paintBackground (g, getLocalBounds().toFloat(), "PIANO");
    // a soft wash of the current piano's colour from the top-right
    const auto c = pv::modeColour (juce::jmax (0, lastMode));
    g.setGradientFill (juce::ColourGradient (c.withAlpha (0.10f), (float) getWidth(), 0.0f, c.withAlpha (0.0f), (float) getWidth() - 520.0f, 0.0f, true));
    g.fillRect (getLocalBounds());
    for (const auto& [t, r] : groups) velvet::paintGroup (g, r, t);
    g.setFont (juce::FontOptions (10.0f));
    g.setColour (juce::Colours::white.withAlpha (0.28f));
    g.drawText ("Grand samples: Salamander Grand Piano by Alexander Holm (CC-BY 3.0)  |  Upright: FreePats Upright KW (CC0)",
                getLocalBounds().removeFromBottom (20).reduced (18, 0), juce::Justification::centredRight);
}

void VelvetPianoAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (18, 0);
    auto header = area.removeFromTop (60).reduced (0, 14);
    presetBar.setBounds (header.removeFromRight (280));
    area.removeFromTop (6);
    cards.setBounds (area.removeFromTop (178));
    area.removeFromTop (14);
    keyboard.setBounds (area.removeFromTop (178));
    area.removeFromTop (14);
    area.removeFromBottom (22);
    auto inner = [] (juce::Rectangle<int> g) { return g.reduced (6, 4).withTrimmedTop (22); };
    auto r = velvet::splitGroups (area, { 4, 2, 2, 2 });
    groups = { { "SOUND", r[0] }, { "SPACE", r[1] }, { "CHARACTER", r[2] }, { "MASTER", r[3] } };
    velvet::placeRow (inner (r[0]), { &tone, &dynamics, &release, &mechanics });
    velvet::placeRow (inner (r[1]), { &width, &reverb });
    velvet::placeRow (inner (r[2]), { &felt, &age });
    velvet::placeRow (inner (r[3]), { &tune, &out });
}
