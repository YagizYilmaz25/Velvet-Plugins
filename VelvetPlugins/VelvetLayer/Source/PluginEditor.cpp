#include "PluginEditor.h"

using P = VelvetLayerAudioProcessor;

namespace
{
juce::String tr8 (const char* s) { return juce::String::fromUTF8 (s); }
}

LayerPanel::LayerPanel (P& p)
    : proc (p), presetBar (p), view (p)
{
    for (juce::Component* c : { (juce::Component*) &presetBar, (juce::Component*) &rollButton, (juce::Component*) &undoButton,
                                (juce::Component*) &captureButton, (juce::Component*) &view, (juce::Component*) &chip,
                                (juce::Component*) &monoButton })
        addAndMakeVisible (*c);

    intervalControl    = seg ("interval",  { "5TH UP", "4TH UP", "4TH DN", "12TH UP" },
                              "INTERVAL katmanının aralığı: beşli üst, dörtlü üst, dörtlü alt ya da oktav + beşli. Hepsi her tonda uyumlu tam aralıklardır.");
    subToneControl     = seg ("subtone",   { "SOFT", "2K", "3.5K", "5K", "OPEN" },
                              "SUB katmanının tonu. SOFT: yumuşak (v2 sesi). 2K / 3.5K / 5K: o frekansın üstünü dik keser (36 dB/oktav), oktav altı tok ve temiz kalır. OPEN: kesmez, en parlak.");
    doubleModeControl  = seg ("dblmode",   { "SPECTRAL", "NATURAL" },
                              "DOUBLE türü. NATURAL: iki ayrı kayıt gibi (sola +cent, sağa -cent, 10-30 ms gecikme), en doğal genişlik. SPECTRAL: v2'nin analizle üretilen dublesi, daha sıkı ve eşzamanlı.");
    qualityControl     = seg ("quality",   { "LOW LAT", "NORMAL", "PAD" },
                              "Analiz penceresi. LOW LAT: 23 ms gecikme, canlı çalmaya uygun; C3 altında katmanlar zayıflar. NORMAL: 44 ms, çoğu melodi için. PAD: 87 ms, en temiz ses; bas melodiler ve pedler için.");
    formantModeControl = seg ("fmtmode",   { "OFF", "UP", "ALL" },
                              "Formant koruma. UP: tize kaydırılan katmanlarda (OCT, AIR, INTERVAL yukarı) sesin rengini korur, \"sincap\" sesini önler. ALL: SUB ve aşağı aralık dahil hepsinde. OFF: renk perdeyle birlikte kayar.");
    bloomModeControl   = seg ("bloommode", P::bloomModeNames,
                              "FLOW: ped çaldığını takip eder. FREEZE: o anki pedi dondurur, sen çalmaya devam ederken arkada asılı kalır.");
    spaceControl       = seg ("spacemode", P::spaceNames,
                              "Yankı türü. Hall: geniş salon. Plate: parlak, yoğun. Room: kısa oda. Shimmer: yankılar her turda bir oktav yükselerek parlar.");
    panControl         = seg ("panrate",   P::panNames,
                              "Autopan hızı, tempoya kilitli (1/16 nota ... 2 ölçü).");
    capBarsControl     = seg ("capbars",   P::capBarNames, "CAPTURE ile kaydedilecek uzunluk (ölçü).");
    capSrcControl      = seg ("capsrc",    P::capSrcNames, "Layer: yalnız katmanı kaydeder. Full Mix: katman + orijinal ses.");

    for (auto* b : { &undoButton, &captureButton })
    {
        b->setColour (juce::TextButton::buttonColourId, velvet::ui::panelDark);
        b->setColour (juce::TextButton::textColourOffId, juce::Colours::white.withAlpha (0.85f));
    }
    captureButton.setColour (juce::TextButton::buttonColourId, velvet::ui::accentA.withAlpha (0.35f));
    monoButton.setClickingTogglesState (true);
    monoButton.setColour (juce::TextButton::buttonColourId, velvet::ui::panelDark);
    monoButton.setColour (juce::TextButton::buttonOnColourId, velvet::ui::accentA.withAlpha (0.55f));
    monoAtt = std::make_unique<APVTS::ButtonAttachment> (p.apvts, "monobass", monoButton);

    rollButton.onClick = [this] { proc.roll(); rollButton.kick(); };
    undoButton.onClick = [this] { proc.undo(); };
    captureButton.onClick = [this] { auto f = proc.capture(); if (f.existsAsFile()) chip.setFile (f); };

    rollButton.setTooltip (tr8 ("Gelen sesin tonuna bakıp uyumlu yeni bir katman ayarı üretir (kilitli modüllere dokunmaz)."));
    undoButton.setTooltip (tr8 ("Son ROLL'u geri alır (32 adıma kadar)."));
    captureButton.setTooltip (tr8 ("Son ölçüleri WAV olarak kaydeder; alttaki karttan DAW'a sürükleyebilirsin."));
    monoButton.setTooltip (tr8 ("Katmanların 120 Hz altını monoya toplar: SUB, DOUBLE ve genişlik bası sağa sola dağıtmaz, mix'te alt uç sağlam ve merkezde kalır."));
    presetBar.setTooltip (tr8 ("Hazır ayarlar: oklarla gez, isme tıklayınca türlere göre ayrılmış liste açılır."));
    view.setTooltip (tr8 ("İnce beyaz çizgi gelen ses, yeşil alan eklenen katmanlar, mor parıltı Bloom pedi."));
    chip.setTooltip (tr8 ("Son kayıt: DAW'a sürükle bırak. Çift tık dosyanın klasörünü açar."));

    knob (sub,       "sub",      "SUB -1",    "Bir oktav aşağı kopya. Artırınca alt uç dolar, ses kalınlaşır; çok açarsan bas gitar ya da 808 ile çakışabilir.");
    knob (up,        "up",       "OCT +1",    "Bir oktav yukarı kopya. Artırınca melodi parlar ve öne çıkar; formant koruma açıkken ince \"sincap\" rengi olmaz.");
    knob (air,       "air",      "AIR +2",    "İki oktav yukarı, yalnız 2 kHz üstü parıltı. Az miktar havadarlık katar, çok açarsan cızırtılı ve ince olur.");
    knob (inter,     "inter",    "INTERVAL",  "Seçilen aralıktaki katmanın seviyesi. Artırınca akor gibi dolgun bir ses (beşli = güç akoru hissi).");
    knob (dbl,       "double",   "DOUBLE",    "Çift kayıt etkisi: sağda ve solda hafif farklı akortlu kopyalar. Artırınca ses genişler ve kalabalıklaşır.");
    knob (detune,    "detune",   "SPREAD",    "DOUBLE kopyalarının akort farkı (cent). 5-9 doğal, 12 üstü belirgin chorus gibi dalgalanır.");
    knob (dblTime,   "dbltime",  "DBL TIME",  "NATURAL dublenin gecikmesi (sağ; sol bunun 3/4'ü). 10-15 ms sıkı, 25-30 ms ayrı bir kayıt gibi duyulur.");
    knob (octDelay,  "octdelay", "OCT DELAY", "OCT +1 katmanını geciktirir. 20-30 ms 12 telli gitar gibi parlak bir açılım verir; 0 ms tam üst üste.");
    knob (formant,   "formant",  "FORMANT",   "Formant koruma açıkken sesin rengini kaydırır. Eksi: daha koyu, iri; artı: daha parlak, küçük. 0 = orijinal renk.");
    knob (attack,    "attack",   "ATTACK",    "Atak koruma: her yeni notanın başında katmanları kısar ve temiz orijinal atağı geçirir. Artırınca vuruşlar netleşir, katmanlar notanın gövdesine yerleşir.");
    knob (bloom,     "bloom",    "BLOOM",     "Katmandan yavaşça açılan ve sesi tutan ped. Artırınca melodinin arkasında yumuşak bir akor bulutu oluşur.");
    knob (bloomSize, "bloomsize","LENGTH",    "Pedin sönme süresi. Kısa: notaları takip eder. Uzun: notalar birbirine karışan geniş bir ped.");
    knob (follow,    "follow",   "FOLLOW",    "Akor değişince eski notaları temizleme hızı. Yüksek: temiz geçişler. Düşük: notalar üst üste birikir.");
    knob (decay,     "decay",    "DECAY",     "Yankı süresi. Uzun değer geniş, sinematik bir alan; kısa değer sıkı, yakın bir ses.");
    knob (spaceAmt,  "spaceamt", "AMOUNT",    "Katmanlara giden yankı miktarı. Orijinal (dry) ses kuru kalır, yalnız katmanlar uzaklaşır.");
    knob (wobble,    "wobble",   "WOBBLE",    "Bant dalgalanması (wow + flutter). %10 belli belirsiz canlılık, %50 üstü belirgin lo-fi kaset sallantısı.");
    knob (wowRate,   "wowrate",  "WOW",       "Yavaş dalgalanmanın hızı (0.3-3 Hz). Düşük: ağır, deniz tutması gibi. Yüksek: titrek. Derinlik hızdan bağımsız sabit kalır.");
    knob (flutRate,  "flutrate", "FLUTTER",   "Hızlı titreşimin hızı (5-15 Hz). Düşük: eski kaset. Yüksek: ince, metalik bir titreme.");
    knob (lofi,      "lofi",     "LO-FI",     "Örnek oranı ve bit düşürme + doygunluk. Artırınca ses kirlenir, eski sampler / oyun konsolu rengi gelir.");
    knob (lowCut,    "lowcut",   "LOW CUT",   "Katmanların altını keser. Yükseltince katmanlar incelir ve orijinal sesin alt ucuna karışmaz.");
    knob (highCut,   "highcut",  "HIGH CUT",  "Katmanların tizini keser. Kısınca katmanlar koyulaşır ve geride kalır.");
    knob (panDepth,  "pandepth", "AUTOPAN",   "Katmanların sağa sola gidip gelme miktarı (tempoya kilitli). Yüksek değer belirgin hareket verir.");
    knob (width,     "width",    "WIDTH",     "Katmanların stereo genişliği. %100 doğal, üstü daha geniş, %0 mono.");
    knob (layer,     "layer",    "LAYER",     "Bütün katmanların toplam seviyesi (dB). Orijinal sesi etkilemez.");
    knob (dry,       "dry",      "DRY",       "Orijinal sesin seviyesi. %0 yapıp eklentiyi ayrı bir send kanalında katman üreticisi olarak kullanabilirsin.");
    knob (output,    "output",   "OUTPUT",    "Çıkış seviyesi. Çıkıştaki güvenlik limiter'ı sesi -0.3 dBFS'in üstüne çıkarmaz.");
    for (auto* k : { &bloom, &bloomSize, &follow, &decay, &spaceAmt, &panDepth, &width, &formant, &attack })
        k->slider.setAccent (velvet::ui::accentB, velvet::ui::accentA);

    addCard ("HARMONY", 0, "harmon",    "HARMONY modülünü açar / kapatır (yumuşak geçişle).");
    addCard ("ENGINE",  -1, nullptr,    nullptr);
    addCard ("TEXTURE", 3, "textureon", "TEXTURE modülünü açar / kapatır.");
    addCard ("BLOOM",   1, "bloomon",   "BLOOM pedini açar / kapatır.");
    addCard ("SPACE",   2, "spaceon",   "SPACE yankısını açar / kapatır.");
    addCard ("MOTION",  4, "motionon",  "MOTION (autopan + genişlik) modülünü açar / kapatır.");
    addCard ("OUTPUT",  -1, nullptr,    nullptr);
    addCard ("CAPTURE", -1, nullptr,    nullptr);

    startTimerHz (30);
}

LayerPanel::~LayerPanel() { stopTimer(); }

void LayerPanel::knob (K& k, const char* id, const char* name, const char* tip)
{
    k.init (*this, proc.apvts, id, name);
    k.slider.setTooltip (tr8 (tip));
}

std::unique_ptr<velvet::ui::SegmentedControl> LayerPanel::seg (const char* id, const juce::StringArray& labels, const char* tip)
{
    auto s = std::make_unique<Seg> (*proc.apvts.getParameter (id), labels);
    s->setFontSize (10.5f);
    s->setTooltip (tr8 (tip));
    addAndMakeVisible (*s);
    return s;
}

LayerPanel::Card& LayerPanel::addCard (const juce::String& title, int module, const char* powerId, const char* tip)
{
    auto c = std::make_unique<Card>();
    c->title = title; c->module = module;
    if (powerId != nullptr)
    {
        c->power = std::make_unique<lyv::IconToggle> (lyv::IconToggle::Power);
        c->power->setTooltip (tr8 (tip));
        addAndMakeVisible (*c->power);
        c->powerAtt = std::make_unique<APVTS::ButtonAttachment> (proc.apvts, powerId, *c->power);
        c->lock = std::make_unique<lyv::IconToggle> (lyv::IconToggle::Lock);
        c->lock->setTooltip (tr8 ("Kilit: ROLL bu modülün ayarlarına dokunmaz."));
        c->lock->setToggleState (proc.isLocked (module), juce::dontSendNotification);
        auto* lockPtr = c->lock.get();
        c->lock->onClick = [this, module, lockPtr] { proc.setLocked (module, lockPtr->getToggleState()); };
        c->lock->setClickingTogglesState (true);
        addAndMakeVisible (*c->lock);
    }
    cards.push_back (std::move (c));
    return *cards.back();
}

void LayerPanel::timerCallback()
{
    auto on = [this] (const char* id) { return proc.getParam (id) > 0.5f; };
    const bool harm = on ("harmon"), natural = (int) proc.getParam ("dblmode") == 1, fmtOn = (int) proc.getParam ("fmtmode") > 0;
    for (auto* k : { &sub, &up, &air, &inter, &dbl, &detune, &octDelay }) k->dim (harm);
    dblTime.dim (harm && natural);
    formant.dim (fmtOn);
    attack.dim (true);
    for (auto* k : { &bloom, &bloomSize, &follow }) k->dim (on ("bloomon"));
    for (auto* k : { &decay, &spaceAmt }) k->dim (on ("spaceon"));
    for (auto* k : { &wobble, &lofi, &lowCut, &highCut }) k->dim (on ("textureon"));
    const bool wob = on ("textureon") && proc.getParam ("wobble") > 0.05f;
    for (auto* k : { &wowRate, &flutRate }) k->dim (wob);
    for (auto* k : { &panDepth, &width }) k->dim (on ("motionon"));
    for (auto* k : { &layer, &dry, &output }) k->dim (true);
    intervalControl->setAlpha (harm ? 1.0f : 0.35f);
    subToneControl->setAlpha (harm ? 1.0f : 0.35f);
    doubleModeControl->setAlpha (harm ? 1.0f : 0.35f);
    bloomModeControl->setAlpha (on ("bloomon") ? 1.0f : 0.35f);
    spaceControl->setAlpha (on ("spaceon") ? 1.0f : 0.35f);
    panControl->setAlpha (on ("motionon") ? 1.0f : 0.35f);
    undoButton.setEnabled (proc.canUndo());
    for (auto& c : cards) if (c->lock) c->lock->setToggleState (proc.isLocked (c->module), juce::dontSendNotification);
    repaint (latencyText);
}

void LayerPanel::paint (juce::Graphics& g)
{
    velvet::paintBackground (g, getLocalBounds().toFloat(), "Harmonizer");
    for (auto& c : cards) velvet::paintGroup (g, c->bounds, c->title);
    for (const auto& c : captions)
        velvet::design::paintCaption (g, c.text, c.r.toFloat(), juce::Justification::centredLeft, velvet::design::ink::muted());
    // latency readout in the ENGINE card
    const double sr = proc.getSampleRate() > 0.0 ? proc.getSampleRate() : 48000.0;
    g.setFont (velvet::design::captionFont (10.5f));
    g.setColour (juce::Colours::white.withAlpha (0.42f));
    g.drawText ("LATENCY " + juce::String (proc.getLatencySamples() / sr * 1000.0, 1) + " ms", latencyText, juce::Justification::centred);
}

void LayerPanel::resized()
{
    captions.clear();
    auto area = getLocalBounds().reduced (18, 0);
    auto header = area.removeFromTop (60).reduced (0, 12);
    undoButton.setBounds (header.removeFromRight (80).reduced (0, 4));
    header.removeFromRight (10);
    rollButton.setBounds (header.removeFromRight (170));
    presetBar.setBounds (header.withSizeKeepingCentre (300, 32).translated (40, 0));

    area.removeFromTop (4);
    view.setBounds (area.removeFromTop (170));
    area.removeFromTop (10);
    auto row1 = area.removeFromTop (214); area.removeFromTop (10);
    auto row2 = area.removeFromTop (200); area.removeFromTop (10);
    auto row3 = area.removeFromTop (178);
    auto r1 = velvet::splitGroups (row1, { 8, 3 });
    auto r2 = velvet::splitGroups (row2, { 6, 3, 2 });
    auto r3 = velvet::splitGroups (row3, { 2, 3, 4 });
    const juce::Rectangle<int> rects[8] = { r1[0], r1[1], r2[0], r2[1], r2[2], r3[0], r3[1], r3[2] };
    for (size_t i = 0; i < cards.size(); ++i)
    {
        auto& c = *cards[i];
        c.bounds = rects[i];
        auto top = c.bounds.withHeight (26).reduced (8, 3);
        if (c.lock)  c.lock->setBounds (top.removeFromRight (22));
        if (c.power) { top.removeFromRight (4); c.power->setBounds (top.removeFromRight (22)); }
    }
    auto body = [] (juce::Rectangle<int> r) { return r.reduced (10, 4).withTrimmedTop (24); };
    // a row of captioned selectors (caption, control, width units): returns the area below it
    struct SelItem { const char* caption; Seg* control; int units; };
    auto selectorRow = [this] (juce::Rectangle<int> r, std::initializer_list<SelItem> items)
    {
        auto capRow = r.removeFromTop (15);
        auto segRow = r.removeFromTop (26);
        int units = 0; for (const auto& it : items) units += it.units;
        const int gap = 10;
        const float unitW = (float) (segRow.getWidth() - gap * ((int) items.size() - 1)) / (float) units;
        int x = segRow.getX(), idx = 0;
        for (const auto& it : items)
        {
            const int w = idx == (int) items.size() - 1 ? segRow.getRight() - x : juce::roundToInt (unitW * (float) it.units);
            it.control->setBounds (juce::Rectangle<int> (x, segRow.getY(), w, segRow.getHeight()).reduced (1, 0));
            captions.push_back ({ it.caption, juce::Rectangle<int> (x + 4, capRow.getY(), w, capRow.getHeight()) });
            x += w + gap; ++idx;
        }
        r.removeFromTop (6);
        return r;
    };

    // HARMONY
    {
        auto h = selectorRow (body (rects[0]), { { "INTERVAL", intervalControl.get(), 4 }, { "SUB TONE", subToneControl.get(), 4 },
                                                 { "DOUBLE", doubleModeControl.get(), 2 } });
        velvet::placeRow (h, { &sub, &up, &air, &inter, &dbl, &detune, &dblTime, &octDelay });
    }
    // ENGINE
    {
        auto h = selectorRow (body (rects[1]), { { "QUALITY", qualityControl.get(), 1 }, { "FORMANT KEEP", formantModeControl.get(), 1 } });
        latencyText = h.removeFromBottom (14);
        velvet::placeRow (h, { &formant, &attack });
    }
    // TEXTURE (knobs aligned with the knob rows of BLOOM and SPACE)
    {
        auto h = body (rects[2]);
        auto capRow = h.removeFromTop (15);
        captions.push_back ({ "TAPE  (WOW + FLUTTER)", capRow.withWidth (capRow.getWidth() / 2).translated (4, 0) });
        captions.push_back ({ "COLOUR", capRow.withTrimmedLeft (capRow.getWidth() / 2).translated (4, 0) });
        h.removeFromTop (32);
        velvet::placeRow (h, { &wobble, &wowRate, &flutRate, &lofi, &lowCut, &highCut });
    }
    velvet::placeRow (selectorRow (body (rects[3]), { { "MODE", bloomModeControl.get(), 1 } }), { &bloom, &bloomSize, &follow });
    velvet::placeRow (selectorRow (body (rects[4]), { { "TYPE", spaceControl.get(), 1 } }), { &decay, &spaceAmt });
    velvet::placeRow (selectorRow (body (rects[5]), { { "RATE", panControl.get(), 1 } }), { &panDepth, &width });
    {
        auto h = body (rects[6]);
        auto capRow = h.removeFromTop (15);
        captions.push_back ({ "LOW END", capRow.translated (4, 0) });
        monoButton.setBounds (h.removeFromTop (26).withSizeKeepingCentre (juce::jmin (h.getWidth(), 220), 26));
        h.removeFromTop (6);
        velvet::placeRow (h, { &layer, &dry, &output });
    }
    {
        auto c = body (rects[7]);
        auto left = c.removeFromLeft (c.getWidth() / 2 - 5);
        c.removeFromLeft (10);
        captions.push_back ({ "LENGTH", left.removeFromTop (15).translated (4, 0) });
        capBarsControl->setBounds (left.removeFromTop (26)); left.removeFromTop (6);
        captions.push_back ({ "SOURCE", left.removeFromTop (15).translated (4, 0) });
        capSrcControl->setBounds (left.removeFromTop (26)); left.removeFromTop (10);
        captureButton.setBounds (left.removeFromTop (34));
        chip.setBounds (c.withTrimmedTop (15).withTrimmedBottom (4));
    }
}

//==============================================================================
VelvetLayerAudioProcessorEditor::VelvetLayerAudioProcessorEditor (P& p)
    : AudioProcessorEditor (&p), proc (p), panel (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (panel);
    panel.setBounds (0, 0, LayerPanel::kWidth, LayerPanel::kHeight);

    float scale = proc.editorScale;
    if (scale <= 0.0f)
    {
        scale = 1.0f;
        if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
            scale = juce::jmin (1.0f, (float) (d->userArea.getHeight() - 120) / (float) LayerPanel::kHeight);
    }
    scale = juce::jlimit (0.6f, 2.0f, scale);
    setResizable (true, true);
    setResizeLimits (juce::roundToInt (LayerPanel::kWidth * 0.6f), juce::roundToInt (LayerPanel::kHeight * 0.6f),
                     LayerPanel::kWidth * 2, LayerPanel::kHeight * 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) LayerPanel::kWidth / (double) LayerPanel::kHeight);
    setSize (juce::roundToInt (LayerPanel::kWidth * scale), juce::roundToInt (LayerPanel::kHeight * scale));
}

VelvetLayerAudioProcessorEditor::~VelvetLayerAudioProcessorEditor() { setLookAndFeel (nullptr); }

void VelvetLayerAudioProcessorEditor::resized()
{
    const float scale = (float) getWidth() / (float) LayerPanel::kWidth;
    panel.setTransform (juce::AffineTransform::scale (scale));
    proc.editorScale = scale;
}
