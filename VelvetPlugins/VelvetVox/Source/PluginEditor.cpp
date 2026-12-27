#include "PluginEditor.h"

using P = VelvetVoxAudioProcessor;
using voxui::u8;

namespace
{
    // chain order; module index 7 (DOUBLER) was added in 1.4
    const char* moduleNames[] = { "TUNE", "GATE", "CLEAN EQ", "DE-ESSER", "COMPRESSOR", "SATURATION", "TONE EQ", "DOUBLER", "REVERB", "DELAY" };
    const char* moduleOn[]    = { "tune_on", "gate_on", "clean_on", "ds_on", "comp_on", "sat_on", "tone_on", "dbl_on", "verb_on", "dly_on" };
    enum { mTune, mGate, mClean, mDs, mComp, mSat, mTone, mDbl, mVerb, mDly };
    juce::String sdb (float v) { return (v > 0.05f ? "+" : "") + juce::String (v, 1); }
    juce::String shz (float v) { return v >= 1000.0f ? juce::String (v / 1000.0f, 1) + "k" : juce::String (juce::roundToInt (v)); }
}

VelvetVoxAudioProcessorEditor::VelvetVoxAudioProcessorEditor (P& p)
    : AudioProcessorEditor (&p), proc (p),
      styleControl (*p.apvts.getParameter ("style"), P::styleNames),
      verbType (*p.apvts.getParameter ("verb_type"), P::verbNames),
      delayTime (*p.apvts.getParameter ("dly_div"), P::delayNames),
      compStyle (*p.apvts.getParameter ("comp_style"), P::compStyleNames),
      satType (*p.apvts.getParameter ("sat_type"), P::satTypeNames),
      dsMode (*p.apvts.getParameter ("ds_mode"), P::dsModeNames),
      dsListen (*p.apvts.getParameter ("ds_listen"), { "Normal", "Dinle" }),
      learn (p), artistButton (p), curve (p),
      inMeter (p.getChain().uiIn, "IN"), outMeter (p.getChain().uiOut, "OUT")
{
    setLookAndFeel (&lnf);
    for (juce::Component* c : { (juce::Component*) &styleControl, (juce::Component*) &verbType, (juce::Component*) &delayTime,
                                (juce::Component*) &learn, (juce::Component*) &curve, (juce::Component*) &inMeter,
                                (juce::Component*) &outMeter, (juce::Component*) &limitButton, (juce::Component*) &artistButton })
        addAndMakeVisible (*c);
    for (auto* c : { &compStyle, &satType, &dsMode, &dsListen }) { addChildComponent (*c); c->setFontSize (12.0f); }
    styleControl.setFontSize (13.5f);
    verbType.setFontSize (12.0f);
    delayTime.setFontSize (12.0f);
    limitAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "limit_on", limitButton);

    auto& s = p.apvts;
    intensity.init (*this, s, "intensity", "INTENSITY");
    input.init (*this, s, "input", "INPUT");             output.init (*this, s, "output", "OUTPUT");
    gateThr.init (*this, s, "gate_thr", "THRESHOLD");    gateRange.init (*this, s, "gate_range", "RANGE");
    hpf.init (*this, s, "hpf", "LOW CUT");
    mudF.init (*this, s, "mud_f", "MUD FREQ");           mudG.init (*this, s, "mud_g", "MUD");
    nasalF.init (*this, s, "nasal_f", "NASAL FREQ");     nasalG.init (*this, s, "nasal_g", "NASAL");
    harshF.init (*this, s, "harsh_f", "HARSH FREQ");     harshG.init (*this, s, "harsh_g", "HARSH");
    dsF.init (*this, s, "ds_f", "FREQUENCY");            dsThr.init (*this, s, "ds_thr", "THRESHOLD");
    dsRange.init (*this, s, "ds_range", "MAX CUT");
    compThr.init (*this, s, "comp_thr", "THRESHOLD");    compRatio.init (*this, s, "comp_ratio", "RATIO");
    compAtt.init (*this, s, "comp_att", "ATTACK");       compRel.init (*this, s, "comp_rel", "RELEASE");
    leveler.init (*this, s, "leveler", "LEVELER");
    satDrive.init (*this, s, "sat_drive", "DRIVE");
    body.init (*this, s, "body", "BODY");                presF.init (*this, s, "pres_f", "PRESENCE FREQ");
    presG.init (*this, s, "pres_g", "PRESENCE");         air.init (*this, s, "air", "AIR");
    verbMix.init (*this, s, "verb_mix", "SEND");         verbDecay.init (*this, s, "verb_decay", "DECAY");
    verbPre.init (*this, s, "verb_pre", "PRE-DELAY");
    dlyMix.init (*this, s, "dly_mix", "SEND");           dlyFb.init (*this, s, "dly_fb", "FEEDBACK");
    tuneSpeed.init (*this, s, "tune_speed", "SPEED");    tuneHumanize.init (*this, s, "tune_humanize", "HUMANIZE");
    tuneAmount.init (*this, s, "tune_amount", "AMOUNT");
    tuneFlex.init (*this, s, "tune_flex", "FLEX");      tuneVibrato.init (*this, s, "tune_vibrato", "VIBRATO");
    compMix.init (*this, s, "comp_mix", "MIX");         harshDyn.init (*this, s, "harsh_dyn", "HARSH DYN");
    dblMix.init (*this, s, "dbl_mix", "MIX");           dblWidth.init (*this, s, "dbl_width", "WIDTH");
    tuneVibrato.slider.getProperties().set ("bipolar", true);
    {
        auto tip = [] (K& k, const char* t) { k.slider.setTooltip (juce::String::fromUTF8 (t)); };
        tip (intensity, "Bütün zincirin ne kadar çalışacağı: %0 çok hafif, %100 stilin hedefi, %150 abartılı.");
        tip (input, "Zincire giren seviye. LEARN bunu senin sesine göre ayarlar.");
        tip (output, "Çıkış seviyesi. LEARN girişle aynı yüksekliğe ayarlar.");
        tip (tuneSpeed, "Notaya ne kadar hızlı çekilsin. 0 ms sert robot etkisi, 10-50 ms doğal düzeltme.");
        tip (tuneHumanize, "Uzun notaları serbest bırakır: kısa notalar düzelir, uzun notalar doğal kalır.");
        tip (tuneAmount, "Düzeltmenin ne kadarı uygulansın.");
        tip (tuneFlex, "Sadece doğru notaya yakın kısımları düzeltir; kaymalar ve süslemeler serbest kalır. 0 = her nota.");
        tip (tuneVibrato, "Kendi vibraton: eksi azaltır, artı çoğaltır (sert tune'da bile vibratoyu geri getirir).");
        tip (gateThr, "Bu seviyenin altındaki ses (nefes, oda gürültüsü) kısılır.");
        tip (gateRange, "Gate en fazla kaç dB kıssın. Az = doğal, çok = tamamen sessiz aralar.");
        tip (hpf, "Bu frekansın altını keser (uğultu, mikrofon gümlemesi). Vokalde genelde 70-120 Hz.");
        tip (mudG, "Çamur (200-500 Hz): kesince ses temizlenir, fazla kesince incelir.");
        tip (nasalG, "Burundan gelen ton (800 Hz-1.5 kHz): kesince nazallık azalır.");
        tip (harshG, "Sertlik (2-5 kHz): kesince kulak tırmalayan bölge yumuşar.");
        tip (harshDyn, "Sertlik kesimi ne kadar dinamik olsun: %0 hep keser, %100 sadece o bölge yükseldiğinde keser (rezonans bastırıcı gibi).");
        tip (dsF, "Sibilansın (s, ş, ç) bulunduğu frekans. Erkek seste 4-7 kHz, kadın seste 6-9 kHz civarı.");
        tip (dsThr, "Düşükse daha çok s yakalanır. Fazla düşük = peltek ses.");
        tip (dsRange, "De-esser en fazla kaç dB kıssın.");
        tip (compThr, "Bu seviyenin üstü sıkıştırılır. Düşürdükçe ses daha sabit ve yoğun olur.");
        tip (compRatio, "Ne kadar sert sıkıştırsın. 2-3:1 doğal, 4-6:1 modern pop, 8:1+ çok sıkı.");
        tip (compAtt, "Ne kadar hızlı tutsun. Hızlı = tepeler gider, ses arkaya düşer; yavaş = vurgu ve ünsüzler korunur.");
        tip (compRel, "Ne kadar hızlı bıraksın. Hızlı = canlı ve yüksek, yavaş = pürüzsüz.");
        tip (leveler, "Yavaş ikinci kompresör: cümleler arası seviye farkını düzler (fader sürer gibi).");
        tip (compMix, "Paralel kompresyon: %100 tamamen sıkıştırılmış, %50 kuru sesle yarı yarıya (dinamik kalır ama dolgunlaşır).");
        tip (satDrive, "Harmonik renk. Az = sıcaklık ve öne çıkma, çok = hırıltı / distortion.");
        tip (body, "Gövde (180 Hz altı): artırınca dolgun, azaltınca ince.");
        tip (presG, "Varlık (2-8 kHz): artırınca öne çıkar ve anlaşılır, fazlası sertleşir.");
        tip (presF, "Varlık bandının merkezi.");
        tip (air, "Hava (11 kHz üstü): artırınca açık ve pahalı duyulur, fazlası sibilansı artırır.");
        tip (dblMix, "Dublaj (ikinci ses) ne kadar duyulsun. Nakaratlarda kalın ve geniş ses için.");
        tip (dblWidth, "Dublaj seslerinin sağ-sola açılması. Az = mono uyumlu, çok = geniş.");
        tip (verbMix, "Reverb'e ne kadar ses gitsin.");
        tip (verbDecay, "Yankının uzunluğu.");
        tip (verbPre, "Yankı başlamadan önceki boşluk: artırınca vokal önde kalır (60-100 ms klasik).");
        tip (dlyMix, "Delay'e ne kadar ses gitsin.");
        tip (dlyFb, "Tekrar sayısı: az = tek yankı, çok = uzun tekrarlar.");
    }
    tuneKey.addItemList (P::tuneKeyNames(), 1);
    for (const auto& x : vtune::scales()) tuneScale.addItem (juce::String::fromUTF8 (x.name), tuneScale.getNumItems() + 1);
    for (auto* c : { &tuneKey, &tuneScale })
    {
        c->setColour (juce::ComboBox::backgroundColourId, velvet::ui::panelDark);
        c->setColour (juce::ComboBox::outlineColourId, velvet::ui::accentA.withAlpha (0.35f));
        c->setColour (juce::ComboBox::textColourId, juce::Colours::white.withAlpha (0.92f));
        c->setColour (juce::ComboBox::arrowColourId, velvet::ui::accentA);
        c->setJustificationType (juce::Justification::centred);
        addChildComponent (*c);
    }
    tuneKeyAttach = std::make_unique<juce::ComboBoxParameterAttachment> (*s.getParameter ("tune_key"), tuneKey);
    tuneScaleAttach = std::make_unique<juce::ComboBoxParameterAttachment> (*s.getParameter ("tune_scale"), tuneScale);
    for (auto* k : { &mudG, &nasalG, &harshG, &body, &presG, &air })
        k->slider.getProperties().set ("bipolar", true);
    intensity.slider.setAccent (velvet::ui::accentB, velvet::ui::accentA);

    moduleKnobs = { { &tuneSpeed, &tuneHumanize, &tuneFlex, &tuneVibrato, &tuneAmount },
                    { &gateThr, &gateRange },
                    { &hpf, &mudF, &mudG, &nasalF, &nasalG, &harshF, &harshG, &harshDyn },
                    { &dsF, &dsThr, &dsRange },
                    { &compThr, &compRatio, &compAtt, &compRel, &leveler, &compMix },
                    { &satDrive },
                    { &body, &presF, &presG, &air },
                    { &dblMix, &dblWidth },
                    { &verbMix, &verbDecay, &verbPre },
                    { &dlyMix, &dlyFb } };

    auto& ch = p.getChain();
    for (int i = 0; i < kModules; ++i)
    {
        auto c = std::make_unique<voxui::ModuleCard> (p, moduleNames[i], moduleOn[i], i);
        c->onSelect = [this] (int m) { select (m); };
        addAndMakeVisible (*c);
        cards.push_back (std::move (c));
    }
    auto prm = [this] (const char* id) { return proc.getParam (id); };
    auto& tn = p.getTune();
    cards[0]->meter = [&tn]   // how far the voice is being moved (0.5 semitone = full)
    {
        const auto f = tn.viewAt (tn.viewWritten());
        return f.inSemi > 0.0f ? std::abs (f.outSemi - f.inSemi) * 36.0f : 0.0f;
    };
    cards[0]->info = [prm, &tn]
    {
        juce::String k;
        if ((int) prm ("tune_key") == 0)
            k = tn.shownKey() >= 0 ? juce::String ("Oto ") + vtune::noteName (tn.shownKey()) : juce::String ("Oto");
        else k = vtune::noteName ((int) prm ("tune_key") - 1);
        const float sp = prm ("tune_speed");
        return k + "  " + (sp < 0.5f ? juce::String::fromUTF8 ("sert") : juce::String (juce::roundToInt (sp)) + " ms");
    };
    cards[1]->meter = [&ch] { return ch.uiGate.load(); };
    cards[3]->meter = [&ch] { return ch.uiDs.load(); };
    cards[4]->meter = [&ch] { return ch.uiComp.load() + ch.uiLev.load(); };
    cards[1]->info = [prm] { return juce::String (prm ("gate_thr"), 0) + " dB / " + juce::String (prm ("gate_range"), 0) + " dB"; };
    cards[2]->info = [prm]
    {
        juce::String t = prm ("hpf") > 20.5f ? "LC " + shz (prm ("hpf")) : juce::String ("LC off");
        const float m = prm ("mud_g"), n = prm ("nasal_g"), h = prm ("harsh_g");
        if (m <= n && m <= h && m < -0.2f) t << "  " << sdb (m) << " @" << shz (prm ("mud_f"));
        else if (n <= h && n < -0.2f)      t << "  " << sdb (n) << " @" << shz (prm ("nasal_f"));
        else if (h < -0.2f)                t << "  " << sdb (h) << " @" << shz (prm ("harsh_f"));
        return t;
    };
    cards[3]->info = [prm] { return shz (prm ("ds_f")) + "Hz  max " + juce::String (prm ("ds_range"), 0) + " dB"; };
    cards[4]->info = [prm] { return P::compStyleNames[(int) prm ("comp_style")] + "  " + juce::String (prm ("comp_ratio"), 1) + ":1"; };
    cards[5]->info = [prm] { return P::satTypeNames[(int) prm ("sat_type")] + "  " + juce::String (juce::roundToInt (prm ("sat_drive"))) + " %"; };
    cards[6]->info = [prm] { return "Pres " + sdb (prm ("pres_g")) + "  Air " + sdb (prm ("air")); };
    cards[mDbl]->info = [prm] { return "Mix " + juce::String (juce::roundToInt (prm ("dbl_mix"))) + " %"; };
    cards[mVerb]->info = [prm] { return P::verbNames[(int) prm ("verb_type")] + "  " + juce::String (juce::roundToInt (prm ("verb_mix"))) + " %"; };
    cards[mDly]->info = [prm] { return P::delayNames[(int) prm ("dly_div")] + "  " + juce::String (juce::roundToInt (prm ("dly_mix"))) + " %"; };

    setSize (1180, 730);
    select (selected);
    startTimerHz (15);
}

VelvetVoxAudioProcessorEditor::~VelvetVoxAudioProcessorEditor() { stopTimer(); setLookAndFeel (nullptr); }

void VelvetVoxAudioProcessorEditor::select (int module)
{
    selected = juce::jlimit (0, kModules - 1, module);
    for (size_t i = 0; i < cards.size(); ++i) { cards[i]->selected = (int) i == selected; cards[i]->repaint(); }
    for (size_t m = 0; m < moduleKnobs.size(); ++m)
        for (auto* k : moduleKnobs[m]) k->setVisible ((int) m == selected);
    verbType.setVisible (selected == mVerb);
    delayTime.setVisible (selected == mDly);
    compStyle.setVisible (selected == mComp);
    satType.setVisible (selected == mSat);
    dsMode.setVisible (selected == mDs);
    dsListen.setVisible (selected == mDs);
    tuneKey.setVisible (selected == 0);
    tuneScale.setVisible (selected == 0);
    resized();
    repaint();
}

void VelvetVoxAudioProcessorEditor::timerCallback()
{
    curve.refresh();
    artistButton.refresh();
    const auto n = proc.getNotes();
    const auto st = proc.getStatus();
    if (n != shownNotes || st != shownStatus) { shownNotes = n; shownStatus = st; repaint (notesArea); }

    // dim the knobs of a module that is switched off
    const bool on = proc.getParam (moduleOn[selected]) > 0.5f;
    for (auto* k : moduleKnobs[(size_t) selected]) k->dim (on);
    for (auto* c : { &verbType, &delayTime, &compStyle, &satType, &dsMode, &dsListen }) c->setAlpha (on ? 1.0f : 0.4f);
    if (selected == 2) hpf.dim (on);
    tuneKey.setAlpha (on || selected != 0 ? 1.0f : 0.4f);
    tuneScale.setAlpha (on || selected != 0 ? 1.0f : 0.4f);
    for (auto* k : { &intensity, &input, &output }) k->dim (true);
}

void VelvetVoxAudioProcessorEditor::paint (juce::Graphics& g)
{
    velvet::paintBackground (g, getLocalBounds().toFloat(), "VocalChain");
    g.setFont (velvet::design::captionFont (10.5f));
    g.setColour (velvet::design::ink::muted());
    g.drawText ("STYLE", styleControl.getBounds().translated (-60, 0).withWidth (54), juce::Justification::centredRight);

    // notes
    const auto nb = notesArea.toFloat();
    velvet::design::paintPanel (g, (nb).toFloat(), lnf.palette(), 12.0f);
    auto tr = notesArea.reduced (14, 8);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.setColour (velvet::ui::accentA.withAlpha (0.85f));
    g.drawText (shownStatus, tr.removeFromTop (18), juce::Justification::centredLeft);
    g.setFont (juce::FontOptions (11.5f));
    const int lineH = shownNotes.size() > 5 ? 15 : 17;
    for (const auto& line : shownNotes)
    {
        if (tr.getHeight() < 13) break;
        g.setColour (juce::Colours::white.withAlpha (0.72f));
        g.drawFittedText (line, tr.removeFromTop (lineH), juce::Justification::centredLeft, 1, 0.9f);
    }

    // chain arrows between the cards
    g.setColour (velvet::ui::accentA.withAlpha (0.45f));
    for (size_t i = 0; i + 1 < cards.size(); ++i)
    {
        const auto a = cards[i]->getBounds(), b = cards[i + 1]->getBounds();
        const float x = (float) (a.getRight() + b.getX()) * 0.5f, y = (float) a.getCentreY();
        juce::Path t; t.addTriangle (x - 3.0f, y - 5.0f, x - 3.0f, y + 5.0f, x + 4.0f, y);
        g.fillPath (t);
    }

    velvet::paintGroup (g, detailArea, juce::String (moduleNames[selected]));
    velvet::paintGroup (g, outputArea, "OUTPUT");
    g.setFont (velvet::design::captionFont (10.5f));
    g.setColour (velvet::design::ink::muted());
    g.drawText ("LIMIT", limitButton.getBounds().translated (0, limitButton.getHeight() - 2).withHeight (14), juce::Justification::centred);
}

void VelvetVoxAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (18, 0);
    auto header = area.removeFromTop (60).reduced (0, 14);
    styleControl.setBounds (header.removeFromRight (560));
    header.removeFromRight (70);
    artistButton.setBounds (header.removeFromRight (290));

    area.removeFromTop (6);
    auto top = area.removeFromTop (128);
    learn.setBounds (top.removeFromLeft (290).reduced (0, 10));
    top.removeFromLeft (14);
    outMeter.setBounds (top.removeFromRight (28));
    top.removeFromRight (4);
    inMeter.setBounds (top.removeFromRight (28));
    top.removeFromRight (10);
    intensity.setBounds (top.removeFromRight (120));
    top.removeFromRight (14);
    notesArea = top;

    area.removeFromTop (10);
    curve.setBounds (area.removeFromTop (190));
    area.removeFromTop (12);
    auto strip = area.removeFromTop (70);
    const int gap = 8, cw = (strip.getWidth() - gap * (kModules - 1)) / kModules;
    for (auto& c : cards) { c->setBounds (strip.removeFromLeft (cw)); strip.removeFromLeft (gap); }

    area.removeFromTop (12);
    auto bottom = area.removeFromTop (getHeight() - area.getY() - 16);
    outputArea = bottom.removeFromRight (300);
    bottom.removeFromRight (12);
    detailArea = bottom;

    auto inner = [] (juce::Rectangle<int> g) { return g.reduced (8, 6).withTrimmedTop (24); };
    auto oa = inner (outputArea);
    auto lim = oa.removeFromRight (70);
    limitButton.setBounds (lim.withSizeKeepingCentre (44, 44).translated (0, -8));
    velvet::placeRow (oa.withSizeKeepingCentre (oa.getWidth(), juce::jmin (oa.getHeight(), 150)), { &input, &output });

    auto da = inner (detailArea);
    if (selected == 0)
    {
        auto col = da.removeFromLeft (210).withSizeKeepingCentre (190, 80);
        tuneKey.setBounds (col.removeFromTop (34));
        col.removeFromTop (12);
        tuneScale.setBounds (col.removeFromTop (34));
        da.removeFromLeft (10);
    }
    if (selected == mVerb || selected == mDly)
    {
        auto seg = da.removeFromLeft (selected == mVerb ? 300 : 340).withSizeKeepingCentre (selected == mVerb ? 280 : 320, 34);
        verbType.setBounds (seg);
        delayTime.setBounds (seg);
        da.removeFromLeft (10);
    }
    if (selected == mComp || selected == mSat)
    {
        auto seg = da.removeFromLeft (220).withSizeKeepingCentre (200, 34);
        compStyle.setBounds (seg);
        satType.setBounds (seg);
        da.removeFromLeft (10);
    }
    if (selected == mDs)
    {
        auto col = da.removeFromLeft (230).withSizeKeepingCentre (210, 80);
        dsMode.setBounds (col.removeFromTop (34));
        col.removeFromTop (12);
        dsListen.setBounds (col.removeFromTop (34));
        da.removeFromLeft (10);
    }
    auto& ks = moduleKnobs[(size_t) selected];
    const int maxW = 128;
    auto row = da.withSizeKeepingCentre (juce::jmin (da.getWidth(), maxW * (int) ks.size()), juce::jmin (da.getHeight(), 150));
    const int kw = row.getWidth() / juce::jmax (1, (int) ks.size());
    for (auto* k : ks) k->setBounds (row.removeFromLeft (kw));
}
