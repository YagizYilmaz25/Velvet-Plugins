#include "PluginEditor.h"

using P = VelvetAmpAudioProcessor;

VelvetAmpAudioProcessorEditor::VelvetAmpAudioProcessorEditor (P& p)
    : AudioProcessorEditor (&p), proc (p), presetBar (p), browser (p), face (p), chain (p), tunerView (p),
      inputSeg (*p.apvts.getParameter ("inch"), P::inputNames),
      pickupSeg (*p.apvts.getParameter ("pickup"), { "No Pickup Fix", "Piezo Dread", "Piezo Small", "Piezo Jumbo", "Piezo Nylon", "Magnetic > Acoustic" }),
      qualitySeg (*p.apvts.getParameter ("quality"), P::qualityNames),
      ampSeg (*p.apvts.getParameter ("amp"), [] { auto n = P::ampNames; n.set (P::kAcClear, "AC Clear"); n.set (P::kAcWood, "AC Wood"); n.set (P::kAcTube, "AC Tube"); return n; }()),
      bassVoiceSeg (*p.apvts.getParameter ("bpvoice"), P::bassVoices), bassMidSeg (*p.apvts.getParameter ("bpmidf"), P::bassMidFreqs),
      cabSeg (*p.apvts.getParameter ("cab"), P::cabNames), micSeg (*p.apvts.getParameter ("mic"), P::micNames), mic2Seg (*p.apvts.getParameter ("mic2"), P::micNames),
      drivePedal (p, "DRIVE", juce::Colour (0xff2f8f5b), "pedalon"), eqPedal (p, "GRAPHIC EQ", juce::Colour (0xffd8d8d2), "eqon"),
      chorusPedal (p, "CHORUS", juce::Colour (0xff4f9fd0), "choon"), delayPedal (p, "DELAY", juce::Colour (0xff2c6f73), "dlyon"),
      reverbPedal (p, "REVERB", juce::Colour (0xff6c4a9a), "revon"),
      compPedal (p, "COMP", juce::Colour (0xff2a5d9e), "cmpon"), germPedal (p, "GERMANIUM", juce::Colour (0xffc9a227), "geon"),
      vibePedal (p, "VIBE", juce::Colour (0xff8a3b5c), "uvon"), tremPedal (p, "TREMOLO", juce::Colour (0xff3d7d4a), "tron"),
      wahPedal (p, "WAH", juce::Colour (0xff2b2b2e), "wahon"), rotaryPedal (p, "ROTARY", juce::Colour (0xffa0582b), "rton")
{
    setLookAndFeel (&lnf);
    for (auto* c : { (juce::Component*) &presetBar, (juce::Component*) &browser, (juce::Component*) &face, (juce::Component*) &chain,
                     (juce::Component*) &tunerView, (juce::Component*) &qualitySeg })
        addAndMakeVisible (c);
    addChildComponent (setupDialog);
    presetBar.showSaveDialog = [this] (const juce::String& suggested) { setupDialog.open (suggested); };
    setupDialog.onSave = [this] (const juce::String& name) { presetBar.save (name); };
    auto& s = p.apvts;
    input.init (*this, s, "input", "INPUT");       tight.init (*this, s, "tight", "TIGHT");      gate.init (*this, s, "gate", "GATE");      gateRel.init (*this, s, "gaterel", "RELEASE");
    gain.init (*this, s, "gain", "GAIN");          bass.init (*this, s, "bass", "BASS");         mid.init (*this, s, "mid", "MIDDLE");      treble.init (*this, s, "treble", "TREBLE");
    presence.init (*this, s, "presence", "PRESENCE"); master.init (*this, s, "master", "MASTER"); sag.init (*this, s, "sag", "SAG");
    depth.init (*this, s, "depth", "DEPTH");
    bodyAmt.init (*this, s, "body", "BODY");
    bassBlend.init (*this, s, "bpblend", "DI BLEND");
    addChildComponent (bassVoiceSeg); addChildComponent (bassMidSeg);
    micPos.init (*this, s, "micpos", "MIC POSITION"); micDist.init (*this, s, "micdist", "DISTANCE");
    mic2Blend.init (*this, s, "mic2blend", "MIC 2 BLEND"); lowCut.init (*this, s, "lowcut", "LOW CUT"); highCut.init (*this, s, "highcut", "HIGH CUT");
    out.init (*this, s, "out", "OUTPUT");
    for (auto* k : { &input, &out }) k->slider.getProperties().set ("bipolar", true);

    auto attach = [&] (const char* id, juce::Button& b) { addChildComponent (b); attachments.push_back (std::make_unique<APVTS::ButtonAttachment> (s, id, b)); };
    for (auto* b : { &brightButton, &cabAutoButton, &tunerMuteButton }) b->setClickingTogglesState (true);
    attach ("gateon", gatePower); attach ("cabon", cabPower);
    attach ("bright", brightButton); attach ("cabauto", cabAutoButton); attach ("tunermute", tunerMuteButton);
    addChildComponent (loadIrButton);
    for (auto* c : { (juce::Component*) &inputSeg, (juce::Component*) &pickupSeg, (juce::Component*) &ampSeg, (juce::Component*) &cabSeg, (juce::Component*) &micSeg, (juce::Component*) &mic2Seg,
                     (juce::Component*) &drivePedal, (juce::Component*) &eqPedal, (juce::Component*) &chorusPedal, (juce::Component*) &delayPedal, (juce::Component*) &reverbPedal,
                     (juce::Component*) &compPedal, (juce::Component*) &germPedal, (juce::Component*) &vibePedal, (juce::Component*) &tremPedal,
                     (juce::Component*) &wahPedal, (juce::Component*) &rotaryPedal })
        addChildComponent (c);

    // ---- stompboxes ----
    drivePedal.addKnob ("pedal", "TYPE", true, P::pedalNames);
    drivePedal.addKnob ("pdrive", "DRIVE"); drivePedal.addKnob ("ptone", "TONE"); drivePedal.addKnob ("plevel", "LEVEL"); drivePedal.addKnob ("pbias", "BIAS");
    drivePedal.titleFn = [this] { static const char* t[] = { "OVERDRIVE", "DISTORTION", "FUZZ", "CAPTURE" }; return juce::String (t[juce::jlimit (0, 3, (int) proc.getParam ("pedal"))]); };
    drivePedal.colourFn = [this] { static const juce::uint32 c[] = { 0xff2f8f5b, 0xffd9822b, 0xffb8322f, 0xff3b3f46 }; return juce::Colour (c[juce::jlimit (0, 3, (int) proc.getParam ("pedal"))]); };
    drivePedal.subtitle = [this]
    {
        if ((int) proc.getParam ("pedal") != 3) return juce::String ("VELVET AUDIO");
        const auto n = proc.pedalSlot().getName();
        return n.isNotEmpty() ? n : juce::String ("pick one in the browser > Pedal");
    };
    eqPedal.addKnob ("eqlevel", "LEVEL");
    for (auto [id, l] : { std::pair { "eq100", "100" }, { "eq200", "200" }, { "eq400", "400" }, { "eq800", "800" }, { "eq1k6", "1.6K" }, { "eq3k2", "3.2K" }, { "eq6k4", "6.4K" } })
        eqPedal.addFader (id, l);
    eqPedal.subtitle = [] { return juce::String ("7-BAND  -  VELVET EQ"); };
    chorusPedal.addKnob ("chomode", "MODE", true, P::chorusModes);
    chorusPedal.addKnob ("chorate", "RATE"); chorusPedal.addKnob ("chodepth", "DEPTH"); chorusPedal.addKnob ("chomix", "MIX");
    chorusPedal.subtitle = [] { return juce::String ("VELVET CHORUS"); };
    delayPedal.addKnob ("dlymode", "MODE", true, P::delayModes);
    delayPedal.addKnob ("dlyms", "TIME"); delayPedal.addKnob ("dlyfb", "REPEATS"); delayPedal.addKnob ("dlytone", "TONE"); delayPedal.addKnob ("dlymix", "MIX");
    delayPedal.subtitle = [] { return juce::String ("VELVET DELAY"); };
    reverbPedal.addKnob ("revmode", "MODE", true, P::reverbModes);
    reverbPedal.addKnob ("revdecay", "DECAY"); reverbPedal.addKnob ("revmix", "MIX");
    reverbPedal.subtitle = [] { return juce::String ("VELVET REVERB"); };
    compPedal.addKnob ("cmpsus", "SUSTAIN"); compPedal.addKnob ("cmptone", "TONE"); compPedal.addKnob ("cmpblend", "BLEND"); compPedal.addKnob ("cmplevel", "LEVEL");
    compPedal.subtitle = [] { return juce::String ("VELVET SUSTAINER"); };
    germPedal.addKnob ("gedrive", "DRIVE"); germPedal.addKnob ("getone", "TONE"); germPedal.addKnob ("gelevel", "LEVEL");
    germPedal.subtitle = [] { return juce::String ("GERMANIUM OD"); };
    vibePedal.addKnob ("uvmode", "MODE", true, P::vibeModes); vibePedal.addKnob ("uvspeed", "SPEED"); vibePedal.addKnob ("uvint", "DEPTH");
    vibePedal.subtitle = [] { return juce::String ("VELVET VIBE"); };
    tremPedal.addKnob ("trspeed", "SPEED"); tremPedal.addKnob ("trdepth", "DEPTH"); tremPedal.addKnob ("trshape", "SHAPE");
    tremPedal.subtitle = [] { return juce::String ("VELVET TREMOLO"); };
    wahPedal.addKnob ("wahpos", "PEDAL"); wahPedal.addKnob ("wahmode", "MODE", true, P::wahModes); wahPedal.addKnob ("wahsens", "SENS"); wahPedal.addKnob ("wahq", "WIDTH");
    wahPedal.subtitle = [] { return juce::String ("VELVET WAH"); };
    rotaryPedal.addKnob ("rtspeed", "SPEED", true, P::rotarySpeeds); rotaryPedal.addKnob ("rtdepth", "DEPTH"); rotaryPedal.addKnob ("rtmix", "MIX");
    rotaryPedal.subtitle = [] { return juce::String ("VELVET ROTARY"); };
    cabAutoButton.setTooltip ("When a capture already contains a cabinet, bypass the cab block automatically");
    loadIrButton.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Load cabinet IR", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.wav;*.aif;*.aiff");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc) { if (fc.getResult().existsAsFile()) proc.loadUserIR (fc.getResult()); });
    };

    auto kc = [] (K& k) -> std::vector<juce::Component*> { return { &k.slider, &k.label }; };
    auto join = [] (std::initializer_list<std::vector<juce::Component*>> parts) { std::vector<juce::Component*> v; for (auto& p : parts) v.insert (v.end(), p.begin(), p.end()); return v; };
    panels = {
        join ({ { &inputSeg, &pickupSeg, &gatePower, &tunerMuteButton }, kc (input), kc (tight), kc (gate), kc (gateRel), kc (bodyAmt) }),
        { &wahPedal, &compPedal, &drivePedal, &germPedal, &vibePedal, &eqPedal },
        join ({ { &ampSeg, &brightButton }, kc (gain), kc (bass), kc (mid), kc (treble), kc (presence), kc (master), kc (sag), kc (depth) }),   // BassPick extras are shown by updateBassControls()
        join ({ { &cabSeg, &micSeg, &mic2Seg, &cabPower, &cabAutoButton, &loadIrButton }, kc (micPos), kc (micDist), kc (mic2Blend), kc (lowCut), kc (highCut) }),
        { &chorusPedal, &rotaryPedal, &tremPedal, &delayPedal, &reverbPedal },
        join ({ kc (out) }),
    };
    chain.onSelect = [this] (int i) { showPanel (i); };
    setSize (1400, 880);
    setResizable (true, true);
    setResizeLimits (1200, 780, 2400, 1500);
    showPanel (2);
    startTimerHz (10);
}

VelvetAmpAudioProcessorEditor::~VelvetAmpAudioProcessorEditor() { stopTimer(); setLookAndFeel (nullptr); }

void VelvetAmpAudioProcessorEditor::showPanel (int i)
{
    current = juce::jlimit (0, (int) panels.size() - 1, i);
    for (size_t k = 0; k < panels.size(); ++k) for (auto* c : panels[k]) c->setVisible ((int) k == current);
    for (auto* c : { (juce::Component*) &bassVoiceSeg, (juce::Component*) &bassMidSeg, (juce::Component*) &bassBlend.slider, (juce::Component*) &bassBlend.label })
        c->setVisible (false);
    static const char* titles[] = { "INPUT & GATE", "PEDALBOARD", "AMP", "CABINET", "FX LOOP", "OUTPUT" };
    static const char* hints[] = {
        "Pick the input your guitar is plugged into. Set INPUT so the IN meter peaks around the middle when you hit hard. Acoustic guitar with a pickup: choose its body shape (PIEZO) to bring back the body and air, BODY sets how much.",
        "Before the amp: Wah > Comp > Drive > Germanium OD > Vibe > EQ. Click a footswitch to turn a pedal on. Turn TYPE on the drive for Overdrive / Distortion / Fuzz, or pick a pedal capture in the browser.",
        "Velvet amp models, the AC acoustic amps, the BassPick bass amp, or a capture from the browser. DEPTH sets the low-end thump of the power amp (on the AC amps: the 120 Hz body boom, turn it down against boom). With a capture, GAIN drives it and the tone knobs are a post-amp EQ.",
        "Speaker cabinet and up to two microphones (MIC 2 BLEND mixes in the second one). LOW CUT / HIGH CUT tidy the recorded tone (metal: about 90 Hz and 9 kHz). AUTO BYPASS turns the cab off for captures that already include one.",
        "After the cabinet, in stereo: Chorus > Rotary > Tremolo > Delay > Reverb. Click a footswitch to turn a pedal on.",
        "Output level and oversampling quality of the Velvet amp models (8x recommended, 16x for final renders)." };
    panelTitle = titles[current]; panelHint = hints[current];
    chain.setSelected (current);
    resized();
    repaint();
}

void VelvetAmpAudioProcessorEditor::timerCallback()
{
    const int amp = (int) proc.getParam ("amp");
    sag.dim (amp != P::kCapture); depth.dim (amp != P::kCapture && amp != P::kBassPick); brightButton.setAlpha (amp != P::kCapture ? 1.0f : 0.35f);
    const bool wantBass = current == 2 && amp == P::kBassPick;
    if (wantBass != bassShown || bassVoiceSeg.isVisible() != wantBass) { bassShown = wantBass; resized(); }
    if (P::isAcoustic (amp) != acousticShown) resized();
    bodyAmt.dim (proc.getParam ("pickup") > 0.5f);
    for (auto* k : { &gate, &gateRel }) k->dim (proc.getParam ("gateon") > 0.5f);
    const bool cabOn = proc.getParam ("cabon") > 0.5f, user = (int) proc.getParam ("cab") == P::kUserCab;
    for (auto* k : { &micPos, &micDist, &mic2Blend }) k->dim (cabOn && ! user);
    mic2Seg.setAlpha (cabOn && ! user && proc.getParam ("mic2blend") > 0.5f ? 1.0f : 0.45f);
    for (auto* k : { &input, &tight, &gain, &bass, &mid, &treble, &presence, &master, &out }) k->dim (true);
    loadIrButton.setButtonText (user && proc.getUserIRName().isNotEmpty() ? proc.getUserIRName() : juce::String ("LOAD IR"));
    if (current == 1 || current == 4) repaint (panelArea);
}

void VelvetAmpAudioProcessorEditor::paintCables (juce::Graphics& g, std::initializer_list<juce::Component*> pedals)
{
    // patch cables: input jack -> pedal -> pedal -> ... -> output jack
    std::vector<juce::Point<float>> pts;
    const float y0 = (float) (*pedals.begin())->getBounds().getCentreY() - 40.0f;
    pts.push_back ({ (float) panelArea.getX() + 14.0f, y0 });
    for (auto* c : pedals) { const auto b = c->getBounds().toFloat(); pts.push_back ({ b.getX() + 4.0f, y0 }); pts.push_back ({ b.getRight() - 4.0f, y0 }); }
    pts.push_back ({ (float) panelArea.getRight() - 14.0f, y0 });
    for (size_t i = 0; i + 1 < pts.size(); i += 2)
    {
        const auto a = pts[i], b = pts[i + 1];
        juce::Path cable;
        cable.startNewSubPath (a);
        const float sagY = juce::jmin (60.0f, 18.0f + (b.x - a.x) * 0.25f);
        cable.cubicTo (a.x + (b.x - a.x) * 0.3f, a.y + sagY, b.x - (b.x - a.x) * 0.3f, b.y + sagY, b.x, b.y);
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.strokePath (cable, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), juce::AffineTransform::translation (0.0f, 2.0f));
        g.setColour (juce::Colour (0xff1c1c1c));
        g.strokePath (cable, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.strokePath (cable, juce::PathStrokeType (1.5f));
        for (auto pt : { a, b })
        {
            g.setColour (juce::Colour (0xffb9b9b9));
            g.fillRoundedRectangle (juce::Rectangle<float> (12.0f, 9.0f).withCentre (pt), 2.0f);
        }
    }
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
    g.drawText (current == 1 ? "GUITAR" : "CAB", juce::Rectangle<float> (pts.front().x - 4.0f, y0 - 22.0f, 60.0f, 12.0f), juce::Justification::left);
    g.drawText (current == 1 ? "AMP" : "OUT", juce::Rectangle<float> (pts.back().x - 56.0f, y0 - 22.0f, 60.0f, 12.0f), juce::Justification::right);
}

void VelvetAmpAudioProcessorEditor::paint (juce::Graphics& g)
{
    velvet::paintBackground (g, getLocalBounds().toFloat(), "AmpRig");
    velvet::paintGroup (g, panelArea, panelTitle);
    g.setFont (juce::FontOptions (11.5f));
    g.setColour (juce::Colours::white.withAlpha (0.4f));
    g.drawFittedText (panelHint, panelArea.reduced (16, 0).removeFromBottom (30), juce::Justification::centredLeft, 2);
    if (current == 1) paintCables (g, { &wahPedal, &compPedal, &drivePedal, &germPedal, &vibePedal, &eqPedal });
    if (current == 4) paintCables (g, { &chorusPedal, &rotaryPedal, &tremPedal, &delayPedal, &reverbPedal });
}

void VelvetAmpAudioProcessorEditor::resized()
{
    setupDialog.setBounds (getLocalBounds());
    auto area = getLocalBounds().reduced (18, 0);
    headerArea = area.removeFromTop (64);
    {
        auto h = headerArea.reduced (0, 12);
        qualitySeg.setBounds (h.removeFromRight (150).reduced (0, 2));
        h.removeFromRight (14);
        tunerView.setBounds (h.removeFromRight (260));
        h.removeFromRight (14);
        presetBar.setBounds (h.removeFromRight (300));
    }
    area.removeFromBottom (16);
    browser.setBounds (area.removeFromLeft (juce::jmax (300, area.getWidth() / 4)));
    area.removeFromLeft (14);
    const bool board = current == 1 || current == 4;
    face.setBounds (area.removeFromTop (board ? 210 : juce::jmax (220, area.getHeight() * 30 / 100)));
    area.removeFromTop (12);
    chain.setBounds (area.removeFromTop (58));
    area.removeFromTop (12);
    panelArea = area;

    auto body = panelArea.reduced (14, 6).withTrimmedTop (26).withTrimmedBottom (30);
    auto topRow = body.removeFromTop (30);
    body.removeFromTop (6);
    auto knobArea = body.withSizeKeepingCentre (body.getWidth(), juce::jmin (body.getHeight(), 230));
    auto rightBtn = [&] (juce::Component& c, int w) { c.setBounds (topRow.removeFromRight (w).reduced (2, 2)); topRow.removeFromRight (8); };
    switch (current)
    {
        case 0:
        {
            gatePower.setBounds (panelArea.withHeight (26).reduced (10, 3).removeFromRight (22)); rightBtn (tunerMuteButton, 170); inputSeg.setBounds (topRow.removeFromLeft (360).reduced (2, 0));
            auto pr = knobArea.removeFromTop (30);
            knobArea.removeFromTop (4);
            pickupSeg.setBounds (pr.withSizeKeepingCentre (juce::jmin (pr.getWidth(), 760), 28));
            velvet::placeRow (knobArea, { &input, &tight, &gate, &gateRel, &bodyAmt });
            break;
        }
        case 1:
        case 4:
        {
            const bool pb = current == 1;
            auto board2 = panelArea.reduced (pb ? 24 : 40, 0).withTrimmedTop (30).withTrimmedBottom (32);
            std::vector<std::pair<juce::Component*, float>> ps = pb ? std::vector<std::pair<juce::Component*, float>> { { &wahPedal, 1.0f }, { &compPedal, 1.0f }, { &drivePedal, 1.0f }, { &germPedal, 0.9f }, { &vibePedal, 0.9f }, { &eqPedal, 1.3f } }
                                                                    : std::vector<std::pair<juce::Component*, float>> { { &chorusPedal, 1.0f }, { &rotaryPedal, 0.9f }, { &tremPedal, 0.9f }, { &delayPedal, 1.0f }, { &reverbPedal, 0.85f } };
            const float gap = ps.size() > 3 ? 22.0f : 46.0f;
            const int h = board2.getHeight();
            const float unitW = juce::jmin ((float) h * 0.68f, ((float) board2.getWidth() - gap * (float) (ps.size() - 1)) / [&] { float t = 0; for (auto& q : ps) t += q.second; return t; }());
            float tot = 0; for (auto& q : ps) tot += q.second * unitW;
            tot += gap * (float) (ps.size() - 1);
            float x = (float) board2.getCentreX() - tot * 0.5f;
            for (auto& q : ps) { q.first->setBounds (juce::roundToInt (x), board2.getY(), juce::roundToInt (q.second * unitW), h); x += q.second * unitW + gap; }
            break;
        }
        case 2:
        {
            rightBtn (brightButton, 90); ampSeg.setBounds (topRow.reduced (2, 0));
            const bool bassMode = (int) proc.getParam ("amp") == P::kBassPick;
            bassShown = bassMode;
            for (auto* c : { (juce::Component*) &bassVoiceSeg, (juce::Component*) &bassMidSeg, (juce::Component*) &bassBlend.slider, (juce::Component*) &bassBlend.label })
                c->setVisible (bassMode);
            acousticShown = P::isAcoustic ((int) proc.getParam ("amp"));
            presence.label.setText (bassMode ? "ULTRA HI" : (acousticShown ? "AIR" : "PRESENCE"), juce::dontSendNotification);
            sag.label.setText (acousticShown ? "COMP" : "SAG", juce::dontSendNotification);
            depth.label.setText (acousticShown ? "BODY RES" : "DEPTH", juce::dontSendNotification);
            if (bassMode)
            {
                auto row = knobArea.removeFromTop (30);
                knobArea.removeFromTop (4);
                const int w = juce::jmin (row.getWidth() / 2 - 10, 420);
                bassVoiceSeg.setBounds (row.removeFromLeft (w).reduced (2, 0));
                bassMidSeg.setBounds (row.removeFromRight (w).reduced (2, 0));
                velvet::placeRow (knobArea, { &gain, &bass, &mid, &treble, &presence, &master, &sag, &bassBlend });
            }
            else velvet::placeRow (knobArea, { &gain, &bass, &mid, &treble, &presence, &master, &sag, &depth });
            break;
        }
        case 3:
        {
            cabPower.setBounds (panelArea.withHeight (26).reduced (10, 3).removeFromRight (22));
            rightBtn (loadIrButton, 150); rightBtn (cabAutoButton, 130);
            cabSeg.setBounds (topRow.reduced (2, 0));
            auto micRow = knobArea.removeFromTop (30);
            {
                const int w = juce::jmin (360, micRow.getWidth() / 2 - 20);
                auto mr = micRow.withSizeKeepingCentre (w * 2 + 40, 28);
                micSeg.setBounds (mr.removeFromLeft (w));
                mic2Seg.setBounds (mr.removeFromRight (w));
            }
            velvet::placeRow (knobArea.withSizeKeepingCentre (juce::jmin (knobArea.getWidth(), 980), knobArea.getHeight()), { &micPos, &micDist, &mic2Blend, &lowCut, &highCut });
            break;
        }
        default: velvet::placeRow (knobArea.withSizeKeepingCentre (juce::jmin (knobArea.getWidth(), 260), knobArea.getHeight()), { &out }); break;
    }
}
