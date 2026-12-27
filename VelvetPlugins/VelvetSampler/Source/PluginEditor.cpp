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
      warpControl   (*p.apvts.getParameter ("warp"),     P::warpNames),
      stretchControl (*p.apvts.getParameter ("stretchmode"), P::stretchNames),
      characterControl (*p.apvts.getParameter ("character"), juce::StringArray { "Clean", "12-Bit", "8-Bit", "Tape" }),
      midiButton (p), presetBar (p),
      wave (p), keys (p), ampEnv (p, false), fltEnv (p, true)
{
    setLookAndFeel (&lnf);
    for (juce::Component* c : { (juce::Component*) &modeControl, (juce::Component*) &loopControl, (juce::Component*) &voiceControl,
                                (juce::Component*) &sliceControl, (juce::Component*) &filterControl, (juce::Component*) &shapeControl,
                                (juce::Component*) &destControl, (juce::Component*) &loadButton, (juce::Component*) &detectButton,
                                (juce::Component*) &reverseButton, (juce::Component*) &wave, (juce::Component*) &keys,
                                (juce::Component*) &ampEnv, (juce::Component*) &fltEnv, (juce::Component*) &warpControl,
                                (juce::Component*) &stretchControl, (juce::Component*) &characterControl, (juce::Component*) &chokeButton,
                                (juce::Component*) &hostBpmButton, (juce::Component*) &midiButton, (juce::Component*) &presetBar })
        addAndMakeVisible (*c);
    for (auto* s : { &loopControl, &voiceControl, &sliceControl, &filterControl, &shapeControl, &destControl, &warpControl, &stretchControl, &characterControl }) s->setFontSize (11.0f);
    chokeButton.setClickingTogglesState (true);
    chokeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "choke", chokeButton);
    hostBpmButton.onClick = [this] { proc.setParam ("srcbpm", (float) proc.getHostBpm()); };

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
    srcbpm.init (*this, s, "srcbpm", "SAMPLE BPM");   drive.init (*this, s, "drive", "DRIVE");
    velstart.init (*this, s, "velstart", "VEL > START");
    fenv.slider.getProperties().set ("bipolar", true);
    for (auto* k : { &cutoff, &reso, &fenv, &keytrack, &fvel, &fattack, &fdecay, &fsustain, &frelease })
        k->slider.setAccent (velvet::ui::accentB, velvet::ui::accentA);

    // tooltips: what it does + what you hear
    auto tip = [] (juce::SettableTooltipClient& c, const char* t) { c.setTooltip (juce::String::fromUTF8 (t)); };
    tip (loadButton, "Ses dosyası aç (WAV, AIFF, FLAC, MP3, OGG). Dosyayı dalga ekranına sürükleyip bırakabilirsin.");
    tip (detectButton, "Sesin perdesini bulur ve ROOT'u ona ayarlar: klavyede çaldığın nota doğru perdeden çıkar.");
    tip (reverseButton, "Sesi tersten çalar.");
    tip (chokeButton, "Choke: Slice ve One-Shot modunda yeni basılan nota, çalmakta olanı keser (davul ve vokal kesmelerinde temiz ritim).");
    tip (hostBpmButton, "Örneğin temposunu şarkının (DAW'ın) temposuna eşitler. Döngü zaten şarkının temposundaysa kullan.");
    tip (midiButton, "Sürükle: dilimleri MIDI olarak DAW'a bırak (her dilim bir nota, orijinal zamanlamasıyla). Piano roll'da yeniden diz.");
    tip (root.slider, "Kök nota: örneğin kendi perdesinde çaldığı tuş. Klasik modda diğer tuşlar buna göre perde kaydırır.");
    tip (transpose.slider, "Bütün sesi yarım ses adımlarıyla yukarı/aşağı kaydırır.");
    tip (fine.slider, "İnce akort (sent).");
    tip (xfade.slider, "Döngü geçişi: döngü başı ile sonu arasında yumuşak geçiş. Tık sesi duyarsan artır.");
    tip (gain.slider, "Çıkış seviyesi.");
    tip (attack.slider, "Atak: sesin açılma süresi. Kısa = vurgulu, uzun = yavaşça yükselen pad.");
    tip (decay.slider, "Decay: ataktan sonra sustain seviyesine iniş süresi.");
    tip (sustain.slider, "Sustain: tuş basılıyken kalınan seviye.");
    tip (release.slider, "Release: tuşu bırakınca sönme süresi.");
    tip (velamp.slider, "Velocity: vuruş gücünün sese etkisi. 0 = her nota aynı, 100 = yumuşak basınca çok kısık.");
    tip (glide.slider, "Glide: Mono/Legato modunda notalar arası kayma süresi.");
    tip (bend.slider, "Pitch bend aralığı (yarım ses).");
    tip (sens.slider, "Dilim hassasiyeti (Auto): yüksek = daha çok dilim, düşük = sadece güçlü vuruşlar.");
    tip (cutoff.slider, "Filtre kesim frekansı. LP'de düşürünce boğuklaşır, HP'de yükseltince incelir.");
    tip (reso.slider, "Rezonans: kesim frekansında vurgu. Çok = ıslık gibi, keskin filtre.");
    tip (fenv.slider, "Filtre zarfı miktarı: notanın başında filtreyi açar (+) ya da kapatır (-). Pluck sesleri için.");
    tip (keytrack.slider, "Key track: tiz notalarda filtre daha açık.");
    tip (fvel.slider, "Sert basınca filtre daha açık (parlak).");
    tip (lforate.slider, "LFO hızı.");
    tip (lfoamt.slider, "LFO miktarı: seçilen hedefi (perde, filtre, ses, pan) dalgalandırır.");
    tip (srcbpm.slider, "Örneğin kendi temposu. Döngülerde otomatik bulunur; Tempo Sync bununla şarkının temposunu karşılaştırır.");
    tip (drive.slider, "Drive: sıcak, doygun sürüş. Çok = kalın ve kirli.");
    tip (velstart.slider, "Velocity > Start: yumuşak basılan notalar örneğin biraz içinden başlar (daha yumuşak atak). Davul ve vokal kesmelerinde doğal his.");

    setSize (1180, 880);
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
    const int warp = (int) proc.getParam ("warp");
    srcbpm.dim (warp != 0);
    drive.dim (true); velstart.dim (true);
    stretchControl.setAlpha (warp == 2 ? 1.0f : 0.35f); stretchControl.setEnabled (warp == 2);
    chokeButton.setAlpha (mode != 0 ? 1.0f : 0.4f); chokeButton.setEnabled (mode != 0);
    midiButton.setAlpha (mode == 1 && hasSample ? 1.0f : 0.4f); midiButton.setEnabled (mode == 1 && hasSample);
    repaint (hostBpmButton.getBounds().translated (0, -17).withHeight (15));
}

void VelvetSamplerAudioProcessorEditor::paint (juce::Graphics& g)
{
    velvet::paintBackground (g, getLocalBounds().toFloat(), "LoopSampler");
    g.setFont (velvet::design::captionFont (10.5f));
    g.setColour (velvet::design::ink::muted());
    g.drawText ("LOOP",   loopControl.getBounds().translated (0, -17).withHeight (15), juce::Justification::centredLeft);
    g.drawText ("VOICE",  voiceControl.getBounds().translated (0, -17).withHeight (15), juce::Justification::centredLeft);
    g.drawText ("SLICES (from middle C)", sliceControl.getBounds().translated (0, -17).withHeight (15), juce::Justification::centredLeft);
    g.drawText ("TEMPO SYNC", warpControl.getBounds().translated (0, -17).withHeight (15), juce::Justification::centredLeft);
    g.drawText ("STRETCH", stretchControl.getBounds().translated (0, -17).withHeight (15), juce::Justification::centredLeft);
    g.drawText ("CHARACTER", characterControl.getBounds().translated (0, -17).withHeight (15), juce::Justification::centredLeft);
    g.setColour (velvet::design::ink::muted());
    g.drawText ("Song: " + juce::String (proc.getHostBpm(), 1) + " BPM", hostBpmButton.getBounds().translated (0, -17).withHeight (15), juce::Justification::centredLeft);
    for (const auto& [t, r] : groups) velvet::paintGroup (g, r, t);
}

void VelvetSamplerAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (18, 0);
    auto header = area.removeFromTop (60).reduced (0, 14);
    modeControl.setBounds (header.removeFromRight (300));
    header.removeFromRight (12);
    presetBar.setBounds (header.removeFromRight (230));
    header.removeFromLeft (200);
    loadButton.setBounds (header.removeFromLeft (80));    header.removeFromLeft (8);
    detectButton.setBounds (header.removeFromLeft (120)); header.removeFromLeft (8);
    reverseButton.setBounds (header.removeFromLeft (90));

    area.removeFromTop (16);
    auto row = area.removeFromTop (30);
    loopControl.setBounds (row.removeFromLeft (290));  row.removeFromLeft (24);
    voiceControl.setBounds (row.removeFromLeft (260)); row.removeFromLeft (24);
    sliceControl.setBounds (row.removeFromLeft (300)); row.removeFromLeft (24);
    chokeButton.setBounds (row.removeFromLeft (90).reduced (0, 2)); row.removeFromLeft (10);
    midiButton.setBounds (row.removeFromLeft (110).reduced (0, 2));

    area.removeFromTop (10);
    wave.setBounds (area.removeFromTop (236));
    area.removeFromTop (8);
    keys.setBounds (area.removeFromTop (54));
    area.removeFromTop (10);

    const int rowH = (getHeight() - area.getY() - 16 - 20) / 3;
    auto row1 = area.removeFromTop (rowH);
    area.removeFromTop (10);
    auto row2 = area.removeFromTop (rowH);
    area.removeFromTop (10);
    auto row3 = area.removeFromTop (rowH);
    auto inner = [] (juce::Rectangle<int> g) { return g.reduced (6, 4).withTrimmedTop (22); };

    auto r1 = velvet::splitGroups (row1, { 5, 7, 3 });
    auto r2 = velvet::splitGroups (row2, { 5, 6, 4 });
    auto r3 = velvet::splitGroups (row3, { 7, 5, 3 });
    groups = { { "SAMPLE", r1[0] }, { "AMP ENVELOPE", r1[1] }, { "VOICE", r1[2] },
               { "FILTER", r2[0] }, { "FILTER ENVELOPE", r2[1] }, { "LFO", r2[2] },
               { "TEMPO", r3[0] }, { "CHARACTER", r3[1] }, { "PLAY", r3[2] } };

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
    {
        auto r = inner (r3[0]);
        auto knobCell = r.removeFromLeft (110);
        srcbpm.setBounds (knobCell);
        r.removeFromLeft (14);
        auto top = r.removeFromTop (r.getHeight() / 2).withTrimmedTop (14);
        auto bottom = r.withTrimmedTop (14);
        warpControl.setBounds (top.removeFromLeft (260).withSizeKeepingCentre (260, 26));
        top.removeFromLeft (14);
        hostBpmButton.setBounds (top.removeFromLeft (120).withSizeKeepingCentre (120, 26));
        stretchControl.setBounds (bottom.removeFromLeft (260).withSizeKeepingCentre (260, 26));
    }
    {
        auto r = inner (r3[1]);
        auto left = r.removeFromLeft (r.getWidth() - 110).reduced (4, 0);
        characterControl.setBounds (left.withSizeKeepingCentre (left.getWidth(), 26).translated (0, 6));
        drive.setBounds (r);
    }
    velvet::placeRow (inner (r3[2]), { &velstart });
}
