#include "PluginEditor.h"

VelvetLimitAudioProcessorEditor::VelvetLimitAudioProcessorEditor (VelvetLimitAudioProcessor& p)
    : AudioProcessorEditor (&p),
      processorRef (p),
      history (p, lnf),
      loudness (p, lnf),
      styleControl (*p.apvts.getParameter ("style"), VelvetLimitAudioProcessor::styleNames, lnf),
      presetBar (p, lnf),
      autoRelChip  (*p.apvts.getParameter ("autorel"),  "AUTO RELEASE", lnf),
      truePeakChip (*p.apvts.getParameter ("truepeak"), "TRUE PEAK",    lnf),
      matchChip    (*p.apvts.getParameter ("match"),    "LEVEL MATCH",  lnf),
      deltaChip    (*p.apvts.getParameter ("delta"),    "DELTA",        lnf)
{
    setLookAndFeel (&lnf);

    for (juce::Component* c : { (juce::Component*) &history, (juce::Component*) &loudness, (juce::Component*) &styleControl,
                                (juce::Component*) &presetBar, (juce::Component*) &autoRelChip, (juce::Component*) &truePeakChip,
                                (juce::Component*) &matchChip, (juce::Component*) &deltaChip })
        addAndMakeVisible (c);

    styleControl.setFontSize (11.5f);

    struct Info { const char* id; const char* name; const char* suffix; };
    const Info infos[] = {
        { "gain",    "GAIN",        " dB"   },
        { "ceiling", "CEILING",     " dBTP" },
        { "release", "RELEASE",     " ms"   },
        { "clip",    "CLIP",        " %"    },
        { "link",    "STEREO LINK", " %"    },
    };

    for (const auto& info : infos)
    {
        auto k = std::make_unique<Knob>();
        k->slider.setTextValueSuffix (info.suffix);
        k->label.setText (info.name, juce::dontSendNotification);
        k->label.setJustificationType (juce::Justification::centred);
        k->label.setFont (juce::FontOptions (11.5f, juce::Font::bold));
        k->label.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.55f));
        addAndMakeVisible (k->slider);
        addAndMakeVisible (k->label);
        k->attachment = std::make_unique<APVTS::SliderAttachment> (processorRef.apvts, info.id, k->slider);
        if (auto* param = processorRef.apvts.getParameter (info.id))
            k->slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
        knobs.push_back (std::move (k));
    }
    knobs[0]->slider.setNumDecimalPlacesToDisplay (1);
    knobs[1]->slider.setNumDecimalPlacesToDisplay (1);

    setSize (1000, 660);
}

VelvetLimitAudioProcessorEditor::~VelvetLimitAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void VelvetLimitAudioProcessorEditor::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setGradientFill (juce::ColourGradient (velvet::ui::bgTop, 0.0f, 0.0f, velvet::ui::bgBottom, 0.0f, b.getHeight(), false));
    g.fillAll();
    g.setGradientFill (juce::ColourGradient (lnf.accent.withAlpha (0.12f), 0.0f, 0.0f, lnf.accent.withAlpha (0.0f), 420.0f, 0.0f, true));
    g.fillRect (b);
    g.setGradientFill (juce::ColourGradient (lnf.accent2.withAlpha (0.07f), b.getRight(), b.getBottom(),
                                             lnf.accent2.withAlpha (0.0f), b.getRight() - 480.0f, b.getBottom(), true));
    g.fillRect (b);

    juce::AttributedString title;
    title.append ("VELVET ", juce::FontOptions (26.0f, juce::Font::bold), lnf.accent);
    title.append ("LIMIT",   juce::FontOptions (26.0f, juce::Font::plain), juce::Colours::white.withAlpha (0.85f));
    title.setJustification (juce::Justification::centredLeft);
    title.draw (g, juce::Rectangle<float> (24.0f, 10.0f, 300.0f, 44.0f));

    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.setColour (juce::Colours::white.withAlpha (0.45f));
    g.drawText ("STYLE", styleControl.getBounds().translated (0, -16).withHeight (14), juce::Justification::centredLeft);

    auto knobPanel = juce::Rectangle<float> (18.0f, (float) history.getBottom() + 12.0f,
                                             b.getWidth() - 36.0f, b.getHeight() - (float) history.getBottom() - 30.0f);
    g.setColour (juce::Colours::white.withAlpha (0.025f));
    g.fillRoundedRectangle (knobPanel, 14.0f);
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    g.drawRoundedRectangle (knobPanel, 14.0f, 1.0f);
}

void VelvetLimitAudioProcessorEditor::resized()
{
    auto area = getLocalBounds();

    auto header = area.removeFromTop (78).reduced (18, 10);
    header.removeFromTop (14);
    styleControl.setBounds (header.removeFromRight (440).reduced (0, 4));
    presetBar.setBounds (header.withSizeKeepingCentre (250, 36).translated (40, 0));

    auto main = area.removeFromTop (330).reduced (18, 0);
    loudness.setBounds (main.removeFromRight (318));
    main.removeFromRight (12);
    history.setBounds (main);

    // bottom: five knobs and four switches
    auto bottom = area.withTrimmedTop (22).reduced (40, 20);
    auto chips = bottom.removeFromRight (170);
    const int chipH = 30, gap = (chips.getHeight() - 4 * chipH) / 5;
    int y = chips.getY() + gap;
    for (auto* c : { &autoRelChip, &truePeakChip, &matchChip, &deltaChip })
    {
        c->setBounds (chips.getX(), y, chips.getWidth(), chipH);
        y += chipH + gap;
    }

    bottom.removeFromRight (20);
    const int colW = bottom.getWidth() / (int) knobs.size();
    for (int i = 0; i < (int) knobs.size(); ++i)
    {
        juce::Rectangle<int> cell (bottom.getX() + i * colW, bottom.getY(), colW, bottom.getHeight());
        cell.reduce (8, 0);
        knobs[(size_t) i]->label.setBounds (cell.removeFromTop (16));
        knobs[(size_t) i]->slider.setBounds (cell);
    }
}
