# Velvet Chorus (eski adı Velvet Chorus) – Kurulum (Windows + FL Studio)

Modülasyon eklentisi: chorus, ensemble, flanger, phaser, vibrato ve dönen hoparlör. On bir mod:
- **Classic I / Classic II**: 80'lerin synth chorus'u (iki BBD hattı, ters üçgen LFO, 0,5 Hz ve 0,86 Hz).
- **Classic I+II**: iki düğme birlikte basılı gibi: hızlı, vibrato'ya yakın titreşim.
- **Dimensional**: fark edilmeyen ama sesi genişleten rack chorus tarzı (yavaş, sığ, ters çapraz karışım).
- **Ensemble**: string synth'lerin 3 sesli ensemble'ı (yavaş + hızlı modülasyon, 120° aralıklı).
- **Wide**: mikro pitch-shift doubler. Sol biraz tiz, sağ biraz pes, titreme yok.
- **Flanger**: jet sesi, ± geri besleme, isteğe bağlı through-zero (bant flanger'ı).
- **Phaser**: 4/6/8/12 kademe, ± geri besleme, stereo yayılım.
- **Vibrato**: saf perde titremesi (MIX %100).
- **Tri-Chorus**: sol / orta / sağda üç ses, gür rack chorus'u.
- **Rotary**: dönen hoparlör (korna + bas rotoru, Slow / Fast).

Dosya adı değişmedi (`Velvet Chorus.vst3`), eski FL Studio projeleri aynı ayarlarla açılır. Ayrıntılı kılavuz Velvet Hub'da.

## Derleme
```
cmake -B build
cmake --build build --config Release --target VelvetChorus_VST3
```

## FL Studio
`Velvet Chorus.vst3` → `C:\Program Files\Common Files\VST3` → **Find installed plugins** → Mixer insert. Eklenti listede **Velvet Chorus** adıyla görünür.
