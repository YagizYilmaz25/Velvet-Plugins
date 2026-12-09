#include "PluginEditor.h"

using P = VelvetSamplerAudioProcessor;

VelvetSamplerAudioProcessorEditor::VelvetSamplerAudioProcessorEditor (P& p)
    : AudioProcessorEditor (&p), proc (p),
      modeControl   (*p.apvts.getParameter ("mode"),     P::modeNames),
      loopControl   (*p.apvts.getParameter ("loop"),     P::loopNames),
      voiceControl  (*p.apvts.getParameter ("voice"),    P::voiceNames),
      sliceControl  (*p.apvts.getParameter ("slices"),   P::sliceNames),
      filterControl (*p.apvts.getParameter ("ftype"),    P::filterNames),
      shapeControl  (*p.apvts.getParameter ("lfoshape"), juce::StringArray { "Sin", "Tri", "Saw", "Sqr", "S&H" }),
      destControl   (*p.apvts.getParameter ("lfodest"),  juce::StringArray { "Pitch", "Cut", "Vol", "Pan" }),
      wave (p), keys (p), ampEnv (p, false), fltEnv (p, true)
{
    setLookAndFeel (&lnf);
    for (juce::Component* c : { (juce::Component*) &modeControl, (juce::Component*) &loopControl, (juce::Component*) &voiceControl,
                                (juce::Component*) &sliceControl, (juce::Component*) &filterControl, (juce::Component*) &shapeControl,
                                (juce::Component*) &destControl, (juce::Component*) &loadButton, (juce::Component*) &detectButton,
                                (juce::Component*) &reverseButton, (juce::Component*) &wave, (juce::Component*) &keys,
                                (juce::Component*) &ampEnv, (juce::Component*) &fltEnv })
        addAndMakeVisible (*c);
    for (auto* s : { &loopControl, &voiceControl, &sliceControl, &filterControl, &shapeControl, &destControl }) s->setFontSize (11.0f);

    reverseButton.setClickingTogglesState (true);
    reverseAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "reverse", reverseButton);
    loadButton.onClick = [this] { browse(); };
    detectButton.onClick = [this] { proc.detectRoot(); };
    wave.onLoadRequest = [this] { browse(); };

    auto& s = p.apvts;
    root.init (*this, s, "root", "ROOT");             transpose.init (*this, s, "transpose", "TRANSPOSE");
    fine.init (*this, s, "fine", "FINE");             xfade.init (*this, s, "xfade", "LOOP XFADE");
    gain.init (*this, s, "gain", "GAIN");
    attack.init (*this, s, "attack", "ATTACK");       decay.init (*this, s, "decay", "DECAY");
    sustain.init (*this, s, "sustain", "SUSTAIN");    release.init (*this, s, "release", "RELEASE");
    velamp.init (*this, s, "velamp", "VELOCITY");
    glide.init (*this, s, "glide", "GLIDE");          bend.init (*this, s, "bend", "BEND");
    sens.init (*this, s, "sens", "SLICE SENS");
    cutoff.init (*this, s, "cutoff", "CUTOFF");       reso.init (*this, s, "reso", "RESONANCE");
    fenv.init (*this, s, "fenv", "ENV AMT");          keytrack.init (*this, s, "keytrack", "KEY TRACK");
    fvel.init (*this, s, "fvel", "VELOCITY");
    fattack.init (*this, s, "fattack", "ATTACK");     fdecay.init (*this, s, "fdecay", "DECAY");
    fsustain.init (*this, s, "fsustain", "SUSTAIN");  frelease.init (*this, s, "frelease", "RELEASE");
    lforate.init (*this, s, "lforate", "RATE");       lfoamt.init (*this, s, "lfoamt", "AMOUNT");
    fenv.slider.getProperties().set ("bipolar", true);
    for (auto* k : { &cutoff, &reso, &fenv, &keytrack, &fvel, &fattack, &fdecay, &fsustain, &frelease })
        k->slider.setAccent (velvet::ui::accentB, velvet::ui::accentA);

    setSize (1180, 800);
    startTimerHz (30);
}

VelvetSamplerAudioProcessorEditor::~VelvetSamplerAudioProcessorEditor() { stopTimer(); setLookAndFeel (nullptr); }

void VelvetSamplerAudioProcessorEditor::browse()
{
    chooser = std::make_unique<juce::FileChooser> ("Load a sample", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
    juce::Component::SafePointer<VelvetSamplerAudioProcessorEditor> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe] (const juce::FileChooser& fc)
    {
        if (safe == nullptr) return;
        const auto f = fc.getResult();
        if (f.existsAsFile()) safe->proc.loadFile (f);
        safe->repaint();
    });
}

void VelvetSamplerAudioProcessorEditor::timerCallback()
{
    const int mode = (int) proc.getParam ("mode");
    const bool hasSample = proc.getSample() != nullptr;
    const bool loopOn = mode == 0 && (int) proc.getParam ("loop") != 0;
    const bool mono = mode == 0 && (int) proc.getParam ("voice") != 0;
    const bool filt = (int) proc.getParam ("ftype") != 0;
    const bool lfo = proc.getParam ("lfoamt") > 0.05f;

    for (auto* k : { &transpose, &fine, &gain, &attack, &decay, &sustain, &release, &velamp, &bend, &lfoamt }) k->dim (true);
    root.dim (mode == 0);
    xfade.dim (loopOn && (int) proc.getParam ("loop") == 1);
    glide.dim (mono);
    sens.dim (mode == 1 && (int) proc.getParam ("slices") == 0);
    for (auto* k : { &cutoff, &reso, &fenv, &keytrack, &fvel, &fattack, &fdecay, &fsustain, &frelease }) k->dim (filt);
    lforate.dim (lfo);
    loopControl.setAlpha (mode == 0 ? 1.0f : 0.35f);  loopControl.setEnabled (mode == 0);
    voiceControl.setAlpha (mode == 0 ? 1.0f : 0.35f); voiceControl.setEnabled (mode == 0);
    sliceControl.setAlpha (mode == 1 ? 1.0f : 0.35f); sliceControl.setEnabled (mode == 1);
    detectButton.setEnabled (hasSample && proc.getSample()->detectedHz > 0.0);
    detectButton.setAlpha (detectButton.isEnabled() ? 1.0f : 0.4f);
    ampEnv.setAlpha (1.0f); fltEnv.setAlpha (filt ? 1.0f : 0.35f);
}

void VelvetSamplerAudioProcessorEditor::paint (juce::Graphics& g)
{
    velvet::paintBackground (g, getLocalBounds().toFloat(), "SAMPLER");
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.setColour (juce::Colours::white.withAlpha (0.45f));
    g.drawText ("LOOP",   loopControl.getBounds().translated (0, -17).withHeight (15), juce::Justification::centredLeft);
    g.drawText ("VOICE",  voiceControl.getBounds().translated (0, -17).withHeight (15), juce::Justification::centredLeft);
    g.drawText ("SLICES (from middle C)", sliceControl.getBounds().translated (0, -17).withHeight (15), juce::Justification::centredLeft);
    for (const auto& [t, r] : groups) velvet::paintGroup (g, r, t);
}

void VelvetSamplerAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (18, 0);
    auto header = area.removeFromTop (60).reduced (0, 14);
    modeControl.setBounds (header.removeFromRight (330));
    header.removeFromLeft (230);
    loadButton.setBounds (header.removeFromLeft (90));    header.removeFromLeft (8);
    detectButton.setBounds (header.removeFromLeft (130)); header.removeFromLeft (8);
    reverseButton.setBounds (header.removeFromLeft (100));

    area.removeFromTop (16);
    auto row = area.removeFromTop (30);
    loopControl.setBounds (row.removeFromLeft (290));  row.removeFromLeft (24);
    voiceControl.setBounds (row.removeFromLeft (260)); row.removeFromLeft (24);
    sliceControl.setBounds (row.removeFromLeft (300));

    area.removeFromTop (10);
    wave.setBounds (area.removeFromTop (236));
    area.removeFromTop (8);
    keys.setBounds (area.removeFromTop (54));
    area.removeFromTop (10);

    const int rowH = (getHeight() - area.getY() - 16 - 10) / 2;
    auto row1 = area.removeFromTop (rowH);
    area.removeFromTop (10);
    auto row2 = area.removeFromTop (rowH);
    auto inner = [] (juce::Rectangle<int> g) { return g.reduced (6, 4).withTrimmedTop (22); };

    auto r1 = velvet::splitGroups (row1, { 5, 7, 3 });
    auto r2 = velvet::splitGroups (row2, { 5, 6, 4 });
    groups = { { "SAMPLE", r1[0] }, { "AMP ENVELOPE", r1[1] }, { "VOICE", r1[2] },
               { "FILTER", r2[0] }, { "FILTER ENVELOPE", r2[1] }, { "LFO", r2[2] } };

    velvet::placeRow (inner (r1[0]), { &root, &transpose, &fine, &xfade, &gain });
    {
        auto r = inner (r1[1]);
        ampEnv.setBounds (r.removeFromLeft (r.getWidth() * 2 / 7).reduced (4, 10));
        velvet::placeRow (r, { &attack, &decay, &sustain, &release, &velamp });
    }
    velvet::placeRow (inner (r1[2]), { &glide, &bend, &sens });

    {
        filterControl.setBounds (r2[0].withTrimmedLeft (r2[0].getWidth() - 250).removeFromTop (26).reduced (6, 3));
        velvet::placeRow (inner (r2[0]), { &cutoff, &reso, &fenv, &keytrack, &fvel });
    }
    {
        auto r = inner (r2[1]);
        fltEnv.setBounds (r.removeFromLeft (r.getWidth() * 2 / 6).reduced (4, 10));
        velvet::placeRow (r, { &fattack, &fdecay, &fsustain, &frelease });
    }
    {
        auto r = inner (r2[2]);
        auto left = r.removeFromLeft (r.getWidth() / 2).reduced (4, 0);
        shapeControl.setBounds (left.removeFromTop (left.getHeight() / 2).withSizeKeepingCentre (left.getWidth(), 26));
        destControl.setBounds (left.withSizeKeepingCentre (left.getWidth(), 26));
        velvet::placeRow (r, { &lforate, &lfoamt });
    }
}
