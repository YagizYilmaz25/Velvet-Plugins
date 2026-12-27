# Velvet Harmonizer (eski adı: Velvet Layer) – Kurulum ve kullanım

Melodini saniyeler içinde **uyumlu, dolgun bir katmana** çeviren efekt. Melodinin olduğu kanala (ya da kopyasına) koy:
oktav altı / üstü, beşli, stereo double, akoru takip eden bir ped (Bloom) ve shimmer üretir; hepsi çaldığın notaya birebir kilitlidir.

Dosya adı değişmedi: `Velvet Layer.vst3`. DAW'da eklenti **Velvet Harmonizer** adıyla görünür; eski projeler aynı dosyayı bulur ve
v2 ayarlarıyla aynı sesle açılır.

## Derleme
```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target VelvetLayer_VST3
```
Geliştirici testleri (yayın derlemesine girmez): `-DVELVETLAYER_BUILD_TESTS=ON` ile `velvetlayer_engine_tests`
(perde, formant, atak, gecikme, örnekleme hızı, blok boyu, tık, fuzz, CPU) ve `velvetlayer_snapshot` (arayüz görüntüsü).

## FL Studio
`Velvet Layer.vst3` → `C:\Program Files\Common Files\VST3` → **Find installed plugins** → Mixer insert.
- Melodinin üstüne katman eklemek için: **DRY %100** (orijinal + katman).
- Katmanı ayrı kanalda işlemek için: melodiyi bir send kanalına gönder, orada **DRY %0** yap.

## Akış
1. Melodini çal, **ROLL**'a bas. Eklenti gelen sesin tonuna bakar (parlak / sıcak) ve ona uyan yeni bir katman ayarı üretir.
2. Beğenmediysen yine **ROLL**. Bir önceki daha iyiydiyse **UNDO** (32 adım geri).
3. Bir modülü beğendiysen başlığındaki **kilit** simgesine bas: ROLL o modülü değiştirmez. **Güç** simgesi modülü yumuşak bir geçişle kapatır.
4. Sonuç hoşuna gittiyse **CAPTURE**: son 1/2/4/8 ölçü WAV olarak kaydedilir (*Layer* = yalnız katman, *Full Mix* = katman + orijinal).
   Altta çıkan karttan dosyayı DAW'ın playlist'ine sürükle. Çift tık dosyanın klasörünü açar. Dosyalar: `Müzik\Velvet Layer Captures`.

## Modüller (kısaca; ayrıntı için Velvet kılavuzu)
- **HARMONY**: SUB −1, OCT +1, AIR +2, INTERVAL (5th Up, 4th Up, 4th Down, 12th Up), DOUBLE + SPREAD, DBL TIME, OCT DELAY;
  SUB TONE (Soft / 2k / 3.5k / 5k / Open) ve DOUBLE türü (Natural: iki ayrı kayıt gibi; Spectral: v2 dublesi).
- **ENGINE**: QUALITY (48 kHz'de Low Lat 23 ms / Normal 44 ms / Pad 87 ms gecikme), FORMANT KEEP (Off / Up / All), FORMANT kaydırma, ATTACK (atak koruma).
- **TEXTURE**: WOBBLE, WOW ve FLUTTER hızları, LO-FI, LOW / HIGH CUT. **BLOOM**: ped, LENGTH, FOLLOW, Freeze.
- **SPACE**: Hall, Plate, Room, Shimmer; DECAY, AMOUNT. **MOTION**: tempoya kilitli autopan ve WIDTH.
- **OUTPUT**: MONO BASS (katmanların 120 Hz altı mono), LAYER, DRY, OUTPUT. Çıkışta -0.3 dBFS güvenlik limiter'ı vardır.

Gecikme: eklenti analiz penceresini (ve 1.5 ms limiter ön-bakışını) DAW'a bildirir; DAW bunu otomatik telafi eder, orijinal ses
ile katmanlar tam üst üste gelir. QUALITY değişince yeni gecikme de bildirilir (geçiş 20 ms'lik yumuşak bir kısılmayla olur).

## Ölçülen değerler (v3, offline testler)
- Perde doğruluğu: bütün katmanlar, sinüs ve harmonik tonlar, C2–C6: en fazla 0,84 cent hata (Pad: 0,03 cent)
- Formant koruma (sesli harf benzeri ton): OCT +1 katmanında giriş zarfından sapma 6,3 dB → 2,1 dB
- Atak koruma: notadan önceki "ön yankı" ATTACK %100'de 13–25 dB daha az
- Gecikme: kuru ses tam olarak bildirilen gecikme kadar geciktirilir; katman zarfı kuru sesle en fazla 0,06 ms kayık
- 44.1–192 kHz arası seviye farkı 0,3 dB; blok boyu 1–4096 arası çıktı birebir aynı
- CPU (48 kHz, 512 blok, bu test makinesinde): varsayılan ≈ %2,3, en ağır ayar ≈ %3; sessizlikte ≈ %0,8

Velvet Harmonizer başka bir eklentinin kopyası değildir; aynı türde (melodiden doku katmanı üreten) kendi tasarımımızdır.
