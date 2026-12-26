#include "PluginEditor.h"

using P = VelvetChorusAudioProcessor;

namespace
{
juce::String tr8 (const char* s) { return juce::String::fromUTF8 (s); }

int modeOf (P& p) { return (int) p.getParam ("mode"); }
}

LagoonPanel::LagoonPanel (P& p)
    : proc (p),
      modeControl (*p.apvts.getParameter ("mode"), P::modeNames),
      stagesControl (*p.apvts.getParameter ("stages"), P::stageNames),
      rotorControl (*p.apvts.getParameter ("rotor"), P::rotorNames),
      presetBar (p), view (p)
{
    for (juce::Component* c : { (juce::Component*) &modeControl, (juce::Component*) &stagesControl, (juce::Component*) &rotorControl,
                                (juce::Component*) &presetBar, (juce::Component*) &view, (juce::Component*) &power })
        addAndMakeVisible (*c);
    modeControl.setFontSize (12.0f);
    stagesControl.setFontSize (12.0f);
    rotorControl.setFontSize (12.0f);

    modeControl.setTooltip (tr8 ("Efekt türü. CLASSIC I/II: 80'lerin synth chorus'u (yavaş / biraz hızlı). CLASSIC I+II: hızlı, sığ titreşim. "
                                 "DIMENSIONAL: fark edilmeden genişleten rack chorus. ENSEMBLE: string synth topluluğu. WIDE: titremesiz pitch doubler. "
                                 "FLANGER: jet sesi. PHASER: kayan çentikler. VIBRATO: perde titremesi. TRI-CHORUS: sol-orta-sağ üç sesli gür chorus. "
                                 "ROTARY: dönen hoparlör (org kabini)."));
    stagesControl.setTooltip (tr8 ("Phaser kademe sayısı. 4: klasik, yumuşak iki çentik. 6-8: daha belirgin. 12: derin, psikedelik süpürme."));
    rotorControl.setTooltip (tr8 ("Dönen hoparlörün hızı. SLOW: yavaş koro dalgası. FAST: hızlı tremolo. Geçişte korna ve bas rotoru gerçekteki gibi yavaş yavaş hızlanır."));
    presetBar.setTooltip (tr8 ("Hazır ayarlar: oklarla gez, isme tıklayınca türlere göre ayrılmış liste açılır."));
    view.setTooltip (tr8 ("Solda her sesin anlık gecikmesi (phaser'da süpürme frekansı), sağda stereo görüntü: dikey çizgi mono, yayılan bulut genişlik."));
    power.setTooltip (tr8 ("Efekti açar / kapatır. Kapatınca ses tık yapmadan, aynı gecikmeyle ham sese geçer."));
    // the power button is lit when the effect is ON; the parameter is "bypass", so the attachment inverts
    power.setClickingTogglesState (true);
    powerAtt = std::make_unique<juce::ParameterAttachment> (*p.apvts.getParameter ("bypass"),
        [this] (float v) { power.setToggleState (v < 0.5f, juce::dontSendNotification); }, nullptr);
    powerAtt->sendInitialUpdate();
    power.onClick = [this] { powerAtt->setValueAsCompleteGesture (power.getToggleState() ? 0.0f : 1.0f); };

    auto& s = p.apvts;
    auto knob = [&] (K& k, const char* id, const char* name, const char* tip)
    {
        k.init (*this, s, id, name);
        k.slider.setTooltip (tr8 (tip));
        k.label.setTooltip (tr8 (tip));
    };
    knob (rate, "rate", "RATE", "LFO hızı, modun kendi hızının çarpanı (x1 = orijinal). Artırınca dalgalanma hızlanır. SYNC açıkken tempo kullanılır.");
    knob (depth, "depth", "DEPTH", "Modülasyon derinliği (%100 = modun orijinali). Artırınca perde salınımı ve genişlik artar; çok yüksekte ses yalpalar.");
    knob (manual, "manual", "MANUAL", "Merkez gecikmeyi (phaser'da merkez frekansı) kaydırır. Düşük: daha tiz, metalik flanger; yüksek: daha geniş, ayrık chorus.");
    knob (feedback, "feedback", "FEEDBACK", "Çıkışı tekrar girişe verir. Artınca rezonans ve metalik tını artar; flanger ve phaser'da jet etkisi. Eksi değer farklı çentikleri vurgular.");
    knob (spread, "spread", "SPREAD", "Sol ve sağ LFO arasındaki faz farkı. %100: modun en geniş hâli; %0: iki taraf birlikte salınır (mono'ya en uyumlu).");
    knob (tone, "tone", "TONE", "Efekt sesinin tizlerini keser. Düşürünce chorus daha koyu ve arkada kalır; Open: kesme yok.");
    knob (bassKeep, "bassmono", "BASS KEEP", "Bu frekansın altı efekte girmez, ham ve ortada kalır. Bas ve kick'te çamuru önler; Off: kapalı.");
    knob (vintage, "vintage", "VINTAGE", "Analog BBD karakteri: bant sınırlaması (uzun gecikmede daha koyu), yumuşak doygunluk ve hafif hışırtı. Phaser ve rotary'de ön amfi sıcaklığı.");
    knob (hiss, "hiss", "HISS", "VINTAGE hışırtısının miktarı. %100: doğal seviye, 0: sessiz, %200: belirgin eski cihaz hışırtısı.");
    knob (width, "width", "WIDTH", "Efekt sesinin stereo genişliği. %0: efekt mono, %150: ekstra geniş.");
    knob (detune, "detune", "DETUNE", "Wide modunda sol / sağ perde farkı (cent). Artırınca daha kalın ve geniş, çok yüksekte akortsuz duyulur.");
    knob (mix, "mix", "MIX", "Ham ses ile efekt sesinin oranı. %50 klasik chorus; %100 saf vibrato. Seviye otomatik dengelenir.");
    knob (output, "output", "OUTPUT", "Çıkış seviyesi (dB).");
    feedback.slider.getProperties().set ("bipolar", true);
    vintage.slider.setAccent (juce::Colour (0xfff783ac), velvet::ui::accentA);
    hiss.slider.setAccent (juce::Colour (0xfff783ac), velvet::ui::accentA);

    initToggle (sync, "sync", "SYNC", "LFO'yu şarkının temposuna kilitler; çalarken fazı da ritme oturur.");
    initToggle (tzf, "tzf", "THROUGH-ZERO", "Flanger'da sıfır noktasından geçen bant flanger'ı: efekt ham sesi geçtiği an derin bir boşluk oluşur. Açıkken 2,5 ms gecikme bildirilir (DAW otomatik telafi eder).");
    initToggle (compander, "compander", "COMPANDER", "Eski analog chorus'lardaki sıkıştır-genişlet devresi. Hışırtı sesle birlikte nefes alır, ses biraz daha yoğun ve vintage olur.");
    initCombo (syncDiv, "syncdiv", P::syncNames, "SYNC açıkken bir LFO turunun uzunluğu (D: noktalı, T: triole).");
    initCombo (shape, "lfoshape", P::shapeNames, "LFO dalga biçimi. Auto: modun orijinali. Triangle: düzenli, klasik. Sine: yumuşak. Rounded: tepeleri yassı, sakin.");

    startTimerHz (30);
}

LagoonPanel::~LagoonPanel() { stopTimer(); }

void LagoonPanel::initToggle (Toggle& t, const char* id, const char* text, const char* tip)
{
    t.button.setButtonText (text);
    t.button.setTooltip (tr8 (tip));
    t.button.setColour (juce::ToggleButton::textColourId, velvet::design::ink::muted());
    addAndMakeVisible (t.button);
    t.att = std::make_unique<ButtonAtt> (proc.apvts, id, t.button);
}

void LagoonPanel::initCombo (Combo& c, const char* id, const juce::StringArray& items, const char* tip)
{
    c.box.addItemList (items, 1);
    c.box.setTooltip (tr8 (tip));
    addAndMakeVisible (c.box);
    c.att = std::make_unique<ComboAtt> (proc.apvts, id, c.box);
}

void LagoonPanel::timerCallback()
{
    const int m = modeOf (proc);
    const bool wide = m == ch::Wide, rot = m == ch::Rotary, phs = m == ch::Phaser;
    const bool syncOn = proc.getParam ("sync") > 0.5f;
    const bool bbd = ch::isBbdMode (m);
    const bool lfoMode = ! wide && ! rot;
    rate.dim (! wide && ! (syncOn && lfoMode));
    depth.dim (! wide);
    manual.dim (! wide && ! rot);
    feedback.dim (! rot);
    spread.dim (! wide);
    tone.dim (true); bassKeep.dim (true); width.dim (true); mix.dim (true); output.dim (true);
    vintage.dim (true);
    hiss.dim (bbd && proc.getParam ("vintage") > 0.05f);
    detune.dim (wide);

    auto fade = [] (float& a, bool on, juce::Component& c)
    {
        a += ((on ? 1.0f : 0.3f) - a) * 0.3f;
        c.setAlpha (a);
    };
    fade (alphaSync, lfoMode, sync.button);
    fade (alphaSyncDiv, lfoMode && syncOn, syncDiv.box);
    fade (alphaShape, lfoMode, shape.box);
    fade (alphaTz, m == ch::Flanger, tzf.button);
    fade (alphaStages, phs, stagesControl);
    fade (alphaRotor, rot, rotorControl);
    fade (alphaComp, bbd, compander.button);

}

void LagoonPanel::paint (juce::Graphics& g)
{
    velvet::paintBackground (g, getLocalBounds().toFloat(), "LAGOON");
    g.setFont (velvet::design::captionFont (10.5f));
    g.setColour (velvet::design::ink::muted());
    for (const auto& [t, r] : captions)
        g.drawText (t, r, juce::Justification::centredLeft);
    for (const auto& [t, r] : groups) velvet::paintGroup (g, r, t);
}

void LagoonPanel::resized()
{
    auto area = getLocalBounds().reduced (18, 0);
    auto header = area.removeFromTop (60).reduced (0, 13);
    presetBar.setBounds (header.removeFromRight (300));
    header.removeFromRight (10);
    power.setBounds (header.removeFromRight (34));

    captions.clear();
    area.removeFromTop (18);
    captions.push_back ({ "MODE", area.withY (area.getY() - 17).withHeight (16) });
    modeControl.setBounds (area.removeFromTop (34));
    area.removeFromTop (12);
    view.setBounds (area.removeFromTop (196));
    area.removeFromTop (12);

    // option strip
    auto strip = area.removeFromTop (30);
    auto take = [&] (int w) { auto r = strip.removeFromLeft (w); strip.removeFromLeft (12); return r; };
    auto withCaption = [&] (const char* cap, int capW, int w)
    {
        auto r = take (capW + w);
        captions.push_back ({ cap, r.removeFromLeft (capW) });
        return r;
    };
    sync.button.setBounds (take (82));
    syncDiv.box.setBounds (take (96));
    shape.box.setBounds (withCaption ("LFO", 30, 112));
    strip.removeFromLeft (10);
    tzf.button.setBounds (take (150));
    stagesControl.setBounds (withCaption ("STAGES", 58, 150));
    rotorControl.setBounds (withCaption ("ROTOR", 50, 120));
    compander.button.setBounds (strip.removeFromRight (140));

    area.removeFromTop (14);
    auto bottom = area.removeFromTop (getHeight() - area.getY() - 16);
    auto r = velvet::splitGroups (bottom, { 5, 4, 2, 2 });
    groups = { { "MODULATION", r[0] }, { "CHARACTER", r[1] }, { "STEREO", r[2] }, { "OUTPUT", r[3] } };
    auto inner = [] (juce::Rectangle<int> gr) { return gr.reduced (6, 6).withTrimmedTop (24); };
    velvet::placeRow (inner (r[0]), { &rate, &depth, &manual, &feedback, &spread });
    velvet::placeRow (inner (r[1]), { &tone, &bassKeep, &vintage, &hiss });
    velvet::placeRow (inner (r[2]), { &width, &detune });
    velvet::placeRow (inner (r[3]), { &mix, &output });
}

//==============================================================================
VelvetChorusAudioProcessorEditor::VelvetChorusAudioProcessorEditor (P& p)
    : AudioProcessorEditor (&p), proc (p), panel (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (panel);
    panel.setBounds (0, 0, LagoonPanel::kWidth, LagoonPanel::kHeight);

    float scale = proc.editorScale;
    if (scale <= 0.0f)
    {
        scale = 1.0f;
        if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
            scale = juce::jmin (1.0f, (float) (d->userArea.getHeight() - 120) / (float) LagoonPanel::kHeight);
    }
    scale = juce::jlimit (0.6f, 2.0f, scale);
    setResizable (true, true);
    setResizeLimits (juce::roundToInt (LagoonPanel::kWidth * 0.6f), juce::roundToInt (LagoonPanel::kHeight * 0.6f),
                     LagoonPanel::kWidth * 2, LagoonPanel::kHeight * 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) LagoonPanel::kWidth / (double) LagoonPanel::kHeight);
    setSize (juce::roundToInt (LagoonPanel::kWidth * scale), juce::roundToInt (LagoonPanel::kHeight * scale));
}

VelvetChorusAudioProcessorEditor::~VelvetChorusAudioProcessorEditor() { setLookAndFeel (nullptr); }

void VelvetChorusAudioProcessorEditor::resized()
{
    const float scale = (float) getWidth() / (float) LagoonPanel::kWidth;
    panel.setTransform (juce::AffineTransform::scale (scale));
    proc.editorScale = scale;
}
