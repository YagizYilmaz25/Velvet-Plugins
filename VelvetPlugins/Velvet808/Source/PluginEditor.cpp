#include "PluginEditor.h"

namespace
{
    bool coloursClose (juce::Colour a, juce::Colour b)
    {
        return std::abs ((int) a.getRed()   - (int) b.getRed())   <= 2
            && std::abs ((int) a.getGreen() - (int) b.getGreen()) <= 2
            && std::abs ((int) a.getBlue()  - (int) b.getBlue())  <= 2;
    }

    constexpr int kCols = 6;
    const char* kRowNames[3] = { "BODY", "ENVELOPE  &  GLIDE", "DIRT  &  OUTPUT" };
}

Velvet808AudioProcessorEditor::Velvet808AudioProcessorEditor (Velvet808AudioProcessor& p)
    : AudioProcessorEditor (&p),
      processorRef (p),
      display (p, lnf),
      driveTypeControl (*p.apvts.getParameter ("drivetype"), Velvet808AudioProcessor::driveTypeNames, lnf),
      glideModeControl (*p.apvts.getParameter ("glidemode"), Velvet808AudioProcessor::glideModeNames, lnf),
      presetBar (p, lnf),
      keyboard (p)
{
    const auto theme = velvet::ui::themeFor ((int) processorRef.get ("drivetype"));
    lnf.accent  = theme.accent;
    lnf.accent2 = theme.accent2;
    keyboard.setAccent (lnf.accent);
    setLookAndFeel (&lnf);

    addAndMakeVisible (display);
    addAndMakeVisible (driveTypeControl);
    addAndMakeVisible (glideModeControl);
    addAndMakeVisible (presetBar);
    addAndMakeVisible (keyboard);

    struct Info { const char* id; const char* name; const char* suffix; };
    const Info infos[] = {
        // Row 1: the body of the 808
        { "tune",      "TUNE",       " st" },
        { "fine",      "FINE",       " ct" },
        { "punch",     "PUNCH",      " st" },
        { "punchtime", "PUNCH TIME", " ms" },
        { "click",     "CLICK",      " %"  },
        { "drop",      "TAIL DROP",  " st" },
        // Row 2: envelope and glide
        { "attack",    "ATTACK",     " ms" },
        { "decay",     "DECAY",      " ms" },
        { "sustain",   "SUSTAIN",    " %"  },
        { "release",   "RELEASE",    " ms" },
        { "glide",     "GLIDE",      " ms" },
        { "bend",      "BEND RANGE", " st" },
        // Row 3: dirt and output
        { "drive",     "DRIVE",      " %"  },
        { "tone",      "TONE",       " Hz" },
        { "sub",       "SUB",        " %"  },
        { "velocity",  "VELOCITY",   " %"  },
        { "output",    "OUTPUT",     " dB" },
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

    setSize (1000, 800);
    startTimerHz (30);
}

Velvet808AudioProcessorEditor::~Velvet808AudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void Velvet808AudioProcessorEditor::timerCallback()
{
    // GLIDE does nothing when the glide mode is Off; DECAY does nothing at full sustain
    const bool glideOn = (int) processorRef.get ("glidemode") != 2;
    const bool decayOn = processorRef.get ("sustain") < 99.9f;
    for (auto& k : knobs)
    {
        if (k->id == "glide")  { k->slider.setAlpha (glideOn ? 1.0f : 0.35f); k->label.setAlpha (glideOn ? 1.0f : 0.5f); }
        if (k->id == "decay")  { k->slider.setAlpha (decayOn ? 1.0f : 0.35f); k->label.setAlpha (decayOn ? 1.0f : 0.5f); }
    }

    // Smooth colour change when the drive type changes
    const auto target = velvet::ui::themeFor ((int) processorRef.get ("drivetype"));
    if (! coloursClose (lnf.accent, target.accent) || ! coloursClose (lnf.accent2, target.accent2))
    {
        lnf.accent  = lnf.accent.interpolatedWith  (target.accent,  0.2f);
        lnf.accent2 = lnf.accent2.interpolatedWith (target.accent2, 0.2f);
        if (coloursClose (lnf.accent, target.accent) && coloursClose (lnf.accent2, target.accent2))
        {
            lnf.accent  = target.accent;
            lnf.accent2 = target.accent2;
        }
        keyboard.setAccent (lnf.accent);
        repaint();
    }
}

void Velvet808AudioProcessorEditor::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();

    g.setGradientFill (juce::ColourGradient (velvet::ui::bgTop, 0.0f, 0.0f,
                                             velvet::ui::bgBottom, 0.0f, b.getHeight(), false));
    g.fillAll();

    g.setGradientFill (juce::ColourGradient (lnf.accent.withAlpha (0.13f), 0.0f, 0.0f,
                                             lnf.accent.withAlpha (0.0f), 420.0f, 0.0f, true));
    g.fillRect (b);
    g.setGradientFill (juce::ColourGradient (lnf.accent2.withAlpha (0.07f), b.getRight(), b.getBottom(),
                                             lnf.accent2.withAlpha (0.0f), b.getRight() - 480.0f, b.getBottom(), true));
    g.fillRect (b);

    // Title
    juce::AttributedString title;
    title.append ("VELVET ", juce::FontOptions (26.0f, juce::Font::bold), lnf.accent);
    title.append ("808",     juce::FontOptions (26.0f, juce::Font::plain), juce::Colours::white.withAlpha (0.85f));
    title.setJustification (juce::Justification::centredLeft);
    title.draw (g, juce::Rectangle<float> (24.0f, 10.0f, 300.0f, 44.0f));

    // Selector captions
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.setColour (juce::Colours::white.withAlpha (0.45f));
    g.drawText ("DRIVE TYPE", driveTypeControl.getBounds().translated (-86, 0).withWidth (80), juce::Justification::centredRight);
    g.drawText ("GLIDE",      glideModeControl.getBounds().translated (-62, 0).withWidth (56), juce::Justification::centredRight);

    // Knob rows
    for (int r = 0; r < 3; ++r)
    {
        const auto row = rowAreas[(size_t) r].toFloat();
        g.setColour (juce::Colours::white.withAlpha (0.025f));
        g.fillRoundedRectangle (row, 12.0f);
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.drawRoundedRectangle (row, 12.0f, 1.0f);

        g.setColour (lnf.accent.withAlpha (0.8f));
        g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        g.saveState();
        g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi, row.getX() + 14.0f, row.getCentreY()));
        g.drawText (kRowNames[r], juce::Rectangle<float> (row.getX() + 14.0f - row.getHeight() * 0.5f, row.getCentreY() - 8.0f, row.getHeight(), 16.0f),
                    juce::Justification::centred);
        g.restoreState();
    }
}

void Velvet808AudioProcessorEditor::resized()
{
    auto area = getLocalBounds();

    // Header: title (painted), presets
    auto header = area.removeFromTop (64).reduced (18, 12);
    presetBar.setBounds (header.withSizeKeepingCentre (300, 36).translated (60, 0));

    // Selectors
    auto selectors = area.removeFromTop (48).reduced (18, 6);
    selectors.removeFromLeft (90);
    driveTypeControl.setBounds (selectors.removeFromLeft (420));
    selectors.removeFromLeft (80);
    glideModeControl.setBounds (selectors.removeFromLeft (300));

    area.removeFromTop (6);
    display.setBounds (area.removeFromTop (180).reduced (18, 0));

    // Keyboard at the bottom
    keyboard.setBounds (area.removeFromBottom (74).reduced (18, 8));
    keyboard.setKeyWidth ((float) keyboard.getWidth() / 36.0f);

    // Three knob rows of six
    auto knobArea = area.reduced (18, 8);
    const int rowH = knobArea.getHeight() / 3;
    for (int r = 0; r < 3; ++r)
        rowAreas[(size_t) r] = juce::Rectangle<int> (knobArea.getX(), knobArea.getY() + r * rowH, knobArea.getWidth(), rowH).reduced (0, 4);

    for (int i = 0; i < (int) knobs.size(); ++i)
    {
        const int r = i / kCols, c = i % kCols;
        auto row = rowAreas[(size_t) r].withTrimmedLeft (34).reduced (10, 4);
        const int colW = row.getWidth() / kCols;
        juce::Rectangle<int> cell (row.getX() + c * colW, row.getY(), colW, row.getHeight());
        cell.reduce (12, 2);
        knobs[(size_t) i]->label.setBounds (cell.removeFromTop (16));
        knobs[(size_t) i]->slider.setBounds (cell);
    }
}
