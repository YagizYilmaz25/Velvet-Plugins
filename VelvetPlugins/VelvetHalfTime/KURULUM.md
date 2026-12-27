# Velvet SlowMo (eski adı Velvet HalfTime) – Kurulum (Windows + FL Studio)

Half-time / yarım hız ve zaman efekti. Bir kanala ya da mixer insert'üne koyduğunda o sesi tempoya senkron olarak yavaşlatır.

## Derleme

### Yol A — GitHub ile otomatik (bilgisayara bir şey kurmadan)
1. github.com → **+** → **New repository** → adı `VelvetHalfTime` → **Create repository**.
2. **uploading an existing file** → `VelvetHalfTime` klasörünün **içindeki her şeyi** sürükle (`CMakeLists.txt`, `Source`, `.github`).
   `.github` görünmüyorsa Gezgin'de **Görünüm → Gizli öğeler**'i aç. Yüklenmezse: **Actions** → **set up a workflow yourself** →
   `.github/workflows/build.yml` içeriğini yapıştır → **Commit**.
3. **Actions** sekmesi → 10–15 dk → yeşil tik → **Artifacts** → `VelvetHalfTime-VST3`'ü indir.

### Yol B — Kendi bilgisayarında
1. **Visual Studio 2022 Community** ("Desktop development with C++"), **CMake**, **Git** kur.
2. `VelvetHalfTime` klasöründe `cmd`:
   ```
   cmake -B build
   cmake --build build --config Release --target VelvetHalfTime_VST3
   ```
3. Eklenti: `build\VelvetHalfTime_artefacts\Release\VST3\Velvet HalfTime.vst3`

## FL Studio'ya ekleme
`Velvet HalfTime.vst3` klasörünü `C:\Program Files\Common Files\VST3` içine kopyala → **Options → Manage plugins → Find installed plugins**
→ Mixer'da bir insert slotuna **Velvet SlowMo** (dosya adı hâlâ `Velvet HalfTime.vst3`, eski projeler açılır).

## Nasıl çalışır
Her döngüde (örn. 1 bar) sesin ilk yarısını alır ve yarım hızda bütün döngüye yayar. Döngüler FL Studio'nun bar çizgisine kilitlidir,
yani şarkının düzeni kaymaz. Transport durduğunda da proje temposunda çalışmaya devam eder.
Bütün kontrollerin açıklaması için Velvet Hub'daki kullanım kılavuzuna bak.

## Kontroller

**Power (büyük düğme)**: efekti açar/kapatır. Otomasyona açıktır (drop öncesi kısa half-time geçişleri için ideal).
Etrafındaki halka döngünün ilerleyişini gösterir, her döngü başında parlar.

**Loop**: döngü uzunluğu.
- **1/16, 1/8T, 1/8**: groove değişmez, ses pitch-shifter gibi pesleşir
- **1/4, 1/2**: ritim yeniden düzenlenir, ilginç yeni groove'lar
- **1 Bar ve üstü**: klasik half-time, uzun yavaşlamalar

**Speed**: **1/2** klasik yarım hız · **2/3** triole hissi · **1/4**, **1/8** çok yavaş · **Double** çift tempo ·
**Reverse**, **Reverse 1/2** ters · **Tape Stop / Tape Start** bant freni / kalkışı · **Repeat x2/x4/x8** stutter

**Mode**
- **Tape**: bant gibi yavaşlatır, ses pesleşir (1/2'de bir oktav). Klasik half-time sesi.
- **Keep Pitch**: perde korunur, vuruşlar ikilenmeden tam zamanında çalar (davul, vokal).
- **Granular**: perde korunur, yumuşak bulut dokusu (ambient).
- **Spectral**: perde korunur, akor/ped/tam miks için en pürüzsüz.
- Gecikme her modda aynıdır (~94 ms, FL Studio otomatik telafi eder). Canlı çalarken **Latency: Low in Tape** seç.

**Time**
- **Smooth**: döngü başındaki geçişin yumuşaklığı. Davullarda kısa (2–5 ms, vuruşlar keskin kalır),
  pad ve vokalde uzun (20–60 ms, tık olmaz).
- **Grain**: Keep Pitch ve Granular modunda işlenen parçaların boyu. Kısa = vuruşlu seslere, uzun = sürekli seslere daha iyi.
- **Fade**: Power açılıp kapanırken geçiş süresi (bar). 0 = anında, 4 bar = yavaşça içine girer.

**Band Split**: efekti sadece bir frekans bölgesine uygular.
- **Low**: sadece bas tarafı yavaşlar (kick ve bas half-time olur, hi-hat'ler normal hızda kalır, ritim bozulmaz)
- **High**: sadece tiz taraf yavaşlar
- **Split Freq**: ayırma frekansı

**Stretch**: **Transient** (atak koruma), **Texture** (Granular rastgeleliği)

**Tape**: **Ramp** ve **Curve** (Tape Stop/Start süresi ve eğrisi), **Wobble** (kaset dalgalanması)

**Tone**: half-time sesinin **Low Cut / High Cut**'ı (kuru sese dokunmaz)

**Output**: **Mix** (kuru/efekt oranı) ve **Output** (çıkış seviyesi)

İpucu: Herhangi bir düğmeye **çift tıklarsan** varsayılan değerine döner.
