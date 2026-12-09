# Velvet Sampler – Kurulum (Windows + FL Studio)

Sample çalan enstrüman. Bir ses dosyası yükle, klavyeyle çal.

## Derleme
### Yol A — GitHub (bilgisayara bir şey kurmadan)
1. github.com → **+** → **New repository** → adı `VelvetSampler` → **Create repository**.
2. **uploading an existing file** → `VelvetSampler` klasörünün **içindeki her şeyi** sürükle (`CMakeLists.txt`, `Source`, `.github`).
   `.github` görünmüyorsa Gezgin'de **Görünüm → Gizli öğeler**.
3. **Actions** → 10–15 dk → yeşil tik → **Artifacts** → `VelvetSampler-VST3`.

### Yol B — Kendi bilgisayarında
```
cmake -B build
cmake --build build --config Release --target VelvetSampler_VST3
```

## FL Studio
`Velvet Sampler.vst3` → `C:\Program Files\Common Files\VST3` → **Options → Manage plugins → Find installed plugins**
→ **Channel Rack → + → Velvet Sampler** (enstrümanlar arasında).

## Sample yükleme
- Dosyayı (WAV, AIFF, FLAC, MP3, OGG) dalga formu alanına **sürükle bırak**, ya da **LOAD**'a bas.
- Proje kaydedilince sample'ın **dosya yolu** saklanır. Dosyayı taşırsan/silersen proje açılırken "Missing sample" yazar; yeniden yükle.
- **DETECT ROOT**: sample'ın notasını bulur, ROOT ve FINE'ı otomatik ayarlar. Böylece C4'e basınca C4 çalar.

## Modlar
- **Classic**: tek sample tüm klavyeye yayılır, ROOT tuşunda orijinal perdede çalar.
- **Slice**: sample parçalara bölünür, her parça bir tuşa gider. İlk parça orta C'de (MIDI 60; FL'nin piyano rulosunda **C5**),
  sonrakiler yukarı doğru. **Auto** vuruşları kendisi bulur (**SLICE SENS** ile hassasiyet), ya da 4/8/16/32 eşit parça.
- **One-Shot**: tuşu bıraksan da sonuna kadar çalar (davullar için).

## Dalga formu editörü
- **S / E** işaretleri: başlangıç ve bitiş. **L / L** (Loop açıkken): döngü aralığı.
- İşaretler sürüklenirken en yakın sıfır geçişine yapışır (tık olmasın diye). Serbest yerleştirmek için **Shift**'e basılı tut.
- Çalan her ses dalga formunda beyaz bir oynatma çizgisi olarak görünür. Slice modunda basılı tuşun parçası yanar.
- Alttaki klavyeye tıklayarak deneyebilirsin (kök nota mor, slice tuşları turkuaz).

## Kontroller
- **LOOP**: *Off* / *Loop* (ileri, **LOOP XFADE** ile tıksız geçiş) / *Ping-Pong* (ileri-geri). **REVERSE**: tersten çalar.
- **SAMPLE**: ROOT, TRANSPOSE (±24 yarım ton), FINE (±100 cent), GAIN.
- **AMP ENVELOPE**: Attack, Decay, Sustain, Release, Velocity (vuruş gücünün sese etkisi). Grafikteki nokta son çalan sesin seviyesini gösterir.
- **VOICE**: *Poly* (32 ses), *Mono*, *Legato* (sample baştan başlamadan nota kayar). **GLIDE**: notalar arası kayma süresi. **BEND**: pitch wheel aralığı.
- **FILTER**: LP12 / LP24 / BP / HP. Cutoff, Resonance, Env Amt (filtre zarfının etkisi, ±), Key Track, Velocity + kendi ADSR'si.
- **LFO**: Sin / Tri / Saw / Sqr / S&H şekilleri. Hedef: Pitch (vibrato), Cut (wah), Vol (tremolo), Pan (auto-pan).
- Sustain pedalı ve pitch wheel desteklenir.

## Ölçülen değerler
- Perde doğruluğu: ±0,0001 cent (44,1 kHz sample, 48 kHz projede bile)
- Yukarı perdelemede aliasing: −63,6 dB (basit doğrusal enterpolasyonda −31,1 dB). 16 tap'lı sinc enterpolatör kullanılıyor.
- Loop crossfade 30 ms: geçişte tık yok (crossfade kapalıyken 24 kat büyük sıçrama oluşuyor)
- 48 nota üst üste: en fazla 32 ses, çalınan sesler 4 ms'de sönerek tıksız devrediliyor
- Otomatik dilimleme: 9 vuruşlu test loop'unda 9/9, sınırlar vuruştan ~0,5 ms önce
- Pitch algılama: 82 Hz – 1 kHz arası en fazla 0,5 cent hata
- CPU: 32 stereo ses + LP24 filtre = tek çekirdeğin %6,6'sı (ses başına %0,2)
