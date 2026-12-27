# Velvet Compressor (eski adı: Velvet Comp) – Kompresör

Davul, vokal, bas, mix bus ve master için kompresör. Altı karakter, look-ahead, M/S, harici sidechain, sidechain EQ ve oversampling.
FL Studio'da **Velvet Compressor** adıyla görünür; dosya adı (`Velvet Comp.vst3`) aynı kaldığı için eski projeler aynı sesle açılır.

## Kurulum
Velvet Hub → **Velvet Compressor** → Kur. FL Studio'da **Options → Manage plugins → Find installed plugins**, sonra mixer insert'ine ekle.

## Karakterler (CHARACTER)
- **Bus**: VCA bus kompresörü; davul grubu ve mix bus için yapıştırıcı.
- **FET**: çok hızlı, agresif, öne çıkaran. **ALL BUTTONS**: aşırı sıkıştırma ve kirlilik (davul smash).
- **Opto**: yumuşak, müzikal; iki aşamalı bırakma (hızlı kısım + uzun sıkıştırmadan sonra yavaş kuyruk). Vokal ve bas.
- **Clean**: renksiz, şeffaf.
- **Vari-Mu**: tüplü mastering kompresörü gibi; ses yükseldikçe oran kendiliğinden artar, çok yumuşak dizin, sıcak renk.
- **Master**: şeffaf mastering kompresörü; kısa tepelerde hızlı, yoğun bölümlerde yavaş bırakır.

## Kontroller
- **THRESHOLD / RATIO / KNEE**: eşik, oran, dizin yumuşaklığı.
- **ATTACK / RELEASE / HOLD**: hız. HOLD, bırakmadan önce kısmayı bir süre tutar (pompalamayı azaltır).
- **RANGE**: en fazla ne kadar kısılabileceği (60 = sınırsız). Sadece birkaç dB'lik kontrol için düşür.
- **LOOK-AHEAD**: 0-10 ms ileri bakış; vuruşun ilk anını da yakalar (gecikme ekler, FL otomatik telafi eder).
- **SC HPF / SC LPF / SC EQ FREQ / SC EQ GAIN**: kompresörü tetikleyen sesi filtreler. Kick'in pompalatmasını önlemek için SC HPF 80-120 Hz; de-esser için SC EQ 6-8 kHz'e +12…+18 dB.
- **SC LISTEN**: tetikleyen sesi dinletir. **EXT SIDECHAIN**: başka bir kanal (ör. kick) tetikler.
- **OVERSAMPLING**: Off / 2x / 4x. COLOR ve hızlı atakta dijital kirliliği temizler.
- **CHANNELS**: Stereo, Mid (sadece orta), Side (sadece kenarlar), Mid/Side (ikisi ayrı).
- **ST LINK, COLOR, MAKEUP, AUTO GAIN, MIX, OUTPUT**: kanal bağlantısı, harmonik renk, kazanç telafisi, paralel karışım, çıkış.

## Hazır ayarlar (35)
Davul, Mix bus, Vokal ve enstrüman, Mastering grupları. Örnekler: Drum Bus Glue, Parallel Drum Crush, Tube Drum Bus,
Kick Sidechain Duck (Ext), Vocal Tube Leveler, De-Esser (S Sounds), Podcast Voice, 808 Sustain Hold, Tube Master Glue,
Transparent Master 1.5:1, Mid Glue Wide Sides, Side Tamer. Seviyeler, tipik malzemede giriş ile çıkış ±2 dB olacak şekilde ölçüldü.

## Notlar
- Look-ahead ve oversampling kapalıyken gecikme 0.
- Kick Sidechain Duck (Ext) için kick kanalını FL'de bu kanala sidechain olarak yönlendir; sinyal gelmezse ekranda NO SIGNAL yazar.
