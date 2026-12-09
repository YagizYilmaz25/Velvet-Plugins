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

VelvetReverbAudioProcessorEditor::VelvetReverbAudioProcessorEditor (VelvetReverbAudioProcessor& p)
    : AudioProcessorEditor (&p),
      processorRef (p),
      display (p, lnf),
      modeControl  (*p.apvts.getParameter ("mode"),  VelvetReverbAudioProcessor::modeNames,  lnf),
      colorControl (*p.apvts.getParameter ("color"), VelvetReverbAudioProcessor::colorNames, lnf),
      syncControl  (*p.apvts.getParameter ("pdsync"), VelvetReverbAudioProcessor::syncNames, lnf),
      presetBar (p, lnf),
      freezeButton (lnf)
{
    // Start directly on the current colour theme
    const auto theme = velvet::ui::themeFor ((int) processorRef.get ("color"));
    lnf.accent  = theme.accent;
    lnf.accent2 = theme.accent2;
    setLookAndFeel (&lnf);

    addAndMakeVisible (display);
    addAndMakeVisible (modeControl);
    addAndMakeVisible (colorControl);
    addAndMakeVisible (syncControl);
    addAndMakeVisible (presetBar);
    addAndMakeVisible (freezeButton);
    freezeAttachment = std::make_unique<APVTS::ButtonAttachment> (processorRef.apvts, "freeze", freezeButton);

    struct Info { const char* id; const char* name; const char* suffix; };
    const Info infos[] = {
        // Row 1: space and motion
        { "decay",     "DECAY",      " s"  },
        { "size",      "SIZE",       " %"  },
        { "predelay",  "PRE-DELAY",  " ms" },
        { "diffusion", "DIFFUSION",  " %"  },
        { "earlylate", "EARLY/LATE", " %"  },
        { "moddepth",  "MOD DEPTH",  " %"  },
        { "modrate",   "MOD RATE",   " Hz" },
        { "width",     "WIDTH",      " %"  },
        // Row 2: tone, dynamics, output
        { "bassmult",  "BASS MULT",  " x"  },
        { "bassx",     "BASS X",     " Hz" },
        { "hidamp",    "HIGH DAMP",  " Hz" },
        { "lowcut",    "LOW CUT",    " Hz" },
        { "highcut",   "HIGH CUT",   " Hz" },
        { "duck",      "DUCKING",    " %"  },
        { "duckrel",   "DUCK REL",   " ms" },
        { "mix",       "MIX",        " %"  },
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

    setSize (1000, 660);
    startTimerHz (60);
}

VelvetReverbAudioProcessorEditor::~VelvetReverbAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void VelvetReverbAudioProcessorEditor::timerCallback()
{
    // Smooth colour-theme transition when the Color mode changes
    const auto target = velvet::ui::themeFor ((int) processorRef.get ("color"));

    if (! coloursClose (lnf.accent, target.accent) || ! coloursClose (lnf.accent2, target.accent2))
    {
        lnf.accent  = lnf.accent.interpolatedWith  (target.accent,  0.12f);
        lnf.accent2 = lnf.accent2.interpolatedWith (target.accent2, 0.12f);

        if (coloursClose (lnf.accent, target.accent) && coloursClose (lnf.accent2, target.accent2))
        {
            lnf.accent  = target.accent;
            lnf.accent2 = target.accent2;
        }

        repaint();
    }
}

void VelvetReverbAudioProcessorEditor::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();

    g.setGradientFill (juce::ColourGradient (velvet::ui::bgTop, 0.0f, 0.0f,
                                             velvet::ui::bgBottom, 0.0f, b.getHeight(), false));
    g.fillAll();

    // Soft colour glows in the corners
    g.setGradientFill (juce::ColourGradient (lnf.accent.withAlpha (0.13f), 0.0f, 0.0f,
                                             lnf.accent.withAlpha (0.0f), 420.0f, 0.0f, true));
    g.fillRect (b);
    g.setGradientFill (juce::ColourGradient (lnf.accent2.withAlpha (0.08f), b.getRight(), b.getBottom(),
                                             lnf.accent2.withAlpha (0.0f), b.getRight() - 480.0f, b.getBottom(), true));
    g.fillRect (b);

    // Title
    juce::AttributedString title;
    title.append ("VELVET ", juce::FontOptions (26.0f, juce::Font::bold), lnf.accent);
    title.append ("REVERB",  juce::FontOptions (26.0f, juce::Font::plain), juce::Colours::white.withAlpha (0.85f));
    title.setJustification (juce::Justification::centredLeft);
    title.draw (g, juce::Rectangle<float> (24.0f, 10.0f, 360.0f, 44.0f));

    // Section captions
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.setColour (juce::Colours::white.withAlpha (0.45f));
    g.drawText ("MODE",  modeControl.getBounds().translated (-58, 0).withWidth (52),  juce::Justification::centredRight);
    g.drawText ("COLOR", colorControl.getBounds().translated (-58, 0).withWidth (52), juce::Justification::centredRight);
    g.drawText ("PRE-DELAY SYNC", syncControl.getBounds().translated (0, -16).withHeight (14), juce::Justification::centredLeft);

    // Knob section panel
    auto knobPanel = juce::Rectangle<float> (18.0f, (float) display.getBottom() + 12.0f,
                                             b.getWidth() - 36.0f, b.getHeight() - (float) display.getBottom() - 30.0f);
    g.setColour (juce::Colours::white.withAlpha (0.025f));
    g.fillRoundedRectangle (knobPanel, 14.0f);
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    g.drawRoundedRectangle (knobPanel, 14.0f, 1.0f);
}

void VelvetReverbAudioProcessorEditor::resized()
{
    auto area = getLocalBounds();

    // Header: title (painted) + freeze
    auto header = area.removeFromTop (64).reduced (18, 12);
    freezeButton.setBounds (header.removeFromRight (140));
    presetBar.setBounds (header.withSizeKeepingCentre (300, 36).translated (40, 0));

    // Selectors
    auto selectors = area.removeFromTop (52).reduced (18, 5).withTrimmedTop (8);
    selectors.removeFromLeft (52);
    modeControl.setBounds (selectors.removeFromLeft (300));
    selectors.removeFromLeft (70);
    colorControl.setBounds (selectors.removeFromLeft (300));
    selectors.removeFromLeft (24);
    syncControl.setBounds (selectors);
    syncControl.setFontSize (11.5f);

    // Display
    area.removeFromTop (8);
    display.setBounds (area.removeFromTop (190).reduced (18, 0));

    // Knobs: two rows of eight
    auto knobArea = area.withTrimmedTop (18).reduced (28, 14);
    const int cols = 8;
    const int rowH = knobArea.getHeight() / 2;
    const int colW = knobArea.getWidth() / cols;

    for (int i = 0; i < (int) knobs.size(); ++i)
    {
        const int r = i < cols ? 0 : 1;
        const int c = i < cols ? i : i - cols;
        const int xOffset = 0;

        juce::Rectangle<int> cell (knobArea.getX() + xOffset + c * colW, knobArea.getY() + r * rowH, colW, rowH);
        cell.reduce (4, 6);

        knobs[(size_t) i]->label.setBounds (cell.removeFromTop (16));
        knobs[(size_t) i]->slider.setBounds (cell);
    }
}
