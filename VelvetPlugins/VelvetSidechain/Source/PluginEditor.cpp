#include "PluginEditor.h"

using P = VelvetSidechainAudioProcessor;

namespace
{
    juce::String tr (const char* utf8) { return juce::String::fromUTF8 (utf8); }
}

TidePanel::TidePanel (P& p)
    : processorRef (p),
      modeControl    (*p.apvts.getParameter ("mode"),    P::modeNames),
      triggerControl (*p.apvts.getParameter ("trigger"), P::triggerNames),
      sourceControl  (*p.apvts.getParameter ("source"),  P::sourceNames),
      bandsControl   (*p.apvts.getParameter ("bands"),   P::bandNames),
      rateControl    (*p.apvts.getParameter ("rate"),
                      { "4 Bar", "2 Bar", "1 Bar", "1/2", "1/4.", "1/4", "1/4T", "1/8.", "1/8", "1/8T", "1/16.", "1/16", "1/16T", "1/32" },
                      { 10, 9, 0, 1, 7, 2, 5, 8, 3, 6, 13, 4, 12, 11 }),
      presetBar (p), curveEditor (p), shapeStrip (p), spectralView (p), meter (p)
{
    setLookAndFeel (&lnf);

    for (juce::Component* c : { (juce::Component*) &modeControl, (juce::Component*) &triggerControl, (juce::Component*) &rateControl,
                                (juce::Component*) &sourceControl, (juce::Component*) &bandsControl, (juce::Component*) &presetBar,
                                (juce::Component*) &curveEditor, (juce::Component*) &shapeStrip, (juce::Component*) &spectralView,
                                (juce::Component*) &meter, (juce::Component*) &listenButton,
                                (juce::Component*) &undoButton, (juce::Component*) &redoButton })
        addAndMakeVisible (*c);
    rateControl.setFontSize (11.0f);
    sourceControl.setFontSize (11.0f);
    bandsControl.setFontSize (11.0f);
    listenAtt = std::make_unique<APVTS::ButtonAttachment> (p.apvts, "sclisten", listenButton);

    modeControl.setTooltip (tr ("Shape: çizdiğin eğriyle ses kısılır (klasik sidechain pompası). Spectral: sidechain'deki sesin frekanslarına göre sadece çakışan bölgeleri oyar (vokal için yer açmak gibi)."));
    triggerControl.setTooltip (tr ("Sync: projenin temposuna kilitli, sıfır gecikme. MIDI: her nota eğriyi baştan başlatır. Audio: kick gibi bir sesin vuruşu eğriyi başlatır."));
    rateControl.setTooltip (tr ("Eğrinin uzunluğu. 1/4: her vuruşta bir pompa (house, EDM). 1/8: iki kat hızlı. T: triplet, nokta: noktalı süre."));
    sourceControl.setTooltip (tr ("Audio tetikleme kaynağı. Sidechain: başka kanaldan gelen kick. Input: bu kanalın kendi sesi."));
    bandsControl.setTooltip (tr ("3-Band: sesi alçak, orta ve tiz olarak böler; sadece basları kısıp tizleri bırakmak için."));
    listenButton.setTooltip (tr ("SC LISTEN: tetikleyen sesi filtrelerden sonra dinlet. SC LOW / HIGH CUT ayarlarken kullan, sonra kapat."));
    undoButton.setTooltip (tr ("Son değişikliği geri al"));
    redoButton.setTooltip (tr ("Geri alınanı yeniden yap"));

    depthK  = &addKnob ("depth", "DEPTH", "Ne kadar kısılacağı. 100: tamamen sessize iner, 50: yarı yarıya. Sert pompa için yüksek, ince yer açmak için düşük.");
    offsetK = &addKnob ("offset", "OFFSET", "Eğriyi zamanda kaydırır. Pompayı vuruşun biraz önüne veya arkasına alıp groove'u değiştirir.");
    swingK  = &addKnob ("swing", "SWING", "Her ikinci pompayı geciktirir. 0: düz. 30-60: lo-fi, house, afro groove. 66 civarı triplet hissi.");
    attackK = &addKnob ("attack", "ATTACK", "Vuruştan hemen önce sesin ne kadar yumuşak inmeye başladığı. Klik sesini önler; çok kısa: daha sert, çok uzun: kick'in önü yumuşar.");
    smoothK = &addKnob ("smooth", "SMOOTH", "Eğrinin keskin köşelerini yumuşatır. Kapı (gate) ve trance eğrilerinde çıtırtıyı alır.");
    threshK = &addKnob ("thresh", "THRESHOLD", "Audio tetiklemede kick'in ne kadar yüksek olunca eğriyi başlatacağı. Kaçan vuruş varsa düşürün, hi-hat tetikliyorsa yükseltin.");
    holdK   = &addKnob ("hold", "HOLD", "İki tetikleme arasındaki en kısa süre. Kick'in kuyruğu ikinci kez tetiklemesin diye.");
    scLowK  = &addKnob ("sclow", "SC LOW CUT", "Tetikleyen sesin altını keser. Genelde kapalı bırakın; uğultu tetikliyorsa açın.");
    scHighK = &addKnob ("schigh", "SC HIGH CUT", "Tetikleyen sesin üstünü keser. 200-400 Hz: sadece kick tetikler, hi-hat ve snare tetiklemez.");
    nudgeK  = &addKnob ("nudge", "NUDGE", "MIDI ve Audio'da pompanın başlama anını kaydırır. Negatif: daha erken, pozitif: daha geç ve daha 'geride' bir his.");
    velK    = &addKnob ("velsens", "VELOCITY", "MIDI'de notanın şiddeti kısma miktarını belirlesin mi. 0: her nota tam kısar, 100: hafif basılan nota az kısar.");
    noteK   = &addKnob ("midinote", "MIDI NOTE", "Sadece bu notalar tetiklesin (her oktavda). All Notes: hepsi. Örn. C: davul kanalında sadece kick notası.");
    lowXK   = &addKnob ("lowx", "LOW X", "Alçak bandın üst sınırı. 100-200 Hz: kick ve bas bölgesi.");
    highXK  = &addKnob ("highx", "HIGH X", "Tiz bandın alt sınırı. Bunun üstü HIGH düğmesiyle kısılır.");
    lowDK   = &addKnob ("lowdepth", "LOW", "Alçak bandın ne kadar kısılacağı. Kick-bas çakışması için 100.");
    midDK   = &addKnob ("middepth", "MID", "Orta bandın ne kadar kısılacağı. Düşük: bas notası duyulmaya devam eder.");
    highDK  = &addKnob ("highdepth", "HIGH", "Tiz bandın ne kadar kısılacağı. 0: parlaklık hiç pompalamaz.");
    mixK    = &addKnob ("mix", "MIX", "Kısılmış ses ile orijinalin karışımı. Pompayı inceltmenin en kolay yolu.");
    outK    = &addKnob ("output", "OUTPUT", "Çıkış seviyesi.");

    amountK  = &addKnob ("amount", "AMOUNT", "Sidechain sesi ne kadar yer açsın. Yüksek: belirgin oyma, düşük: hissedilmeyen temizlik.");
    rangeK   = &addKnob ("range", "RANGE", "Bir frekansta yapılabilecek en büyük kısma. Vokal için 6-10 dB, kick için 12-18 dB.");
    sAttK    = &addKnob ("specatt", "ATTACK", "Oymanın ne kadar hızlı başladığı. Kick için 1-3 ms, vokal için 10-20 ms.");
    sRelK    = &addKnob ("specrel", "RELEASE", "Oymanın ne kadar yavaş geri geldiği. Kısa: daha canlı, uzun: daha düzgün.");
    sensK    = &addKnob ("spsens", "SENSITIVITY", "Sidechain sesi sessizse artırın, çok yüksekse azaltın. Aynı AMOUNT ile oymanın ne zaman başlayacağını ayarlar.");
    scLowK2  = &addKnob ("sclow", "SC LOW CUT", "Bu frekansın altındaki sidechain sesi oyma yapmaz.");
    scHighK2 = &addKnob ("schigh", "SC HIGH CUT", "Bu frekansın üstündeki sidechain sesi oyma yapmaz.");
    mixK2    = &addKnob ("mix", "MIX", "Oyulmuş ses ile orijinalin karışımı.");
    outK2    = &addKnob ("output", "OUTPUT", "Çıkış seviyesi.");

    using namespace velvet::ui;
    for (auto* k : { lowDK, midDK, highDK })
        k->slider.setAccent (accentB, accentA);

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

TidePanel::~TidePanel()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

TidePanel::Knob& TidePanel::addKnob (const char* id, const char* name, const char* tip)
{
    auto k = std::make_unique<Knob>();
    k->label.setText (name, juce::dontSendNotification);
    k->label.setJustificationType (juce::Justification::centred);
    k->label.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    k->label.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.55f));
    k->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 18);
    k->slider.setTooltip (tr (tip));
    addAndMakeVisible (k->slider);
    addAndMakeVisible (k->label);
    k->attachment = std::make_unique<APVTS::SliderAttachment> (processorRef.apvts, id, k->slider);
    if (auto* param = processorRef.apvts.getParameter (id))
        k->slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    knobs.push_back (std::move (k));
    return *knobs.back();
}

void TidePanel::timerCallback()
{
    const int mode = (int) processorRef.getParam ("mode");
    if (mode != shownMode)
    {
        shownMode = mode;
        modeFade = 0.0f;
        layoutForMode();
    }
    if (modeFade < 1.0f)
    {
        modeFade = juce::jmin (1.0f, modeFade + 0.12f);
        for (juce::Component* c : { (juce::Component*) &curveEditor, (juce::Component*) &spectralView, (juce::Component*) &shapeStrip })
            if (c->isVisible()) c->setAlpha (modeFade);
    }

    // dim controls that do nothing in the current setting
    const int trig = (int) processorRef.getParam ("trigger");
    const bool multi = (int) processorRef.getParam ("bands") == 1;
    auto dim = [this] (Knob* k, bool active)
    {
        const float target = (active ? 1.0f : 0.3f) * modeFade;
        k->alpha += (target - k->alpha) * 0.3f;
        k->slider.setAlpha (k->alpha); k->label.setAlpha (k->alpha);
    };
    if (mode == 0)
    {
        for (auto* k : { depthK, attackK, smoothK, mixK, outK }) dim (k, true);
        dim (offsetK, trig == 0);
        dim (swingK, trig == 0);
        for (auto* k : { threshK, holdK, scLowK, scHighK }) dim (k, trig == 2);
        dim (nudgeK, trig != 0);
        dim (velK, trig == 1);
        dim (noteK, trig == 1);
        for (auto* k : { lowXK, highXK, lowDK, midDK, highDK }) dim (k, multi);
        sourceControl.setAlpha (trig == 2 ? 1.0f : 0.35f);
        sourceControl.setEnabled (trig == 2);
    }
    else
    {
        for (auto* k : { amountK, rangeK, sAttK, sRelK, sensK, scLowK2, scHighK2, mixK2, outK2 }) dim (k, true);
    }
    undoButton.setEnabled (processorRef.undo.canUndo());
    redoButton.setEnabled (processorRef.undo.canRedo());
    repaint (getLocalBounds().withHeight (60));
}

void TidePanel::layoutForMode()
{
    const bool shape = shownMode != 1;
    curveEditor.setVisible (shape);
    shapeStrip.setVisible (shape);
    triggerControl.setVisible (shape);
    rateControl.setVisible (shape);
    sourceControl.setVisible (shape);
    bandsControl.setVisible (shape);
    spectralView.setVisible (! shape);

    for (auto* k : { depthK, offsetK, swingK, attackK, smoothK, threshK, holdK, scLowK, scHighK, nudgeK, velK, noteK,
                     lowXK, highXK, lowDK, midDK, highDK, mixK, outK })
        showKnob (k, shape);
    for (auto* k : { amountK, rangeK, sAttK, sRelK, sensK, scLowK2, scHighK2, mixK2, outK2 })
        showKnob (k, ! shape);
    for (auto& k : knobs) k->alpha = 0.0f;
    resized();
    repaint();
}

void TidePanel::paint (juce::Graphics& g)
{
    using namespace velvet::ui;
    const auto b = getLocalBounds().toFloat();

    velvet::design::paintBackdrop (g, b, lnf.palette());
    velvet::design::paintWordmark (g, juce::Rectangle<float> (24.0f, 8.0f, 380.0f, 44.0f), "SidePump", lnf.palette());

    g.setFont (velvet::design::captionFont (10.5f));
    g.setColour (velvet::design::ink::muted());
    g.drawText ("MODE", modeControl.getBounds().translated (-56, 0).withWidth (50), juce::Justification::centredRight);
    g.drawText ("SC LISTEN", listenButton.getBounds().translated (-78, 0).withWidth (72), juce::Justification::centredRight);
    if (shownMode != 1)
    {
        g.drawText ("TRIGGER", triggerControl.getBounds().translated (0, -18).withHeight (16), juce::Justification::centredLeft);
        g.drawText ("RATE / LENGTH", rateControl.getBounds().translated (0, -18).withHeight (16), juce::Justification::centredLeft);
    }
    else
    {
        g.setColour (juce::Colours::white.withAlpha (0.5f));
        g.drawText ("Frequency-aware ducking: the sidechain's spectrum is carved out of this track in 32 bands",
                    juce::Rectangle<int> (18, 78, getWidth() - 36, 34), juce::Justification::centredLeft);
    }

    for (const auto& grp : groups)
    {
        if (grp.mode != (shownMode == 1 ? 1 : 0)) continue;
        const auto r = grp.bounds.toFloat();
        velvet::design::paintPanel (g, r, lnf.palette(), 12.0f);
        g.setColour (accentA.withAlpha (0.8f));
        g.drawText (grp.title, r.withHeight (22.0f).translated (12.0f, 4.0f), juce::Justification::centredLeft);
    }
}

void TidePanel::resized()
{
    auto area = getLocalBounds().reduced (18, 0);

    auto header = area.removeFromTop (60).reduced (0, 14);
    modeControl.setBounds (header.removeFromRight (230));
    header.removeFromRight (66);   // "MODE" caption
    listenButton.setBounds (header.removeFromRight (32));
    header.removeFromRight (96);   // "SC LISTEN" caption
    redoButton.setBounds (header.removeFromRight (58).reduced (0, 1));
    header.removeFromRight (6);
    undoButton.setBounds (header.removeFromRight (58).reduced (0, 1));
    header.removeFromLeft (170);   // wordmark
    presetBar.setBounds (header.withSizeKeepingCentre (juce::jmin (300, header.getWidth() - 20), 32));

    area.removeFromTop (18);
    auto row = area.removeFromTop (34);
    rateControl.setBounds (row.removeFromRight (700));
    row.removeFromRight (24);
    triggerControl.setBounds (row.removeFromLeft (290));

    area.removeFromTop (12);
    auto middle = area.removeFromTop (290);
    meter.setBounds (middle.removeFromRight (78));
    middle.removeFromRight (10);
    curveEditor.setBounds (middle);
    spectralView.setBounds (middle);

    area.removeFromTop (10);
    shapeStrip.setBounds (area.removeFromTop (58));
    spectralView.setBounds (middle.withBottom (shapeStrip.getBottom()));

    area.removeFromTop (12);
    auto bottom = area.removeFromTop (getHeight() - area.getY() - 16);
    const int gap = 10;

    auto placeKnobs = [] (juce::Rectangle<int> r, std::initializer_list<Knob*> ks)
    {
        const int kw = r.getWidth() / (int) ks.size();
        for (auto* k : ks)
        {
            auto cell = r.removeFromLeft (kw);
            k->label.setBounds (cell.removeFromTop (16));
            k->slider.setBounds (cell.withSizeKeepingCentre (juce::jmin (cell.getWidth(), 112), cell.getHeight()));
        }
    };

    groups.clear();
    // ---- shape mode, two rows: CURVE (5) | TRIGGER (selector + 7)  /  MULTIBAND (selector + 5) | OUTPUT (2)
    {
        auto top = bottom.removeFromTop ((bottom.getHeight() - gap) / 2);
        bottom.removeFromTop (gap);
        auto bot = bottom;

        const float unitT = (float) (top.getWidth() - gap) / 12.0f;
        auto rCurve = top.removeFromLeft (juce::roundToInt (unitT * 5.0f)); top.removeFromLeft (gap);
        auto rTrig = top;
        const float unitB = (float) (bot.getWidth() - gap) / 7.0f;
        auto rBand = bot.removeFromLeft (juce::roundToInt (unitB * 5.0f)); bot.removeFromLeft (gap);
        auto rOut = bot;

        groups.push_back ({ "CURVE", rCurve, 0 });
        groups.push_back ({ "TRIGGER", rTrig, 0 });
        groups.push_back ({ "MULTIBAND", rBand, 0 });
        groups.push_back ({ "OUTPUT", rOut, 0 });

        placeKnobs (rCurve.reduced (6, 6).withTrimmedTop (24), { depthK, offsetK, swingK, attackK, smoothK });

        auto t = rTrig.reduced (8, 6);
        sourceControl.setBounds (t.removeFromTop (24).withTrimmedLeft (juce::jmax (0, t.getWidth() - 160)).translated (0, 1));
        placeKnobs (t.withTrimmedTop (2), { threshK, holdK, scLowK, scHighK, nudgeK, velK, noteK });

        auto m = rBand.reduced (8, 6);
        bandsControl.setBounds (m.removeFromTop (24).withTrimmedLeft (juce::jmax (0, m.getWidth() - 130)).translated (0, 1));
        placeKnobs (m.withTrimmedTop (2), { lowXK, highXK, lowDK, midDK, highDK });

        placeKnobs (rOut.reduced (6, 6).withTrimmedTop (24), { mixK, outK });
    }
    // ---- spectral mode: SPECTRAL (5) | SIDECHAIN FILTER (2) | OUTPUT (2), one tall row
    {
        auto bb = area.removeFromTop (0).withY (shapeStrip.getBottom() + 12).withHeight (getHeight() - shapeStrip.getBottom() - 28);
        bb = bb.withX (18).withWidth (getWidth() - 36);
        const float unit = (float) (bb.getWidth() - 2 * gap) / 9.0f;
        auto r0 = bb.removeFromLeft (juce::roundToInt (unit * 5.0f)); bb.removeFromLeft (gap);
        auto r1 = bb.removeFromLeft (juce::roundToInt (unit * 2.0f)); bb.removeFromLeft (gap);
        auto r2 = bb;
        groups.push_back ({ "SPECTRAL DUCKING", r0, 1 });
        groups.push_back ({ "SIDECHAIN FILTER", r1, 1 });
        groups.push_back ({ "OUTPUT", r2, 1 });
        auto knobRow = [] (juce::Rectangle<int> r) { return r.reduced (6, 6).withTrimmedTop (24).withSizeKeepingCentre (r.getWidth() - 12, juce::jmin (r.getHeight() - 36, 150)); };
        placeKnobs (knobRow (r0), { amountK, rangeK, sAttK, sRelK, sensK });
        placeKnobs (knobRow (r1), { scLowK2, scHighK2 });
        placeKnobs (knobRow (r2), { mixK2, outK2 });
    }
}

//==============================================================================
VelvetSidechainAudioProcessorEditor::VelvetSidechainAudioProcessorEditor (P& p)
    : AudioProcessorEditor (&p), processorRef (p), panel (p)
{
    addAndMakeVisible (panel);

    float scale = p.editorScale;
    if (scale <= 0.0f)
    {
        scale = 1.0f;
        if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        {
            const auto user = d->userArea;
            scale = juce::jmin (1.0f, (float) (user.getHeight() - 120) / (float) TidePanel::kHeight,
                                      (float) (user.getWidth() - 80) / (float) TidePanel::kWidth);
        }
        scale = juce::jlimit (0.6f, 1.0f, scale);
    }

    setResizable (true, true);
    setResizeLimits (juce::roundToInt (TidePanel::kWidth * 0.55f), juce::roundToInt (TidePanel::kHeight * 0.55f),
                     juce::roundToInt (TidePanel::kWidth * 1.6f),  juce::roundToInt (TidePanel::kHeight * 1.6f));
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) TidePanel::kWidth / (double) TidePanel::kHeight);
    setSize (juce::roundToInt (TidePanel::kWidth * scale), juce::roundToInt (TidePanel::kHeight * scale));
}

void VelvetSidechainAudioProcessorEditor::resized()
{
    const float scale = (float) getWidth() / (float) TidePanel::kWidth;
    panel.setBounds (0, 0, TidePanel::kWidth, TidePanel::kHeight);
    panel.setTransform (juce::AffineTransform::scale (scale));
    processorRef.editorScale = scale;
}
