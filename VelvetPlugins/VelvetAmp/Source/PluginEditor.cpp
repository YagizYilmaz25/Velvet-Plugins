#include "PluginEditor.h"

using P = VelvetAmpAudioProcessor;

VelvetAmpAudioProcessorEditor::VelvetAmpAudioProcessorEditor (P& p)
    : AudioProcessorEditor (&p), proc (p), presetBar (p), browser (p), face (p), chain (p), tunerView (p),
      inputSeg (*p.apvts.getParameter ("inch"), P::inputNames), qualitySeg (*p.apvts.getParameter ("quality"), P::qualityNames),
      pedalSeg (*p.apvts.getParameter ("pedal"), P::pedalNames), ampSeg (*p.apvts.getParameter ("amp"), P::ampNames),
      cabSeg (*p.apvts.getParameter ("cab"), P::cabNames), micSeg (*p.apvts.getParameter ("mic"), P::micNames),
      dlySeg (*p.apvts.getParameter ("dlymode"), P::delayModes), revSeg (*p.apvts.getParameter ("revmode"), P::reverbModes)
{
    setLookAndFeel (&lnf);
    for (auto* c : { (juce::Component*) &presetBar, (juce::Component*) &browser, (juce::Component*) &face, (juce::Component*) &chain,
                     (juce::Component*) &tunerView, (juce::Component*) &qualitySeg })
        addAndMakeVisible (c);
    auto& s = p.apvts;
    input.init (*this, s, "input", "INPUT");       tight.init (*this, s, "tight", "TIGHT");      gate.init (*this, s, "gate", "GATE");      gateRel.init (*this, s, "gaterel", "RELEASE");
    pDrive.init (*this, s, "pdrive", "DRIVE");     pTone.init (*this, s, "ptone", "TONE");       pLevel.init (*this, s, "plevel", "LEVEL"); pBias.init (*this, s, "pbias", "BIAS");
    gain.init (*this, s, "gain", "GAIN");          bass.init (*this, s, "bass", "BASS");         mid.init (*this, s, "mid", "MIDDLE");      treble.init (*this, s, "treble", "TREBLE");
    presence.init (*this, s, "presence", "PRESENCE"); master.init (*this, s, "master", "MASTER"); sag.init (*this, s, "sag", "SAG");
    micPos.init (*this, s, "micpos", "MIC POSITION"); micDist.init (*this, s, "micdist", "DISTANCE");
    dlyTime.init (*this, s, "dlyms", "TIME");       dlyFb.init (*this, s, "dlyfb", "FEEDBACK");   dlyTone.init (*this, s, "dlytone", "TONE"); dlyMix.init (*this, s, "dlymix", "MIX");
    revDecay.init (*this, s, "revdecay", "DECAY");  revMix.init (*this, s, "revmix", "MIX");
    out.init (*this, s, "out", "OUTPUT");
    for (auto* k : { &input, &pLevel, &out }) k->slider.getProperties().set ("bipolar", true);

    auto attach = [&] (const char* id, juce::Button& b) { addChildComponent (b); attachments.push_back (std::make_unique<APVTS::ButtonAttachment> (s, id, b)); };
    for (auto* b : { &brightButton, &cabAutoButton, &tunerMuteButton }) b->setClickingTogglesState (true);
    attach ("gateon", gatePower); attach ("cabon", cabPower); attach ("dlyon", dlyPower); attach ("revon", revPower);
    attach ("bright", brightButton); attach ("cabauto", cabAutoButton); attach ("tunermute", tunerMuteButton);
    addChildComponent (loadIrButton);
    for (auto* c : { (juce::Component*) &inputSeg, (juce::Component*) &pedalSeg, (juce::Component*) &ampSeg, (juce::Component*) &cabSeg,
                     (juce::Component*) &micSeg, (juce::Component*) &dlySeg, (juce::Component*) &revSeg })
        addChildComponent (c);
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
        join ({ { &inputSeg, &gatePower, &tunerMuteButton }, kc (input), kc (tight), kc (gate), kc (gateRel) }),
        join ({ { &pedalSeg }, kc (pDrive), kc (pTone), kc (pLevel), kc (pBias) }),
        join ({ { &ampSeg, &brightButton }, kc (gain), kc (bass), kc (mid), kc (treble), kc (presence), kc (master), kc (sag) }),
        join ({ { &cabSeg, &micSeg, &cabPower, &cabAutoButton, &loadIrButton }, kc (micPos), kc (micDist) }),
        join ({ { &dlySeg, &dlyPower }, kc (dlyTime), kc (dlyFb), kc (dlyTone), kc (dlyMix) }),
        join ({ { &revSeg, &revPower }, kc (revDecay), kc (revMix) }),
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
    static const char* titles[] = { "INPUT & GATE", "PEDAL", "AMP", "CABINET", "DELAY", "REVERB", "OUTPUT" };
    static const char* hints[] = {
        "Pick the input your guitar is plugged into. Set INPUT so the IN meter peaks around the middle when you hit hard.",
        "Velvet pedals or a pedal capture (choose one in the browser, Pedal tab). DRIVE = how hard the capture is hit.",
        "Velvet amp models or a capture from the browser. With a capture, GAIN drives it and the tone knobs are a post-amp EQ.",
        "Speaker cabinet and microphone. AUTO BYPASS turns the cab off for captures that already include one.",
        "Stereo delay after the cabinet.",
        "Room / chamber / hall / plate reverb at the end of the chain.",
        "Output level and oversampling quality of the Velvet amp models (8x recommended, 16x for final renders)." };
    panelTitle = titles[current]; panelHint = hints[current];
    chain.setSelected (current);
    resized();
    repaint();
}

void VelvetAmpAudioProcessorEditor::timerCallback()
{
    const int pedal = (int) proc.getParam ("pedal"), amp = (int) proc.getParam ("amp");
    for (auto* k : { &pDrive, &pLevel }) k->dim (pedal != 0);
    pTone.dim (pedal >= 1 && pedal <= 3);
    pBias.dim (pedal == 3);
    sag.dim (amp != 4); brightButton.setAlpha (amp != 4 ? 1.0f : 0.35f);
    for (auto* k : { &gate, &gateRel }) k->dim (proc.getParam ("gateon") > 0.5f);
    const bool cabOn = proc.getParam ("cabon") > 0.5f, user = (int) proc.getParam ("cab") == 4;
    for (auto* k : { &micPos, &micDist }) k->dim (cabOn && ! user);
    for (auto* k : { &dlyTime, &dlyFb, &dlyTone, &dlyMix }) k->dim (proc.getParam ("dlyon") > 0.5f);
    for (auto* k : { &revDecay, &revMix }) k->dim (proc.getParam ("revon") > 0.5f);
    for (auto* k : { &input, &tight, &gain, &bass, &mid, &treble, &presence, &master, &out }) k->dim (true);
    loadIrButton.setButtonText (user && proc.getUserIRName().isNotEmpty() ? proc.getUserIRName() : juce::String ("LOAD IR"));
}

void VelvetAmpAudioProcessorEditor::paint (juce::Graphics& g)
{
    velvet::paintBackground (g, getLocalBounds().toFloat(), "AMP");
    velvet::paintGroup (g, panelArea, panelTitle);
    g.setFont (juce::FontOptions (11.5f));
    g.setColour (juce::Colours::white.withAlpha (0.4f));
    g.drawFittedText (panelHint, panelArea.reduced (16, 0).removeFromBottom (30), juce::Justification::centredLeft, 2);
}

void VelvetAmpAudioProcessorEditor::resized()
{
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
    face.setBounds (area.removeFromTop (juce::jmax (220, area.getHeight() * 30 / 100)));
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
        case 0: gatePower.setBounds (panelArea.withHeight (26).reduced (10, 3).removeFromRight (22)); rightBtn (tunerMuteButton, 170); inputSeg.setBounds (topRow.removeFromLeft (360).reduced (2, 0));
                velvet::placeRow (knobArea, { &input, &tight, &gate, &gateRel }); break;
        case 1: pedalSeg.setBounds (topRow.reduced (2, 0)); velvet::placeRow (knobArea, { &pDrive, &pTone, &pLevel, &pBias }); break;
        case 2: rightBtn (brightButton, 90); ampSeg.setBounds (topRow.reduced (2, 0));
                velvet::placeRow (knobArea, { &gain, &bass, &mid, &treble, &presence, &master, &sag }); break;
        case 3:
        {
            cabPower.setBounds (panelArea.withHeight (26).reduced (10, 3).removeFromRight (22));
            rightBtn (loadIrButton, 150); rightBtn (cabAutoButton, 130);
            cabSeg.setBounds (topRow.reduced (2, 0));
            auto micRow = knobArea.removeFromTop (30);
            micSeg.setBounds (micRow.withSizeKeepingCentre (juce::jmin (420, micRow.getWidth()), 28));
            velvet::placeRow (knobArea.withSizeKeepingCentre (juce::jmin (knobArea.getWidth(), 520), knobArea.getHeight()), { &micPos, &micDist });
            break;
        }
        case 4: dlyPower.setBounds (panelArea.withHeight (26).reduced (10, 3).removeFromRight (22)); dlySeg.setBounds (topRow.reduced (2, 0));
                velvet::placeRow (knobArea, { &dlyTime, &dlyFb, &dlyTone, &dlyMix }); break;
        case 5: revPower.setBounds (panelArea.withHeight (26).reduced (10, 3).removeFromRight (22)); revSeg.setBounds (topRow.reduced (2, 0));
                velvet::placeRow (knobArea.withSizeKeepingCentre (juce::jmin (knobArea.getWidth(), 520), knobArea.getHeight()), { &revDecay, &revMix }); break;
        default: velvet::placeRow (knobArea.withSizeKeepingCentre (juce::jmin (knobArea.getWidth(), 260), knobArea.getHeight()), { &out }); break;
    }
}
