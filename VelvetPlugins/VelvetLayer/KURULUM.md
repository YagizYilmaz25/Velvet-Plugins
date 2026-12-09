# Velvet Layer – Kurulum (Windows + FL Studio)

Melodini saniyeler içinde **uyumlu, dolgun bir katmana** çeviren efekt. Melodinin olduğu kanala (ya da kopyasına) koy:
oktav altı/üstü, beşli, stereo double ve akoru takip eden bir ped (Bloom) üretir; hepsi çaldığın notaya birebir kilitli.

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
- **HARMONY**: çaldığın sesin temiz kopyaları, her biri ayrı seviye düğmesiyle:
  - **SUB −1**: bir oktav aşağı (sıcak, alt doldurur). **OCT +1**: bir oktav yukarı. **AIR +2**: iki oktav yukarı, sadece parıltı.
  - **INTERVAL**: seçtiğin aralıkta bir katman: **5th Up** (beşli), **4th Up** (dörtlü), **4th Down**, **12th Up** (oktav + beşli).
    Hepsi her tonda uyumlu "tam" aralıklar; ton/gam seçmen gerekmez.
  - **DOUBLE**: sola ve sağa hafif farklı akortlu iki kopya (çift kayıt etkisi), **SPREAD** aradaki farkı (cent) belirler.
- **BLOOM**: katmandan yavaşça açılan ve sesi tutan bir ped. **LENGTH** pedin ne kadar uzun kalacağı, **FOLLOW** akor
  değişince eski notaları ne kadar hızlı temizleyeceği (yüksek = daha temiz geçişler). **Freeze** o anki pedi dondurur.
- **SPACE**: Hall, Plate, Room, **Shimmer** (yankılar bir oktav yukarı çıkarak parlar). DECAY, AMOUNT.
- **TEXTURE**: WOBBLE (bant dalgalanması), LO-FI (örnek düşürme + bit azaltma + doygunluk), LOW / HIGH CUT.
- **MOTION**: tempoya kilitli autopan (1/16 … 2 Bar), AUTOPAN derinliği, WIDTH.
- **OUTPUT**: LAYER (katman seviyesi), DRY (orijinal ses), OUTPUT.

Üstteki ekranda ince beyaz çizgi gelen ses, yeşil alan eklenen katmanlar, mor parıltı Bloom pedi. Üstteki etiketler
hangi katmanların açık olduğunu gösterir.

Not: Katmanlar sesi analiz etmek için 43 ms'lik bir pencere kullanır. Eklenti bunu FL Studio'ya bildirir, FL de otomatik
telafi eder: kayıtta ve çalarken orijinal ses ile katmanlar tam üst üste gelir.

## Ölçülen değerler (v2)
- Perde doğruluğu: Sub, Oct, Air, beşli: en fazla 2 cent hata; seviye kaybı en fazla 1,3 dB
- Uyum testi (C majörden F majöre geçiş): eski sürümde katmanın %49'u çalınan akorla uyumsuzdu, v2'de %8,5
  (girişin kendisi %8,8)
- Tek notada katman saflığı: eski varsayılan ayarda %29 kirli enerji, v2'de %0,1
- Katman ile orijinal ses arasında kayma: 0,5 ms'nin altında (gecikme telafisiyle)
- CPU en ağır ayarda (tüm katmanlar + Bloom + reverb): tek çekirdeğin yaklaşık %5'i

Velvet Layer başka bir eklentinin kopyası değildir; aynı türde (melodiden doku katmanı üreten) kendi tasarımımızdır.
