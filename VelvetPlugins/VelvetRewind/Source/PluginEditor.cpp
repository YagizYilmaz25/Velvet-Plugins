#include "PluginEditor.h"

namespace
{
    bool coloursClose (juce::Colour a, juce::Colour b)
    {
        return std::abs ((int) a.getRed()   - (int) b.getRed())   <= 2
            && std::abs ((int) a.getGreen() - (int) b.getGreen()) <= 2
            && std::abs ((int) a.getBlue()  - (int) b.getBlue())  <= 2;
    }
}

VelvetRewindAudioProcessorEditor::VelvetRewindAudioProcessorEditor (VelvetRewindAudioProcessor& p)
    : AudioProcessorEditor (&p),
      processorRef (p),
      display (p, lnf),
      modeControl  (*p.apvts.getParameter ("mode"),  VelvetRewindAudioProcessor::modeNames,  lnf),
      spaceControl (*p.apvts.getParameter ("space"), VelvetRewindAudioProcessor::spaceNames, lnf),
      colorControl (*p.apvts.getParameter ("color"), VelvetRewindAudioProcessor::colorNames, lnf),
      syncControl  (*p.apvts.getParameter ("sync"),  VelvetRewindAudioProcessor::syncNames,  lnf),
      presetBar (p, lnf)
{
    const auto theme = velvet::ui::themeFor ((int) processorRef.get ("color"));
    lnf.accent  = theme.accent;
    lnf.accent2 = theme.accent2;
    setLookAndFeel (&lnf);

    addAndMakeVisible (display);
    addAndMakeVisible (modeControl);
    addAndMakeVisible (spaceControl);
    addAndMakeVisible (colorControl);
    addAndMakeVisible (syncControl);
    addAndMakeVisible (presetBar);

    struct Info { const char* id; const char* name; const char* suffix; };
    const Info infos[] = {
        // Row 1: the swell and its space
        { "length",    "LENGTH",    " ms" },
        { "shape",     "SHAPE",     " %"  },
        { "size",      "SIZE",      " %"  },
        { "diffusion", "DIFFUSION", " %"  },
        { "motion",    "MOTION",    " %"  },
        { "damp",      "DAMP",      " Hz" },
        // Row 2: tail, dynamics, tone, output
        { "tail",      "TAIL",      " %"  },
        { "duck",      "DUCKING",   " %"  },
        { "lowcut",    "LOW CUT",   " Hz" },
        { "highcut",   "HIGH CUT",  " Hz" },
        { "width",     "WIDTH",     " %"  },
        { "mix",       "MIX",       " %"  },
    };

    for (const auto& info : infos)
    {
        auto k = std::make_unique<Knob>();
        k->id = info.id;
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

    setSize (1000, 660);
    startTimerHz (30);
}

VelvetRewindAudioProcessorEditor::~VelvetRewindAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void VelvetRewindAudioProcessorEditor::timerCallback()
{
    // LENGTH is used only when SYNC is Free
    const bool free = (int) processorRef.get ("sync") == 0;
    for (auto& k : knobs)
        if (k->id == "length")
        {
            k->slider.setAlpha (free ? 1.0f : 0.35f);
            k->label.setText (free ? "LENGTH" : "LENGTH (SYNC)", juce::dontSendNotification);
        }

    // Smooth colour-theme transition when the Color mode changes
    const auto target = velvet::ui::themeFor ((int) processorRef.get ("color"));

    if (! coloursClose (lnf.accent, target.accent) || ! coloursClose (lnf.accent2, target.accent2))
    {
        lnf.accent  = lnf.accent.interpolatedWith  (target.accent,  0.2f);
        lnf.accent2 = lnf.accent2.interpolatedWith (target.accent2, 0.2f);

        if (coloursClose (lnf.accent, target.accent) && coloursClose (lnf.accent2, target.accent2))
        {
            lnf.accent  = target.accent;
            lnf.accent2 = target.accent2;
        }

        repaint();
    }
}

void VelvetRewindAudioProcessorEditor::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();

    g.setGradientFill (juce::ColourGradient (velvet::ui::bgTop, 0.0f, 0.0f,
                                             velvet::ui::bgBottom, 0.0f, b.getHeight(), false));
    g.fillAll();

    g.setGradientFill (juce::ColourGradient (lnf.accent.withAlpha (0.13f), 0.0f, 0.0f,
                                             lnf.accent.withAlpha (0.0f), 420.0f, 0.0f, true));
    g.fillRect (b);
    g.setGradientFill (juce::ColourGradient (lnf.accent2.withAlpha (0.08f), b.getRight(), b.getBottom(),
                                             lnf.accent2.withAlpha (0.0f), b.getRight() - 480.0f, b.getBottom(), true));
    g.fillRect (b);

    // Title
    juce::AttributedString title;
    title.append ("VELVET ", juce::FontOptions (26.0f, juce::Font::bold), lnf.accent);
    title.append ("REWIND",  juce::FontOptions (26.0f, juce::Font::plain), juce::Colours::white.withAlpha (0.85f));
    title.setJustification (juce::Justification::centredLeft);
    title.draw (g, juce::Rectangle<float> (24.0f, 10.0f, 360.0f, 44.0f));

    // Section captions
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.setColour (juce::Colours::white.withAlpha (0.45f));
    g.drawText ("SPACE", spaceControl.getBounds().translated (-58, 0).withWidth (52), juce::Justification::centredRight);
    g.drawText ("COLOR", colorControl.getBounds().translated (-58, 0).withWidth (52), juce::Justification::centredRight);
    g.drawText ("LENGTH SYNC", syncControl.getBounds().translated (0, -16).withHeight (14), juce::Justification::centredLeft);

    auto knobPanel = juce::Rectangle<float> (18.0f, (float) display.getBottom() + 12.0f,
                                             b.getWidth() - 36.0f, b.getHeight() - (float) display.getBottom() - 30.0f);
    g.setColour (juce::Colours::white.withAlpha (0.025f));
    g.fillRoundedRectangle (knobPanel, 14.0f);
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    g.drawRoundedRectangle (knobPanel, 14.0f, 1.0f);
}

void VelvetRewindAudioProcessorEditor::resized()
{
    auto area = getLocalBounds();

    // Header: title (painted), presets, mode
    auto header = area.removeFromTop (64).reduced (18, 12);
    modeControl.setBounds (header.removeFromRight (230).reduced (0, 2));
    presetBar.setBounds (header.withSizeKeepingCentre (280, 36).translated (70, 0));

    // Selectors
    auto selectors = area.removeFromTop (52).reduced (18, 5).withTrimmedTop (8);
    selectors.removeFromLeft (52);
    spaceControl.setBounds (selectors.removeFromLeft (290));
    selectors.removeFromLeft (70);
    colorControl.setBounds (selectors.removeFromLeft (290));
    selectors.removeFromLeft (20);
    syncControl.setBounds (selectors);
    syncControl.setFontSize (11.0f);

    area.removeFromTop (8);
    display.setBounds (area.removeFromTop (190).reduced (18, 0));

    // Knobs: two rows of six
    auto knobArea = area.withTrimmedTop (18).reduced (60, 14);
    const int cols = 6;
    const int rowH = knobArea.getHeight() / 2;
    const int colW = knobArea.getWidth() / cols;

    for (int i = 0; i < (int) knobs.size(); ++i)
    {
        const int r = i / cols, c = i % cols;
        juce::Rectangle<int> cell (knobArea.getX() + c * colW, knobArea.getY() + r * rowH, colW, rowH);
        cell.reduce (10, 6);
        knobs[(size_t) i]->label.setBounds (cell.removeFromTop (16));
        knobs[(size_t) i]->slider.setBounds (cell);
    }
}
