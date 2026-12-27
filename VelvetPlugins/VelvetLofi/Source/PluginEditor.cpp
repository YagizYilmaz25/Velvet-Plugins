#include "PluginEditor.h"

namespace
{
    enum PanelId { kTape = 0, kCrush, kVinyl, kSpace, kTone, kMaster, kCount };

    juce::String tr (const char* utf8) { return juce::String::fromUTF8 (utf8); }
}

SepiaPanel::SepiaPanel (VelvetLofiAudioProcessor& p, velvet::ui::VelvetLookAndFeel& l)
    : processorRef (p),
      lnf (l),
      display (p, l),
      presetBar (p, l),
      tapePower  (*p.apvts.getParameter ("tape_on"),  l),
      vinylPower (*p.apvts.getParameter ("vinyl_on"), l),
      crushPower (*p.apvts.getParameter ("crush_on"), l),
      spacePower (*p.apvts.getParameter ("space_on"), l),
      rpmSel     (*p.apvts.getParameter ("vinyl_rpm"),  VelvetLofiAudioProcessor::rpmNames, l),
      humSel     (*p.apvts.getParameter ("hum_freq"),   VelvetLofiAudioProcessor::humNames, l),
      spaceSel   (*p.apvts.getParameter ("space_type"), VelvetLofiAudioProcessor::spaceTypeNames, l),
      slopeSel   (*p.apvts.getParameter ("cut_slope"),  juce::StringArray { "12 dB", "24 dB" }, l)
{
    addAndMakeVisible (display);
    addAndMakeVisible (presetBar);
    for (auto* c : { (juce::Component*) &tapePower, (juce::Component*) &vinylPower, (juce::Component*) &crushPower,
                     (juce::Component*) &spacePower, (juce::Component*) &rpmSel, (juce::Component*) &humSel,
                     (juce::Component*) &spaceSel, (juce::Component*) &slopeSel })
        addAndMakeVisible (c);
    for (auto* s : { &rpmSel, &humSel, &spaceSel, &slopeSel })
        s->setFontSize (10.5f);

    tapePower.setTooltip  (tr ("TAPE modülünü açar ya da kapatır (yumuşak geçişle, tık yapmaz)."));
    vinylPower.setTooltip (tr ("VINYL / NOISE modülünü açar ya da kapatır: plak etkileri ve bütün gürültüler."));
    crushPower.setTooltip (tr ("CRUSH modülünü açar ya da kapatır: bit derinliği ve örnekleme hızı düşürme."));
    spacePower.setTooltip (tr ("SPACE modülünü açar ya da kapatır: küçük oda, yay ya da oda yankısı."));
    rpmSel.setTooltip (tr ("Plak hızı: dönme hızını, eğriliği ve tıkırtıların sıklığını belirler. "
                           "78 devir, eski gomalak plaklar gibi koyu ve mono bir yüzey sesi verir."));
    humSel.setTooltip (tr ("Şebeke frekansı: Türkiye ve Avrupa'da 50 Hz, Amerika'da 60 Hz."));
    spaceSel.setTooltip (tr ("Room: küçük oda. Spring: yaylı reverb, vuruşlarda 'boing' der. Chamber: daha büyük, yumuşak bir yankı odası."));
    slopeSel.setTooltip (tr ("Kesme filtrelerinin eğimi: 24 dB/oct daha keskin keser (telefon ve radyo sesi için)."));

    auto setupCombo = [this] (Combo& c, const char* id, const juce::StringArray& items, const char* tip)
    {
        c.box.addItemList (items, 1);
        c.box.setTooltip (tr (tip));
        c.box.setJustificationType (juce::Justification::centredLeft);
        addAndMakeVisible (c.box);
        c.attachment = std::make_unique<APVTS::ComboBoxAttachment> (processorRef.apvts, id, c.box);
    };
    setupCombo (tapeType, "tape_type", VelvetLofiAudioProcessor::tapeTypeNames,
                "Bant türü: her tür bas tümseğini, tiz kaybını, doygunluğu, hışırtının rengini ve titremeyi değiştirir. "
                "Classic, sürüm 1'in bandıdır.");
    setupCombo (crushMode, "crushmode", VelvetLofiAudioProcessor::crushModeNames,
                "Crusher rengi. Sampler: önce ve sonra filtreli, yumuşak. Raw: filtresiz, sert ve dijital. "
                "Vintage 12-Bit: giriş filtresi yok, çevirici hataları, eski sampler gibi. Clean: aliasing yok, yalnız bant genişliği daralır. "
                "Companded: mu-law, sessiz yerlerde temiz, yüksek seslerde kumlu.");

    noiseStop.setButtonText ("STOP");
    noiseStop.setTooltip (tr ("Açıkken gürültü, DAW'da çalma durunca yavaşça susar ve çalmaya basınca geri gelir."));
    addAndMakeVisible (noiseStop);
    noiseStopAttachment = std::make_unique<APVTS::ButtonAttachment> (processorRef.apvts, "noise_stop", noiseStop);

    panels[kTape]   = { "TAPE",          {}, &tapePower };
    panels[kCrush]  = { "CRUSH",         {}, &crushPower };
    panels[kVinyl]  = { "VINYL / NOISE", {}, &vinylPower };
    panels[kSpace]  = { "SPACE",         {}, &spacePower };
    panels[kTone]   = { "TONE",          {}, nullptr };
    panels[kMaster] = { "MASTER",        {}, nullptr };

    struct Info { const char* id; const char* name; int panel; const char* tip; };
    const Info infos[] = {
        { "saturation",   "SATURATION", kTape, "Bant doygunluğu: sesi ısıtır, hafifçe sıkıştırır ve harmonik ekler. Artırdıkça ton kalınlaşır ve kirlenir; seviye yaklaşık sabit kalır." },
        { "wow",          "WOW",        kTape, "Yavaş hız dalgalanması: perde yavaşça kayar. Artırdıkça eski bir kaset gibi sallanır." },
        { "wow_rate",     "WOW RATE",   kTape, "Wow hızı. Düşük değerler geniş ve yavaş, yüksek değerler daha sık bir dalgalanma verir." },
        { "flutter",      "FLUTTER",    kTape, "Hızlı titreşim (motor ve bandın kafaya sürtünmesi). Artırdıkça ses titrer ve bulanıklaşır." },
        { "flutter_rate", "FLUT RATE",  kTape, "Flutter hızı. Düşük değerler titrek, yüksek değerler pürüzlü bir tını verir." },
        { "age",          "AGE",        kTape, "Bandın yaşı: tizler azalır ve 'head bump' denen bas tümseği belirginleşir." },
        { "dropouts",     "DROPOUTS",   kTape, "Bantta kısa ses düşmeleri: ses bir an kısılır ve tizini kaybeder." },
        { "azimuth",      "AZIMUTH",    kTape, "Kafa açısı hatası: sol ve sağ kanal ayrı dalgalanır, stereo genişler, tizler biraz azalır." },

        { "bits",         "BITS",       kCrush, "Bit derinliği: düşürdükçe ses kumlu ve sert olur. 12 bit klasik sampler sesidir." },
        { "rate",         "RATE",       kCrush, "Örnekleme hızı: düşürdükçe tizler kaybolur ve metalik yansımalar (aliasing) belirir." },
        { "jitter",       "JITTER",     kCrush, "Örnekleme saatindeki rastgele kayma: sese pürüzlü, gürültülü bir doku ekler." },

        { "crackle",      "CRACKLE",    kVinyl, "Çıtırtının yoğunluğu ve seviyesi." },
        { "crackle_size", "SIZE",       kVinyl, "Çıtırtı boyu: düşük değerler ince toz, yüksek değerler iri 'pop'lar ve tok vuruşlar verir." },
        { "wear",         "WEAR",       kVinyl, "Plağın aşınması: tizler azalır, tizler hafifçe bozulur, her devirde tekrar eden tıkırtılar ve ince toz eklenir." },
        { "warp",         "WARP",       kVinyl, "Eğri plak: her devirde bir kez perde dalgalanır." },
        { "hiss",         "HISS",       kVinyl, "Hışırtı (bant ya da plak yüzeyi). Rengi bant türüne ve plak hızına göre değişir." },
        { "rumble",       "RUMBLE",     kVinyl, "Pikabın alçak frekanslı uğultusu." },
        { "hum",          "HUM",        kVinyl, "Şebeke vınlaması (50 ya da 60 Hz ve harmonikleri), eski amfi ve kablo sesi." },
        { "follow",       "FOLLOW",     kVinyl, "Gürültü sese bağlı açılır: %0'da hep çalar, %100'de ses yokken gürültü de susar." },
        { "duck",         "DUCK",       kVinyl, "Ses yükseldikçe gürültüyü kısar; gürültü yalnız sessiz anlarda belirgin olur." },

        { "space_decay",  "DECAY",      kSpace, "Yankının süresi (saniye)." },
        { "space_tone",   "TONE",       kSpace, "Yankının parlaklığı: düşük değerler koyu, yüksek değerler parlak bir yankı verir." },
        { "space_mix",    "AMOUNT",     kSpace, "Yankı miktarı." },

        { "lowcut",       "LOW CUT",    kTone, "Bas kesme. En solda (20 Hz) kapalıdır." },
        { "highcut",      "HIGH CUT",   kTone, "Tiz kesme. En sağda (20 kHz) kapalıdır." },
        { "tilt",         "TILT",       kTone, "Ton eğimi: sağa çevirince tizler artar ve baslar azalır, sola çevirince tersi olur." },
        { "width",        "WIDTH",      kTone, "Stereo genişlik: %0 mono, %100 orijinal, %150 daha geniş." },

        { "input",        "INPUT",      kMaster, "Giriş kazancı: bandı ve crusher'ı daha sert sürer. Kuru sinyali etkilemez." },
        { "magnitude",    "MAGNITUDE",  kMaster, "Bütün modüllerin miktarını birlikte ölçekler: %0'da etki yok, %100'de ayarlandığı gibi. Otomasyon için idealdir." },
        { "flux",         "FLUX",       kMaster, "Organik dalgalanma: doygunluk, ton, gürültü ve hız zamanla hafifçe değişir, ses canlanır." },
        { "mix",          "MIX",        kMaster, "Kuru ve işlenmiş sesin karışımı." },
        { "output",       "OUTPUT",     kMaster, "Çıkış seviyesi." },
    };

    for (const auto& info : infos)
    {
        auto k = std::make_unique<Knob>();
        k->id = info.id;
        k->panel = info.panel;

        k->label.setText (info.name, juce::dontSendNotification);
        k->label.setJustificationType (juce::Justification::centred);
        k->label.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        k->label.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.55f));
        k->label.setInterceptsMouseClicks (false, false);
        k->slider.setTooltip (tr (info.tip));

        addAndMakeVisible (k->slider);
        addAndMakeVisible (k->label);

        k->attachment = std::make_unique<APVTS::SliderAttachment> (processorRef.apvts, info.id, k->slider);
        knobs.push_back (std::move (k));
    }

    startTimerHz (30);
}

SepiaPanel::~SepiaPanel()
{
    stopTimer();
}

void SepiaPanel::timerCallback()
{
    // dim the controls of a module that is switched off
    auto alphaFor = [this] (int panel)
    {
        const auto* pw = panels[(size_t) panel].power;
        return (pw == nullptr || pw->isOn()) ? 1.0f : 0.38f;
    };
    for (auto& k : knobs)
    {
        const float a = alphaFor (k->panel);
        if (std::abs (k->slider.getAlpha() - a) > 0.01f)
        {
            k->slider.setAlpha (a);
            k->label.setAlpha (a);
        }
    }
    tapeType.box.setAlpha (alphaFor (kTape));
    crushMode.box.setAlpha (alphaFor (kCrush));
    rpmSel.setAlpha (alphaFor (kVinyl));
    humSel.setAlpha (alphaFor (kVinyl));
    noiseStop.setAlpha (alphaFor (kVinyl));
    spaceSel.setAlpha (alphaFor (kSpace));

    const int state = (tapePower.isOn() ? 1 : 0) | (vinylPower.isOn() ? 2 : 0) | (crushPower.isOn() ? 4 : 0) | (spacePower.isOn() ? 8 : 0);
    if (state != lastPowerState)
    {
        lastPowerState = state;
        repaint (getLocalBounds().withTop (display.getBottom()));
    }
}

void SepiaPanel::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();

    velvet::design::paintBackdrop (g, b, lnf.palette());

    // subtle film grain, fixed pattern
    {
        juce::Random r (7);
        g.setColour (juce::Colours::white.withAlpha (0.025f));
        for (int i = 0; i < 1000; ++i)
            g.fillRect (r.nextFloat() * b.getWidth(), r.nextFloat() * b.getHeight(), 1.0f, 1.0f);
    }

    velvet::design::paintWordmark (g, juce::Rectangle<float> (24.0f, 10.0f, 360.0f, 44.0f), "LofiTape", lnf.palette());

    for (int i = 0; i < kCount; ++i)
    {
        const auto& p = panels[(size_t) i];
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

void SepiaPanel::resized()
{
    auto area = getLocalBounds();

    auto header = area.removeFromTop (64).reduced (18, 12);
    presetBar.setBounds (header.withSizeKeepingCentre (320, 36).translated (60, 0));

    display.setBounds (area.removeFromTop (172).reduced (18, 0));
    area.removeFromTop (12);
    area = area.reduced (18, 0).withTrimmedBottom (14);

    const int gap = 12;
    const int rowH = (area.getHeight() - 2 * gap) / 3;
    auto row1 = area.removeFromTop (rowH);  area.removeFromTop (gap);
    auto row2 = area.removeFromTop (rowH);  area.removeFromTop (gap);
    auto row3 = area;

    // row 1: TAPE (8 knobs) | CRUSH (3 knobs)
    const int unit1 = (row1.getWidth() - gap) / 11;
    panels[kTape].bounds  = row1.removeFromLeft (unit1 * 8);
    row1.removeFromLeft (gap);
    panels[kCrush].bounds = row1;
    // row 2: VINYL / NOISE (9 knobs)
    panels[kVinyl].bounds = row2;
    // row 3: SPACE (3) | TONE (4) | MASTER (5)
    const int unit3 = (row3.getWidth() - 2 * gap) / 12;
    panels[kSpace].bounds  = row3.removeFromLeft (unit3 * 3);
    row3.removeFromLeft (gap);
    panels[kTone].bounds   = row3.removeFromLeft (unit3 * 4);
    row3.removeFromLeft (gap);
    panels[kMaster].bounds = row3;

    for (auto& p : panels)
        if (p.power != nullptr)
            p.power->setBounds (p.bounds.getX() + 12, p.bounds.getY() + 9, 24, 24);

    auto headerRight = [this] (int panel, int w) { const auto& b = panels[(size_t) panel].bounds; return juce::Rectangle<int> (b.getRight() - w - 12, b.getY() + 9, w, 24); };
    tapeType.box.setBounds (headerRight (kTape, 190));
    crushMode.box.setBounds (headerRight (kCrush, 160));
    {
        auto r = headerRight (kVinyl, 470);
        noiseStop.setBounds (r.removeFromRight (80));
        r.removeFromRight (14);
        humSel.setBounds (r.removeFromRight (120));
        r.removeFromRight (14);
        rpmSel.setBounds (r.removeFromRight (180));
    }
    spaceSel.setBounds (headerRight (kSpace, 158));
    slopeSel.setBounds (headerRight (kTone, 120));

    for (int pi = 0; pi < kCount; ++pi)
    {
        std::vector<Knob*> inPanel;
        for (auto& k : knobs) if (k->panel == pi) inPanel.push_back (k.get());
        if (inPanel.empty()) continue;

        auto r = panels[(size_t) pi].bounds.reduced (8, 8).withTrimmedTop (32);
        const int w = r.getWidth() / (int) inPanel.size();
        for (auto* k : inPanel)
        {
            auto cell = r.removeFromLeft (w).reduced (3, 0);
            cell = cell.withSizeKeepingCentre (juce::jmin (cell.getWidth(), 112), cell.getHeight());
            k->label.setBounds (cell.removeFromTop (16));
            k->slider.setBounds (cell);
        }
    }
}

//==============================================================================
VelvetLofiAudioProcessorEditor::VelvetLofiAudioProcessorEditor (VelvetLofiAudioProcessor& p)
    : AudioProcessorEditor (&p),
      processorRef (p),
      panel (p, lnf)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (panel);

    float scale = processorRef.editorScale;
    if (scale <= 0.0f)
        scale = 1.0f;
    // fit the screen on first open
    if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
    {
        const auto ua = d->userArea;
        scale = juce::jmin (scale, (float) (ua.getHeight() - 80) / (float) SepiaPanel::kHeight,
                                   (float) (ua.getWidth() - 40) / (float) SepiaPanel::kWidth);
    }
    scale = juce::jlimit (0.75f, 2.0f, scale);

    setResizable (true, true);
    setResizeLimits (juce::roundToInt (SepiaPanel::kWidth * 0.75f), juce::roundToInt (SepiaPanel::kHeight * 0.75f),
                     SepiaPanel::kWidth * 2, SepiaPanel::kHeight * 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) SepiaPanel::kWidth / (double) SepiaPanel::kHeight);
    setSize (juce::roundToInt (SepiaPanel::kWidth * scale), juce::roundToInt (SepiaPanel::kHeight * scale));
}

VelvetLofiAudioProcessorEditor::~VelvetLofiAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void VelvetLofiAudioProcessorEditor::resized()
{
    const float scale = (float) getWidth() / (float) SepiaPanel::kWidth;
    panel.setBounds (0, 0, SepiaPanel::kWidth, SepiaPanel::kHeight);
    panel.setTransform (juce::AffineTransform::scale (scale));
    processorRef.editorScale = scale;
}
