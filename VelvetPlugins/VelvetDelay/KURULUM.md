# Velvet EchoDelay (eski adı: Velvet Delay) – Kurulum (Windows + FL Studio)

Stüdyo delay eklentisi. Yedi karakter: **Digital** (temiz), **Tape** (bant ekosu: wow/flutter, sıcak doygunluk, her tekrarda kararan ton),
**Analog** (BBD pedalı: koyu, yumuşak, sinyalle nefes alan gürültü), **Diffuse** (tekrarlar reverb gibi yayılır), **Multi-Head**
(üç okuma kafalı bant makinesi), **Reverse** (ters eko), **Cassette** (lo-fi kaset).

Dosya adı hâlâ `Velvet Delay.vst3`: eski FL Studio projeleri aynı eklentiyi bulur ve aynı ayarlarla açılır.
Ayrıntılı Türkçe kılavuz: Velvet Hub kılavuzundaki "Velvet EchoDelay" bölümü.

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
Eklenti listede **Velvet EchoDelay** adıyla görünür. Send kanalında kullanacaksan **MIX**'i %100 yap ya da **DRY KILL**'i aç.

## Kısaca kontroller
- **STEREO**: Stereo, Ping-Pong, Wide (sağ 17 ms kaydırılmış), Mono.
- **TIME**: Sync (tempoya kilitli, T = triole, D = noktalı) ya da ms. **TAP** ile tıklayarak süre verilebilir.
- **L / R**: Link, Free (sağ süre ayrı), Ratio (sağ = sol x R RATIO).
- **TIME CHANGE**: Auto, Glide (bant gibi perde kayar), Jump (perde kaymadan yumuşak geçiş).
- **FEEDBACK**, **LOW/HIGH CUT** (FILTER ON: Repeats ya da All Echoes), **DRIVE**, **WOW/MOD**, **MOD RATE**, **NOISE/AGE**,
  **DIFFUSION**, **HEADS**, **GROOVE** (swing), **FEEL** (önde/geride), **GLIDE**, **DUCKING** (attack/release), **WIDTH**, **MIX**, **OUTPUT**, **FREEZE**.

## Ölçülen değerler (2.0.0)
- Digital: tekrarlar örnek hassasiyetinde ve bit-bit aynı (tekrar başına 0,00 dB kayıp, en fazla ±0,5 örnek yuvarlama)
- %95 feedback: yedi modun hepsi 60 saniyede söner; %100 üstü kontrollü kendi kendine çalma, NaN yok
- Mod değişimi, freeze, süre değişimi: tıksız (25 ms çapraz geçiş)
- CPU (48 kHz, 512): %0,3 (Digital) – %1,5 (en ağır ayar)
