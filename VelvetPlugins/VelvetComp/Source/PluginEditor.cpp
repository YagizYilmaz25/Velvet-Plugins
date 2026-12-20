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

VelvetCompAudioProcessorEditor::VelvetCompAudioProcessorEditor (VelvetCompAudioProcessor& p)
    : AudioProcessorEditor (&p),
      processorRef (p),
      display (p, lnf),
      modeControl (*p.apvts.getParameter ("mode"), VelvetCompAudioProcessor::modeNames, lnf),
      presetBar (p, lnf),
      autoRelButton ("AUTO RELEASE", lnf),
      autoGainButton ("AUTO GAIN", lnf),
      allButton ("ALL BUTTONS", lnf)
{
    const auto theme = velvet::ui::themeFor ((int) processorRef.get ("mode"));
    lnf.accent  = theme.accent;
    lnf.accent2 = theme.accent2;
    setLookAndFeel (&lnf);

    addAndMakeVisible (display);
    addAndMakeVisible (modeControl);
    addAndMakeVisible (presetBar);
    addAndMakeVisible (autoRelButton);
    addAndMakeVisible (autoGainButton);
    addAndMakeVisible (allButton);

    autoRelAtt  = std::make_unique<APVTS::ButtonAttachment> (processorRef.apvts, "autorel",  autoRelButton);
    autoGainAtt = std::make_unique<APVTS::ButtonAttachment> (processorRef.apvts, "autogain", autoGainButton);
    allAtt      = std::make_unique<APVTS::ButtonAttachment> (processorRef.apvts, "all",      allButton);

    struct Info { const char* id; const char* name; const char* suffix; };
    const Info infos[] = {
        // Row 1: the compression itself
        { "threshold", "THRESHOLD", " dB" },
        { "ratio",     "RATIO",     ":1"  },
        { "attack",    "ATTACK",    " ms" },
        { "release",   "RELEASE",   " ms" },
        { "knee",      "KNEE",      " dB" },
        { "schpf",     "SC HPF",    " Hz" },
        // Row 2: tone and level
        { "color",     "COLOR",     " %"  },
        { "makeup",    "MAKEUP",    " dB" },
        { "mix",       "MIX",       " %"  },
        { "link",      "ST LINK",   " %"  },
        { "output",    "OUTPUT",    " dB" },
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

VelvetCompAudioProcessorEditor::~VelvetCompAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void VelvetCompAudioProcessorEditor::timerCallback()
{
    const int mode = (int) processorRef.get ("mode");
    const bool fetAll = mode == 1 && processorRef.get ("all") > 0.5f;
    const bool autoRel = processorRef.get ("autorel") > 0.5f;

    allButton.setEnabled (mode == 1);
    for (auto& k : knobs)
    {
        float alpha = 1.0f;
        if (k->id == "ratio"   && fetAll)    alpha = 0.35f;   // ALL fixes the ratio
        if (k->id == "release" && autoRel)   alpha = 0.6f;    // auto release only uses it as a guide
        if (k->id == "color"   && mode == 3) alpha = 0.35f;   // Clean has no colour
        k->slider.setAlpha (alpha);
    }

    const auto target = velvet::ui::themeFor (mode);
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

void VelvetCompAudioProcessorEditor::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();

    g.setGradientFill (juce::ColourGradient (velvet::ui::bgTop, 0.0f, 0.0f,
                                             velvet::ui::bgBottom, 0.0f, b.getHeight(), false));
    g.fillAll();
    g.setGradientFill (juce::ColourGradient (lnf.accent.withAlpha (0.12f), 0.0f, 0.0f,
                                             lnf.accent.withAlpha (0.0f), 420.0f, 0.0f, true));
    g.fillRect (b);
    g.setGradientFill (juce::ColourGradient (lnf.accent2.withAlpha (0.07f), b.getRight(), b.getBottom(),
                                             lnf.accent2.withAlpha (0.0f), b.getRight() - 480.0f, b.getBottom(), true));
    g.fillRect (b);

    juce::AttributedString title;
    title.append ("VELVET ", juce::FontOptions (26.0f, juce::Font::bold), lnf.accent);
    title.append ("COMP",    juce::FontOptions (26.0f, juce::Font::plain), juce::Colours::white.withAlpha (0.85f));
    title.setJustification (juce::Justification::centredLeft);
    title.draw (g, juce::Rectangle<float> (24.0f, 10.0f, 360.0f, 44.0f));

    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.setColour (juce::Colours::white.withAlpha (0.45f));
    g.drawText ("CHARACTER", modeControl.getBounds().translated (-86, 0).withWidth (80), juce::Justification::centredRight);

    auto knobPanel = juce::Rectangle<float> (18.0f, (float) display.getBottom() + 12.0f,
                                             b.getWidth() - 36.0f, b.getHeight() - (float) display.getBottom() - 30.0f);
    g.setColour (juce::Colours::white.withAlpha (0.025f));
    g.fillRoundedRectangle (knobPanel, 14.0f);
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    g.drawRoundedRectangle (knobPanel, 14.0f, 1.0f);
}

void VelvetCompAudioProcessorEditor::resized()
{
    auto area = getLocalBounds();

    auto header = area.removeFromTop (64).reduced (18, 12);
    presetBar.setBounds (header.withSizeKeepingCentre (300, 36).translated (-90, 0));
    modeControl.setBounds (header.removeFromRight (300).reduced (0, 2));

    auto toggles = area.removeFromTop (44).reduced (18, 6);
    toggles.removeFromLeft (6);
    autoRelButton.setBounds (toggles.removeFromLeft (150));
    toggles.removeFromLeft (10);
    autoGainButton.setBounds (toggles.removeFromLeft (130));
    toggles.removeFromLeft (10);
    allButton.setBounds (toggles.removeFromLeft (140));

    area.removeFromTop (4);
    display.setBounds (area.removeFromTop (236).reduced (18, 0));

    // Knobs: 6 on the first row, 5 centred on the second
    auto knobArea = area.withTrimmedTop (18).reduced (60, 14);
    const int rowH = knobArea.getHeight() / 2;
    const int colW = knobArea.getWidth() / 6;

    for (int i = 0; i < (int) knobs.size(); ++i)
    {
        const int r = i < 6 ? 0 : 1;
        const int c = i < 6 ? i : i - 6;
        const int xOff = r == 1 ? colW / 2 : 0;
        juce::Rectangle<int> cell (knobArea.getX() + xOff + c * colW, knobArea.getY() + r * rowH, colW, rowH);
        cell.reduce (10, 6);
        knobs[(size_t) i]->label.setBounds (cell.removeFromTop (16));
        knobs[(size_t) i]->slider.setBounds (cell);
    }
}
