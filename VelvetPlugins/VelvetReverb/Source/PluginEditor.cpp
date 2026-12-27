#include "PluginEditor.h"

namespace
{
    bool coloursClose (juce::Colour a, juce::Colour b)
    {
        return std::abs ((int) a.getRed()   - (int) b.getRed())   <= 2
            && std::abs ((int) a.getGreen() - (int) b.getGreen()) <= 2
            && std::abs ((int) a.getBlue()  - (int) b.getBlue())  <= 2;
    }

    juce::String T (const char* utf8) { return juce::String::fromUTF8 (utf8); }

    struct Info { const char* id; const char* name; const char* tip; };

    // three rows: space / decay tone, motion, dynamics / EQ and output
    const Info rowSpace[] = {
        { "decay",     "DECAY",      "Kuyruğun 60 dB sönme süresi (orta frekanslar). Artırınca mekân büyür ve ses uzar. Gated modunda kapının açık kalma süresidir." },
        { "size",      "SIZE",       "Mekânın boyutu: yansımaların ve yankı hatlarının uzunluğu. Büyütünce ses daha geniş ve seyrek, küçültünce daha sıkı ve yoğun olur." },
        { "predelay",  "PRE-DELAY",  "Kuru ses ile reverb arasındaki boşluk. Artırınca vokal reverbin önünde net kalır, 0 ms sesi reverbin içine gömer. Tempo senkronu açıkken devre dışıdır." },
        { "attack",    "ATTACK",     "Reverbin açılış hızı. 0'da anında başlar; artırınca kuyruk yavaşça kabarır (bloom). Pad ve sinematik sesler için." },
        { "diffusion", "DIFFUSION",  "Yankı yoğunluğu. Yüksek değer pürüzsüz ve yoğun bir kuyruk verir (davulda iyi), düşük değer daha seyrek ve tane tane olur (vokal ve piyanoda daha temiz)." },
        { "earlylate", "EARLY/LATE", "Erken yansımalar ile kuyruk arasındaki denge. Düşük değer odanın duvarlarını öne çıkarır, yüksek değer yalnız uzun kuyruğu bırakır." },
        { "width",     "WIDTH",      "Reverbin stereo genişliği. %0 mono, %100 tam geniş. Kalabalık bir mikste daraltmak vokali ortada tutar." },
        { "cross",     "CROSS",      "Girişin stereo karışımı. %0 gerçek stereo (soldaki ses solda yankılanır), %100 iki kanalı toplar ve ortalı, dengeli bir alan verir." },
        { "mix",       "MIX",        "Kuru ve reverbli sesin oranı. Send/aux kanalında %100 kullan; doğrudan kanalda %10-30 çoğu zaman yeterlidir." },
    };
    const Info rowTone[] = {
        { "bassmult",  "BASS MULT",  "Bas frekansların sönme süresi çarpanı. 1'in üstü basları uzatır (sıcak, büyük), altı kısaltır (temiz, çamursuz)." },
        { "bassx",     "BASS X",     "Bass Mult'un etkilediği bölgenin üst sınırı (geçiş frekansı)." },
        { "highmult",  "HIGH MULT",  "Tiz frekansların sönme süresi çarpanı. Düşük değer tizleri hızla söndürür (koyu, doğal salon), 1 civarı parlak ve havalı bir kuyruk verir." },
        { "hidamp",    "HIGH DAMP",  "Tizlerin kısalmaya başladığı frekans; High Mult bu frekansın üstünü etkiler. Düşürünce kuyruk koyulaşır." },
        { "moddepth",  "MOD DEPTH",  "Yankı hatlarının modülasyon miktarı. Metalik çınlamayı ve renklenmeyi dağıtır; çok artırınca perde dalgalanması (koro) duyulur. Piyanoda düşük tut." },
        { "modrate",   "MOD RATE",   "Modülasyon hızı. Yavaş değerler doğal, hızlı değerler belirgin bir titreşim verir." },
        { "shimmer",   "SHIMMER",    "Yalnız Shimmer modunda: her yankı turunda sesin ne kadarının perde kaydırılacağı. Artırınca kuyruk bir koro gibi parlar." },
        { "duck",      "DUCKING",    "Kuru ses çalarken reverbi kısar, sus aralarında açar. Vokal ve rapte netlik kazandırır." },
        { "duckrel",   "DUCK REL",   "Ducking'in bırakma süresi: kuru ses bitince reverbin ne kadar sürede geri geleceği." },
    };
    const Info rowEq[] = {
        { "lowcut",    "LOW CUT",    "Reverbin altını keser. 150-300 Hz bas çamurunu temizler, kick ve bası boğmaz." },
        { "eqlow",     "LOW SHELF",  "Reverbin bas bölgesi (220 Hz civarı) için raf EQ. Artı değer sıcaklık, eksi değer temizlik verir." },
        { "eqmid",     "MID GAIN",   "Reverbe orta bölge EQ'su. Vokalle çakışan bölgeyi (300-600 Hz) azaltmak için eksi değer kullan." },
        { "eqmidf",    "MID FREQ",   "Mid Gain'in merkez frekansı." },
        { "eqhigh",    "HIGH SHELF", "Reverbin tiz rafı (5.5 kHz üstü). Artı değer hava ve parlaklık katar, eksi değer sertliği alır." },
        { "highcut",   "HIGH CUT",   "Reverbin üstünü keser. 8-12 kHz cızırtıyı ve sibilansı yumuşatır, kuyruğu mikse oturtur." },
        { "output",    "OUTPUT",     "Eklentinin çıkış seviyesi (kuru ve reverbli ses birlikte). Presetlerin seviyeleri bununla eşitlenmiştir." },
    };

    const juce::StringArray modeShort { "Room", "Chamber", "Hall", "Plate", "Vintage", "Cathedral", "Shimmer", "Ambience", "Gated" };
    const juce::StringArray shimShort { "+1 Oct", "+5th", "+Oct+5th", "-1 Oct" };
}

//==============================================================================
KubbePanel::KubbePanel (VelvetReverbAudioProcessor& p, velvet::ui::VelvetLookAndFeel& l)
    : processorRef (p), lnf (l),
      display (p, l),
      modeControl      (*p.apvts.getParameter ("mode"),      modeShort, l),
      colorControl     (*p.apvts.getParameter ("color"),     VelvetReverbAudioProcessor::colorNames, l),
      syncControl      (*p.apvts.getParameter ("pdsync"),    VelvetReverbAudioProcessor::syncNames, l),
      modStyleControl  (*p.apvts.getParameter ("modstyle"),  VelvetReverbAudioProcessor::modStyleNames, l),
      shimPitchControl (*p.apvts.getParameter ("shimpitch"), shimShort, l),
      presetBar (p, l),
      freezeButton (l)
{
    for (auto* c : std::initializer_list<juce::Component*> { &display, &modeControl, &colorControl, &syncControl, &modStyleControl,
                                                             &shimPitchControl, &presetBar, &freezeButton })
        addAndMakeVisible (c);

    modeControl.setFontSize (12.0f);
    syncControl.setFontSize (11.5f);
    shimPitchControl.setFontSize (11.5f);
    freezeAttachment = std::make_unique<APVTS::ButtonAttachment> (processorRef.apvts, "freeze", freezeButton);

    modeControl.setTooltip (T ("Mekân tipi. Room küçük oda, Chamber yankı odası, Hall konser salonu, Plate metal plaka, Vintage yoğun klasik plaka, "
                               "Cathedral yavaş açılan dev mekân, Shimmer oktavlı ışıltılı kuyruk, Ambience kısa erken yansımalar, Gated 80'ler kapılı reverb."));
    colorControl.setTooltip (T ("Dönem rengi. Modern temiz ve tam bant; 1970s sıcak, koyu ve hafif doygun; 1980s parlak ve bol modülasyonlu dijital; "
                                "Lo-Fi dar bantlı, tozlu ve cızırtılı."));
    syncControl.setTooltip (T ("Pre-delay'i şarkının temposuna kilitler (D noktalı, T triole). Free seçiliyken PRE-DELAY düğmesi geçerlidir."));
    modStyleControl.setTooltip (T ("Modülasyon tipi. Random yumuşak ve rastgele dalgalanır (piyano ve vokalde doğal); Chorus düzenli, geniş bir 80'ler koro titreşimi verir."));
    shimPitchControl.setTooltip (T ("Yalnız Shimmer modunda: kuyruğa eklenen perde. Bir oktav yukarı, beşli yukarı, oktav artı beşli ya da bir oktav aşağı."));
    freezeButton.setTooltip (T ("Kuyruğu dondurur: o anki yankı asılı kalır, yeni ses girmez. Pad ve geçişler için. Tekrar basınca kuyruk doğal olarak söner."));
    presetBar.setTooltip (T ("Hazır ayarlar: oklarla gez, isme tıklayınca türlere göre ayrılmış liste açılır. Kendi sesini de buradan kaydedebilirsin."));
    display.setTooltip (T ("Reverbin şekli: dikey çubuklar erken yansımalar, eğri kuyruğun sönmesi. Sağdaki ölçer reverbin anlık seviyesi."));

    auto addRow = [this] (const Info* infos, int count, int row)
    {
        rowStart[(size_t) row] = (int) knobs.size();
        rowCount[(size_t) row] = count;
        for (int i = 0; i < count; ++i)
        {
            const auto& info = infos[i];
            auto k = std::make_unique<Knob>();
            k->id = info.id;
            k->label.setText (info.name, juce::dontSendNotification);
            k->label.setJustificationType (juce::Justification::centred);
            k->label.setFont (juce::FontOptions (11.5f, juce::Font::bold));
            k->label.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.55f));
            k->label.setInterceptsMouseClicks (false, false);
            k->slider.setTooltip (T (info.tip));

            addAndMakeVisible (k->slider);
            addAndMakeVisible (k->label);
            k->attachment = std::make_unique<APVTS::SliderAttachment> (processorRef.apvts, info.id, k->slider);
            knobs.push_back (std::move (k));
        }
    };
    addRow (rowSpace, (int) std::size (rowSpace), 0);
    addRow (rowTone,  (int) std::size (rowTone),  1);
    addRow (rowEq,    (int) std::size (rowEq),    2);

    // Start directly on the current colour theme
    const auto theme = velvet::ui::themeFor ((int) processorRef.get ("color"));
    lnf.accent  = theme.accent;
    lnf.accent2 = theme.accent2;

    updateContextState();
    startTimerHz (30);
}

KubbePanel::~KubbePanel() { stopTimer(); }

KubbePanel::Knob* KubbePanel::knob (const juce::String& id)
{
    for (auto& k : knobs) if (k->id == id) return k.get();
    return nullptr;
}

void KubbePanel::updateContextState()
{
    const int mode = (int) processorRef.get ("mode");
    const int sync = (int) processorRef.get ("pdsync");
    if (mode == lastMode && sync == lastSync) return;
    lastMode = mode; lastSync = sync;

    const bool shimmer = mode == 6;
    if (auto* k = knob ("shimmer")) { k->slider.setAlpha (shimmer ? 1.0f : 0.35f); k->label.setAlpha (shimmer ? 1.0f : 0.5f); }
    shimPitchControl.setAlpha (shimmer ? 1.0f : 0.4f);
    if (auto* k = knob ("predelay")) { k->slider.setAlpha (sync == 0 ? 1.0f : 0.35f); k->label.setAlpha (sync == 0 ? 1.0f : 0.5f); }
    if (auto* k = knob ("decay")) k->label.setText (mode == 8 ? "GATE TIME" : "DECAY", juce::dontSendNotification);
    repaint();
}

void KubbePanel::timerCallback()
{
    updateContextState();

    // Smooth colour-theme transition when the Color mode changes
    const auto target = velvet::ui::themeFor ((int) processorRef.get ("color"));
    if (! coloursClose (lnf.accent, target.accent) || ! coloursClose (lnf.accent2, target.accent2))
    {
        lnf.accent  = lnf.accent.interpolatedWith  (target.accent,  0.2f);
        lnf.accent2 = lnf.accent2.interpolatedWith (target.accent2, 0.2f);
        if (coloursClose (lnf.accent, target.accent) && coloursClose (lnf.accent2, target.accent2))
        {
            lnf.accent  = target.accent;
            lnf.accent2 = target.accent2;
        }
        repaint();
    }
}

void KubbePanel::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    velvet::design::paintBackdrop (g, b, lnf.palette());
    velvet::design::paintWordmark (g, juce::Rectangle<float> (24.0f, 13.0f, 320.0f, 44.0f), "SpaceVerb", lnf.palette());

    auto caption = [&] (const juce::Component& c, const char* text)
    {
        velvet::design::paintCaption (g, T (text), c.getBounds().toFloat().translated (2.0f, -16.0f).withHeight (14.0f));
    };
    caption (modeControl, "MODE");
    caption (colorControl, "COLOR");
    caption (syncControl, "PRE-DELAY SYNC");
    caption (modStyleControl, "MOD STYLE");
    caption (shimPitchControl, "SHIMMER PITCH");

    // knob panels, one per row, each with its caption
    static const char* rowNames[3] = { "SPACE", "DECAY TONE  /  MOTION  /  DUCKING", "EQ  /  OUTPUT" };
    for (int r = 0; r < 3; ++r)
    {
        const auto& first = knobs[(size_t) rowStart[(size_t) r]];
        const auto& last  = knobs[(size_t) (rowStart[(size_t) r] + rowCount[(size_t) r] - 1)];
        auto area = first->label.getBounds().getUnion (last->slider.getBounds()).toFloat().expanded (12.0f, 8.0f).withTrimmedTop (-14.0f);
        velvet::design::paintPanel (g, area, lnf.palette(), 14.0f);
        velvet::design::paintCaption (g, rowNames[r], area.reduced (14.0f, 6.0f).withHeight (14.0f));
    }
}

void KubbePanel::resized()
{
    // header
    freezeButton.setBounds (kWidth - 24 - 150, 14, 150, 42);
    presetBar.setBounds (kWidth / 2 - 170 + 40, 17, 340, 36);

    // selectors (caption painted above each)
    modeControl.setBounds  (24, 92, 720, 32);
    colorControl.setBounds (770, 92, kWidth - 770 - 24, 32);
    syncControl.setBounds  (24, 150, 560, 30);
    modStyleControl.setBounds (606, 150, 180, 30);
    shimPitchControl.setBounds (808, 150, kWidth - 808 - 24, 30);

    display.setBounds (24, 194, kWidth - 48, 168);

    // knob rows
    const int top = 384, rowH = 148, gap = 8;
    for (int r = 0; r < 3; ++r)
    {
        const int n = rowCount[(size_t) r];
        const int colW = 118;
        const int totalW = colW * n;
        const int x0 = (kWidth - totalW) / 2;
        const int y = top + r * (rowH + gap);
        for (int i = 0; i < n; ++i)
        {
            auto& k = knobs[(size_t) (rowStart[(size_t) r] + i)];
            juce::Rectangle<int> cell (x0 + i * colW, y + 6, colW, rowH - 20);
            cell.reduce (6, 0);
            k->label.setBounds (cell.removeFromTop (16));
            k->slider.setBounds (cell);
        }
    }
}

//==============================================================================
VelvetReverbAudioProcessorEditor::VelvetReverbAudioProcessorEditor (VelvetReverbAudioProcessor& p)
    : AudioProcessorEditor (&p), processorRef (p), panel (p, lnf)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (panel);

    float scale = p.editorScale;
    if (scale <= 0.0f)
    {
        scale = 0.85f;
        if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        {
            const auto area = d->userArea;
            scale = juce::jmin (0.9f, (float) (area.getHeight() - 120) / (float) KubbePanel::kHeight,
                                      (float) (area.getWidth() - 80) / (float) KubbePanel::kWidth);
        }
        scale = juce::jlimit (0.6f, 1.0f, scale);
    }

    setResizable (true, true);
    setResizeLimits (juce::roundToInt (KubbePanel::kWidth * 0.55f), juce::roundToInt (KubbePanel::kHeight * 0.55f),
                     juce::roundToInt (KubbePanel::kWidth * 2.0f),  juce::roundToInt (KubbePanel::kHeight * 2.0f));
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) KubbePanel::kWidth / (double) KubbePanel::kHeight);
    setSize (juce::roundToInt (KubbePanel::kWidth * scale), juce::roundToInt (KubbePanel::kHeight * scale));
}

VelvetReverbAudioProcessorEditor::~VelvetReverbAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void VelvetReverbAudioProcessorEditor::resized()
{
    const float scale = (float) getWidth() / (float) KubbePanel::kWidth;
    panel.setBounds (0, 0, KubbePanel::kWidth, KubbePanel::kHeight);
    panel.setTransform (juce::AffineTransform::scale (scale));
    processorRef.editorScale = scale;
}
