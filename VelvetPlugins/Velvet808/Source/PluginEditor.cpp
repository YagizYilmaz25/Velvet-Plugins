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

    void styleCaption (juce::Label& l, const juce::String& text)
    {
        l.setText (text, juce::dontSendNotification);
        l.setJustificationType (juce::Justification::centred);
        l.setFont (juce::FontOptions (11.5f, juce::Font::bold));
        l.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.55f));
        l.setInterceptsMouseClicks (false, false);
    }
}

//==============================================================================
Velvet808Panel::Velvet808Panel (Velvet808AudioProcessor& p, velvet::ui::VelvetLookAndFeel& l)
    : processorRef (p), lnf (l),
      display (p, l),
      presetBar (p, l),
      keyboard (p)
{
    addAndMakeVisible (display);
    addAndMakeVisible (presetBar);
    addAndMakeVisible (keyboard);
    presetBar.setTooltip (tr ("Hazır ayarlar: oklarla gez, isme tıklayınca türlere göre ayrılmış liste açılır."));

    for (auto* b : { &pageMain, &pageShape })
    {
        b->setClickingTogglesState (true);
        b->setRadioGroupId (808);
        addAndMakeVisible (*b);
    }
    pageMain.setTooltip (tr ("Ana sayfa: gövde, zarf, glide ve distortion."));
    pageShape.setTooltip (tr ("İkinci sayfa: dalga formu, harmonikler, glide eğrisi, sub koruma ve mix bus."));
    pageMain.onClick  = [this] { if (pageMain.getToggleState())  showPage (0); };
    pageShape.onClick = [this] { if (pageShape.getToggleState()) showPage (1); };

    // ---- selectors
    const int sDrive = addSelector ("drivetype", "DRIVE TYPE", Velvet808AudioProcessor::driveTypeNames,
        "Distortion tipi: Soft yumuşak, Tape sıcak, Hard sert, Fold metalik, Tube tüp, Diode asimetrik, Rectify oktav tınılı.");
    const int sGlide = addSelector ("glidemode", "GLIDE", Velvet808AudioProcessor::glideModeNames,
        "Legato: yalnız üst üste binen notalar kayar. Always: her nota kayar. Off: kayma yok.");
    const int sWave = addSelector ("wave", "WAVE", Velvet808AudioProcessor::waveNames,
        "Dalga formu: Sine saf, Warm sıcak, Square kalın, Saw parlak, Circuit klasik devre vuruşu.");
    const int sMode = addSelector ("drivemode", "DRIVE MODE", Velvet808AudioProcessor::driveModeNames,
        "Full: bütün ses distortion'a girer. Keep Sub Clean: alt bant temiz ve mono kalır, yalnız üstü bozulur.");
    const int sCurve = addSelector ("glidecurve", "GLIDE CURVE", juce::StringArray { "Linear", "Exp", "S-Curve" },
        "Kayma eğrisi: Linear eşit hızda, Exp önce hızlı sonra yavaş, S-Curve yumuşak başlar, yumuşak biter.");
    const int sRate = addSelector ("gliderate", "GLIDE TIMING", juce::StringArray { "Time", "Rate" },
        "Time: her kayış aynı sürer. Rate: süre oktav başınadır, büyük aralıklar daha uzun kayar.");
    const int sLow = addSelector ("lowcut", "LOW CUT", juce::StringArray { "Off", "20", "25", "30" },
        "Low cut (Hz): duyulmayan en alt titreşimi keser, mixte yer açar ve clipper'ı rahatlatır.");

    topSelectors[0] = { sDrive, sGlide };
    topSelectors[1] = { sWave, sMode };

    // ---- knobs, page 1 (the 1.x controls + drive mix)
    auto k = [this] (const char* id, const char* name, const char* tip) { addKnob (id, name, tip); return (int) knobs.size() - 1; };
    const int kTune = k ("tune", "TUNE", "Akort: notayı yarım ses adımlarıyla kaydırır. 808'i şarkının tonuna oturt.");
    const int kFine = k ("fine", "FINE", "İnce akort (cent): kick ya da örnekle tam aynı perdeye getirmek için.");
    const int kPunch = k ("punch", "PUNCH", "Vuruş: nota tizden başlayıp perdesine iner. Artırınca giriş sertleşir, kick'e benzer.");
    const int kPunchT = k ("punchtime", "PUNCH TIME", "Vuruşun iniş süresi. Kısa: keskin vuruş; uzun: kayarak gelen giriş.");
    const int kClick = k ("click", "CLICK", "Başa kısa bir tık ekler. Küçük hoparlörde 808'in duyulmasını kolaylaştırır.");
    const int kDrop = k ("drop", "TAIL DROP", "Kuyruk düşüşü: nota sönerken perde aşağı kayar. Klasik 808 kuyruğu.");
    const int kAtt = k ("attack", "ATTACK", "Atak: sesin açılma süresi. Artırınca giriş yumuşar, vuruş azalır.");
    const int kDec = k ("decay", "DECAY", "Sönme süresi. Uzun: boom gibi uzayan 808; kısa: tok ve kısa vuruş.");
    const int kSus = k ("sustain", "SUSTAIN", "Tuş basılıyken kalınan seviye. %0'da nota kendiliğinden söner.");
    const int kRel = k ("release", "RELEASE", "Tuşu bırakınca sesin kesilme süresi. Kısa değer notaları net ayırır.");
    const int kGlide = k ("glide", "GLIDE", "Kayma süresi. Kısa: hızlı slide; uzun: belirgin, yavaş kayış.");
    const int kBend = k ("bend", "BEND RANGE", "Pitch bend tekerleğinin aralığı (yarım ses).");
    const int kDrive = k ("drive", "DRIVE", "Distortion miktarı. Artırınca harmonik ve sertlik artar; seviye otomatik dengelenir.");
    const int kMix = k ("drivemix", "MIX", "Distortion karışımı: temiz ve bozulmuş sesi harmanlar. Düşürünce gövde temizleşir.");
    const int kTone = k ("tone", "TONE", "Ton (low-pass): tizleri keser. Kısınca karanlık ve yumuşak, açınca parlak ve ısırgan.");
    const int kSub = k ("sub", "SUB", "Temiz sub: distortion'dan etkilenmeyen saf sinüs ekler, alt ucu sağlam tutar.");
    const int kVel = k ("velocity", "VELOCITY", "Velocity hassasiyeti: yumuşak basınca ses kısılır. %0: her nota aynı seviyede.");
    const int kOut = k ("output", "OUTPUT", "Çıkış seviyesi (clipper'dan önce). Çok açarsan clipper tepeleri sıkıştırır.");

    // ---- knobs, page 2
    const int kHarm = k ("harmonics", "HARMONICS", "2.-5. harmonikleri ekler. Telefon ve laptop hoparlöründe 808 duyulur hâle gelir.");
    const int kOct = k ("octave", "OCTAVE", "Bir oktav üstte ikinci katman. Notalar daha net seçilir, gövde kalınlaşır.");
    const int kSigh = k ("sigh", "SIGH", "İkinci perde inişi: vuruştan sonra perde yavaşça biraz düşer. Analog 808 hissi verir.");
    const int kSighT = k ("sightime", "SIGH TIME", "İkinci inişin süresi. Uzun değer kuyrukta duyulan bir iç çekiş yapar.");
    const int kVelP = k ("velpunch", "VEL > PUNCH", "Yumuşak çalınan notalarda vuruş azalır. Ritme dinamik ve canlılık katar.");
    const int kVelD = k ("veldrive", "VEL > DRIVE", "Sert çalınan notalarda distortion artar. Vurgulu notalar daha agresif çıkar.");
    const int kX = k ("xover", "CLEAN BELOW", "Keep Sub Clean modunda bu frekansın altı temiz ve mono kalır; yalnız üstü bozulur.");
    const int kWid = k ("width", "WIDTH", "Yalnız 400 Hz üstünü stereo genişletir. Sub her zaman mono kalır, mono uyumludur.");
    const int kGlue = k ("glue", "GLUE", "Kompresör: 808'i toparlar, seviyeyi sabitler. Vuruş korunur; çok açınca ses yassılaşır.");
    const int kClip = k ("clip", "CLIPPER", "Tepeleri keserek sesi yükseltir. Artırınca daha yüksek ve daha sert bir 808.");
    const int kCeil = k ("ceiling", "CEILING", "Tavan: çıkışın aşamayacağı en yüksek seviye. -0.3 dB, çıkışta clip olmasını önler.");

    auto knobCell = [] (int i) { Cell c; c.knob = i; return c; };
    auto selCell = [] (int i, int span) { Cell c; c.selector = i; c.span = span; return c; };

    pages[0] = {
        { "BODY",               { knobCell (kTune), knobCell (kFine), knobCell (kPunch), knobCell (kPunchT), knobCell (kClick), knobCell (kDrop) }, {} },
        { "ENVELOPE  &  GLIDE", { knobCell (kAtt), knobCell (kDec), knobCell (kSus), knobCell (kRel), knobCell (kGlide), knobCell (kBend) }, {} },
        { "DIRT  &  OUTPUT",    { knobCell (kDrive), knobCell (kMix), knobCell (kTone), knobCell (kSub), knobCell (kVel), knobCell (kOut) }, {} },
    };
    pages[1] = {
        { "TONE  &  PITCH",     { knobCell (kHarm), knobCell (kOct), knobCell (kSigh), knobCell (kSighT), knobCell (kVelP), knobCell (kVelD) }, {} },
        { "GLIDE  &  SPLIT",    { selCell (sCurve, 2), selCell (sRate, 2), knobCell (kX), {} }, {} },
        { "MIX  BUS",           { knobCell (kWid), knobCell (kGlue), knobCell (kClip), knobCell (kCeil), selCell (sLow, 2) }, {} },
    };

    const int savedPage = juce::jlimit (0, 1, (int) processorRef.apvts.state.getProperty ("uiPage", 0));
    (savedPage == 0 ? pageMain : pageShape).setToggleState (true, juce::dontSendNotification);
    showPage (savedPage);
    startTimerHz (30);
}

Velvet808Panel::~Velvet808Panel()
{
    stopTimer();
}

Velvet808Panel::Knob& Velvet808Panel::addKnob (const char* id, const char* name, const char* tip)
{
    auto k = std::make_unique<Knob>();
    k->id = id;
    styleCaption (k->label, name);
    k->slider.setTooltip (tr (tip));
    addChildComponent (k->slider);
    addChildComponent (k->label);
    k->attachment = std::make_unique<APVTS::SliderAttachment> (processorRef.apvts, id, k->slider);
    if (auto* param = processorRef.apvts.getParameter (id))
        k->slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    knobs.push_back (std::move (k));
    return *knobs.back();
}

int Velvet808Panel::addSelector (const char* id, const char* caption, const juce::StringArray& items, const char* tip)
{
    Selector s;
    s.id = id;
    s.control = std::make_unique<velvet::ui::SegmentedControl> (*processorRef.apvts.getParameter (id), items, lnf);
    s.control->setTooltip (tr (tip));
    s.label = std::make_unique<juce::Label>();
    styleCaption (*s.label, caption);
    addChildComponent (*s.control);
    addChildComponent (*s.label);
    selectors.push_back (std::move (s));
    return (int) selectors.size() - 1;
}

void Velvet808Panel::showPage (int newPage)
{
    page = juce::jlimit (0, 1, newPage);
    (page == 0 ? pageMain : pageShape).setToggleState (true, juce::dontSendNotification);
    if ((int) processorRef.apvts.state.getProperty ("uiPage", 0) != page)
        processorRef.apvts.state.setProperty ("uiPage", page, nullptr);
    for (auto& k : knobs) { k->slider.setVisible (false); k->label.setVisible (false); }
    for (auto& s : selectors) { s.control->setVisible (false); s.label->setVisible (false); }
    for (int idx : topSelectors[(size_t) page]) { selectors[(size_t) idx].control->setVisible (true); selectors[(size_t) idx].label->setVisible (true); }
    for (auto& row : pages[(size_t) page])
        for (auto& c : row.cells)
        {
            if (c.knob >= 0) { knobs[(size_t) c.knob]->slider.setVisible (true); knobs[(size_t) c.knob]->label.setVisible (true); }
            if (c.selector >= 0) { selectors[(size_t) c.selector].control->setVisible (true); selectors[(size_t) c.selector].label->setVisible (true); }
        }
    resized();
    repaint();
}

void Velvet808Panel::timerCallback()
{
    // controls that do nothing in the current setting are dimmed
    const bool glideOn = (int) processorRef.get ("glidemode") != 2;
    const bool decayOn = processorRef.get ("sustain") < 99.9f;
    const bool splitOn = (int) processorRef.get ("drivemode") == 1;
    const bool driveOn = processorRef.get ("drive") > 0.0f;
    for (auto& k : knobs)
    {
        bool on = true;
        if (k->id == "glide") on = glideOn;
        else if (k->id == "decay") on = decayOn;
        else if (k->id == "xover") on = splitOn;
        else if (k->id == "drivemix" || k->id == "veldrive") on = driveOn;
        k->slider.setAlpha (on ? 1.0f : 0.35f);
        k->label.setAlpha (on ? 1.0f : 0.5f);
    }
    for (auto& s : selectors)
        if (s.id == "glidecurve" || s.id == "gliderate")
            s.control->setAlpha (glideOn ? 1.0f : 0.45f);

    // smooth colour change when the drive type changes
    const auto target = velvet::ui::themeFor ((int) processorRef.get ("drivetype"));
    if (! coloursClose (lnf.accent, target.accent) || ! coloursClose (lnf.accent2, target.accent2))
    {
        lnf.accent  = lnf.accent.interpolatedWith  (target.accent,  0.2f);
        lnf.accent2 = lnf.accent2.interpolatedWith (target.accent2, 0.2f);
        if (coloursClose (lnf.accent, target.accent) && coloursClose (lnf.accent2, target.accent2))
        {
            lnf.accent  = target.accent;
            lnf.accent2 = target.accent2;
        }
        keyboard.setAccent (lnf.accent);
        repaint();
    }
}

void Velvet808Panel::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();

    velvet::design::paintBackdrop (g, b, lnf.palette());
    velvet::design::paintWordmark (g, juce::Rectangle<float> (24.0f, 10.0f, 300.0f, 44.0f), "808 Bass", lnf.palette());

    // knob rows
    for (const auto& r : pages[(size_t) page])
    {
        const auto row = r.area.toFloat();
        velvet::design::paintPanel (g, row, lnf.palette(), 12.0f);

        g.setColour (lnf.accent.withAlpha (0.8f));
        g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        g.saveState();
        g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi, row.getX() + 14.0f, row.getCentreY()));
        g.drawText (r.name, juce::Rectangle<float> (row.getX() + 14.0f - row.getHeight() * 0.5f, row.getCentreY() - 8.0f, row.getHeight(), 16.0f),
                    juce::Justification::centred);
        g.restoreState();
    }
}

void Velvet808Panel::resized()
{
    auto area = getLocalBounds();

    // header: wordmark (painted), presets, page tabs
    auto header = area.removeFromTop (64).reduced (18, 12);
    presetBar.setBounds (header.withSizeKeepingCentre (300, 36).translated (40, 0));
    auto tabs = header.removeFromRight (250).withSizeKeepingCentre (250, 30);
    pageMain.setBounds (tabs.removeFromLeft (100));
    tabs.removeFromLeft (8);
    pageShape.setBounds (tabs);

    // selector bar
    auto bar = area.removeFromTop (48).reduced (18, 6);
    {
        const auto& top = topSelectors[(size_t) page];
        const int widths[2][2] = { { 500, 260 }, { 400, 300 } };
        bar.removeFromLeft (4);
        for (size_t i = 0; i < top.size(); ++i)
        {
            auto& s = selectors[(size_t) top[i]];
            const int capW = i == 0 ? 92 : 100;
            s.label->setJustificationType (juce::Justification::centredRight);
            s.label->setBounds (bar.removeFromLeft (capW));
            bar.removeFromLeft (8);
            s.control->setBounds (bar.removeFromLeft (widths[page][i]));
            bar.removeFromLeft (14);
        }
    }

    area.removeFromTop (6);
    display.setBounds (area.removeFromTop (180).reduced (18, 0));

    // keyboard at the bottom
    keyboard.setBounds (area.removeFromBottom (74).reduced (18, 8));
    keyboard.setKeyWidth ((float) keyboard.getWidth() / 36.0f);
    keyboard.setLowestVisibleKey (24);   // C1: the 808 range

    // three rows
    auto knobArea = area.reduced (18, 8);
    const int rowH = knobArea.getHeight() / 3;
    auto& rows = pages[(size_t) page];
    for (int r = 0; r < (int) rows.size(); ++r)
    {
        auto& row = rows[(size_t) r];
        row.area = juce::Rectangle<int> (knobArea.getX(), knobArea.getY() + r * rowH, knobArea.getWidth(), rowH).reduced (0, 4);
        auto inner = row.area.withTrimmedLeft (34).reduced (10, 4);
        int units = 0;
        for (const auto& c : row.cells) units += c.span;
        const int unitW = inner.getWidth() / juce::jmax (6, units);
        int x = inner.getX();
        for (const auto& c : row.cells)
        {
            juce::Rectangle<int> cell (x, inner.getY(), unitW * c.span, inner.getHeight());
            x += unitW * c.span;
            cell.reduce (12, 2);
            if (c.knob >= 0)
            {
                auto& kn = *knobs[(size_t) c.knob];
                kn.label.setBounds (cell.removeFromTop (16));
                kn.slider.setBounds (cell);
            }
            else if (c.selector >= 0)
            {
                auto& s = selectors[(size_t) c.selector];
                s.label->setJustificationType (juce::Justification::centred);
                s.label->setBounds (cell.removeFromTop (16));
                s.control->setBounds (cell.withSizeKeepingCentre (cell.getWidth(), 32).translated (0, -6));
            }
        }
    }
}

//==============================================================================
Velvet808AudioProcessorEditor::Velvet808AudioProcessorEditor (Velvet808AudioProcessor& p)
    : AudioProcessorEditor (&p),
      processorRef (p),
      panel (p, lnf)
{
    const auto theme = velvet::ui::themeFor ((int) processorRef.get ("drivetype"));
    lnf.accent  = theme.accent;
    lnf.accent2 = theme.accent2;
    setLookAndFeel (&lnf);
    addAndMakeVisible (panel);
    panel.setBounds (0, 0, Velvet808Panel::kWidth, Velvet808Panel::kHeight);

    float scale = processorRef.editorScale;
    if (scale <= 0.0f)
    {
        scale = 1.0f;
        if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
            scale = juce::jmin (1.0f, (float) (d->userArea.getHeight() - 120) / (float) Velvet808Panel::kHeight);
    }
    scale = juce::jlimit (0.6f, 2.0f, scale);

    setResizable (true, true);
    setResizeLimits (juce::roundToInt (Velvet808Panel::kWidth * 0.6f), juce::roundToInt (Velvet808Panel::kHeight * 0.6f),
                     Velvet808Panel::kWidth * 2, Velvet808Panel::kHeight * 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) Velvet808Panel::kWidth / (double) Velvet808Panel::kHeight);
    setSize (juce::roundToInt (Velvet808Panel::kWidth * scale), juce::roundToInt (Velvet808Panel::kHeight * scale));
}

Velvet808AudioProcessorEditor::~Velvet808AudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void Velvet808AudioProcessorEditor::showPage (int p) { panel.showPage (p); }

void Velvet808AudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black);
}

void Velvet808AudioProcessorEditor::resized()
{

    const float scale = (float) getWidth() / (float) Velvet808Panel::kWidth;
    panel.setTransform (juce::AffineTransform::scale (scale));
    processorRef.editorScale = scale;
}
