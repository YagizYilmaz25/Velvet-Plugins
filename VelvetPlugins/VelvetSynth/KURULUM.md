# Velvet Synth – Kurulum ve Kullanım

## Kurulum
En kolayı: **Velvet Hub**'ı aç ve **Velvet Synth**'in yanındaki **Kur**'a bas.
Ya da `Velvet Plugins Setup.exe` dosyasını çalıştır ve **Velvet Synth** kutusunun işaretli olduğundan emin ol.
- Windows: `C:\Program Files\Common Files\VST3\Velvet Synth.vst3`
- Mac: `/Library/Audio/Plug-Ins/VST3/Velvet Synth.vst3` ve `/Library/Audio/Plug-Ins/Components/Velvet Synth.component` (AU)

FL Studio'da: **Options > Manage plugins > Find installed plugins**, sonra Channel Rack'e **Velvet Synth** ekle.

## Ses yapısı
Her ses: **4 osilatör + gürültü → mikser → 24 dB/oktav ladder filtre → ses (VCA)**. Sonra drive pedalı, stereo chorus, HPF, yankı, reverb ve çıkış.
İçeride ses 176–192 kHz'de işlenir (4x oversampling), osilatörler bant sınırlıdır: tiz notalarda bile dijital çınlama (aliasing) olmaz.

| Bölüm | Ne yapar |
|---|---|
| **Osilatörler** | Her birinde 6 dalga (üçgen, köpekbalığı, testere, kare, geniş ve dar pulse), oktav (LO, 32', 16', 8', 4', 2'), ±7 yarım ses akort ve seviye. LO, osilatörü çok yavaş titreşimler için kullanır. |
| **Mikser** | Beyaz / pembe gürültü. **Sıcaklık**: mikseri sürerek filtreye sıcak, hafif bozuk bir ses gönderir. |
| **Filtre** | 4 kutuplu transistör ladder. **Rezonans** sona doğru filtreyi kendi kendine çaldırır, bu ses klavyeyle akortlu kalır. **Zarf** (± yönlü), **Klavye** takibi ve **Hız > Filtre**. |
| **Zarflar** | Filtre ve ses için ayrı ADSR. Analog devre gibi RC eğrileri. |
| **LFO** | 0.05–200 Hz ya da **Tempo** ile şarkıya kilitli (1/1 … 1/32). Perde (vibrato), filtre, pulse genişliği ve ses (tremolo). **Mod tekeri** LFO derinliğini açar; 0 % ise LFO hep tam çalışır. |
| **Çalım** | Kaydırma (glide), **Legato** (bağlı çalınca zarflar baştan başlamaz, kayma yalnız bağlı notalarda), bend aralığı, **Baskı** (aftertouch > filtre). |
| **Karakter** | **Analog kayma**: osilatörlerin yavaş akort kayması ve her sesin parça farkı. **Unison açısı**, **Genişlik** (stereo). **HPF**: 80'ler synth'lerindeki gibi alt frekansı inceltir (20 Hz = kapalı). |
| **Efektler** | **Drive**: pedal tarzı distortion (drive, ton, seviye). **Chorus**: I, II ve I+II modları, karışım. |
| **Yankı & Reverb** (1.1.0) | **Yankı**: Velvet Delay'in bant (tape) yankısı, sağ-sol (ping-pong), şarkının temposuna kilitli (1/16 … 1/2, noktalı ve triole). **Tekrar** ve **Yankı tonu** (koyu-parlak). **Reverb**: Velvet Reverb motoru, 80'ler rengiyle Plate, Oda, Salon, Chamber; **Süre** ve karışım. İkisi de 0 % iken kapalıdır ve işlemci harcamaz. |
| **Arpej** | Yukarı, aşağı, yukarı-aşağı, rastgele, çalınan sıra. 1–4 oktav, 1/4 … 1/32, uzunluk, **Kilit** (tuşu bırakınca çalmaya devam eder). Şarkı çalarken FL'nin tempo ve ölçüsüne kilitlenir. |
| **Çıkış** | İnce akort, transpoze (±24), ses. Çıkışta sesi bozmayan yumuşak bir limiter var. |

## Ses modları
- **POLY**: 8 ses, her seste 4 osilatör ve kendi filtresi. Akorlar ve padler için.
- **MONO**: tek ses, son basılan nota. Bas ve lead için.
- **UNISON**: aynı notada 4 ses üst üste, akort ve stereo açısı **Unison açısı** ve **Genişlik** ile.
- **PARA** (parafonik): 4 osilatör basılan notalara dağılır, hepsi tek filtreden ve tek zarftan geçer. Akorlar tek bir analog ses gibi kabarır; klasik parafonik synth davranışı.

## Presetler
Üstteki adın yanındaki oklarla ya da ada basıp menüden seç: Bas, Lead, Pad, Klavye, Arpej, Efekt, **The Weeknd tarzı** ve **Kavinsky tarzı** (1.1.0).
Sanatçı tarzındaki sesler bu synth'te kulakla ve açık kaynaklardaki ses tasarımı yazılarından yeniden yapıldı; orijinal kayıtların ayarları yayımlanmadığı için birebir kopya değildir.
**Kaydet** kendi sesini `Belgeler/Velvet Synth/Presets` klasörüne `.vsynth` dosyası olarak yazar; menüde **Benim presetlerim** altında çıkar. **Aç** başka bir yerdeki dosyayı açar.
Pencereyi sağ alt köşesinden büyütüp küçültebilirsin; boyut projeyle kaydedilir.

## MIDI
Mod tekeri (CC1), pitch bend, sustain pedalı (CC64), kanal ve nota aftertouch desteklenir.
