#include "PluginEditor.h"

using P = VelvetDriveAudioProcessor;

VelvetDriveAudioProcessorEditor::VelvetDriveAudioProcessorEditor (P& p)
    : AudioProcessorEditor (&p), proc (p), presetBar (p), display (p),
      qualityControl (*p.apvts.getParameter ("quality"), P::qualityNames),
      pedalControl (*p.apvts.getParameter ("pedal"), P::pedalNames),
      ampControl (*p.apvts.getParameter ("amp"), P::ampNames),
      cabControl (*p.apvts.getParameter ("cab"), P::cabChoiceNames),
      micControl (*p.apvts.getParameter ("mic"), P::micChoiceNames),
      mic2Control (*p.apvts.getParameter ("mic2"), P::micChoiceNames)
{
    setLookAndFeel (&lnf);
    for (auto* c : { (juce::Component*) &presetBar, (juce::Component*) &display, (juce::Component*) &qualityControl, (juce::Component*) &pedalControl,
                     (juce::Component*) &ampControl, (juce::Component*) &cabControl, (juce::Component*) &micControl, (juce::Component*) &mic2Control,
                     (juce::Component*) &ampPower, (juce::Component*) &gatePower, (juce::Component*) &cabPower,
                     (juce::Component*) &brightButton, (juce::Component*) &loadIrButton })
        addAndMakeVisible (c);
    auto& s = p.apvts;
    pDrive.init (*this, s, "pdrive", "DRIVE");   pTone.init (*this, s, "ptone", "TONE");     pLevel.init (*this, s, "plevel", "LEVEL");  pBias.init (*this, s, "pbias", "BIAS");
    gain.init (*this, s, "gain", "GAIN");        bass.init (*this, s, "bass", "BASS");       mid.init (*this, s, "mid", "MIDDLE");      treble.init (*this, s, "treble", "TREBLE");
    presence.init (*this, s, "presence", "PRESENCE"); master.init (*this, s, "master", "MASTER"); sag.init (*this, s, "sag", "SAG");
    depth.init (*this, s, "depth", "DEPTH");
    input.init (*this, s, "input", "INPUT");     tight.init (*this, s, "tight", "TIGHT");    gate.init (*this, s, "gate", "GATE");      gateRel.init (*this, s, "gaterel", "RELEASE");
    micPos.init (*this, s, "micpos", "MIC POSITION"); micDist.init (*this, s, "micdist", "DISTANCE");
    mic2Blend.init (*this, s, "mic2blend", "MIC 2"); lowCut.init (*this, s, "lowcut", "LOW CUT"); highCut.init (*this, s, "highcut", "HIGH CUT");
    ampControl.setFontSize (10.0f); cabControl.setFontSize (10.0f);
    mix.init (*this, s, "mix", "MIX");           out.init (*this, s, "out", "OUTPUT");
    for (auto* k : { &pLevel, &input, &out }) k->slider.getProperties().set ("bipolar", true);
    ampAtt = std::make_unique<APVTS::ButtonAttachment> (s, "ampon", ampPower);
    gateAtt = std::make_unique<APVTS::ButtonAttachment> (s, "gateon", gatePower);
    cabAtt = std::make_unique<APVTS::ButtonAttachment> (s, "cabon", cabPower);
    brightButton.setClickingTogglesState (true);
    brightAtt = std::make_unique<APVTS::ButtonAttachment> (s, "bright", brightButton);
    brightButton.setTooltip ("Bright cap: extra sparkle, strongest at low gain");
    ampPower.setTooltip ("Amp on/off (off = pedal only, e.g. into a real amp)");
    gatePower.setTooltip ("Noise gate on/off");
    cabPower.setTooltip ("Cabinet on/off (turn off when using your own cab plugin)");
    loadIrButton.setTooltip ("Load your own cabinet impulse response (.wav)");
    loadIrButton.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Load cabinet IR", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.wav;*.aif;*.aiff");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc) { if (fc.getResult().existsAsFile()) proc.loadUserIR (fc.getResult()); });
    };
    setSize (1180, 790);
    startTimerHz (20);
}

VelvetDriveAudioProcessorEditor::~VelvetDriveAudioProcessorEditor() { stopTimer(); setLookAndFeel (nullptr); }

void VelvetDriveAudioProcessorEditor::timerCallback()
{
    auto on = [this] (const char* id) { return proc.getParam (id) > 0.5f; };
    const int pedal = (int) proc.getParam ("pedal");
    for (auto* k : { &pDrive, &pTone, &pLevel }) k->dim (pedal != 0);
    pBias.dim (pedal == 3);
    for (auto* k : { &gain, &bass, &mid, &treble, &presence, &master, &sag, &depth }) k->dim (on ("ampon"));
    ampControl.setAlpha (on ("ampon") ? 1.0f : 0.35f);
    brightButton.setAlpha (on ("ampon") ? 1.0f : 0.35f);
    for (auto* k : { &gate, &gateRel }) k->dim (on ("gateon"));
    for (auto* k : { &input, &tight, &mix, &out }) k->dim (true);
    const bool cabOn = on ("cabon"), user = (int) proc.getParam ("cab") == 4;
    for (auto* k : { &micPos, &micDist, &mic2Blend }) k->dim (cabOn && ! user);
    micControl.setAlpha (cabOn && ! user ? 1.0f : 0.35f);
    mic2Control.setAlpha (cabOn && ! user && proc.getParam ("mic2blend") > 0.5f ? 1.0f : 0.35f);
    cabControl.setAlpha (cabOn ? 1.0f : 0.35f);
    loadIrButton.setButtonText (user && proc.getUserIRName().isNotEmpty() ? proc.getUserIRName() : juce::String ("LOAD IR"));
}

void VelvetDriveAudioProcessorEditor::paint (juce::Graphics& g)
{
    velvet::paintBackground (g, getLocalBounds().toFloat(), "Overdrive");
    velvet::paintGroup (g, gPedal, "PEDAL");
    velvet::paintGroup (g, gAmp, "AMP");
    velvet::paintGroup (g, gInput, "INPUT & GATE");
    velvet::paintGroup (g, gCab, "CABINET");
    velvet::paintGroup (g, gOut, "OUTPUT");
    g.setFont (velvet::design::captionFont (10.5f));
    g.setColour (velvet::design::ink::muted());
    g.drawText ("QUALITY", qualityLabel, juce::Justification::centredRight);
}

void VelvetDriveAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (18, 0);
    auto header = area.removeFromTop (64).reduced (0, 14);
    auto q = header.removeFromRight (170);
    qualityControl.setBounds (q.reduced (0, 2));
    qualityLabel = header.removeFromRight (70);
    header.removeFromRight (16);
    presetBar.setBounds (header.removeFromRight (300));
    area.removeFromTop (4);
    display.setBounds (area.removeFromTop (226));
    area.removeFromTop (12);
    area.removeFromBottom (14);
    auto rowA = area.removeFromTop ((area.getHeight() - 12) / 2);
    area.removeFromTop (12);
    auto rowB = area;

    auto a = velvet::splitGroups (rowA, { 4, 7 });
    gPedal = a[0]; gAmp = a[1];
    auto b = velvet::splitGroups (rowB, { 4, 6, 2 });
    gInput = b[0]; gCab = b[1]; gOut = b[2];

    auto header26 = [] (juce::Rectangle<int> g) { return g.withHeight (26).reduced (8, 3); };
    auto body = [] (juce::Rectangle<int> g) { return g.reduced (8, 4).withTrimmedTop (24); };
    auto withSeg = [] (juce::Rectangle<int> r, juce::Component& seg) { seg.setBounds (r.removeFromTop (26).reduced (2, 0)); r.removeFromTop (6); return r; };

    velvet::placeRow (withSeg (body (gPedal), pedalControl), { &pDrive, &pTone, &pLevel, &pBias });
    {
        auto h = header26 (gAmp);
        ampPower.setBounds (h.removeFromRight (22));
        h.removeFromRight (8);
        brightButton.setBounds (h.removeFromRight (74).reduced (0, 1));
        velvet::placeRow (withSeg (body (gAmp), ampControl), { &gain, &bass, &mid, &treble, &presence, &master, &sag, &depth });
    }
    {
        auto h = header26 (gInput);
        gatePower.setBounds (h.removeFromRight (22));
        auto r = body (gInput); r.removeFromTop (32);
        velvet::placeRow (r, { &input, &tight, &gate, &gateRel });
    }
    {
        auto h = header26 (gCab);
        cabPower.setBounds (h.removeFromRight (22));
        auto r = body (gCab);
        cabControl.setBounds (r.removeFromTop (26).reduced (2, 0));
        r.removeFromTop (6);
        auto row = r.removeFromTop (26);
        loadIrButton.setBounds (row.removeFromRight (row.getWidth() / 4).reduced (2, 0));
        micControl.setBounds (row.removeFromLeft (row.getWidth() / 2).reduced (2, 0));
        mic2Control.setBounds (row.reduced (2, 0));
        r.removeFromTop (4);
        velvet::placeRow (r, { &micPos, &micDist, &mic2Blend, &lowCut, &highCut });
    }
    {
        auto r = body (gOut); r.removeFromTop (32);
        velvet::placeRow (r, { &mix, &out });
    }
}
