#include "PluginEditor.h"

using P = VelvetHalfTimeAudioProcessor;

namespace
{
juce::String tr8 (const char* s) { return juce::String::fromUTF8 (s); }
}

SyrupPanel::SyrupPanel (P& p)
    : proc (p), presetBar (p),
      speedGrid (*p.apvts.getParameter ("speed"), P::speedNames, 6),
      loopView (p), powerOrb (p)
{
    addAndMakeVisible (presetBar);
    addAndMakeVisible (speedGrid);
    addAndMakeVisible (loopView);
    addAndMakeVisible (powerOrb);
    powerAttachment = std::make_unique<APVTS::ButtonAttachment> (proc.apvts, "power", powerOrb);

    modeControl  = seg ("mode", P::modeNames,
                        "Yavaşlatılan sesin işlenme biçimi. Tape: perde hızla birlikte düşer (bant gibi). Keep Pitch: perde korunur, davul ve vokal için en net atak. "
                        "Granular: perde korunur, yumuşak ve bulut gibi bir doku. Spectral: perde korunur, akor, ped ve tam miks için en pürüzsüz.");
    loopControl  = seg ("loop", P::loopNames,
                        "Döngü uzunluğu. Efekt her döngü başında baştan başlar, böylece şarkının ölçü düzeni kaymaz. Uzun döngü cümleyi korur, kısa döngü ritmi yeniden dizer.");
    splitControl = seg ("split", P::splitNames,
                        "Bant ayırma. Full: bütün ses. Low: yalnız SPLIT FREQ altı yavaşlar (bas düşüşü). High: yalnız üstü yavaşlar, bas ve kick yerinde kalır.");
    latControl   = seg ("latmode", P::latNames,
                        "Gecikme. Fixed: her modda aynı gecikme, mod değiştirmek zamanlamayı oynatmaz (önerilen). Low in Tape: Tape modunda neredeyse sıfır gecikme (canlı çalmak için).");
    loopControl->setFontSize (11.5f);
    splitControl->setFontSize (11.0f);
    latControl->setFontSize (10.5f);
    modeControl->setFontSize (11.5f);
    speedGrid.setFontSize (11.5f);

    speedGrid.setTooltip (tr8 ("Hız / zaman haritası. 1/2, 2/3, 1/4, 1/8: döngünün başı yavaşlayarak bütün döngüyü doldurur. Double: önceki döngü iki kat hızlı, iki kez. "
                               "Reverse: önceki döngü tersten. Tape Stop / Start: bant durur ya da sıfırdan hızlanır. Repeat: döngünün ilk parçası tekrarlanır (stutter)."));
    powerOrb.setTooltip (tr8 ("Efekti açar / kapatır. FADE ayarı kadar yumuşak geçer; drop'larda otomasyonla aç kapa, tık yapmaz."));
    presetBar.setTooltip (tr8 ("Hazır ayarlar: oklarla gez, isme tıklayınca türlere göre ayrılmış liste açılır."));
    loopView.setTooltip (tr8 ("Üstte gelen ses, altta yavaşlatılmış çıkış. Parlak kısım döngüde kullanılan bölüm, şerit onun nasıl gerildiğini gösterir."));

    knob (smoothK,    "smooth",    "SMOOTH",     "Döngü başlarındaki geçiş süresi. Ses, döngüden bu kadar önce temiz olarak girer, vuruş tam seviyede düşer. 2-5 ms davul için sıkı, 20 ms üstü vokal ve ped için yumuşak.");
    knob (grainK,     "grain",     "GRAIN",      "Keep Pitch ve Granular'da tane (grain) boyu. Küçük değer davulda net ama tonlu seslerde pürüzlü; büyük değer vokal ve pedde pürüzsüz ama atakları yumuşatır.");
    knob (fadeK,      "fade",      "FADE",       "Power açılıp kapanırken geçiş süresi (ölçü). Off: hızlı (5 ms). 1-4 ölçü: efekt yavaşça içeri girer ya da çıkar.");
    knob (transientK, "transient", "TRANSIENT",  "Atak koruma hassasiyeti (Keep Pitch, Granular, Spectral). Her vuruşu bir kez, tam zamanında ve orijinal hızda çalar; ikilenme ve yayılma olmaz. Off: eski davranış.");
    knob (textureK,   "texture",   "TEXTURE",    "Granular modunda rastgelelik. Düşük değer daha düzgün, yüksek değer daha dağınık ve rüya gibi bir bulut.");
    knob (rampK,      "ramp",      "RAMP",       "Tape Stop / Tape Start süresi, döngünün yüzdesi olarak. %100: bütün döngü boyunca durur. Kısa değer ani bir fren etkisi verir.");
    knob (curveK,     "curve",     "CURVE",      "Fren eğrisi. Eksi: hız başta hızla düşer, sonra yavaşça durur (bant). Artı: hız uzun süre korunur, sonda birden durur (plak). 0: düz.");
    knob (wobbleK,    "wobble",    "WOBBLE",     "Bant dalgalanması (wow + flutter). %10-20 hafif kaset canlılığı, %50 üstü belirgin lo-fi sallantısı.");
    knob (splitK,     "splitfreq", "SPLIT FREQ", "Bant ayırma frekansı. Low ve High modlarında sesin hangi frekanstan bölüneceğini seçer.");
    knob (lowK,       "lowcut",    "LOW CUT",    "Yavaşlatılmış sesin altını keser. Yavaşlayınca inen bası temizlemek için kullan.");
    knob (highK,      "highcut",   "HIGH CUT",   "Yavaşlatılmış sesin tizini keser. Kısınca \"slowed\" türündeki koyu, uzak ses gelir.");
    knob (mixK,       "mix",       "MIX",        "Orijinal ses ile efektin karışımı. Orijinal ses gecikmeyle hizalıdır, %50'de faz sorunu olmaz.");
    knob (outK,       "output",    "OUTPUT",     "Çıkış seviyesi (dB).");
    for (auto* k : { &transientK, &textureK, &grainK })
        k->slider.setAccent (velvet::ui::accentB, velvet::ui::accentA);

    groups = { { "TIME", {} }, { "STRETCH", {} }, { "TAPE", {} }, { "BAND SPLIT", {} }, { "TONE", {} }, { "OUTPUT", {} } };
    startTimerHz (30);
}

SyrupPanel::~SyrupPanel() { stopTimer(); }

void SyrupPanel::knob (K& k, const char* id, const char* name, const char* tip)
{
    k.init (*this, proc.apvts, id, name);
    k.slider.setTooltip (tr8 (tip));
}

std::unique_ptr<velvet::ui::SegmentedControl> SyrupPanel::seg (const char* id, const juce::StringArray& labels, const char* tip)
{
    auto s = std::make_unique<Seg> (*proc.apvts.getParameter (id), labels);
    s->setFontSize (11.0f);
    s->setTooltip (tr8 (tip));
    addAndMakeVisible (*s);
    return s;
}

void SyrupPanel::timerCallback()
{
    // dim the controls that do nothing in the current setting
    const int mode = (int) proc.getParam ("mode"), speed = (int) proc.getParam ("speed");
    const bool keep = mode != 0;
    const bool tape = speed == 7 || speed == 8;
    grainK.dim (mode == 1 || mode == 2);
    transientK.dim (keep);
    textureK.dim (mode == 2);
    rampK.dim (tape);
    curveK.dim (tape);
    splitK.dim ((int) proc.getParam ("split") != 0);
    const int lat = proc.getReportedLatency();
    if (lat != lastLatency) { lastLatency = lat; repaint (latencyText); }
}

void SyrupPanel::paint (juce::Graphics& g)
{
    velvet::paintBackground (g, getLocalBounds().toFloat(), "SlowMo");
    const auto pal = velvet::ui::makePalette();
    for (const auto& c : captions)
        velvet::design::paintCaption (g, c.text, c.r.toFloat(), juce::Justification::centredLeft, velvet::design::ink::muted());
    for (const auto& grp : groups)
        velvet::paintGroup (g, grp.bounds, grp.title);

    const double ms = 1000.0 * (double) proc.getReportedLatency() / juce::jmax (1.0, proc.getSampleRate());
    g.setFont (velvet::design::captionFont (10.0f));
    g.setColour (velvet::design::ink::faint());
    g.drawText ("LATENCY " + juce::String (ms, 1) + " ms", latencyText, juce::Justification::centredRight);
    juce::ignoreUnused (pal);
}

void SyrupPanel::resized()
{
    captions.clear();
    auto area = getLocalBounds().reduced (18, 0);

    // header: wordmark | preset bar | mode
    auto header = area.removeFromTop (62).reduced (0, 14);
    modeControl->setBounds (header.removeFromRight (420));
    header.removeFromRight (20);
    presetBar.setBounds (header.removeFromRight (300).reduced (0, 1));

    // loop + latency
    area.removeFromTop (4);
    auto capRow = area.removeFromTop (16);
    auto row = area.removeFromTop (32);
    auto latArea = row.removeFromRight (250);
    row.removeFromRight (20);
    loopControl->setBounds (row);
    latControl->setBounds (latArea);
    captions.push_back ({ "LOOP", capRow.withWidth (200) });
    latencyText = capRow.withX (latArea.getX()).withWidth (latArea.getWidth());

    // speed grid
    area.removeFromTop (8);
    captions.push_back ({ "SPEED", area.removeFromTop (16).withWidth (200) });
    speedGrid.setBounds (area.removeFromTop (66));

    // view + power orb
    area.removeFromTop (12);
    auto middle = area.removeFromTop (262);
    powerOrb.setBounds (middle.removeFromRight (262));
    middle.removeFromRight (10);
    loopView.setBounds (middle);

    // controls
    area.removeFromTop (12);
    auto bottom = area.withTrimmedBottom (14);
    auto rects = velvet::splitGroups (bottom, { 3, 2, 3, 2, 2, 2 }, 10);
    for (size_t i = 0; i < groups.size(); ++i) groups[i].bounds = rects[i];

    auto inner = [] (juce::Rectangle<int> r) { return r.reduced (8, 6).withTrimmedTop (24); };
    velvet::placeRow (inner (rects[0]), { &smoothK, &grainK, &fadeK });
    velvet::placeRow (inner (rects[1]), { &transientK, &textureK });
    velvet::placeRow (inner (rects[2]), { &rampK, &curveK, &wobbleK });
    {
        auto r = inner (rects[3]);
        auto top = r.removeFromTop (30);
        splitControl->setBounds (top.reduced (4, 2));
        velvet::placeRow (r, { &splitK });
    }
    velvet::placeRow (inner (rects[4]), { &lowK, &highK });
    velvet::placeRow (inner (rects[5]), { &mixK, &outK });
}

//==============================================================================
VelvetHalfTimeAudioProcessorEditor::VelvetHalfTimeAudioProcessorEditor (P& p)
    : AudioProcessorEditor (&p), proc (p), panel (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (panel);
    panel.setBounds (0, 0, SyrupPanel::kWidth, SyrupPanel::kHeight);

    float scale = proc.editorScale;
    if (scale <= 0.0f)
    {
        scale = 1.0f;
        if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
            scale = juce::jmin (1.0f, (float) (d->userArea.getHeight() - 120) / (float) SyrupPanel::kHeight);
    }
    scale = juce::jlimit (0.6f, 2.0f, scale);
    setResizable (true, true);
    setResizeLimits (juce::roundToInt (SyrupPanel::kWidth * 0.6f), juce::roundToInt (SyrupPanel::kHeight * 0.6f),
                     SyrupPanel::kWidth * 2, SyrupPanel::kHeight * 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) SyrupPanel::kWidth / (double) SyrupPanel::kHeight);
    setSize (juce::roundToInt (SyrupPanel::kWidth * scale), juce::roundToInt (SyrupPanel::kHeight * scale));
}

VelvetHalfTimeAudioProcessorEditor::~VelvetHalfTimeAudioProcessorEditor() { setLookAndFeel (nullptr); }

void VelvetHalfTimeAudioProcessorEditor::resized()
{
    const float scale = (float) getWidth() / (float) SyrupPanel::kWidth;
    panel.setTransform (juce::AffineTransform::scale (scale));
    proc.editorScale = scale;
}
