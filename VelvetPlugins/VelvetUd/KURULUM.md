# Velvet Ud – Kurulum (Windows + FL Studio)

Velvet Ud bir **enstrüman** eklentisidir: MIDI klavyeyle ya da FL Studio'nun Piano Roll'uyla çalınır.

## Derleme

### Yol A — GitHub ile otomatik (bilgisayara bir şey kurmadan)
1. github.com'da ücretsiz hesap aç → sağ üstte **+** → **New repository** → adı `VelvetUd` → **Create repository**.
2. **uploading an existing file** bağlantısına tıkla ve `VelvetUd` klasörünün **içindeki her şeyi** sürükle
   (`CMakeLists.txt`, `Source`, `.github`). `.github` görünmüyorsa Gezgin'de **Görünüm → Gizli öğeler**'i aç.
   - `.github` yüklenmezse: **Actions** → **set up a workflow yourself** → `.github/workflows/build.yml` içeriğini yapıştır → **Commit**.
3. **Commit changes** → **Actions** sekmesi → 10–15 dk bekle → yeşil tik → en alttaki **Artifacts**'tan `VelvetUd-VST3`'ü indir.

### Yol B — Kendi bilgisayarında
1. **Visual Studio 2022 Community** ("Desktop development with C++" seçili), **CMake** ve **Git** kur.
2. `VelvetUd` klasöründe adres çubuğuna `cmd` yaz:
   ```
   cmake -B build
   cmake --build build --config Release --target VelvetUd_VST3
   ```
3. Eklenti: `build\VelvetUd_artefacts\Release\VST3\Velvet Ud.vst3`

## FL Studio'ya ekleme
1. `Velvet Ud.vst3` klasörünü `C:\Program Files\Common Files\VST3` içine kopyala.
2. FL Studio → **Options → Manage plugins** → **Find installed plugins**.
3. Channel Rack'te **+** → **Velvet Ud** (enstrümanlar arasında çıkar).

## Kullanım

**Makam ve Karar**
- **Makam**: Rast, Uşşak, Hüseyni, Hicaz, Hicazkâr, Saba, Nihavend, Kürdi, Buselik, Çargah ya da normal 12-TET.
- **Karar**: makamın durak (tonik) perdesi. Örn. Hicaz + D = Dügâh'ta Hicaz.
- Perdeler Arel-Ezgi-Uzdilek'in 53 koma sistemine göre otomatik kayar. Klavyede turuncu çizgili tuşlar
  makamın perdeleridir, üzerlerindeki sayılar o perdenin sent cinsinden kayması (+13, −15 gibi),
  nokta da karar perdesidir.

**Mızrap**
- **Sertlik**: yumuşak (koyu) ↔ sert (parlak, vurgulu) mızrap
- **Vuruş Yeri**: telin neresine vurulduğu. Küçük değer = köprüye yakın, tınlı; büyük = daha yuvarlak
- **Hassasiyet**: tuşa basma kuvvetinin sese etkisi
- **Doğallık**: her notada perdede, vuruş yerinde ve parlaklıkta küçük rastgele farklar (0 = makine gibi birebir aynı)

**Tel**
- **Çınlama**: notanın ne kadar uzun çınladığı (saniye)
- **Parmak**: perdesiz sapta teli basan parmak etinin yumuşaklığı. Yüksek = basılan notalar daha yuvarlak ve kısa,
  tizleri hemen söner (perdesiz ud karakteri). Açık teller (C2 F2 A2 D3 G3 C4) her zaman parlak ve uzun kalır.
- **Sönüm**: tizlerin ne kadar çabuk söndüğü (yüksek = daha boğuk, eski tel gibi)
- **Çift Tel**: bir perdedeki iki telin akort farkı (sent). Udun o kendine has dalgalı sesini verir.
- **Bırakma**: tuşu bırakınca sesin kesilme süresi

**Gövde & Oda**
- **Gövde**: armudi ud gövdesinin rezonansı (sıcaklık, dolgunluk)
- **Rezonans**: çalınmayan açık tellerin birlikte titreşmesi
- **Oda**: küçük oda yankısı · **Genişlik**: stereo genişlik

**Çalım**
- **Tremolo**: tuşa basılı tuttuğun sürece mızrapla tremolo yapar. **Mod wheel**'i çevirmek de tremoloyu açar
  (çevirdikçe güçlenir). **Tremolo Hızı**: saniyedeki vuruş sayısı.
- **Poly / Legato / Mono**:
  - **Legato** (varsayılan): önceki tuşu bırakmadan yakın bir notaya (5 yarım sese kadar) geçersen tel yeniden vurulmaz, ses perdesiz sapta
    parmak kaydırır gibi kayar. Aynı anda basılan akorlar normal çalar.
  - **Mono**: her legato geçiş kayar, tek ses çalar.
  - **Poly**: her nota ayrı mızraplanır, kayma yok.
  - **Kaydırma**: kayma süresi. **0** yaparsan kayma yerine çekiç/çekme vuruşu (hammer-on / pull-off) olur.
- **Bend**: pitch wheel aralığı (yarım ses)

**Vibrato**
- Uzun tuttuğun notalarda parmak vibratosu yaklaşık 0,3 sn sonra yavaşça başlar.
- **Derinlik**: vibratonun genişliği (sent), 0 = kapalı. **Hız**: saniyedeki salınım.
- Klavyende **aftertouch** varsa tuşa bastırdıkça vibrato artar.

**Akort**
- **Transpoze**: bütün udu yarım ses adımlarıyla kaydırır (ahenk değiştirmek için)
- **İnce Akort**: sent cinsinden ince ayar

**Çıkış**
- **Kompresör**: kayıtlardaki gibi yumuşak sıkıştırma, sesi daha dengeli ve "plak gibi" yapar
- **Ses**: çıkış seviyesi

Not: Ekrandaki klavyeye fareyle tıklayarak da çalabilirsin. Sustain pedalı (CC64) desteklenir.
Herhangi bir düğmeye **çift tıklarsan** varsayılan değerine döner.
