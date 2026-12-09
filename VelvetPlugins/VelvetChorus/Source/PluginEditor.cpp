#include "PluginEditor.h"

using P = VelvetChorusAudioProcessor;

VelvetChorusAudioProcessorEditor::VelvetChorusAudioProcessorEditor (P& p)
    : AudioProcessorEditor (&p), proc (p),
      modeControl (*p.apvts.getParameter ("mode"), P::modeNames),
      presetBar (p), view (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (modeControl);
    addAndMakeVisible (presetBar);
    addAndMakeVisible (view);
    modeControl.setFontSize (12.5f);

    auto& s = p.apvts;
    rate.init (*this, s, "rate", "RATE");        depth.init (*this, s, "depth", "DEPTH");
    feedback.init (*this, s, "feedback", "FEEDBACK");
    tone.init (*this, s, "tone", "TONE");        bassKeep.init (*this, s, "bassmono", "BASS KEEP");
    vintage.init (*this, s, "vintage", "VINTAGE");
    width.init (*this, s, "width", "WIDTH");     detune.init (*this, s, "detune", "DETUNE");
    mix.init (*this, s, "mix", "MIX");           output.init (*this, s, "output", "OUTPUT");
    feedback.slider.getProperties().set ("bipolar", true);
    vintage.slider.setAccent (juce::Colour (0xfff783ac), velvet::ui::accentA);

    setSize (1040, 640);
    startTimerHz (30);
}

VelvetChorusAudioProcessorEditor::~VelvetChorusAudioProcessorEditor() { stopTimer(); setLookAndFeel (nullptr); }

void VelvetChorusAudioProcessorEditor::timerCallback()
{
    const bool wide = (int) proc.getParam ("mode") == 5;
    for (auto* k : { &tone, &bassKeep, &vintage, &width, &mix, &output, &feedback }) k->dim (true);
    rate.dim (! wide); depth.dim (! wide);
    detune.dim (wide);
}

void VelvetChorusAudioProcessorEditor::paint (juce::Graphics& g)
{
    velvet::paintBackground (g, getLocalBounds().toFloat(), "CHORUS");
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.setColour (juce::Colours::white.withAlpha (0.45f));
    g.drawText ("MODE", modeControl.getBounds().translated (0, -18).withHeight (16), juce::Justification::centredLeft);
    for (const auto& [t, r] : groups) velvet::paintGroup (g, r, t);
}

void VelvetChorusAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (18, 0);
    auto header = area.removeFromTop (60).reduced (0, 14);
    presetBar.setBounds (header.removeFromRight (300));

    area.removeFromTop (18);
    modeControl.setBounds (area.removeFromTop (36));
    area.removeFromTop (14);
    view.setBounds (area.removeFromTop (250));
    area.removeFromTop (14);
    auto bottom = area.removeFromTop (getHeight() - area.getY() - 16);

    auto r = velvet::splitGroups (bottom, { 3, 3, 2, 2 });
    groups = { { "MODULATION", r[0] }, { "TONE", r[1] }, { "STEREO", r[2] }, { "OUTPUT", r[3] } };
    auto inner = [] (juce::Rectangle<int> g) { return g.reduced (6, 6).withTrimmedTop (24); };
    velvet::placeRow (inner (r[0]), { &rate, &depth, &feedback });
    velvet::placeRow (inner (r[1]), { &tone, &bassKeep, &vintage });
    velvet::placeRow (inner (r[2]), { &width, &detune });
    velvet::placeRow (inner (r[3]), { &mix, &output });
}
