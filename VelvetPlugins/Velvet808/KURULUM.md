# Velvet 808 Bass (eski adı: Velvet 808) – 808 bas

Rap, trap, drill, phonk ve pop için 808 bas: tek ses (mono), kayan notalar (glide / slide), iki aşamalı perde vuruşu,
telefon hoparlöründe de duyulan harmonikler, yedi tip aliasing'siz distortion, temiz ve mono kalan sub, glue kompresör
ve tavanlı clipper. 50 hazır ses var (1.x'in 14 sesi aynı sırada ve aynı seste).

## Kurulum
Velvet Hub → **Velvet 808 Bass** → Kur. Dosya adı değişmedi (`Velvet 808.vst3`), bu yüzden eski FL Studio projelerin
aynı eklentiyi ve aynı ayarları açar. FL Studio'da **Options → Manage plugins → Find installed plugins**,
sonra Channel Rack'e **Velvet 808 Bass**'yı ekle ve piano roll'da çal.

## Slide (glide) nasıl yapılır
- **GLIDE: Legato** (varsayılan): bir nota çalarken ikinci notaya basarsan ses kayarak oraya gider ve yeniden vurmaz.
  FL Studio piano roll'da iki notayı biraz **üst üste bindir**: ikinci nota kayar. Ayrı duran notalar normal vurur.
- **Always**: önceki nota hâlâ çınlıyorsa her yeni nota oradan kayarak başlar. **Off**: kayma yok.
- **GLIDE** düğmesi kaymanın süresidir. İkinci sayfada **GLIDE CURVE** (Linear / Exp / S-Curve) kaymanın biçimini,
  **GLIDE TIMING** (Time / Rate) süreyi kayış başına mı, oktav başına mı sayacağını seçer.

## İki sayfa
- **MAIN**: gövde (tune, punch, click, tail drop), zarf ve glide, distortion ve çıkış.
- **SHAPE & MIX**: dalga formu, harmonikler, oktav katmanı, ikinci perde inişi (sigh), velocity bağlantıları,
  Keep Sub Clean (altı temiz kalan distortion), stereo genişlik (yalnız tizlerde), glue, clipper, tavan ve low cut.

Her düğmenin üstüne fareyi getirince kısa bir Türkçe açıklama çıkar. Ayrıntılı kılavuz: Velvet kılavuzunda **Velvet 808 Bass** bölümü.

## Notlar
- 808'i şarkının tonuna akort et; ekrandaki nota ve Hz göstergesi yardımcı olur.
- Distortion 4 kat doğrusal fazlı oversampling ve ADAA ile çalışır; gecikme 38 örnektir ve FL Studio'ya bildirilir.
- Çıkışta tavanlı bir clipper var: OUTPUT'u ne kadar açarsan aç, ses CEILING'i (varsayılan -0.3 dB) geçmez.
