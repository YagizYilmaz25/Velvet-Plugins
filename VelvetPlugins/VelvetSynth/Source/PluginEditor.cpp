#include "PluginEditor.h"

namespace
{
    constexpr int kKnobUnit = 78;

    const juce::StringArray& modSourceLabels()
    {
        static const juce::StringArray s { T ("—"), "LFO 1", "LFO 2", T ("Filtre zarfı"), T ("Ses zarfı"), T ("Mod zarfı"),
                                           "Velocity", T ("Mod tekeri"), "Aftertouch", T ("Klavye (nota)"), T ("Rastgele (nota)"),
                                           "Pitch bend", T ("Unison sırası"), "Makro 1", "Makro 2", "Makro 3", "Makro 4",
                                           T ("Gürültü (yumuşak)") };
        return s;
    }
    const juce::StringArray& modDestLabels()
    {
        static const juce::StringArray d { T ("—"), T ("Perde (hepsi)"), "Osc 1 perde", "Osc 2 perde", "Osc 3 perde", "Osc 4 perde",
                                           "Osc 1 seviye", "Osc 2 seviye", "Osc 3 seviye", "Osc 4 seviye", T ("Pulse genişliği"),
                                           T ("Filtre kesimi"), "Rezonans", "Filtre morph", T ("Ses seviyesi"), "Pan",
                                           T ("LFO 1 hızı"), T ("LFO 2 hızı"), T ("Drive (sıcaklık)"), T ("Gürültü"), T ("Unison açısı"),
                                           T ("FM 1>2 miktarı"), T ("Yankı karışımı"), T ("Reverb karışımı"),
                                           T ("Dalga tablosu konumu"), T ("FM 3>4 miktarı"), "Ring mod", T ("Gürültü tonu"),
                                           T ("LFO 1 derinliği"), T ("LFO 2 derinliği") };
        return d;
    }
}

SynthPanel::SynthPanel (VelvetSynthAudioProcessor& p)
    : processorRef (p),
      modeControl (*p.apvts.getParameter ("mode"), juce::StringArray { "POLY", "MONO", "UNISON", "PARA" }),
      scope (p),
      leds (p),
      keyboard (p),
      wtView (p),
      browser (p, library)
{
    setLookAndFeel (&lnf);
    lnf.setColour (juce::ComboBox::backgroundColourId, velvet::ui::panelDark);
    lnf.setColour (juce::ComboBox::outlineColourId, juce::Colours::white.withAlpha (0.08f));
    lnf.setColour (juce::ComboBox::textColourId, juce::Colours::white.withAlpha (0.85f));
    lnf.setColour (juce::ComboBox::arrowColourId, velvet::ui::accentA);
    lnf.setColour (juce::TextButton::buttonColourId, velvet::ui::panelDark);
    lnf.setColour (juce::TextButton::buttonOnColourId, velvet::ui::accentA.darker (0.5f));
    lnf.setColour (juce::TextButton::textColourOffId, juce::Colours::white.withAlpha (0.8f));
    lnf.setColour (juce::TextButton::textColourOnId, juce::Colours::white);

    // ================================================================ page 0 (ANA)
    // ---- oscillators
    static const juce::StringArray ranges { "LO", "32'", "16'", "8'", "4'", "2'" };
    for (int o = 0; o < 4; ++o)
    {
        const juce::String n (o + 1);
        auto& row = oscRows[(size_t) o];
        row.wave  = std::make_unique<WaveSelector> (*p.apvts.getParameter ("o" + n + "wave"));
        row.wave->setTooltip (T ("Dalga: üçgen yumuşak, köpekbalığı yumuşakla parlak arası, testere en parlak ve dolgun, "
                                 "kare oyuk, geniş ve dar pulse giderek ince ve nazal."));
        row.range = std::make_unique<velvet::ui::SegmentedControl> (*p.apvts.getParameter ("o" + n + "range"), ranges);
        row.range->setFontSize (11.0f);
        row.range->setTooltip (T ("Oktav (ayak): 16' bir oktav aşağı, 4' bir oktav yukarı. LO çok yavaş titreşir; modülasyon ve efekt için."));
        addAndMakeVisible (*row.wave);
        addAndMakeVisible (*row.range);
        row.tune  = &addKnob ("o" + n + "tune",  T ("AKORT"), " st",
                              "Osilatörün akordu (yarım ses). ±0,1 gibi küçük değerler iki osilatörü hafifçe ayırıp sesi kalınlaştırır; ±7 ile beşli ve dörtlü aralıklar kurulur.", true);
        row.level = &addKnob ("o" + n + "level", T ("SEVİYE"), " %",
                              "Osilatörün mikserdeki seviyesi. 0'da osilatör susar ve işlemci harcamaz.");
    }

    // ---- mixer
    mixer.title = T ("MİKSER");
    mixer.knobs = { &addKnob ("noise", T ("GÜRÜLTÜ"), " %", "Gürültü seviyesi. Nefes, rüzgâr ve vuruş sesi katar; efekt ve perküsyon seslerinde kullanılır."),
                    &addKnob ("mixdrive", T ("SICAKLIK"), " %", "Mikseri sürer: filtreye sıcak, hafif doygun bir ses gider. Artırınca ses kalınlaşır ve sertleşir.") };
    mixer.extras = { { &addSegment ("noisecolor", { T ("BEYAZ"), T ("PEMBE") }, "Beyaz gürültü parlak ve tıslamalı, pembe gürültü daha yumuşak ve koyu."), 110, 26, T ("GÜRÜLTÜ RENGİ") } };
    mixer.extraWidth = 120;

    // ---- filter
    filter.title = T ("FİLTRE");
    auto& cutoff = addKnob ("cutoff", T ("KESİM"), " Hz", "Filtrenin kesim frekansı. Kısınca ses kararır ve yumuşar, açınca parlaklaşır.");
    cutoff.slider.setNumDecimalPlacesToDisplay (0);
    filter.knobs = { &cutoff,
                     &addKnob ("reso", T ("REZONANS"), " %", "Rezonans: kesim frekansının çevresini öne çıkarır. Artırınca ses 'vıyklar'; sona doğru ladder filtre kendi kendine öter."),
                     &addKnob ("envamt", T ("ZARF"), " %", "Filtre zarfının filtreyi ne kadar açacağı. Artı yönde nota parlak başlar ve kararır, eksi yönde tersi olur.", true),
                     &addKnob ("keytrack", T ("KLAVYE"), " %", "Kesim frekansı çalınan notayı izler. %100'de tiz notalar bas notalar kadar parlak kalır."),
                     &addKnob ("velfilter", T ("HIZ > FİLTRE"), " %", "Tuşa sert basınca filtre daha çok açılır. Çalışa dinamik ve canlılık katar.") };

    // ---- envelopes
    fenv.title = T ("FİLTRE ZARFI");
    fenv.knobs = { &addKnob ("fa", "A", " s", "Atak: filtrenin açılma süresi. Uzun değer yavaşça parlayan, 'wah' gibi açılan bir ses verir."),
                   &addKnob ("fd", "D", " s", "Düşüş: filtrenin tepeden sustain seviyesine inme süresi. Kısa değer pluck sesi verir."),
                   &addKnob ("fs", "S", "", "Sustain: tuş basılıyken filtrenin kaldığı seviye."),
                   &addKnob ("fr", "R", " s", "Bırakma: tuşu bırakınca filtrenin kapanma süresi.") };
    aenv.title = T ("SES ZARFI");
    aenv.knobs = { &addKnob ("aa", "A", " s", "Atak: sesin açılma süresi. Kısa değer vuruşlu, uzun değer yavaş kabaran bir ses verir."),
                   &addKnob ("ad", "D", " s", "Düşüş: sesin tepeden sustain seviyesine inme süresi."),
                   &addKnob ("as", "S", "", "Sustain: tuş basılıyken sesin kaldığı seviye. 0'da nota kendiliğinden söner (pluck, zil)."),
                   &addKnob ("ar", "R", " s", "Bırakma: tuşu bırakınca sesin sönme süresi. Uzun değer pad'lerde kuyruk bırakır."),
                   &addKnob ("velamp", T ("HIZ > SES"), " %", "Tuşa sert basınca ses yükselir. %0'da her nota aynı seviyede çalar.") };

    // ---- LFO
    lfo.title = "LFO 1";
    auto& lfoDiv = addCombo ("lfodiv", { "1/1", "1/2", "1/4", "1/4T", "1/8", "1/8T", "1/16", "1/16T", "1/32" },
                             "Tempo kilidi açıkken LFO'nun bir turunun uzunluğu (1/1 = bir ölçü).");
    lfoDivBox = &lfoDiv;
    lfo.extras = { { &addSegment ("lfowave", { "TRI", "KARE", "TES", "RMP", "S&H", "RND", "SIN" },
                                  "LFO dalgası: üçgen ve sinüs yumuşak salınır, kare atlar, testere ve rampa tek yönde kayar, S&H rastgele basamaklar, RND rastgele ama yumuşak dolaşır."),
                     230, 26, T ("DALGA") },
                   { &addToggle ("lfosync", T ("TEMPO"), "LFO'yu şarkının temposuna kilitler; hızı yanındaki bölme belirler."), 108, 26, {} },
                   { &lfoDiv, 108, 24, {} } };
    lfo.extraWidth = 236;
    lfo.knobs = { &addKnob ("lforate", T ("HIZ"), " Hz", "LFO hızı. Yavaş değerler süzülme ve nefes, hızlı değerler titreme ve vibrato verir."),
                  &addKnob ("lfopitch", T ("PERDE"), " %", "LFO'nun perdeyi oynatma miktarı (vibrato). Küçük değerler doğal, büyükler siren gibi."),
                  &addKnob ("lfofilter", T ("FİLTRE"), " %", "LFO'nun filtreyi oynatma miktarı: wah ve wobble etkisi."),
                  &addKnob ("lfopw", T ("PULSE"), " %", "LFO'nun pulse genişliğini oynatma miktarı (PWM). Kare ve pulse dalgalarında sesi canlı ve geniş yapar."),
                  &addKnob ("lfoamp", T ("SES"), " %", "LFO'nun ses seviyesini oynatma miktarı (tremolo).") };

    // ---- play
    play.title = T ("ÇALIM");
    play.extras = { { &addToggle ("legato", "LEGATO", "Legato: bağlı çalınca zarflar baştan başlamaz, kayma yalnız üst üste binen notalarda olur."), 100, 26, {} } };
    play.extraWidth = 108;
    play.knobs = { &addKnob ("glide", T ("KAYDIRMA"), " s", "Kaydırma (portamento): notalar arasında perde süzülerek geçer. Artırınca kayış uzar."),
                   &addKnob ("bend", "BEND", " st", "Pitch bend tekerleğinin aralığı (yarım ses)."),
                   &addKnob ("wheel", T ("MOD TEKERİ"), " %", "Mod tekerinin LFO derinliğine etkisi. %100'de LFO yalnız teker açılınca çalışır, %0'da LFO hep tam çalışır."),
                   &addKnob ("atfilter", T ("BASKI"), " %", "Aftertouch: tuşa bastırınca filtre açılır. Klavyen destekliyorsa ifadeli çalmanı sağlar.") };

    // ---- character
    character.title = T ("KARAKTER");
    character.knobs = { &addKnob ("analog", T ("ANALOG KAYMA"), " %", "Analog kayma: her sesin akordu ve filtresi biraz farklı olur, perde yavaşça oynar. Sıcak ve canlı ses verir; 0'da tam dijital temizlik."),
                        &addKnob ("unidetune", T ("UNISON AÇISI"), " %", "Unison seslerinin akort farkı. Artırınca ses kalınlaşır ve dalgalanır; sona doğru çok geniş bir süper testereye döner."),
                        &addKnob ("width", T ("GENİŞLİK"), " %", "Stereo genişlik: sesleri sağa sola yayar. 0'da mono.") };
    auto& hpf = addKnob ("hpf", "HPF", " Hz", "Çıkıştaki HPF: alt frekansları inceltir (80'ler synth'lerindeki gibi). 20 Hz'de kapalıdır.");
    hpf.slider.setNumDecimalPlacesToDisplay (0);
    character.knobs.push_back (&hpf);

    // ---- effects
    fx.title = T ("EFEKTLER");
    auto& chorusBox = addCombo ("chorus", { T ("KAPALI"), "I", "II", "I+II", "VINTAGE I", "VINTAGE II", "VINTAGE I+II" },
                                "Chorus tipi: I ve II klasik çift chorus, I+II hızlı ve sığ. Vintage modları 80'lerin klasik poly chorus'unun ölçülmüş hız ve gecikmeleriyle çalışır.");
    fx.extras = { { &addToggle ("dist", "DRIVE", "Drive pedalını açar ya da kapatır."), 116, 26, {} },
                  { &chorusBox, 116, 26, "CHORUS" } };
    fx.extraWidth = 124;
    fx.knobs = { &addKnob ("distdrive", "DRIVE", " %", "Distortion miktarı. Artırınca ses sertleşir ve harmonik kazanır."),
                 &addKnob ("disttone", "TON", " %", "Drive tonu: kısınca koyu, açınca parlak ve cızırtılı."),
                 &addKnob ("distlevel", T ("SEVİYE"), " %", "Drive çıkış seviyesi."),
                 &addKnob ("chorusmix", T ("CHORUS MİX"), " %", "Chorus karışımı. Artırınca ses genişler ve dalgalanır.") };

    // ---- echo + reverb
    space.title = T ("YANKI & REVERB");
    {
        auto& echoDiv = addSegment ("echodiv", { "1/16", "1/8T", "1/8", "1/8.", "1/4", "1/4.", "1/2" }, "Yankı zamanı, tempoya kilitli (noktalı ve triole dahil).");
        echoDiv.setFontSize (10.0f);
        auto& verbType = addSegment ("verbtype", { "PLATE", "ODA", "SALON", "CHAMBER" }, "Reverb tipi: Plate parlak, Oda kısa ve yakın, Salon geniş, Chamber yoğun ve sıcak.");
        verbType.setFontSize (10.0f);
        space.extras = { { &echoDiv, 236, 26, T ("YANKI ZAMANI") },
                         { &verbType, 236, 26, T ("REVERB TİPİ") } };
    }
    space.extraWidth = 244;
    space.knobs = { &addKnob ("echomix", T ("YANKI"), " %", "Yankı (delay) seviyesi. 0'da kapalıdır ve işlemci harcamaz."),
                    &addKnob ("echofb", T ("TEKRAR"), " %", "Yankının ne kadar tekrar edeceği. Artırınca kuyruk uzar."),
                    &addKnob ("echotone", T ("YANKI TONU"), " %", "Yankı tonu: kısınca koyu ve bant gibi, açınca parlak."),
                    &addKnob ("verbmix", "REVERB", " %", "Reverb seviyesi. 0'da kapalıdır."),
                    &addKnob ("verbdecay", T ("SÜRE"), " s", "Reverb kuyruğunun süresi.") };

    // ---- arpeggiator
    arpGroup.title = T ("ARPEJ");
    auto& arpModeSeg = addSegment ("arpmode", { T ("YUKARI"), T ("AŞAĞI"), "Y-A", "RND", T ("SIRA") },
                                   "Arpej yönü: yukarı, aşağı, yukarı-aşağı, rastgele ya da tuşlara basılış sırası.");
    arpModeSeg.setFontSize (9.5f);
    arpGroup.extras = { { &addToggle ("arp", T ("ARPEJ AÇIK"), "Arpejatörü açar: basılı notaları sırayla, tempoya kilitli çalar."), 200, 26, {} },
                        { &arpModeSeg, 200, 24, {} },
                        { &addSegment ("arprate", { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" }, "Arpej hızı, tempoya kilitli."), 200, 24, {} },
                        { &addToggle ("arplatch", T ("KİLİT"), "Kilit: tuşları bırakınca arpej çalmaya devam eder; yeni akor basınca değişir."), 200, 24, {} } };
    arpGroup.extraWidth = 210;
    arpGroup.knobs = { &addKnob ("arpoct", T ("OKTAV"), "", "Arpejin kaç oktava yayılacağı."),
                       &addKnob ("arpgate", T ("UZUNLUK"), " %", "Arpej notalarının uzunluğu. Kısa değer kesik (staccato) çalar, %100 notaları bağlar.") };

    // ---- output
    output.title = T ("ÇIKIŞ");
    output.knobs = { &addKnob ("tune", T ("İNCE AKORT"), " c", "Genel ince akort (cent).", true),
                     &addKnob ("transpose", T ("TRANSPOZE"), " st", "Bütün synth'i yarım ses adımlarıyla kaydırır.", true),
                     &addKnob ("volume", T ("SES"), " dB", "Çıkış seviyesi.") };

    // ================================================================ page 1 (MOD & UNISON)
    unison.title = T ("SÜPER UNISON");
    unison.page = 1;
    unison.extras = { { &addSegment ("oscphase", { "OTO", "SERBEST", "RASTGELE", T ("SIFIR") },
                                     "Nota başında osilatör fazı. OTO: unisonda rastgele, tek seste serbest. SERBEST: osilatörler hep döner (analog gibi). "
                                     "RASTGELE: her nota farklı başlar. SIFIR: her nota aynı vuruşla başlar (bas ve pluck için)."), 240, 26, T ("OSİLATÖR FAZI") } };
    unison.extraWidth = 250;
    unison.knobs = { &addKnob ("unicount", T ("SESLER"), "", "Süper unison: her notada kaç osilatör takımı çalacağı (POLY ve MONO modunda). 1 kapalıdır; 5-8 dev bir süper testere duvarı yapar. Ses sayısı işlemci yükünü artırır."),
                     &addKnob ("unidetune", T ("AÇI"), " %", "Unison seslerinin akort farkı. Düğmenin çoğu ince ayardır, son çeyrekte açı hızla genişler (en sonda toplam 90 cent)."),
                     &addKnob ("uniblend", T ("KARIŞIM"), " %", "Ortadaki ses ile yan seslerin dengesi. Artırınca yan sesler öne çıkar, ses genişler ve dalgalanır."),
                     &addKnob ("width", T ("GENİŞLİK"), " %", "Stereo genişlik: unison seslerini sağa sola yayar. 0'da mono.") };

    filterPlus.title = T ("FİLTRE TİPİ");
    filterPlus.page = 1;
    {
        auto& ft = addSegment ("filtertype", { "24 dB", "18 dB", "12 dB", "SEM", "SEM BP" },
                               "Filtre tipi: Ladder 24 dB kalın ve klasik; 18 ve 12 dB daha açık ve parlak; SEM 12 dB yumuşak ve LP-notch-HP arasında kayar; SEM BP bant geçiren, ince ve nazal.");
        ft.setFontSize (10.0f);
        filterPlus.extras = { { &ft, 250, 26, T ("TİP") } };
    }
    filterPlus.extraWidth = 260;
    auto& prehpf = addKnob ("prehpf", T ("ÖN HPF"), " Hz", "Filtreden önceki high-pass: alt frekansları keserek pad ve akorları temizler, mixte yer açar. 20 Hz'de kapalıdır.");
    prehpf.slider.setNumDecimalPlacesToDisplay (0);
    filterPlus.knobs = { &addKnob ("filtermorph", "MORPH", " %", "SEM filtresinde tipi kaydırır: 0 alçak geçiren, %50 notch (oyuk), %100 yüksek geçiren."),
                         &prehpf };

    // ================================================================ page 2 (DALGA & FM)
    wtGroup.title = T ("DALGA TABLOSU");
    wtGroup.page = 2;
    wtView.setTooltip (T ("Dalga tablosu: bir osilatörde WT dalgası seçince tablonun kareleri burada görünür. Parlayan çizgi "
                          "şu anki konumdur; KONUM düğmesi ve mod matrisi (Dalga tablosu konumu hedefi) onu tarar."));
    addChildComponent (wtView);
    wtGroup.extras = { { &wtView, 470, 150, {} } };
    wtGroup.extraWidth = 480;
    wtGroup.knobs = { &addKnob ("wtpos", "KONUM", " %", "Dalga tablosu konumu: bütün WT dalgalarında tablonun hangi karesinin çalacağı. "
                                                       "Analog'da sinüsten testereye, Vokal'de a'dan u'ya, Org'da yumuşaktan tam registere geçer. "
                                                       "LFO ya da zarfla oynatınca ses canlanır.") };

    noiseRing.title = T ("GÜRÜLTÜ & RING");
    noiseRing.page = 2;
    noiseRing.knobs = { &addKnob ("noisetone", T ("GÜRÜLTÜ TONU"), " %", "Gürültü katmanının rengi: eksi yönde koyulaşır (rüzgâr, uğultu), artı yönde incelir (nefes, tıslama, riser). "
                                                                          "Mod matrisindeki Gürültü tonu hedefiyle süpürünce riser ve rüzgâr efektleri yapılır.", true),
                        &addKnob ("ring", "RING 1x2", " %", "Ring modülasyon: osilatör 2, osilatör 1 ile çarpılır. Metalik, çan gibi, akortsuz tınılar; "
                                                            "robot sesleri ve bilim kurgu efektleri için. Osilatör 1 kapalıyken de çalışır.") };

    syncFm.title = T ("FM 1>2  ·  SYNC");
    syncFm.page = 2;
    {
        auto& ratio = addCombo ("fmratio", { T ("OSC 1"), "1:0.5", "1:1", "1:1.5", "1:2", "1:3", "1:3.5", "1:4", "1:5", "1:7", "1:9", "1:14",
                                             "1:1.41", "1:2.76", "1:5.4", "1:11" },
                                "FM oranı. OSC 1: osilatör 1 (kendi dalga ve akordu) osilatör 2'yi modüle eder. Oranlar: osilatör 2'nin frekansının o katında "
                                "gizli bir sinüs modülatör çalar; osilatör 1 serbest kalır. Tam sayılar (1:1, 1:2) armonik, elektrik piyano ve bas; "
                                "1:3.5, 1:2.76, 1:1.41 akortsuz, zil ve metal; 1:14 elektrik piyanonun 'tine' vuruşu.");
        syncFm.extras = { { &addToggle ("sync", "SYNC 2>1", "Osilatör 2'yi osilatör 1'e kilitler (hard sync). Osc 2'nin akordunu oynattıkça çığlık atan, metalik bir lead sesi çıkar."), 150, 26, {} },
                          { &ratio, 150, 26, T ("ORAN") },
                          { &addSegment ("fmmode", { T ("LİNEER"), T ("ÜSTEL") }, "FM tipi (OSC 1 oranında): LİNEER sıfırdan geçen FM (zil ve elektrik piyano tınıları), ÜSTEL analog tarzı, daha sert ve kaba."), 150, 26, T ("FM TİPİ") } };
    }
    syncFm.extraWidth = 160;
    syncFm.knobs = { &addKnob ("fm", T ("MİKTAR"), " %", "FM 1>2 miktarı (oranlı modda modülasyon indeksi 0-6). Artırınca parlaklık, zil ve metal tınısı artar."),
                     &addKnob ("fmfb", T ("GERİ BESLEME"), " %", "Oranlı modda modülatörün kendini modüle etmesi: sinüsten testereye doğru kirlenir. Hırlayan bas ve sert lead'ler için."),
                     &addKnob ("fmenv", "ZARF", " %", "FM zarfı: her notanın başında FM miktarına eklenen, sonra sönen kısım. Elektrik piyano ve zilin parlak vuruşu buradan gelir."),
                     &addKnob ("fmdecay", T ("ZARF SÜRESİ"), " s", "FM zarfının sönme süresi. Kısa: vuruşlu, perküsif; uzun: zamanla yumuşayan zil."),
                     &addKnob ("fmvel", T ("HIZ > FM"), " %", "Velocity'nin iki FM çiftine etkisi: sert basınca daha parlak, yumuşak basınca daha yuvarlak (gerçek elektrik piyano gibi).") };

    fmB.title = T ("FM 3>4");
    fmB.page = 2;
    fmB.extras = { { &addCombo ("fm2ratio", { T ("OSC 3"), "1:0.5", "1:1", "1:1.5", "1:2", "1:3", "1:3.5", "1:4", "1:5", "1:7", "1:9", "1:14",
                                               "1:1.41", "1:2.76", "1:5.4", "1:11" },
                                "FM 3>4 oranı. OSC 3: osilatör 3 osilatör 4'ü modüle eder. Oranlar: osilatör 4'ün frekansının o katında gizli bir sinüs modülatör çalar."),
                     150, 26, T ("ORAN") } };
    fmB.extraWidth = 160;
    fmB.knobs = { &addKnob ("fm2", T ("MİKTAR"), " %", "FM 3>4 miktarı: ikinci FM çifti. Elektrik piyanoda 'tine' vuruşu ya da zilde ikinci bir parıltı katmanı için."),
                  &addKnob ("fm2env", "ZARF", " %", "FM 3>4 zarfı: notanın başında eklenen, sonra sönen FM miktarı."),
                  &addKnob ("fm2decay", T ("ZARF SÜRESİ"), " s", "FM 3>4 zarfının sönme süresi.") };

    lfo2.title = T ("LFO 2  ·  HER NOTADA AYRI");
    lfo2.page = 1;
    auto& lfo2Div = addCombo ("lfo2div", { "1/1", "1/2", "1/4", "1/4T", "1/8", "1/8T", "1/16", "1/16T", "1/32" },
                              "Tempo kilidi açıkken LFO 2'nin bir turunun uzunluğu.");
    lfo2DivBox = &lfo2Div;
    lfo2.extras = { { &addSegment ("lfo2wave", { "TRI", "KARE", "TES", "RMP", "S&H", "RND", "SIN" },
                                   "LFO 2 dalgası. LFO 2 her nota için ayrı çalışır ve her yeni notada baştan başlar; mod matrisinden istediğin ayara bağla."),
                      230, 26, T ("DALGA") },
                    { &addToggle ("lfo2sync", T ("TEMPO"), "LFO 2'yi şarkının temposuna kilitler."), 108, 26, {} },
                    { &lfo2Div, 108, 24, {} } };
    lfo2.extraWidth = 236;
    lfo2.knobs = { &addKnob ("lfo2rate", T ("HIZ"), " Hz", "LFO 2 hızı.") };

    lfo1Plus.title = T ("LFO 1 EK");
    lfo1Plus.page = 1;
    lfo1Plus.extras = { { &addToggle ("lforetrig", T ("BAŞTAN"), "LFO 1 ilk tuşla (MONO ve UNISON modunda her yeni notada) baştan başlar; her nota aynı salınımla açılır."), 120, 26, {} } };
    lfo1Plus.extraWidth = 130;
    lfo1Plus.knobs = { &addKnob ("lfodelay", T ("GECİKME"), " s", "LFO 1'in nota başladıktan sonra yavaşça devreye girmesi: uzun notalarda gecikmeli vibrato (brass ve lead için).") };

    modEnv.title = T ("MOD ZARFI");
    modEnv.page = 1;
    modEnv.knobs = { &addKnob ("ma", "A", " s", "Mod zarfı atağı. Mod zarfı yalnız mod matrisine gider: perde vuruşu, FM açılışı, yükselen efektler için."),
                     &addKnob ("md", "D", " s", "Mod zarfı düşüşü."),
                     &addKnob ("ms", "S", "", "Mod zarfı sustain seviyesi."),
                     &addKnob ("mr", "R", " s", "Mod zarfı bırakma süresi.") };

    macros.title = "MAKROLAR";
    macros.page = 1;
    for (int i = 1; i <= 4; ++i)
        macros.knobs.push_back (&addKnob ("macro" + juce::String (i), "MAKRO " + juce::String (i), " %",
                                          "Makro: mod matrisinde kaynak olarak kullanılır. Tek düğmeyle birden çok ayarı birlikte çevir; otomasyona uygundur."));

    engineGroup.title = T ("MOTOR");
    engineGroup.page = 1;
    engineGroup.extras = { { &addSegment ("quality", { "NORMAL", "HQ" },
                                          "Kalite: HQ iç örnekleme hızını ikiye katlar; yüksek notalar, sync ve FM daha da temiz olur. İki kat işlemci harcar; değiştirince çalan notalar kısa bir an susar."),
                             120, 26, T ("KALİTE") } };
    engineGroup.extraWidth = 130;
    engineGroup.knobs = { &addKnob ("polyphony", T ("POLİFONİ"), "", "Aynı anda çalabilen nota sayısı. Fazlası gelince en eski nota 5 ms içinde yumuşakça susturulur."),
                          &addKnob ("chorushiss", "HISS", " %", "Vintage chorus modlarında bant cızırtısı. Lo-fi ve eski kayıt hissi verir.") };

    // ---- mod matrix
    for (int i = 0; i < vsynth::kNumModSlots; ++i)
    {
        auto& row = modSlots[(size_t) i];
        const juce::String n (i + 1);
        row.number.setText (n, juce::dontSendNotification);
        row.number.setJustificationType (juce::Justification::centred);
        row.number.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        row.number.setColour (juce::Label::textColourId, velvet::ui::accentA.withAlpha (0.85f));
        row.source.addItemList (modSourceLabels(), 1);
        row.dest.addItemList (modDestLabels(), 1);
        row.source.setTooltip (T ("Kaynak: modülasyonu yapan sinyal (LFO, zarf, velocity, mod tekeri, makro...)."));
        row.dest.setTooltip (T ("Hedef: kaynağın oynattığı ayar. Unison sırası kaynağı yalnız perde, pan ve pulse genişliğinde çalışır."));
        row.amount.setSliderStyle (juce::Slider::LinearHorizontal);
        row.amount.setTextBoxStyle (juce::Slider::TextBoxRight, false, 58, 20);
        row.amount.setTextValueSuffix (" %");
        row.amount.getProperties().set ("bipolar", true);
        row.amount.setTooltip (T ("Miktar: kaynağın hedefi ne kadar oynatacağı; eksi değer ters yönde oynatır. Perde hedeflerinde %100 = 24 yarım ses, filtrede 6 oktav."));
        for (juce::Component* c : { (juce::Component*) &row.number, (juce::Component*) &row.source, (juce::Component*) &row.dest, (juce::Component*) &row.amount })
            addChildComponent (c);
        row.srcAtt = std::make_unique<APVTS::ComboBoxAttachment> (p.apvts, "m" + n + "src", row.source);
        row.dstAtt = std::make_unique<APVTS::ComboBoxAttachment> (p.apvts, "m" + n + "dst", row.dest);
        row.amtAtt = std::make_unique<APVTS::SliderAttachment> (p.apvts, "m" + n + "amt", row.amount);
        row.amount.setDoubleClickReturnValue (true, 0.0);
    }

    // ================================================================ header
    modeControl.setFontSize (12.0f);
    modeControl.setTooltip (T ("Ses modu: POLY akor çalar; MONO tek nota (bas ve lead); UNISON 4 sesi tek notada üst üste koyar; "
                               "PARA 4 osilatörü basılan notalara dağıtıp tek filtreden geçirir."));
    addAndMakeVisible (modeControl);

    pageMain.setButtonText ("ANA");
    pageMod.setButtonText ("MOD & UNISON");
    pageWave.setButtonText ("DALGA & FM");
    pageMain.setTooltip (T ("Ana sayfa: osilatörler, filtre, zarflar, LFO, efektler ve arpej."));
    pageMod.setTooltip (T ("İkinci sayfa: süper unison, filtre tipleri, LFO 2, mod zarfı, mod matrisi ve makrolar."));
    pageWave.setTooltip (T ("Üçüncü sayfa: dalga tabloları, iki FM çifti (elektrik piyano, zil, FM bas), ring mod ve gürültü tonu."));
    for (auto* b : { &pageMain, &pageMod, &pageWave })
    {
        b->setClickingTogglesState (true);
        b->setRadioGroupId (4711);
        addAndMakeVisible (*b);
    }
    pageMain.onClick = [this] { if (pageMain.getToggleState()) showPage (0); };
    pageMod.onClick  = [this] { if (pageMod.getToggleState())  showPage (1); };
    pageWave.onClick = [this] { if (pageWave.getToggleState()) showPage (2); };

    for (auto* b : { &prevButton, &nextButton, &presetButton, &saveButton, &loadButton })
        addAndMakeVisible (*b);
    saveButton.setButtonText (T ("KAYDET"));
    loadButton.setButtonText (T ("AÇ"));
    presetButton.setTooltip (T ("Hazır sesler: isme tıklayınca tarayıcı açılır (arama, kategori, tür ve karakter etiketleri, favoriler). "
                                "Oklar tarayıcıdaki süzülmüş listede bir önceki / sonraki sese geçer."));
    saveButton.setTooltip (T ("Şu anki sesi kendi preset'in olarak kaydeder (Belgeler/Velvet Synth/Presets)."));
    loadButton.setTooltip (T ("Kaydettiğin bir preset dosyasını açar."));
    prevButton.onClick   = [this] { stepPreset (-1); };
    nextButton.onClick   = [this] { stepPreset (+1); };
    presetButton.onClick = [this] { showBrowser (! browser.isVisible()); };
    saveButton.onClick   = [this] { savePreset(); };
    loadButton.onClick   = [this] { loadPreset(); };

    scope.setTooltip (T ("Solda çıkan dalga, sağda filtrenin o anki eğrisi ve çalan ses sayısı."));
    leds.setTooltip (T ("Modülasyon ışıkları: LFO 1, LFO 2, filtre zarfı, ses zarfı ve mod zarfı."));
    addAndMakeVisible (scope);
    addAndMakeVisible (leds);
    addAndMakeVisible (keyboard);

    browser.onLoad = [this] (const PresetLibrary::Entry& e)
    {
        if (e.program >= 0) processorRef.setCurrentProgram (e.program);
        else processorRef.loadUserPreset (e.file);
    };
    browser.onClose = [this] { showBrowser (false); };
    addChildComponent (browser);

    timerCallback();
    startTimerHz (10);
    setSize (kWidth, kHeight);
    showPage (processorRef.editorPage);
}

SynthPanel::~SynthPanel()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

SynthPanel::Knob& SynthPanel::addKnob (const juce::String& id, const juce::String& name, const juce::String& suffix, const char* tip, bool bipolar)
{
    auto k = std::make_unique<Knob>();
    k->slider.setTextValueSuffix (suffix);
    k->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 18);
    if (bipolar) k->slider.getProperties().set ("bipolar", true);
    k->slider.setTooltip (T (tip));

    k->label.setText (name, juce::dontSendNotification);
    k->label.setJustificationType (juce::Justification::centred);
    k->label.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    k->label.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.55f));
    k->label.setInterceptsMouseClicks (false, false);

    addChildComponent (k->slider);
    addChildComponent (k->label);
    k->attachment = std::make_unique<APVTS::SliderAttachment> (processorRef.apvts, id, k->slider);

    if (auto* param = processorRef.apvts.getParameter (id))
        k->slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));

    knobs.push_back (std::move (k));
    return *knobs.back();
}

PillToggle& SynthPanel::addToggle (const juce::String& id, const juce::String& text, const char* tip)
{
    auto t = std::make_unique<PillToggle> (text);
    t->setTooltip (T (tip));
    addChildComponent (*t);
    toggleAttachments.push_back (std::make_unique<APVTS::ButtonAttachment> (processorRef.apvts, id, *t));
    toggles.push_back (std::move (t));
    return *toggles.back();
}

velvet::ui::SegmentedControl& SynthPanel::addSegment (const juce::String& id, const juce::StringArray& items, const char* tip)
{
    auto s = std::make_unique<velvet::ui::SegmentedControl> (*processorRef.apvts.getParameter (id), items);
    s->setFontSize (10.5f);
    s->setTooltip (T (tip));
    addChildComponent (*s);
    segments.push_back (std::move (s));
    return *segments.back();
}

juce::ComboBox& SynthPanel::addCombo (const juce::String& id, const juce::StringArray& items, const char* tip)
{
    auto c = std::make_unique<juce::ComboBox>();
    c->addItemList (items, 1);
    c->setJustificationType (juce::Justification::centred);
    c->setTooltip (T (tip));
    addChildComponent (*c);
    comboAttachments.push_back (std::make_unique<APVTS::ComboBoxAttachment> (processorRef.apvts, id, *c));
    combos.push_back (std::move (c));
    return *combos.back();
}

std::vector<SynthPanel::Group*> SynthPanel::allGroups()
{
    return { &mixer, &filter, &fenv, &aenv, &lfo, &play, &character, &fx, &space, &arpGroup, &output,
             &unison, &filterPlus, &lfo2, &lfo1Plus, &modEnv, &macros, &engineGroup,
             &wtGroup, &noiseRing, &syncFm, &fmB };
}

//==============================================================================
void SynthPanel::showPage (int newPage)
{
    page = juce::jlimit (0, 2, newPage);
    processorRef.editorPage = page;
    (page == 0 ? pageMain : (page == 1 ? pageMod : pageWave)).setToggleState (true, juce::dontSendNotification);

    // components shared by several groups (e.g. the unison detune knob is only on one) are handled per group
    for (auto* g : allGroups())
    {
        const bool vis = g->page == page;
        for (auto* k : g->knobs) { k->slider.setVisible (vis); k->label.setVisible (vis); }
        for (auto& e : g->extras) e.comp->setVisible (vis);
    }
    for (int o = 0; o < 4; ++o)
    {
        auto& row = oscRows[(size_t) o];
        row.wave->setVisible (page == 0);
        row.range->setVisible (page == 0);
        row.tune->slider.setVisible (page == 0);
        row.level->slider.setVisible (page == 0);
        row.tune->label.setVisible (page == 0 && o == 0);
        row.level->label.setVisible (page == 0 && o == 0);
    }
    for (auto& row : modSlots)
        for (juce::Component* c : { (juce::Component*) &row.number, (juce::Component*) &row.source, (juce::Component*) &row.dest, (juce::Component*) &row.amount })
            c->setVisible (page == 1);
    resized();
    repaint();
}

void SynthPanel::showBrowser (bool show)
{
    if (show == browser.isVisible()) return;
    if (show) { browser.setVisible (true); browser.toFront (true); browser.open(); }
    else browser.setVisible (false);
    repaint();
}

void SynthPanel::timerCallback()
{
    const float wtPos = processorRef.getParam ("wtpos") / 100.0f;
    for (auto& row : oscRows) row.wave->setTablePosition (wtPos);
    const auto name = processorRef.getPresetName();
    if (name != shownPresetName)
    {
        shownPresetName = name;
        presetButton.setButtonText (name.isEmpty() ? "Init" : name);
    }
    // tempo division boxes are only active with tempo sync
    if (lfoDivBox != nullptr)  lfoDivBox->setEnabled (processorRef.getParam ("lfosync") > 0.5f);
    if (lfo2DivBox != nullptr) lfo2DivBox->setEnabled (processorRef.getParam ("lfo2sync") > 0.5f);
    const int ft = juce::roundToInt (processorRef.getParam ("filtertype"));
    if (ft != shownFilterType)
    {
        shownFilterType = ft;
        static const char* names[5] = { "FİLTRE  ·  LADDER 24 dB", "FİLTRE  ·  LADDER 18 dB", "FİLTRE  ·  LADDER 12 dB",
                                         "FİLTRE  ·  SEM 12 dB", "FİLTRE  ·  SEM BAND" };
        filter.title = T (names[juce::jlimit (0, 4, ft)]);
        if (filterPlus.knobs.size() > 0) filterPlus.knobs[0]->slider.setEnabled (ft == 3);
        repaint();
    }
}

// previous / next: through the browser's current (filtered) list, user presets included
void SynthPanel::stepPreset (int delta)
{
    browser.step (delta);
}

void SynthPanel::savePreset()
{
    const auto folder = VelvetSynthAudioProcessor::userPresetFolder();
    folder.createDirectory();
    chooser = std::make_unique<juce::FileChooser> (T ("Preseti kaydet"), folder.getChildFile (processorRef.getPresetName() + ".vsynth"), "*.vsynth");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this] (const juce::FileChooser& fc)
                          {
                              auto f = fc.getResult();
                              if (f == juce::File()) return;
                              f = f.withFileExtension ("vsynth");
                              processorRef.saveUserPreset (f, f.getFileNameWithoutExtension());
                              library.rebuild();
                          });
}

void SynthPanel::loadPreset()
{
    const auto folder = VelvetSynthAudioProcessor::userPresetFolder();
    chooser = std::make_unique<juce::FileChooser> (T ("Preset aç"), folder, "*.vsynth");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
                          {
                              const auto f = fc.getResult();
                              if (f.existsAsFile()) processorRef.loadUserPreset (f);
                          });
}

//==============================================================================
void SynthPanel::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();

    velvet::design::paintBackdrop (g, b, lnf.palette());

    const float wm = velvet::design::paintWordmark (g, juce::Rectangle<float> (24.0f, 10.0f, 260.0f, 44.0f), "PolySynth", lnf.palette());

    g.setFont (juce::FontOptions (11.5f));
    g.setColour (juce::Colours::white.withAlpha (0.38f));
    {
        const int x = 24 + juce::roundToInt (wm) + 14;
        const int w = pageMain.getX() - 10 - x;
        if (w > 60) g.drawFittedText (T ("4 osilatör · dalga tablosu · FM"), juce::Rectangle<int> (x, 10, w, 44), juce::Justification::centredLeft, 2);
    }

    auto drawPanel = [&g, this] (juce::Rectangle<int> r, const juce::String& t)
    {
        const auto rf = r.toFloat();
        velvet::design::paintPanel (g, rf, lnf.palette(), 12.0f);
        g.setColour (velvet::ui::accentA);
        g.fillRoundedRectangle (juce::Rectangle<float> (rf.getX() + 13.0f, rf.getY() + 11.0f, 3.0f, 10.0f), 1.5f);
        velvet::design::paintCaption (g, t, rf.withHeight (22.0f).translated (21.0f, 4.0f), juce::Justification::centredLeft,
                                      velvet::ui::accentA.interpolatedWith (juce::Colours::white, 0.35f).withAlpha (0.85f));
    };

    if (page == 0)
    {
        drawPanel (oscBounds, T ("OSİLATÖRLER"));
        for (int o = 0; o < 4; ++o)
        {
            const auto wb = oscRows[(size_t) o].wave->getBounds();
            g.setColour (velvet::ui::accentA.withAlpha (0.8f));
            g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
            g.drawText (juce::String (o + 1), juce::Rectangle<int> (oscBounds.getX() + 8, wb.getY(), 22, wb.getHeight()), juce::Justification::centred);
        }
    }
    else if (page == 1)
    {
        drawPanel (matrixBounds, T ("MOD MATRİSİ  ·  KAYNAK  >  HEDEF  ·  MİKTAR"));
    }
    else
    {
        drawPanel (tipsBounds, T ("TARİFLER"));
        static const char* tips =
            "Elektrik piyano (tine): Osc 2 ve Osc 4 sinüs. FM 1>2 oranı 1:1, miktar %8, zarf %30, süre 1.2 s. "
            "FM 3>4 oranı 1:14, zarf %20, süre 0.25 s. Hız > FM %70.\n"
            "Zil: Osc 2 sinüs, oran 1:3.5 ya da 1:2.76, zarf %40, süre 2 s; ses zarfında S 0, uzun D.\n"
            "FM bas: Osc 2 sinüs, oran 1:1, miktar %20, geri besleme %40; Osc 1 alt oktav sub.\n"
            "Hareketli pad: Osc 1 WT Analog ya da Vokal; mod matrisinde LFO 2 > Dalga tablosu konumu.\n"
            "Riser: gürültü %60, mod zarfı (A 6 s) > Gürültü tonu ve Filtre kesimi.";
        g.setFont (juce::FontOptions (12.5f));
        g.setColour (juce::Colours::white.withAlpha (0.62f));
        g.drawFittedText (T (tips), tipsBounds.reduced (18, 10).withTrimmedTop (26), juce::Justification::topLeft, 14, 1.0f);
    }

    for (auto* grp : allGroups())
    {
        if (grp->page != page) continue;
        drawPanel (grp->bounds, grp->title);
        g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        for (const auto& e : grp->extras)
            if (e.caption.isNotEmpty())
                g.drawText (e.caption, e.comp->getBounds().translated (2, -14).withHeight (12), juce::Justification::centredLeft);
    }
}

void SynthPanel::layoutGroup (Group& grp)
{
    auto inner = grp.bounds.reduced (8, 6).withTrimmedTop (22);

    if (grp.extraWidth > 0)
    {
        auto col = inner.removeFromLeft (grp.extraWidth).reduced (4, 0);
        int total = 0;
        for (const auto& e : grp.extras) total += e.height + (e.caption.isNotEmpty() ? 14 : 0);
        const int gap = grp.extras.size() > 1 ? juce::jmax (4, (col.getHeight() - total) / (int) (grp.extras.size() + 1)) : 0;
        int y = col.getY() + (grp.extras.size() > 1 ? gap : (col.getHeight() - total) / 2);
        for (auto& e : grp.extras)
        {
            if (e.caption.isNotEmpty()) y += 14;
            const int w = juce::jmin (e.width, col.getWidth());
            e.comp->setBounds (col.getX() + (col.getWidth() - w) / 2, y, w, e.height);
            y += e.height + gap;
        }
    }

    if (grp.knobs.empty()) return;
    // knobs keep a sensible size in wide groups (and the row stays centred)
    const int kw = juce::jmin (130, inner.getWidth() / (int) grp.knobs.size());
    inner.removeFromLeft ((inner.getWidth() - kw * (int) grp.knobs.size()) / 2);
    for (auto* k : grp.knobs)
    {
        auto cell = inner.removeFromLeft (kw);
        k->label.setBounds (cell.removeFromTop (15));
        k->slider.setBounds (cell.reduced (2, 0));
    }
}

void SynthPanel::layoutRow (juce::Rectangle<int> row, std::vector<Group*> gs)
{
    int totalUnits = 0;
    for (auto* gp : gs) totalUnits += (int) gp->knobs.size() * kKnobUnit + gp->extraWidth + 16;
    const int gap = 10;
    const float scale = (float) (row.getWidth() - gap * ((int) gs.size() - 1)) / (float) totalUnits;
    for (size_t i = 0; i < gs.size(); ++i)
    {
        const int units = (int) gs[i]->knobs.size() * kKnobUnit + gs[i]->extraWidth + 16;
        const int w = (i == gs.size() - 1) ? row.getWidth() : juce::roundToInt ((float) units * scale);
        gs[i]->bounds = row.removeFromLeft (w);
        row.removeFromLeft (gap);
        layoutGroup (*gs[i]);
    }
}

void SynthPanel::resized()
{
    auto area = getLocalBounds().reduced (16, 0);

    // ---- header: wordmark (painted) | page tabs | presets | voice mode
    auto header = area.removeFromTop (62);
    modeControl.setBounds (header.removeFromRight (300).withSizeKeepingCentre (300, 30));
    header.removeFromRight (16);
    auto pb = header.removeFromRight (440).withSizeKeepingCentre (440, 30);
    loadButton.setBounds (pb.removeFromRight (56));
    pb.removeFromRight (6);
    saveButton.setBounds (pb.removeFromRight (80));
    pb.removeFromRight (10);
    prevButton.setBounds (pb.removeFromLeft (32));
    nextButton.setBounds (pb.removeFromRight (32));
    presetButton.setBounds (pb.reduced (4, 0));
    header.removeFromRight (14);
    auto tabs = header.removeFromRight (330).withSizeKeepingCentre (330, 30);
    pageMain.setBounds (tabs.removeFromLeft (70));
    tabs.removeFromLeft (6);
    pageMod.setBounds (tabs.removeFromLeft (124));
    tabs.removeFromLeft (6);
    pageWave.setBounds (tabs);

    // ---- bottom: scope + keyboard
    auto bottom = area.removeFromBottom (124).withTrimmedBottom (12);
    scope.setBounds (bottom.removeFromLeft (400));
    bottom.removeFromLeft (8);
    leds.setBounds (bottom.removeFromLeft (170).withSizeKeepingCentre (170, 40));
    bottom.removeFromLeft (6);
    keyboard.setBounds (bottom);
    keyboard.setKeyWidth ((float) keyboard.getWidth() / 43.0f);
    area.removeFromBottom (10);

    // the preset browser covers the pages (the keyboard stays free to audition)
    browser.setBounds (area.expanded (4, 4).withTrimmedTop (4));

    if (page == 2)
    {
        const int rowH = (area.getHeight() - 20) / 3;
        auto row1 = area.removeFromTop (rowH + 20);
        area.removeFromTop (10);
        auto row2 = area.removeFromTop (rowH - 10);
        area.removeFromTop (10);
        auto row3 = area;
        layoutRow (row1, { &wtGroup, &noiseRing });
        layoutRow (row2, { &syncFm });
        fmB.bounds = row3.removeFromLeft (juce::roundToInt ((float) row3.getWidth() * 0.46f));
        layoutGroup (fmB);
        row3.removeFromLeft (10);
        tipsBounds = row3;
        return;
    }

    if (page == 1)
    {
        auto row1 = area.removeFromTop (196);
        area.removeFromTop (10);
        auto row2 = area.removeFromTop (186);
        area.removeFromTop (10);
        auto row3 = area;
        layoutRow (row1, { &unison, &filterPlus });
        layoutRow (row2, { &lfo2, &lfo1Plus, &modEnv });

        matrixBounds = row3.removeFromLeft (juce::roundToInt ((float) row3.getWidth() * 0.62f));
        row3.removeFromLeft (10);
        auto right = row3;
        macros.bounds = right.removeFromTop ((right.getHeight() - 10) / 2);
        right.removeFromTop (10);
        engineGroup.bounds = right;
        layoutGroup (macros);
        layoutGroup (engineGroup);

        auto inner = matrixBounds.reduced (12, 6).withTrimmedTop (24);
        const int rowH = inner.getHeight() / vsynth::kNumModSlots;
        for (auto& r : modSlots)
        {
            auto line = inner.removeFromTop (rowH).reduced (0, 2);
            r.number.setBounds (line.removeFromLeft (24));
            line.removeFromLeft (4);
            r.source.setBounds (line.removeFromLeft (200));
            line.removeFromLeft (8);
            r.dest.setBounds (line.removeFromLeft (220));
            line.removeFromLeft (12);
            r.amount.setBounds (line);
        }
        return;
    }

    // ---- row A: oscillators | mixer | filter
    auto rowA = area.removeFromTop (262);
    area.removeFromTop (10);
    oscBounds = rowA.removeFromLeft (650);
    rowA.removeFromLeft (10);
    {
        auto inner = oscBounds.reduced (10, 4).withTrimmedTop (22);
        inner.removeFromLeft (26);
        auto captions = inner.removeFromTop (14);
        const int rowH = inner.getHeight() / 4;
        for (int o = 0; o < 4; ++o)
        {
            auto r = inner.removeFromTop (rowH);
            auto& row = oscRows[(size_t) o];
            row.wave->setBounds (r.removeFromLeft (186).withSizeKeepingCentre (186, 34));
            r.removeFromLeft (10);
            row.range->setBounds (r.removeFromLeft (180).withSizeKeepingCentre (180, 28));
            r.removeFromLeft (10);
            const int kw = r.getWidth() / 2;
            for (auto* k : { row.tune, row.level })
            {
                auto cell = r.removeFromLeft (kw);
                k->slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 58, 16);
                k->slider.setBounds (cell.reduced (0, 1));
                if (o == 0)
                    k->label.setBounds (juce::Rectangle<int> (cell.getX(), captions.getY(), cell.getWidth(), 14));
                k->label.setJustificationType (juce::Justification::centredLeft);
            }
        }
    }
    mixer.bounds = rowA.removeFromLeft (290);
    layoutGroup (mixer);
    rowA.removeFromLeft (10);
    filter.bounds = rowA;
    {
        // big cutoff on the left, the other four in a 2x2 grid
        auto inner = filter.bounds.reduced (8, 6).withTrimmedTop (22);
        auto big = inner.removeFromLeft (inner.getWidth() * 2 / 5);
        filter.knobs[0]->label.setBounds (big.removeFromTop (16));
        filter.knobs[0]->slider.setBounds (big.reduced (4));
        filter.knobs[0]->label.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        const int cw = inner.getWidth() / 2, ch = inner.getHeight() / 2;
        for (int i = 1; i < 5; ++i)
        {
            auto cell = juce::Rectangle<int> (inner.getX() + ((i - 1) % 2) * cw, inner.getY() + ((i - 1) / 2) * ch, cw, ch);
            filter.knobs[(size_t) i]->label.setBounds (cell.removeFromTop (15));
            filter.knobs[(size_t) i]->slider.setBounds (cell.reduced (2, 0));
        }
    }

    // ---- three rows of knob groups
    const int rowH = (area.getHeight() - 20) / 3;
    auto rowB = area.removeFromTop (rowH);
    area.removeFromTop (10);
    auto rowC = area.removeFromTop (rowH);
    area.removeFromTop (10);
    auto rowD = area;
    layoutRow (rowB, { &fenv, &aenv, &lfo });
    layoutRow (rowC, { &fx, &space });
    layoutRow (rowD, { &play, &character, &arpGroup, &output });
}

//==============================================================================
VelvetSynthAudioProcessorEditor::VelvetSynthAudioProcessorEditor (VelvetSynthAudioProcessor& p)
    : AudioProcessorEditor (&p), processorRef (p), panel (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (panel);

    // default size: fit comfortably on the screen the host is on
    float scale = p.editorScale;
    if (scale <= 0.0f)
    {
        scale = 1.0f;
        if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        {
            const auto area = d->userArea;
            scale = juce::jmin (1.0f, (float) (area.getHeight() - 120) / (float) SynthPanel::kHeight,
                                      (float) (area.getWidth() - 80) / (float) SynthPanel::kWidth);
        }
        scale = juce::jlimit (0.6f, 1.0f, scale);
    }

    setResizable (true, true);
    setResizeLimits (juce::roundToInt (SynthPanel::kWidth * 0.55f), juce::roundToInt (SynthPanel::kHeight * 0.55f),
                     juce::roundToInt (SynthPanel::kWidth * 2.0f),  juce::roundToInt (SynthPanel::kHeight * 2.0f));
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) SynthPanel::kWidth / (double) SynthPanel::kHeight);
    setSize (juce::roundToInt (SynthPanel::kWidth * scale), juce::roundToInt (SynthPanel::kHeight * scale));
}

VelvetSynthAudioProcessorEditor::~VelvetSynthAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void VelvetSynthAudioProcessorEditor::resized()
{
    const float scale = (float) getWidth() / (float) SynthPanel::kWidth;
    panel.setBounds (0, 0, SynthPanel::kWidth, SynthPanel::kHeight);
    panel.setTransform (juce::AffineTransform::scale (scale));
    processorRef.editorScale = scale;
}
