#include "PluginEditor.h"

VelvetHalfTimeAudioProcessorEditor::VelvetHalfTimeAudioProcessorEditor (VelvetHalfTimeAudioProcessor& p)
    : AudioProcessorEditor (&p),
      processorRef (p),
      loopControl  (*p.apvts.getParameter ("loop"),  VelvetHalfTimeAudioProcessor::loopNames),
      speedControl (*p.apvts.getParameter ("speed"), VelvetHalfTimeAudioProcessor::speedNames),
      modeControl  (*p.apvts.getParameter ("mode"),  VelvetHalfTimeAudioProcessor::modeNames),
      splitControl (*p.apvts.getParameter ("split"), VelvetHalfTimeAudioProcessor::splitNames),
      loopView (p),
      powerOrb (p)
{
    setLookAndFeel (&lnf);

    for (auto* c : { &loopControl, &speedControl, &modeControl, &splitControl })
        addAndMakeVisible (*c);
    loopControl.setFontSize (12.0f);
    splitControl.setFontSize (12.0f);

    addAndMakeVisible (loopView);
    addAndMakeVisible (powerOrb);
    powerAttachment = std::make_unique<APVTS::ButtonAttachment> (processorRef.apvts, "power", powerOrb);

    smoothK = &addKnob ("smooth", "SMOOTH");
    grainK  = &addKnob ("grain", "GRAIN");
    fadeK   = &addKnob ("fade", "FADE");
    splitK  = &addKnob ("splitfreq", "SPLIT FREQ");
    lowK    = &addKnob ("lowcut", "LOW CUT");
    highK   = &addKnob ("highcut", "HIGH CUT");
    mixK    = &addKnob ("mix", "MIX");
    outK    = &addKnob ("output", "OUTPUT");

    groups = { Group { "TIME", {} }, Group { "BAND SPLIT", {} }, Group { "TONE", {} }, Group { "OUTPUT", {} } };

    setSize (1000, 640);
    startTimerHz (30);
}

VelvetHalfTimeAudioProcessorEditor::~VelvetHalfTimeAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

VelvetHalfTimeAudioProcessorEditor::Knob& VelvetHalfTimeAudioProcessorEditor::addKnob (const char* id, const char* name)
{
    auto k = std::make_unique<Knob>();
    k->label.setText (name, juce::dontSendNotification);
    k->label.setJustificationType (juce::Justification::centred);
    k->label.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    k->label.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.55f));
    addAndMakeVisible (k->slider);
    addAndMakeVisible (k->label);
    k->attachment = std::make_unique<APVTS::SliderAttachment> (processorRef.apvts, id, k->slider);
    if (auto* param = processorRef.apvts.getParameter (id))
        k->slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    knobs.push_back (std::move (k));
    return *knobs.back();
}

void VelvetHalfTimeAudioProcessorEditor::timerCallback()
{
    // Dim controls that do nothing in the current mode
    const bool keep = (int) processorRef.getParam ("mode") == 1;
    const bool split = (int) processorRef.getParam ("split") != 0;
    grainAlpha += ((keep ? 1.0f : 0.3f) - grainAlpha) * 0.25f;
    splitAlpha += ((split ? 1.0f : 0.3f) - splitAlpha) * 0.25f;
    grainK->slider.setAlpha (grainAlpha); grainK->label.setAlpha (grainAlpha);
    splitK->slider.setAlpha (splitAlpha); splitK->label.setAlpha (splitAlpha);
}

void VelvetHalfTimeAudioProcessorEditor::paint (juce::Graphics& g)
{
    using namespace velvet::ui;
    const auto b = getLocalBounds().toFloat();

    g.setGradientFill (juce::ColourGradient (velvet::ui::bgTop, 0.0f, 0.0f, velvet::ui::bgBottom, 0.0f, b.getHeight(), false));
    g.fillAll();
    g.setGradientFill (juce::ColourGradient (accentA.withAlpha (0.13f), 0.0f, 0.0f, accentA.withAlpha (0.0f), 460.0f, 0.0f, true));
    g.fillRect (b);
    g.setGradientFill (juce::ColourGradient (accentB.withAlpha (0.08f), b.getRight(), b.getBottom(),
                                             accentB.withAlpha (0.0f), b.getRight() - 520.0f, b.getBottom(), true));
    g.fillRect (b);

    juce::AttributedString title;
    title.append ("VELVET ", juce::FontOptions (26.0f, juce::Font::bold), accentA);
    title.append ("HALFTIME", juce::FontOptions (26.0f, juce::Font::plain), juce::Colours::white.withAlpha (0.85f));
    title.setJustification (juce::Justification::centredLeft);
    title.draw (g, juce::Rectangle<float> (24.0f, 8.0f, 360.0f, 44.0f));

    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.setColour (juce::Colours::white.withAlpha (0.45f));
    g.drawText ("MODE",  modeControl.getBounds().translated (-56, 0).withWidth (50), juce::Justification::centredRight);
    g.drawText ("LOOP",  loopControl.getBounds().translated (0, -18).withHeight (16), juce::Justification::centredLeft);
    g.drawText ("SPEED", speedControl.getBounds().translated (0, -18).withHeight (16), juce::Justification::centredLeft);

    for (const auto& grp : groups)
    {
        const auto r = grp.bounds.toFloat();
        g.setColour (juce::Colours::white.withAlpha (0.025f));
        g.fillRoundedRectangle (r, 12.0f);
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.drawRoundedRectangle (r, 12.0f, 1.0f);
        g.setColour (accentA.withAlpha (0.8f));
        g.drawText (grp.title, r.withHeight (22.0f).translated (12.0f, 4.0f), juce::Justification::centredLeft);
    }
}

void VelvetHalfTimeAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (18, 0);

    auto header = area.removeFromTop (60).reduced (0, 14);
    modeControl.setBounds (header.removeFromRight (240));

    area.removeFromTop (18);
    auto row = area.removeFromTop (34);
    speedControl.setBounds (row.removeFromRight (230));
    row.removeFromRight (24);
    loopControl.setBounds (row);

    area.removeFromTop (14);
    auto middle = area.removeFromTop (290);
    powerOrb.setBounds (middle.removeFromRight (290));
    middle.removeFromRight (10);
    loopView.setBounds (middle);

    area.removeFromTop (14);
    auto bottom = area.removeFromTop (getHeight() - area.getY() - 16);

    // Groups: TIME (3 knobs) | BAND SPLIT (selector + knob) | TONE (2) | OUTPUT (2)
    const int units = 3 * 100 + 220 + 2 * 100 + 2 * 100;
    const int gap = 10;
    const float scale = (float) (bottom.getWidth() - 3 * gap) / (float) units;
    const int widths[4] = { juce::roundToInt (300 * scale), juce::roundToInt (220 * scale), juce::roundToInt (200 * scale), 0 };
    for (int i = 0; i < 4; ++i)
    {
        groups[(size_t) i].bounds = (i == 3) ? bottom : bottom.removeFromLeft (widths[i]);
        bottom.removeFromLeft (gap);
    }

    auto placeKnobs = [] (juce::Rectangle<int> r, std::initializer_list<Knob*> ks)
    {
        const int kw = r.getWidth() / (int) ks.size();
        for (auto* k : ks)
        {
            auto cell = r.removeFromLeft (kw);
            k->label.setBounds (cell.removeFromTop (16));
            k->slider.setBounds (cell);
        }
    };

    placeKnobs (groups[0].bounds.reduced (8, 6).withTrimmedTop (20), { smoothK, grainK, fadeK });
    {
        auto r = groups[1].bounds.reduced (10, 6).withTrimmedTop (20);
        auto left = r.removeFromLeft (r.getWidth() / 2);
        splitControl.setBounds (left.withSizeKeepingCentre (left.getWidth() - 6, 30).translated (0, -6));
        placeKnobs (r, { splitK });
    }
    placeKnobs (groups[2].bounds.reduced (8, 6).withTrimmedTop (20), { lowK, highK });
    placeKnobs (groups[3].bounds.reduced (8, 6).withTrimmedTop (20), { mixK, outK });
}
