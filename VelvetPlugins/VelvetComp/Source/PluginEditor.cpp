#include "PluginEditor.h"

namespace
{
    bool coloursClose (juce::Colour a, juce::Colour b)
    {
        return std::abs ((int) a.getRed()   - (int) b.getRed())   <= 2
            && std::abs ((int) a.getGreen() - (int) b.getGreen()) <= 2
            && std::abs ((int) a.getBlue()  - (int) b.getBlue())  <= 2;
    }

    juce::String tr (const char* utf8) { return juce::String::fromUTF8 (utf8); }
}

CompPanel::CompPanel (VelvetCompAudioProcessor& p, velvet::ui::VelvetLookAndFeel& l)
    : lnf (l),
      processorRef (p),
      display (p, lnf),
      modeControl (*p.apvts.getParameter ("mode"), VelvetCompAudioProcessor::modeNames, lnf),
      hqControl   (*p.apvts.getParameter ("hq"),   VelvetCompAudioProcessor::hqNames, lnf),
      chanControl (*p.apvts.getParameter ("chan"), juce::StringArray { "Stereo", "Mid", "Side", "M/S" }, lnf),
      presetBar (p, lnf),
      autoRelButton ("AUTO RELEASE", lnf),
      autoGainButton ("AUTO GAIN", lnf),
      allButton ("ALL BUTTONS", lnf),
      listenButton ("SC LISTEN", lnf),
      extScButton ("EXT SIDECHAIN", lnf)
{
    const auto theme = velvet::ui::themeFor ((int) processorRef.get ("mode"));
    lnf.accent  = theme.accent;
    lnf.accent2 = theme.accent2;

    for (juce::Component* c : { (juce::Component*) &display, (juce::Component*) &modeControl, (juce::Component*) &hqControl,
                                (juce::Component*) &chanControl, (juce::Component*) &presetBar, (juce::Component*) &autoRelButton,
                                (juce::Component*) &autoGainButton, (juce::Component*) &allButton, (juce::Component*) &listenButton,
                                (juce::Component*) &extScButton, (juce::Component*) &undoButton, (juce::Component*) &redoButton })
        addAndMakeVisible (*c);

    autoRelAtt  = std::make_unique<APVTS::ButtonAttachment> (processorRef.apvts, "autorel",  autoRelButton);
    autoGainAtt = std::make_unique<APVTS::ButtonAttachment> (processorRef.apvts, "autogain", autoGainButton);
    allAtt      = std::make_unique<APVTS::ButtonAttachment> (processorRef.apvts, "all",      allButton);
    listenAtt   = std::make_unique<APVTS::ButtonAttachment> (processorRef.apvts, "sclisten", listenButton);
    extScAtt    = std::make_unique<APVTS::ButtonAttachment> (processorRef.apvts, "extsc",    extScButton);

    modeControl.setTooltip (tr ("Karakter. Bus: davul ve mix'i yapıştırır. FET: hızlı, agresif, öne çıkarır. Opto: yumuşak, müzikal. "
                                "Clean: renksiz. Vari-Mu: sıcak tüp, zorladıkça sertleşir. Master: şeffaf mastering, pompalamadan toparlar."));
    hqControl.setTooltip (tr ("Oversampling: renk (COLOR) ve hızlı atakta oluşan dijital kirliliği (aliasing) temizler. 2x/4x daha fazla işlemci ve biraz gecikme ister."));
    chanControl.setTooltip (tr ("Stereo: iki kanal birlikte. Mid: sadece ortadaki ses sıkışır (vokal, bas, kick), kenarlar açık kalır. Side: sadece kenarlar. M/S: ikisi ayrı ayrı."));
    autoRelButton.setTooltip (tr ("Kısa vuruşlardan sonra hızlı, uzun yüksek bölümlerde yavaş bırakır: pompalama azalır."));
    autoGainButton.setTooltip (tr ("Kısılan sesi yaklaşık olarak geri verir; sıkıştırmanın etkisini aynı seviyede duyarsın."));
    allButton.setTooltip (tr ("FET'in efsanevi 'tüm düğmeler basılı' modu: sert, kirli, enerjik. Davul odası ve paralel davul için."));
    listenButton.setTooltip (tr ("Kompresörü tetikleyen sesi (filtrelerden sonra) dinlet. SC HPF / LPF ayarlarken kullan, sonra kapat."));
    extScButton.setTooltip (tr ("Kompresörü başka bir kanal tetikler (ör. kick basın sesini kıssın). FL Studio: kick kanalını bu eklentinin mixer kanalına sidechain olarak yönlendir."));

    struct Info { const char* id; const char* name; const char* tip; };
    const Info infos[] = {
        // Row 1: the compression itself
        { "threshold", "THRESHOLD", "Sıkıştırmanın başladığı seviye. Aşağı çektikçe daha çok ses sıkışır." },
        { "ratio",     "RATIO",     "Eşiğin üstündeki sesin ne kadar bastırılacağı. 2:1 hafif, 4:1 belirgin, 10:1 ve üstü limitleme." },
        { "attack",    "ATTACK",    "Ne kadar hızlı yakalar. Kısa: vuruşları törpüler. Uzun (10-30 ms): vuruşun ucu geçer, ses daha 'punch'lı olur." },
        { "release",   "RELEASE",   "Ne kadar sürede bırakır. Kısa: daha yüksek ama pompalar. Uzun: daha doğal, daha az hareket." },
        { "hold",      "HOLD",      "Bırakmadan önce bekleme. Bas ve 808'de dalga şeklini bozan titremeyi (distorsiyon) önler." },
        { "knee",      "KNEE",      "Eşik çevresinde geçişin yumuşaklığı. 0: sert, 12+: fark edilmeden başlar." },
        { "range",     "RANGE",     "En fazla kısma miktarı. Ör. 6 dB: hiçbir zaman 6 dB'den fazla kısmaz (de-esser, sidechain için ideal)." },
        { "lookahead", "LOOK-AHEAD","Sesi önceden görüp vuruştan hemen önce kısmaya başlar: en hızlı tepeler bile kaçmaz. Biraz gecikme ekler (DAW telafi eder)." },
        // Row 2: side-chain, tone and level
        { "schpf",     "SC HPF",    "Tetikleyicinin bası kesilir: kick ve bas kompresörü boşuna çalıştırmaz. Mix bus için 60-120 Hz." },
        { "sclpf",     "SC LPF",    "Tetikleyicinin tizi kesilir. Sadece bası kontrol etmek için düşür." },
        { "scbellf",   "SC EQ FREQ","Tetikleyicide öne çıkarılacak (ya da bastırılacak) bölge. De-esser için 5-8 kHz." },
        { "scbellg",   "SC EQ GAIN","Artı: o bölge yükselince daha çok sıkıştırır (ör. +18 dB, 7 kHz = de-esser). Eksi: o bölgeye daha az tepki verir." },
        { "link",      "ST LINK",   "%100: iki kanal birlikte sıkışır, stereo görüntü kaymaz. Düşürünce kanallar ayrı çalışır." },
        { "color",     "COLOR",     "Analog renk (armonik). Bus: konsol, FET: grenli, Opto/Vari-Mu: sıcak. Clean ve Master'da yok." },
        { "makeup",    "MAKEUP",    "Sıkıştırmadan sonra sesi geri yükselt." },
        { "mix",       "MIX",       "Paralel sıkıştırma: %100 tamamen sıkışmış, %30-50 sert sıkıştırılmış sesi doğal sesin altına karıştırır." },
        { "output",    "OUTPUT",    "Son çıkış seviyesi." },
    };

    for (const auto& info : infos)
    {
        auto k = std::make_unique<Knob>();
        k->id = info.id;
        k->slider.setTooltip (tr (info.tip));

        k->label.setText (info.name, juce::dontSendNotification);
        k->label.setJustificationType (juce::Justification::centred);
        k->label.setFont (velvet::design::captionFont (11.0f));
        k->label.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.55f));
        k->label.setInterceptsMouseClicks (false, false);

        addAndMakeVisible (k->slider);
        addAndMakeVisible (k->label);

        k->attachment = std::make_unique<APVTS::SliderAttachment> (processorRef.apvts, info.id, k->slider);
        if (auto* param = processorRef.apvts.getParameter (info.id))
            k->slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));

        knobs.push_back (std::move (k));
    }

    for (auto* b : { &undoButton, &redoButton })
    {
        b->setColour (juce::TextButton::buttonColourId, juce::Colours::black.withAlpha (0.3f));
        b->setColour (juce::TextButton::textColourOffId, juce::Colours::white.withAlpha (0.7f));
    }
    undoButton.onClick = [this] { processorRef.undo.undo(); };
    redoButton.onClick = [this] { processorRef.undo.redo(); };

    setSize (kWidth, kHeight);
    startTimerHz (30);
}

CompPanel::~CompPanel()
{
    stopTimer();
}

void CompPanel::timerCallback()
{
    const int mode = (int) processorRef.get ("mode");
    const bool fetAll = mode == 1 && processorRef.get ("all") > 0.5f;
    const bool autoRel = processorRef.get ("autorel") > 0.5f || mode == 4;

    allButton.setEnabled (mode == 1);
    for (auto& k : knobs)
    {
        float alpha = 1.0f;
        if (k->id == "ratio"   && fetAll)    alpha = 0.35f;   // ALL fixes the ratio
        if (k->id == "release" && autoRel)   alpha = 0.6f;    // auto release only uses it as a guide
        if (k->id == "color"   && (mode == 3 || mode == 5)) alpha = 0.35f;   // Clean and Master have no colour
        if (k->id == "attack"  && mode == 2) alpha = 0.6f;    // opto: never faster than 10 ms
        k->slider.setAlpha (alpha);
    }

    const auto target = velvet::ui::themeFor (mode);
    if (! coloursClose (lnf.accent, target.accent) || ! coloursClose (lnf.accent2, target.accent2))
    {
        lnf.accent  = lnf.accent.interpolatedWith  (target.accent,  0.25f);
        lnf.accent2 = lnf.accent2.interpolatedWith (target.accent2, 0.25f);
        if (coloursClose (lnf.accent, target.accent) && coloursClose (lnf.accent2, target.accent2))
        {
            lnf.accent  = target.accent;
            lnf.accent2 = target.accent2;
        }
        repaint();
    }
}

void CompPanel::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();

    velvet::design::paintBackdrop (g, b, lnf.palette());
    velvet::design::paintWordmark (g, juce::Rectangle<float> (24.0f, 10.0f, 360.0f, 44.0f), "Compressor", lnf.palette());

    g.setFont (velvet::design::captionFont (10.5f));
    g.setColour (velvet::design::ink::muted());
    g.drawText ("CHARACTER", modeControl.getBounds().translated (-86, 0).withWidth (80), juce::Justification::centredRight);
    g.drawText ("OVERSAMPLING", hqControl.getBounds().translated (0, -16).withHeight (14), juce::Justification::centredLeft);
    g.drawText ("CHANNELS", chanControl.getBounds().translated (0, -16).withHeight (14), juce::Justification::centredLeft);

    auto knobPanel = juce::Rectangle<float> (18.0f, (float) display.getBottom() + 12.0f,
                                             b.getWidth() - 36.0f, b.getHeight() - (float) display.getBottom() - 30.0f);
    velvet::design::paintPanel (g, knobPanel, lnf.palette(), 14.0f);

    // group captions above the knob rows
    g.setFont (velvet::design::captionFont (10.0f));
    g.setColour (lnf.accent.withAlpha (0.55f));
    if (knobs.size() > 8)
    {
        g.drawText ("DYNAMICS", knobs[0]->label.getBounds().translated (0, -16).withWidth (200), juce::Justification::centredLeft);
        g.drawText ("SIDECHAIN, TONE AND LEVEL", knobs[8]->label.getBounds().translated (0, -16).withWidth (300), juce::Justification::centredLeft);
    }
}

void CompPanel::resized()
{
    auto area = getLocalBounds();

    auto header = area.removeFromTop (64).reduced (18, 12);
    modeControl.setBounds (header.removeFromRight (440).reduced (0, 2));
    header.removeFromRight (96);   // "CHARACTER" caption
    redoButton.setBounds (header.removeFromRight (58).reduced (0, 5));
    header.removeFromRight (6);
    undoButton.setBounds (header.removeFromRight (58).reduced (0, 5));
    header.removeFromLeft (196);   // wordmark ("Compressor")
    presetBar.setBounds (header.withSizeKeepingCentre (juce::jmin (300, header.getWidth() - 20), 36));

    auto toggles = area.removeFromTop (58).reduced (18, 6);
    toggles.removeFromTop (14);
    toggles.removeFromLeft (6);
    for (auto* t : { &autoRelButton, &autoGainButton, &allButton, &listenButton, &extScButton })
    {
        const int w = t == &extScButton ? 142 : (t == &autoRelButton ? 132 : 114);
        t->setBounds (toggles.removeFromLeft (w));
        toggles.removeFromLeft (8);
    }
    chanControl.setBounds (toggles.removeFromRight (210).reduced (0, 2));
    toggles.removeFromRight (16);
    hqControl.setBounds (toggles.removeFromRight (150).reduced (0, 2));

    area.removeFromTop (4);
    display.setBounds (area.removeFromTop (250).reduced (18, 0));

    // Knobs: 8 on the first row (dynamics), 9 on the second (side-chain, tone, level)
    auto knobArea = area.withTrimmedTop (30).reduced (24, 14);
    const int rowH = knobArea.getHeight() / 2;
    const int colW = knobArea.getWidth() / 9;

    for (int i = 0; i < (int) knobs.size(); ++i)
    {
        const int r = i < 8 ? 0 : 1;
        const int c = i < 8 ? i : i - 8;
        const int xOff = r == 0 ? colW / 2 : 0;
        juce::Rectangle<int> cell (knobArea.getX() + xOff + c * colW, knobArea.getY() + r * rowH + (r == 1 ? 10 : 0), colW, rowH - 10);
        cell.reduce (8, 4);
        knobs[(size_t) i]->label.setBounds (cell.removeFromTop (16));
        knobs[(size_t) i]->slider.setBounds (cell);
    }
}

//==============================================================================
VelvetCompAudioProcessorEditor::VelvetCompAudioProcessorEditor (VelvetCompAudioProcessor& p)
    : AudioProcessorEditor (&p), processorRef (p), panel (p, lnf)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (panel);

    float scale = p.editorScale;
    if (scale <= 0.0f)
    {
        scale = 1.0f;
        if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        {
            const auto user = d->userArea;
            scale = juce::jmin (1.0f, (float) (user.getHeight() - 120) / (float) CompPanel::kHeight,
                                      (float) (user.getWidth() - 80) / (float) CompPanel::kWidth);
        }
        scale = juce::jlimit (0.6f, 1.0f, scale);
    }

    setResizable (true, true);
    setResizeLimits (juce::roundToInt (CompPanel::kWidth * 0.55f), juce::roundToInt (CompPanel::kHeight * 0.55f),
                     juce::roundToInt (CompPanel::kWidth * 1.6f),  juce::roundToInt (CompPanel::kHeight * 1.6f));
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) CompPanel::kWidth / (double) CompPanel::kHeight);
    setSize (juce::roundToInt (CompPanel::kWidth * scale), juce::roundToInt (CompPanel::kHeight * scale));
}

VelvetCompAudioProcessorEditor::~VelvetCompAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void VelvetCompAudioProcessorEditor::resized()
{
    const float scale = (float) getWidth() / (float) CompPanel::kWidth;
    panel.setBounds (0, 0, CompPanel::kWidth, CompPanel::kHeight);
    panel.setTransform (juce::AffineTransform::scale (scale));
    processorRef.editorScale = scale;
}
