# Velvet Chorus – Kurulum (Windows + FL Studio)

Klasik chorus eklentisi. Altı mod:
- **Juno I / Juno II**: efsanevi synth chorus'u (iki BBD hattı, ters üçgen LFO, 0,5 Hz ve 0,86 Hz).
- **Juno I+II**: iki düğme birlikte basılı. Hızlı, vibrato'ya yakın titreşim.
- **Dimension**: fark edilmeyen ama sesi genişleten rack chorus tarzı. Yavaş, sığ, çapraz karıştırılmış.
- **Ensemble**: string synth'lerin 3 sesli ensemble'ı (yavaş + hızlı modülasyon, 120° aralıklı).
- **Wide**: mikro pitch-shift doubler. Sol biraz tiz, sağ biraz pes, titreme yok. Vokal ve gitar genişletmek için.

## Derleme
### Yol A — GitHub
1. github.com → **+** → **New repository** → adı `VelvetChorus` → **Create repository**.
2. **uploading an existing file** → `VelvetChorus` klasörünün **içindeki her şeyi** sürükle (`CMakeLists.txt`, `Source`, `.github`).
3. **Actions** → 10–15 dk → **Artifacts** → `VelvetChorus-VST3`.

### Yol B — Kendi bilgisayarında
```
cmake -B build
cmake --build build --config Release --target VelvetChorus_VST3
```

## FL Studio
`Velvet Chorus.vst3` → `C:\Program Files\Common Files\VST3` → **Find installed plugins** → Mixer insert.

## Kontroller
- **RATE**: modun kendi hızının çarpanı (x1 = orijinal). **DEPTH**: modülasyon derinliği (%100 = orijinal).
- **FEEDBACK**: + / − yönde artırınca flanger'a yaklaşır.
- **TONE**: chorus'un tiz kısmını yumuşatır. **VINTAGE**: BBD karakteri (bant sınırlaması, yumuşak doygunluk, çok hafif hışırtı).
- **BASS KEEP**: bu frekansın altı chorus'tan hiç etkilenmez. Bas sağlam ve mono kalır, seviye düşmez.
- **WIDTH**: stereo genişlik. **DETUNE**: Wide modunda sol/sağ pitch farkı (cent).
- **MIX**: %50 = klasik yarı-yarı. Seviye otomatik dengelenir, A/B yaparken ses yükselmez.

Ekranda solda her sesin anlık gecikmesi canlı çizilir. Sağda stereo görüntü (vektörskop) var: dikey çizgi = mono,
yayılan bulut = genişlik.

## Ölçülen değerler
- Juno I/II gecikme aralığı 1,65–5,35 ms, LFO 0,50 / 0,86 Hz; I+II 9,75 Hz
- %50 mix'te seviye farkı −0,04 dB (Juno), mono toplamda ek kayıp sadece 0,6 dB
- Bass Keep 150 Hz: 50 Hz sinüs ham sesle 0,1 dB içinde, L−R farkı yok denecek kadar az
- Wide 9 cent: ölçülen +9,01 / −9,06 cent
- CPU: %0,5 – %0,8
