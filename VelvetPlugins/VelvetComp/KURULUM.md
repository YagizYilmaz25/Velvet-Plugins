# Velvet Comp – Kompresör (davul ve mix bus)

Davul grubunu ve mix bus'ı toparlayan kompresör. Dört karakteri var: klasik VCA bus kompresörü (SSL bus tarzı),
hızlı FET kompresör (1176 tarzı, "All Buttons" modu dahil), yumuşak opto (LA-2A tarzı) ve renksiz Clean.
Gecikme yok (latency 0), canlı kayıtta da kullanılabilir.

## Kurulum
Velvet Hub → **Velvet Comp** → Kur. FL Studio'da **Options → Manage plugins → Find installed plugins**,
sonra davul grubunun ya da master'ın mixer insert'ine ekle.

## Karakterler
- **BUS**: VCA bus kompresörü. Davul grubu ve mix bus için "yapıştırıcı". Hafif konsol rengi (tek harmonikler).
- **FET**: çok hızlı atak (0.02 ms'ye kadar), agresif ve öne çıkan ton. Sıkıştırma derinleştikçe release yavaşlar.
  Renk 2. harmonik ağırlıklıdır ve sıkıştırma arttıkça artar. **ALL BUTTONS**: oran sabit ~20:1, eşiğin üstünde
  eğri geri iner (aşırı sıkıştırma), daha çok kirlilik: davul "smash" sesi.
- **OPTO**: RMS dedektör, atak en az 10 ms, uzun sıkıştırmadan sonra daha yavaş bırakır (opto hücresinin hafızası).
  Vokal, bas, akustik gitar için yumuşak seviyeleme.
- **CLEAN**: renksiz, şeffaf RMS kompresör.

## Kontroller
- **THRESHOLD / RATIO / KNEE**: eşik, oran ve dizin yumuşaklığı. Ekrandaki eğri anlık ayarı gösterir, nokta gelen sesin yeri.
- **ATTACK / RELEASE**: milisaniye. **AUTO RELEASE**: kısa vuruşlarda hızlı, uzun sıkıştırmada yavaş bırakır (bus için ideal).
- **SC HPF**: dedektöre giden sesin bas kısmını keser. Kick ve 808 kompresörü pompalatmasın diye 60–120 Hz iyi bir başlangıç.
- **COLOR**: karaktere göre harmonik doygunluk (Clean'de yok).
- **MAKEUP / AUTO GAIN**: sıkıştırmayla düşen seviyeyi geri verir. Auto Gain eşik ve orana göre kendisi ekler.
- **MIX**: paralel sıkıştırma (New York usulü). %100 = sadece sıkıştırılmış ses.
- **ST LINK**: sol ve sağ kanalın birlikte sıkışması. %100 stereo görüntüyü korur.
- **OUTPUT**: çıkış seviyesi.

Ekranda giriş seviyesi (gri), çıkış (çizgi) ve gain reduction (üstten inen alan) kayarak görünür; sağda IN / GR / OUT metreleri.

## Hazır ayarlar
- **Davul**: Drum Bus Glue, Drum Bus Punch, Drum Smash (All), NY Parallel Drums, Kick Punch, Snare Snap, Room Crush,
  Trap Drum Bus, Hi-Hat Tame
- **Mix bus**: Mix Bus Glue 2:1, Mix Bus Gentle 1.5:1, Master Glue 4:1, Bus Transparent
- **Vokal ve enstrüman**: Vocal FET Forward, Vocal Opto Smooth, Rap Vocal Aggressive, Bass Even, 808 Control,
  Acoustic Guitar, Piano Smooth

Hazır ayarların MAKEUP değerleri, tipik seviyedeki malzemede çıkış girişle aynı yükseklikte olacak şekilde ölçüldü.
Kendi kaydında THRESHOLD'u, GR metresi davulda 3–6 dB, mix bus'ta 1–3 dB gösterecek kadar ayarla.

## Notlar
- Yavaş ataklı ayarlarda (Punch, Snare Snap) vuruşun ilk anı bilerek geçer, tepe seviyesi biraz yükselebilir.
  Master'da tepe kontrolü için arkasına limiter koy.
