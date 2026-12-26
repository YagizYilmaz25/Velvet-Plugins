# Velvet Yakamoz – Kurulum ve Kullanım

Velvet Yakamoz, eski adıyla **Velvet Synth**'tir (2.0.0). Eski projelerin aynen açılır ve aynı sesi verir; eklenti dosyası da aynı kalır (`Velvet Synth.vst3`).

## Kurulum
En kolayı: **Velvet Hub**'ı aç ve **Velvet Yakamoz**'un yanındaki **Kur**'a bas.
Ya da `Velvet Plugins Setup.exe` dosyasını çalıştır ve **Velvet Yakamoz** kutusunun işaretli olduğundan emin ol.
- Windows: `C:\Program Files\Common Files\VST3\Velvet Synth.vst3`
- Mac: `/Library/Audio/Plug-Ins/VST3/Velvet Synth.vst3` ve `/Library/Audio/Plug-Ins/Components/Velvet Synth.component` (AU)

FL Studio'da: **Options > Manage plugins > Find installed plugins**, sonra Channel Rack'e **Velvet Yakamoz** ekle (eski listede **Velvet Synth** olarak görünebilir; aynı eklentidir).

## Ses yapısı
Her nota: **4 osilatör (+ süper unison) + gürültü → mikser → ön HPF → filtre (ladder ya da SEM) → ses (VCA)**. Sonra drive pedalı, stereo chorus, yankı, reverb ve çıkış.
İçeride ses 176–192 kHz'de işlenir (4x oversampling, **HQ** ile iki katı), osilatörler bant sınırlıdır: tiz notalarda, sync ve FM'de bile dijital çınlama (aliasing) olmaz.
Pencerenin üstündeki **ANA** ve **MOD & UNISON** sekmeleri iki sayfa arasında geçer. Her düğmenin üstünde fareyi bekletince ne işe yaradığı yazar.

### ANA sayfa
| Bölüm | Ne yapar |
|---|---|
| **Osilatörler** | Her birinde 6 dalga (üçgen, köpekbalığı, testere, kare, geniş ve dar pulse), oktav (LO, 32', 16', 8', 4', 2'), ±7 yarım ses akort ve seviye. |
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

### MOD & UNISON sayfası (2.0.0)
| Bölüm | Ne yapar |
|---|---|
| **Süper unison** | Her notaya 1–8 ses: **Sesler**, **Açı** (kenarlara doğru açılan doğal akort), **Karışım** (orta ses / yan sesler), **Genişlik**. **Osilatör fazı**: Oto, Serbest, Rastgele, Sıfır. |
| **Filtre tipi** | Ladder **24 / 18 / 12 dB**, **SEM** (LP → notch → HP arası **Morph**) ve **SEM BP** (bant). **Ön HPF**: filtreden önce alt frekansı temizler. |
| **Sync & FM** | Osilatör 2'yi 1'e senkronlar (sert, çığlık gibi lead'ler). **FM 1>2**: lineer ya da üstel frekans modülasyonu (zil, metal, growl). |
| **LFO 2** | Her notada ayrı çalışan ikinci LFO; nota basınca baştan başlar. Tempoya kilitlenebilir. |
| **LFO 1 ek** | **Gecikme**: vibrato notadan sonra yavaşça girer. **Baştan**: her notada LFO 1 başa döner. |
| **Mod zarfı** | Üçüncü ADSR, mod matrisinde kaynak olarak kullanılır. |
| **Mod matrisi** | 8 yuva: kaynak (LFO 1/2, zarflar, velocity, mod tekeri, aftertouch, klavye, rastgele, bend, unison konumu, makrolar) → hedef (perde, tek tek osilatör perdesi ve seviyesi, pulse, kesim, rezonans, morph, ses, pan, LFO hızları, drive, gürültü, unison açısı, FM, yankı, reverb) → miktar (±). |
| **Makrolar** | 4 düğme; mod matrisinde kaynak olarak bağlanır, otomasyona açıktır. |
| **Motor** | **Kalite** Normal / HQ, **Polifoni** 1–16, vintage chorus **Hiss**. |

## Ses modları
- **POLY**: 1–16 nota (varsayılan 8), her notada kendi osilatörleri ve filtresi. Nota sayısı dolunca en eski nota 5 ms'de kısılıp yeni nota başlar (tık olmaz).
- **MONO**: tek nota, son basılan. Süper unison ile tek notada 8 ses olabilir.
- **UNISON**: aynı notada 4 ses üst üste.
- **PARA** (parafonik): 4 osilatör basılan notalara dağılır, hepsi tek filtreden geçer.

## Presetler
Üstteki adın yanındaki oklarla ya da ada basıp menüden seç. 128 hazır ses türlere göre gruplu: Başlangıç, Synthwave, 80'ler Synth-Pop, Modern Pop, R&B / Neo-Soul, Trap / Drill, Hip-Hop, EDM / House, Techno / Acid, Sinematik, Ambient, Lo-Fi, Bas, Lead, Pad, Klavye, Brass & Yaylılar, Arpej, Efekt.
Bütün hazır sesler aynı ses seviyesine (yaklaşık -18 LUFS) ayarlandı; preset değiştirince ses birden patlamaz ya da kaybolmaz.
**Kaydet** kendi sesini `Belgeler/Velvet Synth/Presets` klasörüne `.vsynth` dosyası olarak yazar; menüde **Benim presetlerim** altında çıkar. **Aç** başka bir yerdeki dosyayı açar.
Pencereyi sağ alt köşesinden büyütüp küçültebilirsin; boyut ve açık sayfa projeyle kaydedilir.

## MIDI
Mod tekeri (CC1), pitch bend, sustain pedalı (CC64), kanal ve nota aftertouch. CC120 (bütün sesleri kes), CC121 (kontrolleri sıfırla) ve CC123 (bütün notaları bırak) desteklenir.
