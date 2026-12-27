# Velvet VocalChain (vox) 1.4.0

Otomatik vokal zinciri: vokalini birkaç saniye dinler, pitch düzeltmeden reverb'e kadar bütün zinciri sesine göre kurar; her modülü sonra elle de ayarlayabilirsin.
Eski adı: Velvet Vox (eski projeler aynı eklentiyi ve aynı ayarları açar).

## Sinyal akışı
Giriş -> TUNE -> GATE -> CLEAN EQ -> DE-ESSER -> COMPRESSOR (+ Leveler) -> SATURATION -> TONE EQ -> DOUBLER -> REVERB / DELAY (send) -> LIMIT -> Çıkış

## Nasıl başlanır
1. Üstten **STYLE** seç (Pop, Rap, Rock, R&B, Akustik, Podcast), istersen **TON** menüsünden o stilin bir tonunu seç.
2. **LEARN**'e bas ve vokali çal: 8 saniye şarkı duyunca kendisi durur (erken bitirmek için tekrar bas, en az 2 sn).
3. Zincir sesine göre kurulur; çıkış seviyesi girişle eşitlenir, böylece aç/kapa karşılaştırması adil olur.
4. **INTENSITY** ile hepsinin ne kadar çalışacağını ayarla.
5. Bir modülün kartına tıkla: altta o modülün düğmeleri açılır. Karttaki nokta modülü açar/kapatır (tık yapmaz).

## Kontroller

### Genel
| Kontrol | Aralık / varsayılan | Ne yapar | Artırınca / değiştirince ses |
|---|---|---|---|
| STYLE | Pop, Rap, Rock, R&B, Akustik, Podcast | Zincirin hedef sesini seçer | Ton dengesi, kompresör tipi, saturasyon, reverb/delay değişir |
| TON | stil ayarı + stile göre 6-12 ton | Stilin içinde daha belirli bir karakter | Parlaklık, sıkıştırma, doubler, tune, yankı ona göre kurulur |
| INTENSITY | %0-150, %100 | Bütün zincirin ne kadar çalışacağı | Az: çok hafif dokunuş. Çok: daha sıkı, daha parlak, daha çok efekt |
| LEARN | düğme | Sesini dinleyip zinciri kurar | Gürültü, ses rengi, sibilans frekansı, seviye ölçülür |
| INPUT | -24/+24 dB | Zincire giren seviye | LEARN ayarlar; yükseltmek kompresörü ve saturasyonu daha çok çalıştırır |
| OUTPUT | -24/+12 dB | Çıkış seviyesi | LEARN girişle eşitler |
| LIMIT | açık | -1 dBFS look-ahead limiter (1,5 ms gecikme) | Tepeleri temiz tutar; kapalıyken çıkış 0 dBFS'i aşabilir |

### TUNE (perde düzeltme)
| Kontrol | Aralık / varsayılan | Ne yapar | Artırınca / değiştirince ses |
|---|---|---|---|
| Ton / Gam | Oto, C-B / 13 gam (Hicaz, Kürdi dahil) | Hangi notalara düzeltileceği | Oto: söylediğin notalardan tonu bulur |
| SPEED | 0-400 ms, 20 ms | Notaya ne kadar hızlı çekileceği | 0 ms: sert robot sesi. 10-50 ms: doğal. 100 ms+: çok hafif |
| HUMANIZE | %0-100, %20 | Uzun notalarda düzeltmeyi yavaşlatır | Artınca uzun notalar daha doğal, kısa notalar yine düzelir |
| FLEX | %0-100, %0 | Sadece doğru notaya zaten yakın kısımları düzeltir | Artınca kaymalar, süslemeler, bilerek kayan notalar serbest kalır |
| VIBRATO | -100/+100, doğal | Şarkıcının kendi vibratosu | Eksi: vibrato azalır (-100 düz). Artı: vibrato geri gelir / derinleşir (sert tune'da bile) |
| AMOUNT | %0-100, %100 | Düzeltmenin ne kadarı uygulansın | %50: notaya yarı yolda bırakır |
Açılınca yaklaşık 39 ms gecikme bildirir; FL Studio otomatik telafi eder. Kayıt sırasında dinlerken bu gecikme duyulur; canlı kullanım için ayrı Velvet PitchFix'in Canlı modunu kullan.

### GATE
| Kontrol | Aralık / varsayılan | Ne yapar | Artırınca / değiştirince ses |
|---|---|---|---|
| THRESHOLD | -80/-20 dB | Bu seviyenin altı kısılır | Yükseltince nefes ve oda gürültüsü daha çok kısılır, çok yüksekte kelime sonları kesilir |
| RANGE | 0-30 dB | En fazla ne kadar kısılacağı | Az: doğal, aralarda hafif oda sesi kalır. Çok: aralar tamamen sessiz |

### CLEAN EQ
| Kontrol | Aralık | Ne yapar | Artırınca / değiştirince ses |
|---|---|---|---|
| LOW CUT | Off-300 Hz | Uğultu ve mikrofon gümlemesini keser | Vokalde genelde 70-120 Hz; çok yüksek = ince, cılız ses |
| MUD FREQ / MUD | 120-700 Hz, -12/+6 dB | Çamur bölgesi | Kesince ses temizlenir; fazlası sesi inceltir |
| NASAL FREQ / NASAL | 500 Hz-2.5 kHz | Burundan gelen ton | Kesince nazallık azalır |
| HARSH FREQ / HARSH | 1.5-7 kHz | Kulak tırmalayan bölge | Kesince yumuşar; fazlası sesi donuklaştırır |
| HARSH DYN | %0-100 | Sertlik kesiminin dinamikliği | %0 hep keser. %100 sadece o bölge sertleştiği anda keser (rezonans bastırıcı gibi), diğer anlarda ses açık kalır |

### DE-ESSER
| Kontrol | Aralık | Ne yapar | Artırınca / değiştirince ses |
|---|---|---|---|
| Tiz bant / Tüm ses | seçim | Neyi kısacağı | Tiz bant: sadece frekansın üstü (doğal). Tüm ses: s anında bütün ses biraz iner (peltekleşme riski azalır) |
| Normal / Dinle | seçim | Kontrol dinleme | Dinle: sadece kesilen sesi duyarsın (+6 dB). Ayarlarken aç, sonra Normal'e dön |
| FREQUENCY | 3-12 kHz | Sibilansın bulunduğu frekans | Erkek seste 4-7 kHz, kadın seste 6-9 kHz civarı. LEARN bulur |
| THRESHOLD | -30/+10 dB | Ne zaman devreye gireceği | Düşürünce daha çok s yakalanır; çok düşük = peltek ses |
| MAX CUT | 0-18 dB | En fazla kesim | Az: hafif yumuşatma. Çok: s'ler belirgin şekilde iner |
Reverb ve delay'e giden sinyal ayrıca biraz daha derin de-ess edilir (parlak reverb s'leri büyütmesin diye); kuru vokal bundan etkilenmez.

### COMPRESSOR
| Kontrol | Aralık | Ne yapar | Artırınca / değiştirince ses |
|---|---|---|---|
| Temiz / FET / Opto | seçim | Kompresör karakteri | Temiz: şeffaf. FET: çok hızlı tepe yakalama, sıkıştırdıkça hafif hırıltı (agresif, öne çıkan, rap/pop/rock). Opto: yumuşak, programa göre yavaşlayan release (pürüzsüz, R&B/akustik) |
| THRESHOLD | -50/0 dB | Bu seviyenin üstü sıkıştırılır | Düşürdükçe ses daha sabit ve yoğun |
| RATIO | 1-20:1 | Ne kadar sert | 2-3:1 doğal, 4-6:1 modern pop, 8:1+ çok sıkı |
| ATTACK | 0.1-100 ms | Ne kadar hızlı tuttuğu | Hızlı: tepeler gider ama ünsüzler yumuşar. Yavaş: vurgu ve ünsüzler kalır |
| RELEASE | 20-1000 ms | Ne kadar hızlı bıraktığı | Hızlı: canlı, yüksek. Yavaş: pürüzsüz, bazen "nefes almaz" |
| LEVELER | %0-100 | Arkada yavaş ikinci kompresör (fader sürer gibi) | Artınca cümleler arası seviye farkı azalır |
| MIX | %0-100, %100 | Paralel kompresyon | %100 tamamen sıkıştırılmış. %50-80: dinamik kalır ama dolgunlaşır (rock vokallerinde klasik) |

### SATURATION
| Kontrol | Aralık | Ne yapar | Artırınca / değiştirince ses |
|---|---|---|---|
| Tüp / Bant / Konsol | seçim | Harmonik karakteri | Tüp: sıcak, çift harmonik. Bant: yuvarlak tepeler, tizi biraz yumuşatır. Konsol: daha sıkı diz, tek harmonik, parlak ısırma |
| DRIVE | %0-100 | Renk miktarı | Az: sıcaklık ve öne çıkma. Çok: hırıltı / distortion. 4x oversampling ile işlenir (yüksek drive'da bile aliasing -80 dB altında) |

### TONE EQ
| Kontrol | Aralık | Ne yapar | Artırınca / değiştirince ses |
|---|---|---|---|
| BODY | -6/+6 dB (180 Hz shelf) | Gövde | Artınca dolgun, azalınca ince |
| PRESENCE FREQ / PRESENCE | 2-8 kHz, -6/+9 dB | Varlık, anlaşılırlık | Artınca öne çıkar; fazlası sertleşir |
| AIR | -6/+9 dB (11 kHz shelf) | Hava | Artınca açık ve pahalı duyulur; fazlası sibilansı artırır |

### DOUBLER (yeni)
| Kontrol | Aralık | Ne yapar | Artırınca / değiştirince ses |
|---|---|---|---|
| MIX | %0-100 | İki dublaj sesinin seviyesi | Artınca daha kalın, koro gibi (nakaratlarda) |
| WIDTH | %0-100 | Dublajların sağa sola açılması | Az: mono uyumlu, ortada. Çok: geniş stereo |
İki ses 12-28 ms arası yavaşça kayan gecikmelerle (çift kayıt / ADT tekniği) üretilir; birkaç cent perde farkı oluşur, 160 Hz altı ve 8.5 kHz üstü filtrelenir.

### REVERB / DELAY
| Kontrol | Aralık | Ne yapar | Artırınca / değiştirince ses |
|---|---|---|---|
| Plate / Room / Chamber / Hall | seçim | Yankı tipi | Plate: parlak, pop. Room: kısa, yakın. Chamber: sıcak. Hall: büyük, baladlar |
| SEND | %0-100 | Reverb'e giden ses | Artınca ses geriye ve büyük mekâna gider |
| DECAY | 0.3-6 s | Yankı uzunluğu | Uzun: büyük ve rüya gibi; hızlı şarkılarda bulanıklaştırır |
| PRE-DELAY | 0-150 ms | Yankı başlamadan önceki boşluk | Artınca vokal önde kalır (60-100 ms klasik) |
| Delay zamanı | 1/16-1/2 | FL temposuna kilitli | 1/4 ve 1/8. pop'ta klasik; 1/16 kısa slap |
| SEND (delay) | %0-100 | Delay'e giden ses | Artınca tekrarlar belirginleşir |
| FEEDBACK | %0-90 | Tekrar sayısı | Az: tek yankı. Çok: uzun tekrarlar |
Reverb ve delay vokal çalarken hafifçe kısılır (ducking), aralarda açılır: vokal net kalır.

## Türlere göre başlangıç ayarları
- **Trap / hip-hop:** STYLE Rap, TON "Hyper Robot Trap" (sert tune) ya da "Dark Auto Trap"; FET kompresör, Konsol saturasyon %30-40; reverb az, 1/8 delay hafif.
- **Rap (kuru, net):** "Aggressive Rap Lead" ya da "Clear Conscious Rap"; reverb kapalıya yakın, de-esser biraz derin.
- **Pop:** STYLE Pop, "Polished Pop Lead"; FET + Leveler %40, plate %25-30, 1/4 delay %15-20, AIR +2/+4 dB.
- **R&B:** "80s Synthwave R&B" ya da "Dreamy Neo-Soul"; Opto, Bant saturasyon, hall + delay, doubler %15-20.
- **Rock / metal:** STYLE Rock, "Heavy Metal Lead" ya da "Nu-Metal Power"; FET MIX %80 (paralel), Konsol saturasyon, doubler %25-30.
- **Akustik / balad:** STYLE Akustik, "Natural Folk" ya da "Powerful Ballad"; Opto, düşük INTENSITY (%70-90), hall.
- **Lo-fi:** STYLE Pop, "Lo-fi Bedroom": karanlık üst, Bant saturasyon belirgin, chamber.
- **Podcast / konuşma:** STYLE Podcast, "Broadcast Voice" ya da "Clear Interview"; reverb ve delay kapalı, gate biraz sıkı.
- **Türk pop / arabesk:** TUNE'da gamı Hicaz ya da Kürdi seç, SPEED 25-40 ms, HUMANIZE %40; Pop ya da R&B tonları.

## Hazır ayarlar (TON menüsü)
- **Pop:** Polished Pop Lead (parlak, cilalı), Warm Intimate Pop (sıcak, yakın), Airy Pop Diva (bol hava, hall), Smooth Modern Pop (yumuşak), Melodic Pop-Rap (orta hızda tune), Whisper Close-Up (kuru, fısıltı gibi yakın), Dance Pop Punch (vurucu dans pop), Retro Funk Pop (retro, kısa oda), Big Stage Pop (büyük, doubler), Light Bubblegum Pop (hafif, tatlı), Lo-fi Bedroom (karanlık, bant rengi).
- **Rap:** Moody Melodic Rap (hafif tune, kuru), Aggressive Rap Lead (sıkı, kuru), Dry Soul Rap (reverbsiz, sıcak), Dark Space Trap (sert tune, büyük yankı), Emo Melodic Trap (hızlı tune), Clear Conscious Rap (net), Dark Auto Trap (çok hızlı tune), Deep Dry Trap (kalın, kuru), Hyper Robot Trap (0 ms tune), Warm Boom Bap (sıcak), UK Drill Edge (sert, 1/16 delay).
- **Rock:** Nu-Metal Power, Epic Arena Rock, Indie Slapback, Funk Rock Punch, Raw Grunge, Hard Rock Scream, Heavy Metal Lead, 80s Hard Rock, Stadium Ambient Rock, Modern Anthem Rock, Alt Rock Melancholy.
- **R&B:** 80s Synthwave R&B, Bright Pop R&B, Glossy Dance R&B, Dreamy Neo-Soul, Intimate Alt R&B, Power Diva R&B, Smooth Classic R&B, Soft Soul Hall, Dark Slow R&B, Deep Baritone Soul, Trip-Hop Noir, Vintage Soul Tape.
- **Akustik:** Powerful Ballad, Deep Soul Folk, Natural Folk, Bright Acoustic Pop, Airy Indie Folk, Street Busker, Raspy Big Ballad, Laid-back Beach, Honest Singer-Songwriter, Jazz Lounge.
- **Podcast:** Broadcast Voice (yayın sesi), Warm Storyteller (anlatıcı), Clear Interview (röportaj).
Menüde "· tune" yazan tonlar perde düzeltmeyi kendi hızıyla açar; "Stil ayarı"na dönünce açtıkları tune kapanır.

## İpuçları ve sık hatalar
- Önce LEARN, sonra ince ayar: kayıt seviyen değişirse LEARN'e bir kez daha bas.
- De-esser'i ayarlarken **Dinle**'yi aç: kelimeler duyuluyorsa threshold çok düşük, sadece "sss" duymalısın.
- FET kompresörde ATTACK'i çok kısa tutup THRESHOLD'u çok düşürürsen ünsüzler kaybolur; önce THRESHOLD, sonra MIX ile paralel dene.
- Doubler'ı nakaratta aç, kıtada kapat (FL'de otomasyonla): nakarat kendiliğinden büyür.
- Reverb'i çok açınca vokal geriye düşer: SEND'i azaltmak yerine PRE-DELAY'i artırmayı dene.
- TUNE açıkken kayıt yaparken 39 ms gecikme duyulur: kayıtta Velvet PitchFix'i Canlı modda kullan, mix'te VocalChain'in TUNE'unu aç.
- 1.4 ile eski projeler aynı ayarlarla açılır; yeni modüller (FET/Opto, MIX, saturasyon tipi, HARSH DYN, doubler) kapalı/nötr gelir. Tek fark: eski sürümde saturasyon açıkken 10 kHz üstünde istenmeden 2-3 dB tiz kaybı oluyordu, düzeltildi; eski projeler o bölgede biraz daha açık duyulabilir.
