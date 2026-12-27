#include "PluginEditor.h"

using P = VelvetDelayAudioProcessor;

namespace
{
    juce::String tr (const char* utf8) { return juce::String::fromUTF8 (utf8); }
}

CanyonPanel::CanyonPanel (P& p)
    : proc (p),
      modeControl    (*p.apvts.getParameter ("mode"),    P::modeNames),
      stereoControl  (*p.apvts.getParameter ("stereo"),  P::stereoNames),
      syncControl    (*p.apvts.getParameter ("sync"),    P::syncNames),
      linkControl    (*p.apvts.getParameter ("link"),    P::linkNames),
      timeChgControl (*p.apvts.getParameter ("timechg"), P::timeChangeNames),
      filtPosControl (*p.apvts.getParameter ("filtpos"), P::filterPosNames),
      presetBar (p), echoView (p)
{
    for (juce::Component* c : { (juce::Component*) &modeControl, (juce::Component*) &stereoControl, (juce::Component*) &syncControl,
                                (juce::Component*) &linkControl, (juce::Component*) &timeChgControl, (juce::Component*) &filtPosControl,
                                (juce::Component*) &presetBar, (juce::Component*) &echoView, (juce::Component*) &freezeButton,
                                (juce::Component*) &tapButton, (juce::Component*) &dryKillButton, (juce::Component*) &headsBox,
                                (juce::Component*) &headsLabel, (juce::Component*) &filtPosLabel })
        addAndMakeVisible (*c);
    modeControl.setFontSize (12.0f);
    freezeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "freeze", freezeButton);
    dryKillButton.setClickingTogglesState (true);
    dryKillAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "drykill", dryKillButton);
    headsBox.addItemList (P::headNames, 1);
    headsAttachment = std::make_unique<juce::ComboBoxParameterAttachment> (*p.apvts.getParameter ("heads"), headsBox);
    tapButton.onClick = [this] { tap(); };
    for (auto* l : { &headsLabel, &filtPosLabel })
    {
        l->setJustificationType (juce::Justification::centred);
        l->setFont (velvet::design::captionFont (10.5f));
        l->setColour (juce::Label::textColourId, velvet::design::ink::muted());
    }
    headsLabel.setText ("HEADS", juce::dontSendNotification);
    filtPosLabel.setText ("FILTER ON", juce::dontSendNotification);

    auto& s = p.apvts;
    divL.init (*this, s, "divl", "TIME L");      divR.init (*this, s, "divr", "TIME R");
    msL.init (*this, s, "msl", "TIME L");        msR.init (*this, s, "msr", "TIME R");
    ratio.init (*this, s, "ratio", "R RATIO");   feel.init (*this, s, "feel", "FEEL");
    groove.init (*this, s, "groove", "GROOVE");  glide.init (*this, s, "glide", "GLIDE");
    feedback.init (*this, s, "feedback", "FEEDBACK");
    lowCut.init (*this, s, "lowcut", "LOW CUT"); highCut.init (*this, s, "highcut", "HIGH CUT");
    diffusion.init (*this, s, "diffusion", "DIFFUSION");
    drive.init (*this, s, "drive", "DRIVE");     mod.init (*this, s, "mod", "WOW / MOD");
    modRate.init (*this, s, "modrate", "MOD RATE"); noise.init (*this, s, "noise", "NOISE / AGE");
    duck.init (*this, s, "duck", "DUCKING");     duckAtt.init (*this, s, "duckatt", "ATTACK");
    duckRel.init (*this, s, "duckrel", "RELEASE");
    width.init (*this, s, "width", "WIDTH");     mix.init (*this, s, "mix", "MIX");
    output.init (*this, s, "output", "OUTPUT");
    feedback.slider.setAccent (velvet::ui::accentB, velvet::ui::accentA);
    feel.slider.getProperties().set ("bipolar", true);

    // ---- Turkish tooltips ----
    auto tip = [] (K& k, const char* t) { k.slider.setTooltip (tr (t)); };
    modeControl.setTooltip (tr ("Eko karakteri. Digital: temiz. Tape: bant ekosu (wow/flutter, sıcak doygunluk). Analog: BBD pedalı (koyu, yumuşak). "
                                "Diffuse: tekrarlar reverb gibi dağılır. Multi-Head: üç okuma kafalı bant makinesi. Reverse: ters eko. Cassette: lo-fi kaset."));
    stereoControl.setTooltip (tr ("Stereo: sol ve sağ ayrı. Ping-Pong: tekrarlar sağ-sol gezer. Wide: sağ taraf 17 ms kaydırılır, geniş. Mono: tek ve ortada."));
    syncControl.setTooltip (tr ("Sync: süre şarkının temposuna kilitlenir. ms: süreyi milisaniye olarak serbestçe ayarlarsın."));
    linkControl.setTooltip (tr ("Link: sağ ve sol aynı süre. Free: sağ süre ayrı ayarlanır. Ratio: sağ süre, sol sürenin R RATIO katıdır."));
    timeChgControl.setTooltip (tr ("Süre değişince ne olsun. Auto: moda göre. Glide: bant gibi kayarak değişir (perde kayar). Jump: perde kaymadan, yumuşak geçişle atlar."));
    filtPosControl.setTooltip (tr ("Repeats: LOW/HIGH CUT sadece tekrarları her turda biraz daha süzer (ilk eko tam). All Echoes: ilk ekodan itibaren hepsi süzülür."));
    freezeButton.setTooltip (tr ("O anki tekrarları sonsuza kadar döndürür, yeni ses girmez. Açıp kapatmak tıksızdır."));
    tapButton.setTooltip (tr ("Tempoya birkaç kez tıkla: süre tıklama aralığına ayarlanır (ms moduna geçer)."));
    dryKillButton.setTooltip (tr ("Kuru (işlenmemiş) sesi tamamen keser, sadece eko çıkar. Send/aux kanalında kullan."));
    headsBox.setTooltip (tr ("Multi-Head modunda hangi okuma kafaları çalsın. Kafalar 1x, 2x ve 3x süredir; karışımları ritmik desenler verir."));
    tip (divL, "Sol kanalın (Link açıksa ikisinin) eko süresi, tempoya göre. T = triole, D = noktalı.");
    tip (divR, "Sağ kanalın eko süresi (Link kapalıyken).");
    tip (msL, "Sol kanalın (Link açıksa ikisinin) eko süresi, milisaniye. 80-120 ms slapback, 250-500 ms klasik eko.");
    tip (msR, "Sağ kanalın eko süresi (Link kapalıyken).");
    tip (ratio, "Ratio modunda sağ süre = sol süre x bu oran. 0.75x ya da 1.50x hoş poliritimler verir.");
    tip (feel, "Ekoları ızgaradan oynatır. Eksi: önde (aceleci, enerjik). Artı: geride (rahat, ağır).");
    tip (groove, "Swing: ekolar sırayla uzun-kısa olur. 50 = düz, 66 = triole swing, 75 = ağır shuffle.");
    tip (glide, "Glide sırasında yeni süreye ne kadar sürede kayılacağı. Uzun = yavaş perde kayması.");
    tip (feedback, "Tekrar sayısı. %100'e yaklaştıkça eko uzar; %100 üstü kontrollü kendi kendine çalma (siren).");
    tip (lowCut, "Tekrarların basını keser. 150-300 Hz vokalde ve gitarda çamuru önler. Off = kapalı.");
    tip (highCut, "Tekrarların tizini keser. Düşük değer ekoyu koyulaştırır ve miksin arkasına iter.");
    tip (diffusion, "Diffuse modunda ekoların ne kadar dağılıp reverb gibi yayılacağı.");
    tip (drive, "Bant/BBD doygunluğu. Artınca ekolar ısınır, sıkışır ve hafifçe kirlenir.");
    tip (mod, "Wow ve flutter (bant), chorus (BBD). Artınca perde dalgalanır; çok olunca kaset gibi yalpalar.");
    tip (modRate, "Modülasyon hızı. 1.00x makinenin doğal hızı; yüksek değer chorus/vibrato gibi.");
    tip (noise, "Yaş ve gürültü: bant hışırtısı, BBD gürültüsü, kasette hışırtı ve anlık ses düşmeleri. 0 = temiz.");
    tip (duck, "Sen çalarken/söylerken eko kısılır, boşluklarda yükselir. Vokalde ekoyu anlaşılır tutar.");
    tip (duckAtt, "Ducking'in ne kadar hızlı devreye gireceği. Kısa = hemen kısar.");
    tip (duckRel, "Ses bitince ekonun geri gelme süresi. Kısa: hemen gelir, uzun: yavaşça yükselir.");
    tip (width, "Eko stereo genişliği. %0 mono, %100 normal, %150 çok geniş.");
    tip (mix, "Kuru ses ile eko dengesi. Send kanalında %100 yap.");
    tip (output, "Çıkış seviyesi.");

    startTimerHz (30);
}

CanyonPanel::~CanyonPanel() { stopTimer(); }

void CanyonPanel::tap()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    if (! tapTimes.empty() && now - tapTimes.back() > 2000.0) tapTimes.clear();
    tapTimes.push_back (now);
    if (tapTimes.size() > 5) tapTimes.erase (tapTimes.begin());
    if (tapTimes.size() < 2) return;
    const double interval = (tapTimes.back() - tapTimes.front()) / (double) (tapTimes.size() - 1);
    auto set = [this] (const char* id, float v)
    {
        if (auto* rp = proc.apvts.getParameter (id))
        {
            rp->beginChangeGesture();
            rp->setValueNotifyingHost (rp->convertTo0to1 (v));
            rp->endChangeGesture();
        }
    };
    set ("sync", 1.0f);
    set ("msl", (float) juce::jlimit (1.0, 3900.0, interval));
}

void CanyonPanel::timerCallback()
{
    const int sync = (int) proc.getParam ("sync");
    if (sync != shownSync)
    {
        shownSync = sync;
        divL.setVisible (sync == 0); divR.setVisible (sync == 0);
        msL.setVisible (sync == 1);  msR.setVisible (sync == 1);
    }
    const int link = (int) proc.getParam ("link");
    const int stereo = (int) proc.getParam ("stereo");
    const int mode = (int) proc.getParam ("mode");
    const bool freeze = proc.getParam ("freeze") > 0.5f;
    for (auto* k : { &divL, &msL, &mix, &output, &feel, &duck }) k->dim (true);
    for (auto* k : { &divR, &msR }) k->dim (link == 0 && stereo != 3);
    ratio.dim (link == 2 && stereo != 3);
    width.dim (stereo != 3);
    linkControl.setAlpha (stereo == 3 ? 0.35f : 1.0f);
    for (auto* k : { &feedback, &lowCut, &highCut }) k->dim (! freeze);
    groove.dim (mode != 4 && mode != 5);
    const bool glides = (int) proc.getParam ("timechg") == 1 || ((int) proc.getParam ("timechg") == 0 && (mode == 1 || mode == 2 || mode == 4 || mode == 6));
    glide.dim (glides && mode != 5);
    drive.dim (mode != 0);
    mod.dim (mode != 0 && mode != 5);
    modRate.dim (mode != 0 && mode != 5 && proc.getParam ("mod") > 0.5f);
    noise.dim (mode == 1 || mode == 2 || mode == 4 || mode == 6);
    diffusion.dim (mode == 3);
    duckAtt.dim (proc.getParam ("duck") > 0.5f);
    duckRel.dim (proc.getParam ("duck") > 0.5f);
    headsBox.setAlpha (mode == 4 ? 1.0f : 0.35f);
    headsLabel.setAlpha (mode == 4 ? 1.0f : 0.35f);
}

void CanyonPanel::paint (juce::Graphics& g)
{
    velvet::paintBackground (g, getLocalBounds().toFloat(), "EchoDelay");
    g.setFont (velvet::design::captionFont (10.5f));
    g.setColour (velvet::design::ink::muted());
    g.drawText ("STEREO", stereoControl.getBounds().translated (0, -18).withHeight (16), juce::Justification::centredLeft);
    g.drawText ("TIME", syncControl.getBounds().translated (0, -18).withHeight (16), juce::Justification::centredLeft);
    g.drawText ("L / R", linkControl.getBounds().translated (0, -18).withHeight (16), juce::Justification::centredLeft);
    g.drawText ("TIME CHANGE", timeChgControl.getBounds().translated (0, -18).withHeight (16), juce::Justification::centredLeft);
    for (const auto& [t, r] : groups) velvet::paintGroup (g, r, t);
}

void CanyonPanel::resized()
{
    auto area = getLocalBounds().reduced (18, 0);
    auto header = area.removeFromTop (62).reduced (0, 15);
    modeControl.setBounds (header.removeFromRight (590));
    presetBar.setBounds (header.withSizeKeepingCentre (290, 32).translated (60, 0));

    area.removeFromTop (20);
    auto row = area.removeFromTop (32);
    freezeButton.setBounds (row.removeFromRight (130));
    row.removeFromRight (10);
    tapButton.setBounds (row.removeFromRight (70));
    stereoControl.setBounds (row.removeFromLeft (330));
    row.removeFromLeft (22);
    syncControl.setBounds (row.removeFromLeft (130));
    row.removeFromLeft (22);
    linkControl.setBounds (row.removeFromLeft (200));
    row.removeFromLeft (22);
    timeChgControl.setBounds (row.removeFromLeft (210));

    area.removeFromTop (12);
    echoView.setBounds (area.removeFromTop (222));
    area.removeFromTop (12);
    auto bottom = area.removeFromTop (getHeight() - area.getY() - 14);

    auto r = velvet::splitGroups (bottom, { 4, 4, 4, 2, 3 });
    groups = { { "TIME", r[0] }, { "FEEDBACK", r[1] }, { "CHARACTER", r[2] }, { "DUCKING", r[3] }, { "OUTPUT", r[4] } };
    auto inner = [] (juce::Rectangle<int> g) { return g.reduced (6, 6).withTrimmedTop (24); };
    auto rows = [&] (juce::Rectangle<int> g, juce::Rectangle<int>& top, juce::Rectangle<int>& bot)
    {
        auto in = inner (g);
        top = in.removeFromTop (in.getHeight() / 2);
        bot = in;
        // compact knob cells (label, knob, value close together), centred in each half
        top = top.withSizeKeepingCentre (top.getWidth(), juce::jmin (top.getHeight(), 156));
        bot = bot.withSizeKeepingCentre (bot.getWidth(), juce::jmin (bot.getHeight(), 156));
    };
    juce::Rectangle<int> t, b;

    rows (r[0], t, b);
    { auto tt = t; velvet::placeRow (tt.removeFromLeft (t.getWidth() / 2), { &divL, &divR }); }
    { auto tt = t; velvet::placeRow (tt.removeFromLeft (t.getWidth() / 2), { &msL, &msR }); }
    { auto tt = t; tt.removeFromLeft (t.getWidth() / 2); velvet::placeRow (tt, { &ratio, &feel }); }
    { auto bb = b; bb.removeFromLeft (b.getWidth() / 4); velvet::placeRow (bb.removeFromLeft (b.getWidth() / 2), { &groove, &glide }); }

    rows (r[1], t, b);
    velvet::placeRow (t.removeFromLeft (t.getWidth() * 3 / 4), { &feedback, &lowCut, &highCut });
    {
        auto bb = b;
        auto seg = bb.removeFromLeft (b.getWidth() / 2);
        filtPosLabel.setBounds (seg.removeFromTop (16));
        filtPosControl.setBounds (seg.withSizeKeepingCentre (seg.getWidth() - 12, 30).translated (0, -10));
        velvet::placeRow (bb.removeFromLeft (b.getWidth() / 4), { &diffusion });
    }

    rows (r[2], t, b);
    velvet::placeRow (t.removeFromLeft (t.getWidth() * 3 / 4), { &drive, &mod, &modRate });
    {
        auto bb = b;
        velvet::placeRow (bb.removeFromLeft (b.getWidth() / 4), { &noise });
        auto hb = bb.removeFromLeft (b.getWidth() / 2);
        headsLabel.setBounds (hb.removeFromTop (16));
        headsBox.setBounds (hb.withSizeKeepingCentre (hb.getWidth() - 20, 28).translated (0, -10));
    }

    rows (r[3], t, b);
    velvet::placeRow (t, { &duck, &duckAtt });
    { auto bb = b; bb.removeFromLeft (b.getWidth() / 4); velvet::placeRow (bb.removeFromLeft (b.getWidth() / 2), { &duckRel }); }

    rows (r[4], t, b);
    velvet::placeRow (t, { &width, &mix, &output });
    dryKillButton.setBounds (b.withSizeKeepingCentre (juce::jmin (150, b.getWidth() - 20), 30).translated (0, -12));
}

//==============================================================================
VelvetDelayAudioProcessorEditor::VelvetDelayAudioProcessorEditor (P& p)
    : AudioProcessorEditor (&p), proc (p), panel (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (panel);
    panel.setBounds (0, 0, CanyonPanel::kWidth, CanyonPanel::kHeight);
    const double scale = juce::jlimit (0.6, 2.0, (double) p.apvts.state.getProperty ("uiScale", 1.0));
    setResizable (true, true);
    setResizeLimits (juce::roundToInt (CanyonPanel::kWidth * 0.6), juce::roundToInt (CanyonPanel::kHeight * 0.6),
                     juce::roundToInt (CanyonPanel::kWidth * 2.0), juce::roundToInt (CanyonPanel::kHeight * 2.0));
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) CanyonPanel::kWidth / (double) CanyonPanel::kHeight);
    setSize (juce::roundToInt (CanyonPanel::kWidth * scale), juce::roundToInt (CanyonPanel::kHeight * scale));
}

VelvetDelayAudioProcessorEditor::~VelvetDelayAudioProcessorEditor() { setLookAndFeel (nullptr); }

void VelvetDelayAudioProcessorEditor::resized()
{
    const float scale = (float) getWidth() / (float) CanyonPanel::kWidth;
    panel.setTransform (juce::AffineTransform::scale (scale));
    proc.apvts.state.setProperty ("uiScale", scale, nullptr);
}
