# Velvet Audio – ücretsiz eklentiler + Velvet Hub

**Yeni:** Her şey ücretsiz ve **Velvet Hub** üzerinden dağıtılıyor. Kullanıcı yalnızca `Velvet-Hub-Setup.exe`'yi indirir,
istediği eklentiyi Hub'dan kurar. Yayınlama ayarı için `VelvetHub/KURULUM.md`'ye bak (herkese açık `Velvet-Audio` deposu + `RELEASES_TOKEN`).

**Tasarım:** Bütün eklentiler ve uygulamalar ortak Velvet tasarım dilini kullanır: `Shared/VelvetDesign.h` (knob, menü, buton, panel, logo, animasyonlar) ve gömülü Inter yazı tipi (`Shared/VelvetFonts.h`, lisansı `Shared/fonts/Inter-LICENSE.txt`). Yeni bir eklentinin `UI.h` dosyası bu başlığı içerip `velvet::design::LookAndFeel`'den türemeli.

Eklentiler: Reverb, EQ, HalfTime, Sidechain, Delay, Chorus, Sampler, Layer, Piano, Synth, Drive, Vox, Rewind, Comp (kompresör), Limit (limiter + LUFS ölçer), Lofi, Tune (perde düzeltme), 808 (808 bas), Amp (program + VST3).

---

## Eski notlar (tek paket)

İçindekiler: **Velvet Reverb**, **Velvet EQ**, **Velvet Ud** (enstrüman), **Velvet HalfTime**, **Velvet Sidechain**, **Velvet Delay**, **Velvet Chorus**, **Velvet Sampler** (enstrüman), **Velvet Layer**.
Her klasörde o eklentinin kendi KURULUM.md dosyası (kontrollerin açıklaması) var.

## En kolay yol: tek kurulum dosyası (Velvet Plugins Setup.exe)
1. github.com'da ücretsiz hesap aç → sağ üstte **+** → **New repository** → adı `VelvetPlugins` → **Create repository**.
2. **uploading an existing file** bağlantısına tıkla ve `VelvetPlugins` klasörünün **içindeki her şeyi** sürükle
   (`CMakeLists.txt`, `BENIOKU.md`, `installer`, eklenti klasörleri ve `.github`).
   - `.github` görünmüyorsa Gezgin'de **Görünüm → Gizli öğeler**'i aç.
   - `.github` yüklenmezse: **Actions** → **set up a workflow yourself** → `.github/workflows/build.yml` içeriğini yapıştır → **Commit**.
3. **Commit changes** → **Actions** sekmesi → 20–30 dk bekle → yeşil tik.
4. En alttaki **Artifacts**'tan **Velvet-Plugins-Setup**'ı indir, ZIP'i aç → **Velvet Plugins Setup.exe**.
5. Çift tıkla → Türkçe kurulum sihirbazı → istersen eklentileri tek tek seç → **Kur**.
   Eklentiler `C:\Program Files\Common Files\VST3` içine kurulur. Kaldırmak: **Ayarlar → Uygulamalar → Velvet Plugins**.
6. FL Studio → **Options → Manage plugins → Find installed plugins**.
   - Reverb, EQ, HalfTime, Sidechain, Delay, Chorus, Layer: Mixer insert slotunda
   - Sampler: Channel Rack → **+** → enstrümanlar arasında

Bu .exe'yi sitende satacağın dosya olarak kullanabilirsin. Kurulum Velvet Ud'u içermez (şimdilik satışta değil).
Windows, imzasız kurulum dosyalarında "Windows bilgisayarınızı korudu" uyarısı gösterir: **Ek bilgi → Yine de çalıştır**.
Bu uyarıyı kaldırmak için ileride bir kod imzalama sertifikası alman gerekir.

## Hepsini birden derlemek (bilgisayara bir şey kurmadan)
1. github.com'da ücretsiz hesap aç → sağ üstte **+** → **New repository** → adı `VelvetPlugins` → **Create repository**.
2. **uploading an existing file** bağlantısına tıkla ve `VelvetPlugins` klasörünün **içindeki her şeyi** sürükle
   (`CMakeLists.txt`, `BENIOKU.md`, 9 eklenti klasörü ve `.github`).
   - `.github` görünmüyorsa Gezgin'de **Görünüm → Gizli öğeler**'i aç.
   - `.github` yüklenmezse: **Actions** → **set up a workflow yourself** → `.github/workflows/build.yml` içeriğini yapıştır → **Commit**.
3. **Commit changes** → **Actions** sekmesi → 15–25 dk bekle → yeşil tik → en alttaki **Artifacts**'tan `Velvet-Plugins-VST3`'ü indir.
4. ZIP'ten çıkan dokuz `.vst3` klasörünü `C:\Program Files\Common Files\VST3` içine kopyala.
5. FL Studio → **Options → Manage plugins → Find installed plugins**.
   - Reverb, EQ, HalfTime, Sidechain, Delay, Chorus, Layer: Mixer insert slotunda
   - Ud ve Sampler: Channel Rack → **+** → enstrümanlar arasında

## Kendi bilgisayarında derlemek
Visual Studio 2022 ("Desktop development with C++"), CMake ve Git kurulu olsun. `VelvetPlugins` klasöründe `cmd`:
```
cmake -B build
cmake --build build --config Release
```
Eklentiler `build\<EklentiAdı>\<EklentiAdı>_artefacts\Release\VST3\` altında oluşur.

Derlemede hata çıkarsa Actions sayfasındaki kırmızı adımın ekran görüntüsünü gönder, düzeltirim.
