# Velvet Overdrive (eski adı Velvet Drive) – Kurulum ve Kullanım

Elektro gitar için tam bir rig: **pedal → lambalı amfi → kabin**, önünde noise gate. Synth, bas ve davula
distortion vermek için de kullanılır.

## Kurulum
`Velvet Plugins Setup.exe` dosyasını çalıştır, **Velvet Drive** kutusu işaretli olsun.
FL Studio: **Options > Manage plugins > Find installed plugins** → gitar kanalının Mixer insert'üne **Velvet Overdrive**
(dosya adı hâlâ Velvet Drive.vst3; eski projeler aynen açılır).
Gitarı ses kartının **Hi-Z / Instrument** girişine bağla (ses kartında "INST" düğmesi varsa aç).

## Bölümler
- **INPUT & GATE**: INPUT (gelen ses seviyesi; gitarın çok zayıf ya da çok güçlüyse buradan ayarla), TIGHT (bas
  amfiye girmeden kesilir; metal için 90–160 Hz sıkı ve net yapar), GATE (çalmadığında uğultuyu keser) ve RELEASE.
- **PEDAL**: Off, **Overdrive** (orta frekansı öne çıkaran yeşil overdrive tarzı), **Distortion** (op-amp'lı sert distortion),
  **Fuzz** (duvar gibi kalın fuzz; BIAS açıldıkça "çatırdayan" fuzz). DRIVE, TONE, LEVEL.
  İpucu: metal için Overdrive'ı DRIVE 0, LEVEL +6 dB yapıp yüksek gain'li amfiye sür.
- **AMP**: **Clean** (Amerikan temiz), **Crunch** (60'ların İngiliz rock'ı), **Lead** (80'lerin İngiliz solo kanalı),
  **Modern** (yüksek gain'li metal), **Tweed 50** (EL84'lü çan gibi crunch), **Custom 100** (büyük temiz alanlı 100 W),
  **Blue Lead** (yumuşak, uzun sustain'li lead), **German Lead** (sıkı alt, kalın orta), **Iron Dual** (gevşek dev alt, derin orta çukuru),
  **Red Thrash** (beş kademe, çok sıkı thrash), **Steel Modern** (düşük akort için ultra sıkı). GAIN, BASS / MIDDLE / TREBLE (gerçek amfi ton devresi gibi birbirini etkiler),
  PRESENCE, MASTER (güç lambalarını zorlar), SAG (sert vuruşlarda lamba amfisi gibi hafif sıkışma), DEPTH (alt "göğüs" vuruşu), BRIGHT.
  Güç düğmesi kapalıysa sadece pedal çalışır (gerçek amfiye ya da başka bir amfi eklentisine göndermek için).
- **CABINET**: 1x12 Open, 2x12 Blue, 4x12 Green, 4x12 V-Type, 4x10 Tweed, 4x12 Hi-Power, 4x12 Oversize V ya da **User IR**
  (LOAD IR ile kendi .wav IR dosyan). Mikrofon: Dynamic, Ribbon, Condenser ve ikinci mikrofon (MIC 2 karışımı, stüdyodaki gibi).
  MIC POSITION (merkez = parlak, kenar = koyu), DISTANCE (uzaklaştıkça bas azalır, oda rengi gelir), LOW CUT / HIGH CUT (kayıt sonrası temizlik).
- **OUTPUT**: MIX (paralel distortion: synth ve davulda %40–60 dene), OUTPUT.
- **QUALITY**: 4x / 8x / 16x oversampling. 8x varsayılan; 16x en temiz, mix render için.

## Hazır ayarlar (24)
Default Crunch, Glass Clean, Edge of Breakup, Blues Overdrive, Vintage British Crunch, Classic Rock Lead, 80s Hair Lead, Modern Metal,
Djent Tight, Thrash Scoop, Grunge Distortion, Fuzz Wall, Sputter Fuzz, Synth Grit, Bass Drive, Lo-Fi Room Crunch ve 1.2.0 ile gelen
Tight Thrash Rhythm, Modern Metal Wall, Low Tuned Djent, Doom Sludge, Arena Rock Rhythm, Shred Lead, Chimey EL84 Crunch, Stoner Fuzz.
Bütün hazır ayarlar ölçülerek aynı seviyeye getirildi (aynı çalışta yaklaşık -16 LUFS).

## 1.2.0'da düzelenler
- FL Studio projesi açılınca eklentinin kayıtlı ayarları hazır ayarla eziliyordu; artık kayıtlı ayarla açılır.
- Amfi, pedal türü ya da kalite değiştirilince ses tık yapıyordu; artık kısa bir geçişle tıksız değişir.
- Mono gitar stereo kanalda ise bir kez işlenir: işlemci yükü yarıya indi. Küçük ses bloklarında yük 4 kat azaldı.

## Ölçülen değerler
- Aliasing (3,7 kHz sinüs, Lead amfi + overdrive, en zor test): 4x'te −67 dB, 8x'te −71 dB
- Gain düğmesi: Clean'de %1 → %13, Crunch'ta %6 → %36 harmonik bozulma (gerçek amfilerdeki gibi kademeli)
- Amfi modelleri arasında ses seviyesi farkı 2 dB içinde
- Gate: çalmayı bıraktıktan sonra gürültü −44 dB'den −99 dB'ye iner
- Gecikme: 4–5 örnek (0,1 ms), FL Studio'ya bildirilir
- CPU (en ağır ayar, stereo): 8x'te tek çekirdeğin yaklaşık %5'i

Kabin sesleri hiçbir kayıttan alınmadı; hoparlör ve mikrofonun akustik özelliklerinden hesaplanır.
