#include "PluginEditor.h"

using P = VelvetVoxAudioProcessor;
using voxui::u8;

namespace
{
    const char* moduleNames[] = { "TUNE", "GATE", "CLEAN EQ", "DE-ESSER", "COMPRESSOR", "SATURATION", "TONE EQ", "REVERB", "DELAY" };
    const char* moduleOn[]    = { "tune_on", "gate_on", "clean_on", "ds_on", "comp_on", "sat_on", "tone_on", "verb_on", "dly_on" };
    juce::String sdb (float v) { return (v > 0.05f ? "+" : "") + juce::String (v, 1); }
    juce::String shz (float v) { return v >= 1000.0f ? juce::String (v / 1000.0f, 1) + "k" : juce::String (juce::roundToInt (v)); }
}

VelvetVoxAudioProcessorEditor::VelvetVoxAudioProcessorEditor (P& p)
    : AudioProcessorEditor (&p), proc (p),
      styleControl (*p.apvts.getParameter ("style"), P::styleNames),
      verbType (*p.apvts.getParameter ("verb_type"), P::verbNames),
      delayTime (*p.apvts.getParameter ("dly_div"), P::delayNames),
      learn (p), artistButton (p), curve (p),
      inMeter (p.getChain().uiIn, "IN"), outMeter (p.getChain().uiOut, "OUT")
{
    setLookAndFeel (&lnf);
    for (juce::Component* c : { (juce::Component*) &styleControl, (juce::Component*) &verbType, (juce::Component*) &delayTime,
                                (juce::Component*) &learn, (juce::Component*) &curve, (juce::Component*) &inMeter,
                                (juce::Component*) &outMeter, (juce::Component*) &limitButton, (juce::Component*) &artistButton })
        addAndMakeVisible (*c);
    styleControl.setFontSize (13.5f);
    verbType.setFontSize (12.0f);
    delayTime.setFontSize (12.0f);
    limitAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "limit_on", limitButton);

    auto& s = p.apvts;
    intensity.init (*this, s, "intensity", "INTENSITY");
    input.init (*this, s, "input", "INPUT");             output.init (*this, s, "output", "OUTPUT");
    gateThr.init (*this, s, "gate_thr", "THRESHOLD");    gateRange.init (*this, s, "gate_range", "RANGE");
    hpf.init (*this, s, "hpf", "LOW CUT");
    mudF.init (*this, s, "mud_f", "MUD FREQ");           mudG.init (*this, s, "mud_g", "MUD");
    nasalF.init (*this, s, "nasal_f", "NASAL FREQ");     nasalG.init (*this, s, "nasal_g", "NASAL");
    harshF.init (*this, s, "harsh_f", "HARSH FREQ");     harshG.init (*this, s, "harsh_g", "HARSH");
    dsF.init (*this, s, "ds_f", "FREQUENCY");            dsThr.init (*this, s, "ds_thr", "THRESHOLD");
    dsRange.init (*this, s, "ds_range", "MAX CUT");
    compThr.init (*this, s, "comp_thr", "THRESHOLD");    compRatio.init (*this, s, "comp_ratio", "RATIO");
    compAtt.init (*this, s, "comp_att", "ATTACK");       compRel.init (*this, s, "comp_rel", "RELEASE");
    leveler.init (*this, s, "leveler", "LEVELER");
    satDrive.init (*this, s, "sat_drive", "DRIVE");
    body.init (*this, s, "body", "BODY");                presF.init (*this, s, "pres_f", "PRESENCE FREQ");
    presG.init (*this, s, "pres_g", "PRESENCE");         air.init (*this, s, "air", "AIR");
    verbMix.init (*this, s, "verb_mix", "SEND");         verbDecay.init (*this, s, "verb_decay", "DECAY");
    verbPre.init (*this, s, "verb_pre", "PRE-DELAY");
    dlyMix.init (*this, s, "dly_mix", "SEND");           dlyFb.init (*this, s, "dly_fb", "FEEDBACK");
    tuneSpeed.init (*this, s, "tune_speed", "SPEED");    tuneHumanize.init (*this, s, "tune_humanize", "HUMANIZE");
    tuneAmount.init (*this, s, "tune_amount", "AMOUNT");
    tuneKey.addItemList (P::tuneKeyNames(), 1);
    for (const auto& x : vtune::scales()) tuneScale.addItem (juce::String::fromUTF8 (x.name), tuneScale.getNumItems() + 1);
    for (auto* c : { &tuneKey, &tuneScale })
    {
        c->setColour (juce::ComboBox::backgroundColourId, velvet::ui::panelDark);
        c->setColour (juce::ComboBox::outlineColourId, velvet::ui::accentA.withAlpha (0.35f));
        c->setColour (juce::ComboBox::textColourId, juce::Colours::white.withAlpha (0.92f));
        c->setColour (juce::ComboBox::arrowColourId, velvet::ui::accentA);
        c->setJustificationType (juce::Justification::centred);
        addChildComponent (*c);
    }
    tuneKeyAttach = std::make_unique<juce::ComboBoxParameterAttachment> (*s.getParameter ("tune_key"), tuneKey);
    tuneScaleAttach = std::make_unique<juce::ComboBoxParameterAttachment> (*s.getParameter ("tune_scale"), tuneScale);
    for (auto* k : { &mudG, &nasalG, &harshG, &body, &presG, &air })
        k->slider.getProperties().set ("bipolar", true);
    intensity.slider.setAccent (velvet::ui::accentB, velvet::ui::accentA);

    moduleKnobs = { { &tuneSpeed, &tuneHumanize, &tuneAmount },
                    { &gateThr, &gateRange },
                    { &hpf, &mudF, &mudG, &nasalF, &nasalG, &harshF, &harshG },
                    { &dsF, &dsThr, &dsRange },
                    { &compThr, &compRatio, &compAtt, &compRel, &leveler },
                    { &satDrive },
                    { &body, &presF, &presG, &air },
                    { &verbMix, &verbDecay, &verbPre },
                    { &dlyMix, &dlyFb } };

    auto& ch = p.getChain();
    for (int i = 0; i < 9; ++i)
    {
        auto c = std::make_unique<voxui::ModuleCard> (p, moduleNames[i], moduleOn[i], i);
        c->onSelect = [this] (int m) { select (m); };
        addAndMakeVisible (*c);
        cards.push_back (std::move (c));
    }
    auto prm = [this] (const char* id) { return proc.getParam (id); };
    auto& tn = p.getTune();
    cards[0]->meter = [&tn]   // how far the voice is being moved (0.5 semitone = full)
    {
        const auto f = tn.viewAt (tn.viewWritten());
        return f.inSemi > 0.0f ? std::abs (f.outSemi - f.inSemi) * 36.0f : 0.0f;
    };
    cards[0]->info = [prm, &tn]
    {
        juce::String k;
        if ((int) prm ("tune_key") == 0)
            k = tn.shownKey() >= 0 ? juce::String ("Oto ") + vtune::noteName (tn.shownKey()) : juce::String ("Oto");
        else k = vtune::noteName ((int) prm ("tune_key") - 1);
        const float sp = prm ("tune_speed");
        return k + "  " + (sp < 0.5f ? juce::String::fromUTF8 ("sert") : juce::String (juce::roundToInt (sp)) + " ms");
    };
    cards[1]->meter = [&ch] { return ch.uiGate.load(); };
    cards[3]->meter = [&ch] { return ch.uiDs.load(); };
    cards[4]->meter = [&ch] { return ch.uiComp.load() + ch.uiLev.load(); };
    cards[1]->info = [prm] { return juce::String (prm ("gate_thr"), 0) + " dB / " + juce::String (prm ("gate_range"), 0) + " dB"; };
    cards[2]->info = [prm]
    {
        juce::String t = prm ("hpf") > 20.5f ? "LC " + shz (prm ("hpf")) : juce::String ("LC off");
        const float m = prm ("mud_g"), n = prm ("nasal_g"), h = prm ("harsh_g");
        if (m <= n && m <= h && m < -0.2f) t << "  " << sdb (m) << " @" << shz (prm ("mud_f"));
        else if (n <= h && n < -0.2f)      t << "  " << sdb (n) << " @" << shz (prm ("nasal_f"));
        else if (h < -0.2f)                t << "  " << sdb (h) << " @" << shz (prm ("harsh_f"));
        return t;
    };
    cards[3]->info = [prm] { return shz (prm ("ds_f")) + "Hz  max " + juce::String (prm ("ds_range"), 0) + " dB"; };
    cards[4]->info = [prm] { return juce::String (prm ("comp_thr"), 0) + " dB  " + juce::String (prm ("comp_ratio"), 1) + ":1"; };
    cards[5]->info = [prm] { return "Drive " + juce::String (juce::roundToInt (prm ("sat_drive"))) + " %"; };
    cards[6]->info = [prm] { return "Pres " + sdb (prm ("pres_g")) + "  Air " + sdb (prm ("air")); };
    cards[7]->info = [prm] { return P::verbNames[(int) prm ("verb_type")] + "  " + juce::String (juce::roundToInt (prm ("verb_mix"))) + " %"; };
    cards[8]->info = [prm] { return P::delayNames[(int) prm ("dly_div")] + "  " + juce::String (juce::roundToInt (prm ("dly_mix"))) + " %"; };

    setSize (1180, 730);
    select (selected);
    startTimerHz (15);
}

VelvetVoxAudioProcessorEditor::~VelvetVoxAudioProcessorEditor() { stopTimer(); setLookAndFeel (nullptr); }

void VelvetVoxAudioProcessorEditor::select (int module)
{
    selected = juce::jlimit (0, 8, module);
    for (size_t i = 0; i < cards.size(); ++i) { cards[i]->selected = (int) i == selected; cards[i]->repaint(); }
    for (size_t m = 0; m < moduleKnobs.size(); ++m)
        for (auto* k : moduleKnobs[m]) k->setVisible ((int) m == selected);
    verbType.setVisible (selected == 7);
    delayTime.setVisible (selected == 8);
    tuneKey.setVisible (selected == 0);
    tuneScale.setVisible (selected == 0);
    resized();
    repaint();
}

void VelvetVoxAudioProcessorEditor::timerCallback()
{
    curve.refresh();
    artistButton.refresh();
    const auto n = proc.getNotes();
    const auto st = proc.getStatus();
    if (n != shownNotes || st != shownStatus) { shownNotes = n; shownStatus = st; repaint (notesArea); }

    // dim the knobs of a module that is switched off
    const bool on = proc.getParam (moduleOn[selected]) > 0.5f;
    for (auto* k : moduleKnobs[(size_t) selected]) k->dim (on);
    verbType.setAlpha (on ? 1.0f : 0.4f);
    delayTime.setAlpha (on ? 1.0f : 0.4f);
    if (selected == 2) hpf.dim (on);
    tuneKey.setAlpha (on || selected != 0 ? 1.0f : 0.4f);
    tuneScale.setAlpha (on || selected != 0 ? 1.0f : 0.4f);
    for (auto* k : { &intensity, &input, &output }) k->dim (true);
}

void VelvetVoxAudioProcessorEditor::paint (juce::Graphics& g)
{
    velvet::paintBackground (g, getLocalBounds().toFloat(), "VOX");
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.setColour (juce::Colours::white.withAlpha (0.45f));
    g.drawText ("STYLE", styleControl.getBounds().translated (-60, 0).withWidth (54), juce::Justification::centredRight);

    // notes
    const auto nb = notesArea.toFloat();
    g.setColour (juce::Colours::white.withAlpha (0.025f));
    g.fillRoundedRectangle (nb, 12.0f);
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    g.drawRoundedRectangle (nb, 12.0f, 1.0f);
    auto tr = notesArea.reduced (14, 8);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.setColour (velvet::ui::accentA.withAlpha (0.85f));
    g.drawText (shownStatus, tr.removeFromTop (18), juce::Justification::centredLeft);
    g.setFont (juce::FontOptions (11.5f));
    const int lineH = shownNotes.size() > 5 ? 15 : 17;
    for (const auto& line : shownNotes)
    {
        if (tr.getHeight() < 13) break;
        g.setColour (juce::Colours::white.withAlpha (0.72f));
        g.drawFittedText (line, tr.removeFromTop (lineH), juce::Justification::centredLeft, 1, 0.9f);
    }

    // chain arrows between the cards
    g.setColour (velvet::ui::accentA.withAlpha (0.45f));
    for (size_t i = 0; i + 1 < cards.size(); ++i)
    {
        const auto a = cards[i]->getBounds(), b = cards[i + 1]->getBounds();
        const float x = (float) (a.getRight() + b.getX()) * 0.5f, y = (float) a.getCentreY();
        juce::Path t; t.addTriangle (x - 3.0f, y - 5.0f, x - 3.0f, y + 5.0f, x + 4.0f, y);
        g.fillPath (t);
    }

    velvet::paintGroup (g, detailArea, juce::String (moduleNames[selected]));
    velvet::paintGroup (g, outputArea, "OUTPUT");
    g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    g.setColour (juce::Colours::white.withAlpha (0.5f));
    g.drawText ("LIMIT", limitButton.getBounds().translated (0, limitButton.getHeight() - 2).withHeight (14), juce::Justification::centred);
}

void VelvetVoxAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (18, 0);
    auto header = area.removeFromTop (60).reduced (0, 14);
    styleControl.setBounds (header.removeFromRight (560));
    header.removeFromRight (70);
    artistButton.setBounds (header.removeFromRight (290));

    area.removeFromTop (6);
    auto top = area.removeFromTop (128);
    learn.setBounds (top.removeFromLeft (290).reduced (0, 10));
    top.removeFromLeft (14);
    outMeter.setBounds (top.removeFromRight (28));
    top.removeFromRight (4);
    inMeter.setBounds (top.removeFromRight (28));
    top.removeFromRight (10);
    intensity.setBounds (top.removeFromRight (120));
    top.removeFromRight (14);
    notesArea = top;

    area.removeFromTop (10);
    curve.setBounds (area.removeFromTop (190));
    area.removeFromTop (12);
    auto strip = area.removeFromTop (70);
    const int gap = 10, cw = (strip.getWidth() - gap * 8) / 9;
    for (auto& c : cards) { c->setBounds (strip.removeFromLeft (cw)); strip.removeFromLeft (gap); }

    area.removeFromTop (12);
    auto bottom = area.removeFromTop (getHeight() - area.getY() - 16);
    outputArea = bottom.removeFromRight (300);
    bottom.removeFromRight (12);
    detailArea = bottom;

    auto inner = [] (juce::Rectangle<int> g) { return g.reduced (8, 6).withTrimmedTop (24); };
    auto oa = inner (outputArea);
    auto lim = oa.removeFromRight (70);
    limitButton.setBounds (lim.withSizeKeepingCentre (44, 44).translated (0, -8));
    velvet::placeRow (oa.withSizeKeepingCentre (oa.getWidth(), juce::jmin (oa.getHeight(), 150)), { &input, &output });

    auto da = inner (detailArea);
    if (selected == 0)
    {
        auto col = da.removeFromLeft (250).withSizeKeepingCentre (230, 80);
        tuneKey.setBounds (col.removeFromTop (34));
        col.removeFromTop (12);
        tuneScale.setBounds (col.removeFromTop (34));
        da.removeFromLeft (10);
    }
    if (selected == 7 || selected == 8)
    {
        auto seg = da.removeFromLeft (selected == 7 ? 340 : 400).withSizeKeepingCentre (selected == 7 ? 320 : 380, 34);
        verbType.setBounds (seg);
        delayTime.setBounds (seg);
        da.removeFromLeft (10);
    }
    auto& ks = moduleKnobs[(size_t) selected];
    const int maxW = 128;
    auto row = da.withSizeKeepingCentre (juce::jmin (da.getWidth(), maxW * (int) ks.size()), juce::jmin (da.getHeight(), 150));
    const int kw = row.getWidth() / juce::jmax (1, (int) ks.size());
    for (auto* k : ks) k->setBounds (row.removeFromLeft (kw));
}
