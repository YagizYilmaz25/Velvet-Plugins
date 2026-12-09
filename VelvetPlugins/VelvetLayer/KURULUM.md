# Velvet Layer – Kurulum (Windows + FL Studio)

Melodini saniyeler içinde dokulu bir **arka katmana** çeviren efekt. Melodinin olduğu kanala (ya da kopyasına) koy;
pitch, granular bulut, reverb, doku ve hareketle yepyeni bir katman üretir.

## Derleme
### Yol A — GitHub
1. github.com → **+** → **New repository** → adı `VelvetLayer` → **Create repository**.
2. **uploading an existing file** → `VelvetLayer` klasörünün **içindeki her şeyi** sürükle (`CMakeLists.txt`, `Source`, `.github`).
3. **Actions** → 10–15 dk → **Artifacts** → `VelvetLayer-VST3`.

### Yol B — Kendi bilgisayarında
```
cmake -B build
cmake --build build --config Release --target VelvetLayer_VST3
```

## FL Studio
`Velvet Layer.vst3` → `C:\Program Files\Common Files\VST3` → **Find installed plugins** → Mixer insert.
- Melodinin üstüne katman eklemek için: **DRY %100** (orijinal + katman).
- Katmanı ayrı kanalda işlemek için: melodiyi bir send kanalına gönder, orada **DRY %0** yap.

## Akış
1. Melodini çal, **ROLL**'a bas. Eklenti gelen sesin tonuna bakar (parlak / sıcak) ve ona uyan yeni bir katman ayarı üretir.
   Parlak seslerde daha pes ve koyu, sıcak seslerde daha tiz ve havadar sonuçlara yönelir.
2. Beğenmediysen yine **ROLL**. Bir önceki daha iyiydiyse **UNDO** (32 adım geri).
3. Bir modülü beğendiysen başlığındaki **kilit** simgesine bas: ROLL o modülü değiştirmez. **Güç** simgesi modülü kapatır.
4. Sonuç hoşuna gittiyse **CAPTURE**: son 1/2/4/8 bar WAV olarak kaydedilir (*Layer* = sadece katman, *Full Mix* = katman + orijinal).
   Altta çıkan karttan dosyayı **FL Studio'nun playlist'ine sürükle**. Çift tık → dosyanın klasörünü açar.
   Dosyalar: `Müzik\Velvet Layer Captures`.

## Modüller
- **PITCH**: oktav (−1 / 0 / +1 / +2), SEMI (±12 yarım ton; +7 = beşli), DETUNE (sol/sağ arası incelik farkı).
- **GRAIN**: sesi küçük tanelere bölüp yeniden dizer.
  - **1x / 1/2 / 1/4**: katman orijinal hızda / yarım / çeyrek hızda ilerler (yavaşlatılmış, uzayan doku).
  - **Freeze**: o anki sesi dondurur; melodi bitse bile katman çalmaya devam eder (önce ses gelmeli).
  - SIZE (tane boyu), DENSITY (saniyedeki tane), SPRAY (ne kadar geriden tane alınacağı), JITTER (tane perdelerine
    sapma + ara sıra oktav/beşli sıçramaları), REVERSE (tersten çalan tane oranı).
- **SPACE**: Hall, Plate, Room, **Shimmer** (yankılar bir oktav yukarı çıkarak parlar). DECAY, AMOUNT.
- **TEXTURE**: WOBBLE (bant dalgalanması), LO-FI (örnek düşürme + bit azaltma + doygunluk), LOW / HIGH CUT.
- **MOTION**: tempoya kilitli autopan (1/16 … 2 Bar), AUTOPAN derinliği, WIDTH.
- **OUTPUT**: LAYER (katman seviyesi), DRY (orijinal ses), OUTPUT.

Ekrandaki "grain cloud"da her ışık bir tane: soldan sağa rastgele dağılır, yüksekliği tanenin perdesidir
(orta çizgi = 0, üst = +12, alt = −12). Ortadaki ışık çıkış seviyesiyle nefes alır ve autopan ile sağa-sola kayar.

## Ölçülen değerler
- Pitch doğruluğu: −1 / +1 / +2 oktavda en fazla 0,5 cent hata, seviye kaybı 0,1 dB
- Granular katman 1x, 1/2, 1/4 hızlarında seviyesi sabit (±1 dB), patlama/NaN yok
- Freeze: giriş kesildikten 3 saniye sonra katman seviyesi değişmeden duruyor
- Reverb: 4 s ayarında ölçülen RT60 3,6–3,7 s (Hall, Plate, Room); Shimmer kararlı
- CPU en ağır ayarda (40 tane/s × 250 ms, +2 oktav, shimmer, lo-fi, wobble): tek çekirdeğin %4,5'i

Velvet Layer başka bir eklentinin kopyası değildir; aynı türde (melodiden doku katmanı üreten) kendi tasarımımızdır.
