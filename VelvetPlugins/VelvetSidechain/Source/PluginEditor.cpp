#include "PluginEditor.h"

using P = VelvetSidechainAudioProcessor;

VelvetSidechainAudioProcessorEditor::VelvetSidechainAudioProcessorEditor (P& p)
    : AudioProcessorEditor (&p),
      processorRef (p),
      modeControl    (*p.apvts.getParameter ("mode"),    P::modeNames),
      triggerControl (*p.apvts.getParameter ("trigger"), P::triggerNames),
      rateControl    (*p.apvts.getParameter ("rate"),    P::rateNames),
      sourceControl  (*p.apvts.getParameter ("source"),  P::sourceNames),
      bandsControl   (*p.apvts.getParameter ("bands"),   P::bandNames),
      presetBar (p), curveEditor (p), shapeStrip (p), spectralView (p), meter (p)
{
    setLookAndFeel (&lnf);

    for (juce::Component* c : { (juce::Component*) &modeControl, (juce::Component*) &triggerControl, (juce::Component*) &rateControl,
                                (juce::Component*) &sourceControl, (juce::Component*) &bandsControl, (juce::Component*) &presetBar,
                                (juce::Component*) &curveEditor, (juce::Component*) &shapeStrip, (juce::Component*) &spectralView,
                                (juce::Component*) &meter })
        addAndMakeVisible (*c);
    rateControl.setFontSize (12.0f);
    sourceControl.setFontSize (11.0f);
    bandsControl.setFontSize (11.0f);

    depthK  = &addKnob ("depth", "DEPTH");
    offsetK = &addKnob ("offset", "OFFSET");
    attackK = &addKnob ("attack", "ATTACK");
    smoothK = &addKnob ("smooth", "SMOOTH");
    threshK = &addKnob ("thresh", "THRESHOLD");
    holdK   = &addKnob ("hold", "HOLD");
    scLowK  = &addKnob ("sclow", "SC LOW CUT");
    scHighK = &addKnob ("schigh", "SC HIGH CUT");
    lowXK   = &addKnob ("lowx", "LOW X");
    highXK  = &addKnob ("highx", "HIGH X");
    lowDK   = &addKnob ("lowdepth", "LOW");
    midDK   = &addKnob ("middepth", "MID");
    highDK  = &addKnob ("highdepth", "HIGH");
    mixK    = &addKnob ("mix", "MIX");
    outK    = &addKnob ("output", "OUTPUT");

    amountK  = &addKnob ("amount", "AMOUNT");
    rangeK   = &addKnob ("range", "RANGE");
    sAttK    = &addKnob ("specatt", "ATTACK");
    sRelK    = &addKnob ("specrel", "RELEASE");
    scLowK2  = &addKnob ("sclow", "SC LOW CUT");
    scHighK2 = &addKnob ("schigh", "SC HIGH CUT");
    mixK2    = &addKnob ("mix", "MIX");
    outK2    = &addKnob ("output", "OUTPUT");

    using namespace velvet::ui;
    for (auto* k : { lowDK, midDK, highDK })
        k->slider.setAccent (accentB, accentA);

    setSize (1120, 730);
    startTimerHz (30);
}

VelvetSidechainAudioProcessorEditor::~VelvetSidechainAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

VelvetSidechainAudioProcessorEditor::Knob& VelvetSidechainAudioProcessorEditor::addKnob (const char* id, const char* name)
{
    auto k = std::make_unique<Knob>();
    k->label.setText (name, juce::dontSendNotification);
    k->label.setJustificationType (juce::Justification::centred);
    k->label.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    k->label.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.55f));
    k->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 76, 18);
    addAndMakeVisible (k->slider);
    addAndMakeVisible (k->label);
    k->attachment = std::make_unique<APVTS::SliderAttachment> (processorRef.apvts, id, k->slider);
    if (auto* param = processorRef.apvts.getParameter (id))
        k->slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    knobs.push_back (std::move (k));
    return *knobs.back();
}

void VelvetSidechainAudioProcessorEditor::timerCallback()
{
    const int mode = (int) processorRef.getParam ("mode");
    if (mode != shownMode)
    {
        shownMode = mode;
        modeFade = 0.0f;
        layoutForMode();
    }
    if (modeFade < 1.0f)
    {
        modeFade = juce::jmin (1.0f, modeFade + 0.12f);
        for (juce::Component* c : { (juce::Component*) &curveEditor, (juce::Component*) &spectralView, (juce::Component*) &shapeStrip })
            if (c->isVisible()) c->setAlpha (modeFade);
    }

    // dim controls that do nothing in the current setting
    const int trig = (int) processorRef.getParam ("trigger");
    const bool multi = (int) processorRef.getParam ("bands") == 1;
    auto dim = [this] (Knob* k, bool active)
    {
        const float target = (active ? 1.0f : 0.3f) * modeFade;
        k->alpha += (target - k->alpha) * 0.3f;
        k->slider.setAlpha (k->alpha); k->label.setAlpha (k->alpha);
    };
    if (mode == 0)
    {
        for (auto* k : { depthK, attackK, smoothK, mixK, outK }) dim (k, true);
        dim (offsetK, trig == 0);
        for (auto* k : { threshK, holdK, scLowK, scHighK }) dim (k, trig == 2);
        for (auto* k : { lowXK, highXK, lowDK, midDK, highDK }) dim (k, multi);
        rateControl.setAlpha (1.0f);
        sourceControl.setAlpha (trig == 2 ? 1.0f : 0.35f);
        sourceControl.setEnabled (trig == 2);
    }
    else
    {
        for (auto* k : { amountK, rangeK, sAttK, sRelK, scLowK2, scHighK2, mixK2, outK2 }) dim (k, true);
    }
    repaint (getLocalBounds().withHeight (60));
}

void VelvetSidechainAudioProcessorEditor::layoutForMode()
{
    const bool shape = shownMode != 1;
    curveEditor.setVisible (shape);
    shapeStrip.setVisible (shape);
    triggerControl.setVisible (shape);
    rateControl.setVisible (shape);
    sourceControl.setVisible (shape);
    bandsControl.setVisible (shape);
    spectralView.setVisible (! shape);

    for (auto* k : { depthK, offsetK, attackK, smoothK, threshK, holdK, scLowK, scHighK, lowXK, highXK, lowDK, midDK, highDK, mixK, outK })
        showKnob (k, shape);
    for (auto* k : { amountK, rangeK, sAttK, sRelK, scLowK2, scHighK2, mixK2, outK2 })
        showKnob (k, ! shape);
    for (auto& k : knobs) k->alpha = 0.0f;
    resized();
    repaint();
}

void VelvetSidechainAudioProcessorEditor::paint (juce::Graphics& g)
{
    using namespace velvet::ui;
    const auto b = getLocalBounds().toFloat();

    g.setGradientFill (juce::ColourGradient (velvet::ui::bgTop, 0.0f, 0.0f, velvet::ui::bgBottom, 0.0f, b.getHeight(), false));
    g.fillAll();
    g.setGradientFill (juce::ColourGradient (accentA.withAlpha (0.13f), 0.0f, 0.0f, accentA.withAlpha (0.0f), 480.0f, 0.0f, true));
    g.fillRect (b);
    g.setGradientFill (juce::ColourGradient (accentB.withAlpha (0.08f), b.getRight(), b.getBottom(),
                                             accentB.withAlpha (0.0f), b.getRight() - 560.0f, b.getBottom(), true));
    g.fillRect (b);

    juce::AttributedString title;
    title.append ("VELVET ", juce::FontOptions (26.0f, juce::Font::bold), accentA);
    title.append ("SIDECHAIN", juce::FontOptions (26.0f, juce::Font::plain), juce::Colours::white.withAlpha (0.85f));
    title.setJustification (juce::Justification::centredLeft);
    title.draw (g, juce::Rectangle<float> (24.0f, 8.0f, 380.0f, 44.0f));

    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.setColour (juce::Colours::white.withAlpha (0.45f));
    g.drawText ("MODE", modeControl.getBounds().translated (-56, 0).withWidth (50), juce::Justification::centredRight);
    if (shownMode != 1)
    {
        g.drawText ("TRIGGER", triggerControl.getBounds().translated (0, -18).withHeight (16), juce::Justification::centredLeft);
        g.drawText ("RATE / LENGTH", rateControl.getBounds().translated (0, -18).withHeight (16), juce::Justification::centredLeft);
    }
    else
    {
        g.setColour (juce::Colours::white.withAlpha (0.5f));
        g.drawText ("Frequency-aware ducking: the sidechain's spectrum is carved out of this track in 32 bands",
                    juce::Rectangle<int> (18, 78, getWidth() - 36, 34), juce::Justification::centredLeft);
    }

    for (const auto& grp : groups)
    {
        if (grp.mode != (shownMode == 1 ? 1 : 0)) continue;
        const auto r = grp.bounds.toFloat();
        g.setColour (juce::Colours::white.withAlpha (0.025f));
        g.fillRoundedRectangle (r, 12.0f);
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.drawRoundedRectangle (r, 12.0f, 1.0f);
        g.setColour (accentA.withAlpha (0.8f));
        g.drawText (grp.title, r.withHeight (22.0f).translated (12.0f, 4.0f), juce::Justification::centredLeft);
    }
}

void VelvetSidechainAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (18, 0);

    auto header = area.removeFromTop (60).reduced (0, 14);
    modeControl.setBounds (header.removeFromRight (230));
    presetBar.setBounds (header.withSizeKeepingCentre (300, 32).translated (60, 0));

    area.removeFromTop (18);
    auto row = area.removeFromTop (34);
    rateControl.setBounds (row.removeFromRight (560));
    row.removeFromRight (24);
    triggerControl.setBounds (row.removeFromLeft (290));

    area.removeFromTop (12);
    auto middle = area.removeFromTop (300);
    meter.setBounds (middle.removeFromRight (78));
    middle.removeFromRight (10);
    curveEditor.setBounds (middle);
    spectralView.setBounds (middle);

    area.removeFromTop (10);
    shapeStrip.setBounds (area.removeFromTop (58));
    spectralView.setBounds (middle.withBottom (shapeStrip.getBottom()));

    area.removeFromTop (12);
    auto bottom = area.removeFromTop (getHeight() - area.getY() - 16);
    const int gap = 10;

    auto placeKnobs = [] (juce::Rectangle<int> r, std::initializer_list<Knob*> ks)
    {
        const int kw = r.getWidth() / (int) ks.size();
        for (auto* k : ks)
        {
            auto cell = r.removeFromLeft (kw);
            k->label.setBounds (cell.removeFromTop (16));
            k->slider.setBounds (cell.withSizeKeepingCentre (juce::jmin (cell.getWidth(), 118), cell.getHeight()));
        }
    };

    groups.clear();
    // ---- shape mode: CURVE (4) | TRIGGER (selector + 4) | BANDS (selector + 5) | OUTPUT (2)
    {
        auto bb = bottom;
        const int units[4] = { 4, 4, 5, 2 };
        const int total = 15;
        const float unit = (float) (bb.getWidth() - 3 * gap) / (float) total;
        juce::Rectangle<int> r[4];
        for (int i = 0; i < 4; ++i)
        {
            r[i] = i == 3 ? bb : bb.removeFromLeft (juce::roundToInt (unit * (float) units[i]));
            bb.removeFromLeft (gap);
        }
        groups.push_back ({ "CURVE", r[0], 0 });
        groups.push_back ({ "AUDIO TRIGGER", r[1], 0 });
        groups.push_back ({ "MULTIBAND", r[2], 0 });
        groups.push_back ({ "OUTPUT", r[3], 0 });

        placeKnobs (r[0].reduced (6, 6).withTrimmedTop (24), { depthK, offsetK, attackK, smoothK });

        auto t = r[1].reduced (8, 6);
        sourceControl.setBounds (t.removeFromTop (24).withTrimmedLeft (juce::jmax (0, t.getWidth() - 160)).translated (0, 1));
        placeKnobs (t.withTrimmedTop (2), { threshK, holdK, scLowK, scHighK });

        auto m = r[2].reduced (8, 6);
        bandsControl.setBounds (m.removeFromTop (24).withTrimmedLeft (juce::jmax (0, m.getWidth() - 130)).translated (0, 1));
        placeKnobs (m.withTrimmedTop (2), { lowXK, highXK, lowDK, midDK, highDK });

        placeKnobs (r[3].reduced (6, 6).withTrimmedTop (24), { mixK, outK });
    }
    // ---- spectral mode: SPECTRAL (4) | SIDECHAIN FILTER (2) | OUTPUT (2)
    {
        auto bb = bottom;
        const float unit = (float) (bb.getWidth() - 2 * gap) / 8.0f;
        auto r0 = bb.removeFromLeft (juce::roundToInt (unit * 4.0f)); bb.removeFromLeft (gap);
        auto r1 = bb.removeFromLeft (juce::roundToInt (unit * 2.0f)); bb.removeFromLeft (gap);
        auto r2 = bb;
        groups.push_back ({ "SPECTRAL DUCKING", r0, 1 });
        groups.push_back ({ "SIDECHAIN FILTER", r1, 1 });
        groups.push_back ({ "OUTPUT", r2, 1 });
        placeKnobs (r0.reduced (6, 6).withTrimmedTop (24), { amountK, rangeK, sAttK, sRelK });
        placeKnobs (r1.reduced (6, 6).withTrimmedTop (24), { scLowK2, scHighK2 });
        placeKnobs (r2.reduced (6, 6).withTrimmedTop (24), { mixK2, outK2 });
    }
}
