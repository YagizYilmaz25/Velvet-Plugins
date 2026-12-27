# Velvet PolySynth – Kurulum ve Kullanım

Velvet PolySynth, eski adıyla **Velvet Synth**'tir (2.1.0). Eski projelerin aynen açılır ve aynı sesi verir; eklenti dosyası da aynı kalır (`Velvet Synth.vst3`).

## Kurulum
En kolayı: **Velvet Hub**'ı aç ve **Velvet PolySynth**'un yanındaki **Kur**'a bas.
Ya da `Velvet Plugins Setup.exe` dosyasını çalıştır ve **Velvet PolySynth** kutusunun işaretli olduğundan emin ol.
- Windows: `C:\Program Files\Common Files\VST3\Velvet Synth.vst3`
- Mac: `/Library/Audio/Plug-Ins/VST3/Velvet Synth.vst3` ve `/Library/Audio/Plug-Ins/Components/Velvet Synth.component` (AU)

FL Studio'da: **Options > Manage plugins > Find installed plugins**, sonra Channel Rack'e **Velvet PolySynth** ekle (eski listede **Velvet Synth** olarak görünebilir; aynı eklentidir).

## Ses yapısı
Her nota: **4 osilatör (6 klasik dalga, sinüs, 8 dalga tablosu; + süper unison, sync, iki FM çifti, ring mod) + gürültü → mikser → ön HPF → filtre (ladder ya da SEM) → ses (VCA)**. Sonra drive pedalı, stereo chorus, yankı, reverb ve çıkış.
İçeride ses 176–192 kHz'de işlenir (4x oversampling, **HQ** ile iki katı), osilatörler ve dalga tabloları bant sınırlıdır: tiz notalarda, sync ve FM'de bile dijital çınlama (aliasing) olmaz.
Pencerenin üstündeki **ANA**, **MOD & UNISON** ve **DALGA & FM** sekmeleri sayfalar arasında geçer. Her düğmenin üstünde fareyi bekletince ne işe yaradığı yazar.

### ANA sayfa
| Bölüm | Ne yapar |
|---|---|
| **Osilatörler** | Her birinde 6 klasik dalga (üçgen, köpekbalığı, testere, kare, geniş ve dar pulse), sinüs ve **WT** kutusunda 8 dalga tablosu; oktav (LO, 32', 16', 8', 4', 2'), ±7 yarım ses akort ve seviye. Dalga değiştirmek tık yapmaz. |
| **Mikser** | Beyaz / pembe gürültü. **Sıcaklık**: mikseri sürerek filtreye sıcak, hafif bozuk bir ses gönderir. |
| **Filtre** | Kesim, rezonans, zarf (± yönlü), klavye takibi, **Hız > Filtre**. Filtre tipi MOD & UNISON sayfasında seçilir. |
| **Zarflar** | Filtre ve ses için ayrı ADSR, analog devre gibi RC eğrileri. |
| **LFO 1** | Üçgen, kare, testere, rampa, S&H, yumuşak rastgele, sinüs. 0.05–200 Hz ya da **Tempo** ile şarkıya kilitli. Perde, filtre, pulse ve ses. **Mod tekeri** derinliği açar. |
| **Efektler** | **Drive** pedalı (drive, ton, seviye). **Chorus**: I, II, I+II ve 80'lerin poly synth chorus'unun ölçülmüş değerleriyle **Vintage I / II / I+II**. |
| **Yankı & Reverb** | Tempoya kilitli bant yankısı (ping-pong) ve Plate / Oda / Salon / Chamber reverb. 0 % iken kapalıdır. |
| **Çalım** | Kaydırma (glide), **Legato**, bend aralığı, mod tekeri, **Baskı** (aftertouch). |
| **Karakter** | Analog kayma, unison açısı, stereo genişlik, çıkış HPF'i. |
| **Arpej** | Yukarı, aşağı, yukarı-aşağı, rastgele, çalınan sıra; 1–4 oktav, 1/4 … 1/32, uzunluk, **Kilit**. Şarkı çalarken tempo ve ölçüye kilitlenir. |
| **Çıkış** | İnce akort, transpoze, ses. Çıkışta yumuşak bir limiter var. |

### MOD & UNISON sayfası
| Bölüm | Ne yapar |
|---|---|
| **Süper unison** | Her notaya 1–8 ses: **Sesler**, **Açı** (kenarlara doğru açılan doğal akort), **Karışım** (orta ses / yan sesler), **Genişlik**. **Osilatör fazı**: Oto, Serbest, Rastgele, Sıfır. |
| **Filtre tipi** | Ladder **24 / 18 / 12 dB**, **SEM** (LP → notch → HP arası **Morph**) ve **SEM BP** (bant). **Ön HPF**: filtreden önce alt frekansı temizler. |
| **LFO 2** | Her notada ayrı çalışan ikinci LFO; nota basınca baştan başlar. Tempoya kilitlenebilir. |
| **LFO 1 ek** | **Gecikme**: vibrato notadan sonra yavaşça girer. **Baştan**: her notada LFO 1 başa döner. |
| **Mod zarfı** | Üçüncü ADSR, mod matrisinde kaynak olarak kullanılır. |
| **Mod matrisi** | 8 yuva: kaynak (LFO 1/2, zarflar, velocity, mod tekeri, aftertouch, klavye, rastgele, bend, unison konumu, makrolar, gürültü) → hedef (perde, tek tek osilatör perdesi ve seviyesi, pulse, kesim, rezonans, morph, ses, pan, LFO hızları, drive, gürültü, unison açısı, FM, yankı, reverb, dalga tablosu konumu, FM 3>4, ring mod, gürültü tonu, LFO 1/2 derinliği) → miktar (±). |
| **Makrolar** | 4 düğme; mod matrisinde kaynak olarak bağlanır, otomasyona açıktır. |
| **Motor** | **Kalite** Normal / HQ, **Polifoni** 1–16, vintage chorus **Hiss**. |

### DALGA & FM sayfası (2.1.0)
| Bölüm | Ne yapar |
|---|---|
| **Dalga tablosu** | Seçili tabloyu bütün kareleriyle çizer. **KONUM** tablonun içinde gezer (Analog: sinüs → testere → pulse, Vokal: a-e-i-o-u, Dijital, Org drawbar, Cam zil, PWM, Kamış: ney → zurna, 8-Bit). Mod matrisinde **Dalga tablosu konumu** hedefiyle hareket eder. |
| **Gürültü & Ring** | **Gürültü tonu**: eksi koyu, artı ince gürültü. **Ring 1x2**: osilatör 2'yi 1 ile çarpar (çan, robot, metal). |
| **FM 1>2 · Sync** | Sync 2>1. **Oran**: Osc (osilatör 1 modüle eder, 2.0'daki gibi) ya da sabit oranlı dahili sinüs (1:0.5 … 1:14, çan oranları 1:1.41, 1:2.76, 1:5.4, 1:11). **Miktar**, **Geri besleme**, **Zarf** ve **Zarf süresi** (atakta parlayan FM), **Hız > FM**, FM tipi (lineer / üstel). |
| **FM 3>4** | İkinci FM çifti: osilatör 3 → 4 ya da osilatör 4'ün dahili sinüsü; miktar, zarf, zarf süresi. Elektrik piyano, zil ve FM bas için. |
| **Tarifler** | Elektrik piyano, zil, FM bas, hareketli pad ve riser için hazır başlangıç ayarları. |

## Ses modları
- **POLY**: 1–16 nota (varsayılan 8), her notada kendi osilatörleri ve filtresi. Nota sayısı dolunca en eski nota 5 ms'de kısılıp yeni nota başlar (tık olmaz).
- **MONO**: tek nota, son basılan. Süper unison ile tek notada 8 ses olabilir.
- **UNISON**: aynı notada 4 ses üst üste.
- **PARA** (parafonik): 4 osilatör basılan notalara dağılır, hepsi tek filtreden geçer.

## Presetler
**430 hazır ses** (2.0'ın 128 sesi aynı numarada ve aynı seste, 302 yeni ses). 14 kategori: Başlangıç, Bas, Lead, Pad, Pluck, Klavye, Org, Zil & Mallet, Brass & Yaylı, Arpej & Sekans, Akor & Stab, Atmosfer & Doku, Efekt, Perküsyon. 20 tür etiketi (Synthwave, 80'ler Synth-Pop, Modern Pop, R&B / Neo-Soul, Trap, Drill, Hip-Hop, House, Techno / Acid, Trance, EDM / Future Bass, Dubstep, Drum & Bass, Lo-Fi, Sinematik, Ambient, Funk / Disco, Rock, Anadolu, Chiptune) ve 16 karakter etiketi (sıcak, parlak, koyu, geniş …).

**Preset tarayıcısı:** üstteki preset adına tıkla.
- Arama kutusuna yaz (ör. "koyu bas", "elektrik piyano", "anadolu"); Türkçe harfler ve büyük/küçük harf fark etmez.
- Soldan kategori, üstten tür ve karakter etiketleri seç; **Favoriler** ve **Benim presetlerim** de soldadır.
- **Tek tık** sesi yükler (hemen çalıp dinle), **çift tık** ya da **Enter** yükleyip kapatır, **Esc** kapatır, **yukarı/aşağı okları** listede gezer.
- Satırdaki **yıldız** favorilere ekler (`Belgeler/Velvet Synth/favourites.xml`).
- Üstteki **<** **>** okları süzülmüş listede önceki/sonraki sese geçer.

2.1'in yeni seslerinde makrolar hep aynı işi yapar: **1 parlaklık, 2 hareket, 3 mekân, 4 karakter**; mod tekeri de her seste müzikal bir şey yapar (vibrato, filtre, growl …).
Bütün hazır sesler kategorisi içinde aynı ses seviyesine (yaklaşık -18 LUFS, perküsyon -21 LUFS) ayarlandı; preset değiştirince ses birden patlamaz ya da kaybolmaz.
**Kaydet** kendi sesini `Belgeler/Velvet Synth/Presets` klasörüne `.vsynth` dosyası olarak yazar; tarayıcıda **Benim presetlerim** altında çıkar. **Aç** başka bir yerdeki dosyayı açar.
Pencereyi sağ alt köşesinden büyütüp küçültebilirsin; boyut ve açık sayfa projeyle kaydedilir.

## MIDI
Mod tekeri (CC1), pitch bend, sustain pedalı (CC64), kanal ve nota aftertouch. CC120 (bütün sesleri kes), CC121 (kontrolleri sıfırla) ve CC123 (bütün notaları bırak) desteklenir.
