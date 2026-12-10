# Velvet Drive – Kurulum ve Kullanım

Elektro gitar için tam bir rig: **pedal → lambalı amfi → kabin**, önünde noise gate. Synth, bas ve davula
distortion vermek için de kullanılır.

## Kurulum
`Velvet Plugins Setup.exe` dosyasını çalıştır, **Velvet Drive** kutusu işaretli olsun.
FL Studio: **Options > Manage plugins > Find installed plugins** → gitar kanalının Mixer insert'üne **Velvet Drive**.
Gitarı ses kartının **Hi-Z / Instrument** girişine bağla (ses kartında "INST" düğmesi varsa aç).

## Bölümler
- **INPUT & GATE**: INPUT (gelen ses seviyesi; gitarın çok zayıf ya da çok güçlüyse buradan ayarla), TIGHT (bas
  amfiye girmeden kesilir; metal için 90–160 Hz sıkı ve net yapar), GATE (çalmadığında uğultuyu keser) ve RELEASE.
- **PEDAL**: Off, **Overdrive** (Tube Screamer tarzı orta frekans vurgulu), **Distortion** (RAT tarzı sert),
  **Fuzz** (Big Muff tarzı duvar gibi; BIAS açıldıkça "çatırdayan" fuzz). DRIVE, TONE, LEVEL.
  İpucu: metal için Overdrive'ı DRIVE 0, LEVEL +6 dB yapıp yüksek gain'li amfiye sür.
- **AMP**: **Clean** (Fender tarzı temiz), **Crunch** (Plexi tarzı rock), **Lead** (JCM800 tarzı solo),
  **Modern** (yüksek gain'li metal). GAIN, BASS / MIDDLE / TREBLE (gerçek amfi ton devresi gibi birbirini etkiler),
  PRESENCE, MASTER (güç lambalarını zorlar), SAG (sert vuruşlarda lamba amfisi gibi hafif sıkışma), BRIGHT.
  Güç düğmesi kapalıysa sadece pedal çalışır (gerçek amfiye ya da başka bir amfi eklentisine göndermek için).
- **CABINET**: 1x12 Open, 2x12 Blue, 4x12 Green, 4x12 V-Type ya da **User IR** (LOAD IR ile kendi .wav IR dosyan).
  Mikrofon: Dynamic, Ribbon, Condenser. MIC POSITION (merkez = parlak, kenar = koyu), DISTANCE (uzaklaştıkça bas azalır, oda rengi gelir).
- **OUTPUT**: MIX (paralel distortion: synth ve davulda %40–60 dene), OUTPUT.
- **QUALITY**: 4x / 8x / 16x oversampling. 8x varsayılan; 16x en temiz, mix render için.

## Hazır ayarlar (16)
Glass Clean, Edge of Breakup, Blues Screamer, Plexi Crunch, Classic Rock Lead, 80s Hair Lead, Modern Metal,
Djent Tight, Thrash Scoop, Grunge Rat, Fuzz Wall, Sputter Fuzz, Synth Grit, Bass Drive, Lo-Fi Room Crunch ve Default Crunch.

## Ölçülen değerler
- Aliasing (3,7 kHz sinüs, Lead amfi + overdrive, en zor test): 4x'te −67 dB, 8x'te −71 dB
- Gain düğmesi: Clean'de %1 → %13, Crunch'ta %6 → %36 harmonik bozulma (gerçek amfilerdeki gibi kademeli)
- Amfi modelleri arasında ses seviyesi farkı 2 dB içinde
- Gate: çalmayı bıraktıktan sonra gürültü −44 dB'den −99 dB'ye iner
- Gecikme: 4–5 örnek (0,1 ms), FL Studio'ya bildirilir
- CPU (en ağır ayar, stereo): 8x'te tek çekirdeğin yaklaşık %5'i

Kabin sesleri hiçbir kayıttan alınmadı; hoparlör ve mikrofonun akustik özelliklerinden hesaplanır.
