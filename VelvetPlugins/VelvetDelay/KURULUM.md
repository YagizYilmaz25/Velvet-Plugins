# Velvet Delay – Kurulum (Windows + FL Studio)

Stüdyo delay eklentisi. Dört karakter: **Digital** (temiz), **Tape** (bant: wow/flutter, doygunluk, her tekrarda kararan ton),
**Analog** (BBD: koyu, yumuşak, hafif chorus'lu), **Diffuse** (tekrarlar reverb gibi yayılır).

## Derleme
### Yol A — GitHub (bilgisayara bir şey kurmadan)
1. github.com → **+** → **New repository** → adı `VelvetDelay` → **Create repository**.
2. **uploading an existing file** → `VelvetDelay` klasörünün **içindeki her şeyi** sürükle (`CMakeLists.txt`, `Source`, `.github`).
   `.github` görünmüyorsa Gezgin'de **Görünüm → Gizli öğeler**. Yüklenmezse: **Actions** → **set up a workflow yourself** →
   `.github/workflows/build.yml` içeriğini yapıştır → **Commit**.
3. **Actions** → 10–15 dk → yeşil tik → **Artifacts** → `VelvetDelay-VST3`.

### Yol B — Kendi bilgisayarında
Visual Studio 2022 ("Desktop development with C++"), CMake, Git. Klasörde `cmd`:
```
cmake -B build
cmake --build build --config Release --target VelvetDelay_VST3
```

## FL Studio
`Velvet Delay.vst3` → `C:\Program Files\Common Files\VST3` → **Options → Manage plugins → Find installed plugins** → Mixer insert.
Send kanalında kullanacaksan **MIX**'i %100 yap.

## Kontroller
- **STEREO**: *Stereo* (L ve R ayrı), *Ping-Pong* (tekrarlar sağ-sol gezer), *Wide* (R tarafı 17 ms kaydırılmış, geniş).
- **TIME**: *Sync* = FL temposuna kilitli (1/64 … 1 Bar, T = triole, nokta = noktalı); *ms* = serbest süre (1 ms – 3,9 s).
- **L / R**: *Link* iki tarafı aynı süreye kilitler; *Free* ile TIME R ayrı ayarlanır (örn. L 1/8, R 1/8.).
- **FREEZE**: o anki tekrarları sonsuza kadar döndürür, yeni ses girmez. Geçişlerde otomasyonla aç-kapa.
- **FEEDBACK**: tekrar sayısı. %100'ün üstü kontrollü "kendi kendine çalma"dır; güvenli limitör patlamayı engeller.
- **LOW CUT / HIGH CUT**: geri besleme döngüsündeki filtreler. Her tekrar biraz daha incelir/kararır (dub sesi).
- **DRIVE**: Tape/Analog'da doygunluk. **WOW / MOD**: bant dalgalanması / BBD chorus'u. **DIFFUSION**: Diffuse modunda yayılma.
- **DUCKING**: ses çalarken delay kısılır, boşluklarda açılır (vokal delay'leri için ideal). **RELEASE**: geri açılma hızı.
- **WIDTH, MIX, OUTPUT**.
- Süre değişince: Tape/Analog'da gerçek bant gibi pitch kayar; Digital/Diffuse'da tık'sız crossfade yapılır.

Ekrandaki zaman çizgisi her tekrarı gösterir (üst = L, alt = R). Her yeni vuruşta bir ışık çizgide ilerleyip tekrarları yakar.

## Ölçülen değerler
- Zamanlama örnek hassasiyetinde (1/8 @120 BPM = 12 000 örnek → 12 000, 24 000, 36 000)
- %50 feedback → tekrarlar tam −6,02 / −12,04 dB
- Ping-pong: tekrarlar sırasıyla L, R, L, R (karşı kanal −240 dB, yani tamamen sessiz)
- %110 feedback, 20 saniye: dört modda da sınırlı, NaN yok
- Süre değişimi: Digital ve Tape'te tık yok (en büyük örnek sıçraması sinüsün kendisiyle aynı)
- Freeze: 6 saniye sonra seviye kaybı 0,00 dB
- CPU: %0,25 (Digital) – %0,57 (Diffuse)
