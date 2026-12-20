#include "PluginEditor.h"

namespace
{
    enum PanelId { kTape = 0, kVinyl, kCrush, kTone, kOut };
}

VelvetLofiAudioProcessorEditor::VelvetLofiAudioProcessorEditor (VelvetLofiAudioProcessor& p)
    : AudioProcessorEditor (&p),
      processorRef (p),
      display (p, lnf),
      presetBar (p, lnf),
      tapePower  (*p.apvts.getParameter ("tape_on"),  lnf),
      vinylPower (*p.apvts.getParameter ("vinyl_on"), lnf),
      crushPower (*p.apvts.getParameter ("crush_on"), lnf),
      crushMode  (*p.apvts.getParameter ("crushmode"), VelvetLofiAudioProcessor::crushModeNames, lnf)
{
    setLookAndFeel (&lnf);

    addAndMakeVisible (display);
    addAndMakeVisible (presetBar);
    addAndMakeVisible (tapePower);
    addAndMakeVisible (vinylPower);
    addAndMakeVisible (crushPower);
    addAndMakeVisible (crushMode);
    crushMode.setFontSize (11.0f);

    panels[kTape]  = { "TAPE",   {}, &tapePower };
    panels[kVinyl] = { "VINYL",  {}, &vinylPower };
    panels[kCrush] = { "CRUSH",  {}, &crushPower };
    panels[kTone]  = { "TONE",   {}, nullptr };
    panels[kOut]   = { "OUTPUT", {}, nullptr };

    struct Info { const char* id; const char* name; const char* suffix; int panel; };
    const Info infos[] = {
        { "saturation", "SATURATION", " %",  kTape },
        { "wow",        "WOW",        " %",  kTape },
        { "flutter",    "FLUTTER",    " %",  kTape },
        { "age",        "AGE",        " %",  kTape },
        { "crackle",    "CRACKLE",    " %",  kVinyl },
        { "hiss",       "HISS",       " %",  kVinyl },
        { "rumble",     "RUMBLE",     " %",  kVinyl },
        { "follow",     "FOLLOW",     " %",  kVinyl },
        { "bits",       "BITS",       " bit", kCrush },
        { "rate",       "RATE",       "",    kCrush },
        { "lowcut",     "LOW CUT",    " Hz", kTone },
        { "highcut",    "HIGH CUT",   " Hz", kTone },
        { "width",      "WIDTH",      " %",  kTone },
        { "mix",        "MIX",        " %",  kOut },
        { "output",     "OUTPUT",     " dB", kOut },
    };

    for (const auto& info : infos)
    {
        auto k = std::make_unique<Knob>();
        k->id = info.id;
        k->panel = info.panel;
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

    setSize (1000, 720);
    startTimerHz (30);
}

VelvetLofiAudioProcessorEditor::~VelvetLofiAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void VelvetLofiAudioProcessorEditor::timerCallback()
{
    // dim the knobs of a module that is switched off
    for (auto& k : knobs)
    {
        const auto* pw = panels[(size_t) k->panel].power;
        const float a = (pw == nullptr || pw->isOn()) ? 1.0f : 0.38f;
        if (std::abs (k->slider.getAlpha() - a) > 0.01f)
        {
            k->slider.setAlpha (a);
            k->label.setAlpha (a);
        }
    }
    crushMode.setAlpha (crushPower.isOn() ? 1.0f : 0.38f);

    // panel frames show the module state
    const int state = (tapePower.isOn() ? 1 : 0) | (vinylPower.isOn() ? 2 : 0) | (crushPower.isOn() ? 4 : 0);
    if (state != lastPowerState)
    {
        lastPowerState = state;
        repaint (getLocalBounds().withTop (display.getBottom()));
    }
}

void VelvetLofiAudioProcessorEditor::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();

    g.setGradientFill (juce::ColourGradient (velvet::ui::bgTop, 0.0f, 0.0f,
                                             velvet::ui::bgBottom, 0.0f, b.getHeight(), false));
    g.fillAll();

    g.setGradientFill (juce::ColourGradient (lnf.accent.withAlpha (0.12f), 0.0f, 0.0f,
                                             lnf.accent.withAlpha (0.0f), 420.0f, 0.0f, true));
    g.fillRect (b);
    g.setGradientFill (juce::ColourGradient (lnf.accent2.withAlpha (0.08f), b.getRight(), b.getBottom(),
                                             lnf.accent2.withAlpha (0.0f), b.getRight() - 480.0f, b.getBottom(), true));
    g.fillRect (b);

    // subtle film grain, fixed pattern
    {
        juce::Random r (7);
        g.setColour (juce::Colours::white.withAlpha (0.025f));
        for (int i = 0; i < 900; ++i)
            g.fillRect (r.nextFloat() * b.getWidth(), r.nextFloat() * b.getHeight(), 1.0f, 1.0f);
    }

    // Title
    juce::AttributedString title;
    title.append ("VELVET ", juce::FontOptions (26.0f, juce::Font::bold), lnf.accent);
    title.append ("LOFI",    juce::FontOptions (26.0f, juce::Font::plain), juce::Colours::white.withAlpha (0.85f));
    title.setJustification (juce::Justification::centredLeft);
    title.draw (g, juce::Rectangle<float> (24.0f, 10.0f, 360.0f, 44.0f));

    // Panels
    for (const auto& p : panels)
    {
        const auto r = p.bounds.toFloat();
        const bool on = p.power == nullptr || p.power->isOn();
        g.setColour (juce::Colours::white.withAlpha (on ? 0.03f : 0.015f));
        g.fillRoundedRectangle (r, 14.0f);
        g.setColour ((on ? lnf.accent.withAlpha (0.18f) : juce::Colours::white.withAlpha (0.05f)));
        g.drawRoundedRectangle (r.reduced (0.5f), 14.0f, 1.0f);

        auto cap = r.reduced (16.0f, 10.0f).removeFromTop (22.0f);
        if (p.power != nullptr) cap.removeFromLeft (30.0f);
        g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
        g.setColour (on ? lnf.accent.withAlpha (0.9f) : juce::Colours::white.withAlpha (0.35f));
        g.drawText (p.title, cap, juce::Justification::centredLeft);
    }
}

void VelvetLofiAudioProcessorEditor::resized()
{
    auto area = getLocalBounds();

    auto header = area.removeFromTop (64).reduced (18, 12);
    presetBar.setBounds (header.withSizeKeepingCentre (300, 36).translated (90, 0));

    display.setBounds (area.removeFromTop (190).reduced (18, 0));
    area.removeFromTop (12);
    area = area.reduced (18, 0).withTrimmedBottom (16);

    const int gap = 12;
    const int rowH = (area.getHeight() - gap) / 2;
    auto row1 = area.removeFromTop (rowH);
    area.removeFromTop (gap);
    auto row2 = area;

    const int half = (row1.getWidth() - gap) / 2;
    panels[kTape].bounds  = row1.removeFromLeft (half);
    row1.removeFromLeft (gap);
    panels[kVinyl].bounds = row1;

    const int unit = (row2.getWidth() - 2 * gap) / 7;
    panels[kCrush].bounds = row2.removeFromLeft (unit * 2 + 40);
    row2.removeFromLeft (gap);
    panels[kOut].bounds   = row2.removeFromRight (unit * 2 - 20);
    row2.removeFromRight (gap);
    panels[kTone].bounds  = row2;

    for (auto& p : panels)
        if (p.power != nullptr)
            p.power->setBounds (p.bounds.getX() + 12, p.bounds.getY() + 9, 24, 24);

    crushMode.setBounds (panels[kCrush].bounds.getRight() - 150, panels[kCrush].bounds.getY() + 9, 136, 24);

    for (int pi = 0; pi < (int) panels.size(); ++pi)
    {
        std::vector<Knob*> inPanel;
        for (auto& k : knobs) if (k->panel == pi) inPanel.push_back (k.get());
        if (inPanel.empty()) continue;

        auto r = panels[(size_t) pi].bounds.reduced (10, 8).withTrimmedTop (32);
        const int w = r.getWidth() / (int) inPanel.size();
        for (auto* k : inPanel)
        {
            auto cell = r.removeFromLeft (w).reduced (4, 0);
            cell = cell.withSizeKeepingCentre (juce::jmin (cell.getWidth(), 118), cell.getHeight());
            k->label.setBounds (cell.removeFromTop (16));
            k->slider.setBounds (cell);
        }
    }
}
