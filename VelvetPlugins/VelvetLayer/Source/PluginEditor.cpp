#include "PluginEditor.h"

using P = VelvetLayerAudioProcessor;

VelvetLayerAudioProcessorEditor::VelvetLayerAudioProcessorEditor (P& p)
    : AudioProcessorEditor (&p), proc (p), presetBar (p), view (p),
      intervalControl  (*p.apvts.getParameter ("interval"),  P::intervalNames),
      bloomModeControl (*p.apvts.getParameter ("bloommode"), P::bloomModeNames),
      spaceControl   (*p.apvts.getParameter ("spacemode"), P::spaceNames),
      panControl     (*p.apvts.getParameter ("panrate"),   P::panNames),
      capBarsControl (*p.apvts.getParameter ("capbars"),   P::capBarNames),
      capSrcControl  (*p.apvts.getParameter ("capsrc"),    P::capSrcNames)
{
    setLookAndFeel (&lnf);
    for (juce::Component* c : { (juce::Component*) &presetBar, (juce::Component*) &rollButton, (juce::Component*) &undoButton,
                                (juce::Component*) &captureButton, (juce::Component*) &view, (juce::Component*) &chip,
                                (juce::Component*) &intervalControl, (juce::Component*) &bloomModeControl, (juce::Component*) &spaceControl,
                                (juce::Component*) &panControl, (juce::Component*) &capBarsControl, (juce::Component*) &capSrcControl })
        addAndMakeVisible (*c);
    for (auto* s : { &intervalControl, &bloomModeControl, &spaceControl, &panControl, &capBarsControl, &capSrcControl }) s->setFontSize (11.0f);

    for (auto* b : { &undoButton, &captureButton })
    {
        b->setColour (juce::TextButton::buttonColourId, velvet::ui::panelDark);
        b->setColour (juce::TextButton::textColourOffId, juce::Colours::white.withAlpha (0.85f));
    }
    captureButton.setColour (juce::TextButton::buttonColourId, velvet::ui::accentA.withAlpha (0.35f));
    rollButton.onClick = [this] { proc.roll(); rollButton.kick(); };
    undoButton.onClick = [this] { proc.undo(); };
    captureButton.onClick = [this] { auto f = proc.capture(); if (f.existsAsFile()) chip.setFile (f); };

    auto& s = p.apvts;
    sub.init (*this, s, "sub", "SUB -1");           up.init (*this, s, "up", "OCT +1");
    air.init (*this, s, "air", "AIR +2");           inter.init (*this, s, "inter", "INTERVAL");
    dbl.init (*this, s, "double", "DOUBLE");        detune.init (*this, s, "detune", "SPREAD");
    bloom.init (*this, s, "bloom", "BLOOM");        bloomSize.init (*this, s, "bloomsize", "LENGTH");
    follow.init (*this, s, "follow", "FOLLOW");
    decay.init (*this, s, "decay", "DECAY");         spaceAmt.init (*this, s, "spaceamt", "AMOUNT");
    wobble.init (*this, s, "wobble", "WOBBLE");      lofi.init (*this, s, "lofi", "LO-FI");
    lowCut.init (*this, s, "lowcut", "LOW CUT");     highCut.init (*this, s, "highcut", "HIGH CUT");
    panDepth.init (*this, s, "pandepth", "AUTOPAN"); width.init (*this, s, "width", "WIDTH");
    layer.init (*this, s, "layer", "LAYER");         dry.init (*this, s, "dry", "DRY");
    output.init (*this, s, "output", "OUTPUT");
    for (auto* k : { &bloom, &bloomSize, &follow, &decay, &spaceAmt, &panDepth, &width }) k->slider.setAccent (velvet::ui::accentB, velvet::ui::accentA);

    addCard ("HARMONY", 0, "harmon");
    addCard ("BLOOM", 1, "bloomon");
    addCard ("SPACE", 2, "spaceon");
    addCard ("TEXTURE", 3, "textureon");
    addCard ("MOTION", 4, "motionon");
    addCard ("OUTPUT", -1, nullptr);

    setSize (1180, 780);
    startTimerHz (30);
}

VelvetLayerAudioProcessorEditor::~VelvetLayerAudioProcessorEditor() { stopTimer(); setLookAndFeel (nullptr); }

VelvetLayerAudioProcessorEditor::Card& VelvetLayerAudioProcessorEditor::addCard (const juce::String& title, int module, const char* powerId)
{
    auto c = std::make_unique<Card>();
    c->title = title; c->module = module;
    if (powerId != nullptr)
    {
        c->power = std::make_unique<lyv::IconToggle> (lyv::IconToggle::Power);
        c->power->setTooltip ("Module on/off");
        addAndMakeVisible (*c->power);
        c->powerAtt = std::make_unique<APVTS::ButtonAttachment> (proc.apvts, powerId, *c->power);
        c->lock = std::make_unique<lyv::IconToggle> (lyv::IconToggle::Lock);
        c->lock->setTooltip ("Lock: ROLL leaves this module alone");
        c->lock->setToggleState (proc.isLocked (module), juce::dontSendNotification);
        auto* lockPtr = c->lock.get();
        c->lock->onClick = [this, module, lockPtr] { proc.setLocked (module, lockPtr->getToggleState()); };
        c->lock->setClickingTogglesState (true);
        addAndMakeVisible (*c->lock);
    }
    cards.push_back (std::move (c));
    return *cards.back();
}

void VelvetLayerAudioProcessorEditor::timerCallback()
{
    auto on = [this] (const char* id) { return proc.getParam (id) > 0.5f; };
    for (auto* k : { &sub, &up, &air, &inter, &dbl, &detune }) k->dim (on ("harmon"));
    for (auto* k : { &bloom, &bloomSize, &follow }) k->dim (on ("bloomon"));
    for (auto* k : { &decay, &spaceAmt }) k->dim (on ("spaceon"));
    for (auto* k : { &wobble, &lofi, &lowCut, &highCut }) k->dim (on ("textureon"));
    for (auto* k : { &panDepth, &width }) k->dim (on ("motionon"));
    for (auto* k : { &layer, &dry, &output }) k->dim (true);
    intervalControl.setAlpha (on ("harmon") ? 1.0f : 0.35f);
    bloomModeControl.setAlpha (on ("bloomon") ? 1.0f : 0.35f);
    spaceControl.setAlpha (on ("spaceon") ? 1.0f : 0.35f);
    panControl.setAlpha (on ("motionon") ? 1.0f : 0.35f);
    undoButton.setEnabled (proc.canUndo());
    for (auto& c : cards) if (c->lock) c->lock->setToggleState (proc.isLocked (c->module), juce::dontSendNotification);
}

void VelvetLayerAudioProcessorEditor::paint (juce::Graphics& g)
{
    velvet::paintBackground (g, getLocalBounds().toFloat(), "LAYER");
    for (auto& c : cards) velvet::paintGroup (g, c->bounds, c->title);
    velvet::paintGroup (g, capturePanel, "CAPTURE");
    g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    g.setColour (juce::Colours::white.withAlpha (0.38f));
    g.drawText ("INTERVAL LAYER PLAYS A", intervalLabel, juce::Justification::centredRight);
    g.setFont (juce::FontOptions (11.0f));
    g.setColour (juce::Colours::white.withAlpha (0.45f));
    g.drawText ("Records the last bars to a WAV you can drag into your project.",
                capturePanel.reduced (12, 0).withTrimmedTop (24).withHeight (16), juce::Justification::centredLeft);
}

void VelvetLayerAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (18, 0);
    auto header = area.removeFromTop (60).reduced (0, 12);
    undoButton.setBounds (header.removeFromRight (80).reduced (0, 4));
    header.removeFromRight (10);
    rollButton.setBounds (header.removeFromRight (170));
    presetBar.setBounds (header.withSizeKeepingCentre (280, 32).translated (30, 0));

    area.removeFromTop (8);
    auto middle = area.removeFromTop (250);
    capturePanel = middle.removeFromRight (330);
    middle.removeFromRight (10);
    view.setBounds (middle);
    {
        auto c = capturePanel.reduced (12, 10).withTrimmedTop (36);
        capBarsControl.setBounds (c.removeFromTop (30)); c.removeFromTop (8);
        capSrcControl.setBounds (c.removeFromTop (30)); c.removeFromTop (10);
        captureButton.setBounds (c.removeFromTop (36)); c.removeFromTop (10);
        chip.setBounds (c);
    }

    area.removeFromTop (10);
    const int rowH = (getHeight() - area.getY() - 16 - 10) / 2;
    auto row1 = area.removeFromTop (rowH); area.removeFromTop (10);
    auto row2 = area.removeFromTop (rowH);
    auto r1 = velvet::splitGroups (row1, { 6, 3, 2 });
    auto r2 = velvet::splitGroups (row2, { 4, 3, 3 });
    const juce::Rectangle<int> rects[6] = { r1[0], r1[1], r1[2], r2[0], r2[1], r2[2] };
    for (size_t i = 0; i < cards.size(); ++i)
    {
        auto& c = *cards[i];
        c.bounds = rects[i];
        auto top = c.bounds.withHeight (26).reduced (8, 3);
        if (c.lock)  c.lock->setBounds (top.removeFromRight (22));
        if (c.power) { top.removeFromRight (4); c.power->setBounds (top.removeFromRight (22)); }
    }
    auto body = [] (juce::Rectangle<int> r) { return r.reduced (8, 4).withTrimmedTop (24); };
    auto withSeg = [] (juce::Rectangle<int> r, velvet::ui::SegmentedControl& seg)
    {
        seg.setBounds (r.removeFromTop (26).reduced (2, 0));
        r.removeFromTop (4);
        return r;
    };
    {
        // interval selector sits above the INTERVAL knob's side of the card
        auto h = body (rects[0]);
        auto seg = h.removeFromTop (26);
        intervalControl.setBounds (seg.removeFromRight (seg.getWidth() * 3 / 5).reduced (2, 0));
        intervalLabel = seg.reduced (6, 0);
        h.removeFromTop (4);
        velvet::placeRow (h, { &sub, &up, &air, &inter, &dbl, &detune });
    }
    velvet::placeRow (withSeg (body (rects[1]), bloomModeControl), { &bloom, &bloomSize, &follow });
    velvet::placeRow (withSeg (body (rects[2]), spaceControl), { &decay, &spaceAmt });
    velvet::placeRow (body (rects[3]), { &wobble, &lofi, &lowCut, &highCut });
    velvet::placeRow (withSeg (body (rects[4]), panControl), { &panDepth, &width });
    velvet::placeRow (body (rects[5]), { &layer, &dry, &output });
}
