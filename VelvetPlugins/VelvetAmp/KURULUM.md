# Velvet AmpRig (eski adı Velvet Amp) – Kurulum ve Kullanım

Gitarını ses kartına tak, bilgisayarın amfi olsun. Hem **tek başına çalışan program** (Velvet Amp.exe) hem de
FL Studio içinde **VST3 eklenti** olarak çalışır.

## İçinde ne var
- **Kendi amfileri:** 11 Velvet elektro gitar amfi modeli, 3 akustik gitar amfisi ve BassPick bas amfisi. 59 hazır ayarın hepsi bunlarla çalar.
- **İsteğe bağlı ek: AmpRig Kayıt Paketi.** NAM (Neural Amp Modeler) topluluğunun kaydettiği 231 gerçek amfi ve pedal. Velvet Hub'da ayrı bir
  indirmedir; kurunca tarayıcıda çıkar. Kayıtlar otomatik kalite taramasından geçirildi, sesleri aynı seviyeye getirildi.
- **Pedalbord (amfiden önce):** Velvet Wah, Velvet Comp (sustainer), Drive pedalı (Velvet Overdrive / Distortion / Fuzz ya da topluluğun pedal kayıtları), Germanium OD, Velvet Vibe ve 7 bantlı Velvet grafik EQ pedalı.
- **FX loop (kabinden sonra, stereo):** Velvet Chorus, Velvet Rotary, Velvet Tremolo, Velvet Delay ve Velvet Reverb pedalları. Her pedal gerçek bir pedal gibi görünür: knoblar, LED ve basılan ayak anahtarı.
- **Kabin:** 7 gitar kabini (4x10 Tweed, 4x12 Hi-Power ve 4x12 Oversize V dahil), 3 mikrofon ve ikinci mikrofon karışımı, konum, uzaklık, low/high cut; ya da kendi IR dosyan. Kabini zaten içinde olan kayıtlarda
  kabin bölümü otomatik kapanır (AUTO BYPASS).
- **Gate, akort aleti (TUNER), Delay, Reverb.** 47 hazır rig.

## İlk açılış (Velvet Amp.exe)
1. Başlat menüsü → **Velvet Amp**. İlk açılışta ses ayarları penceresi açılır.
2. **Audio device type:** **Windows Audio (Exclusive Mode)** seç (en düşük gecikme). ASIO sürücüsünü kullanmak istersen
   AmpRig'i FL Studio içinde eklenti olarak aç.
3. **Input:** gitarın takılı olduğu giriş (genelde Input 1). **Output:** kulaklık / hoparlör çıkışı.
4. **Sample rate: 48000 Hz** (kayıtlar 48 kHz'de yapıldı; başka hızda da çalışır, otomatik çevrilir).
5. **Buffer size: 64 ya da 128** (düşük = daha az gecikme; cızırtı olursa 256 yap).
6. Ses kartında **INST / Hi-Z** düğmesi varsa aç. Programda INPUT bloğunda girişi seç ve sert çaldığında
   IN göstergesi ortaya gelecek şekilde INPUT'u ayarla.
Ayarları sonradan değiştirmek için pencerenin sol üstündeki **Options → Audio/MIDI Settings**.

## Kullanım
- Soldaki **TONE BROWSER**: Clean / Crunch / High Gain / Pedal sekmeleri ya da arama. Tıkla, yüklensin.
- Ortadaki zincir: **INPUT → PEDALS → AMP → CABINET → FX LOOP → OUTPUT**. Bir bloğa tıkla, ayarları altta açılır.
- PEDALS ve FX LOOP'ta pedalı açıp kapatmak için alttaki **ayak anahtarına** tıkla (LED yanar). Drive pedalında **TYPE** knobu türü değiştirir.
- Kayıt (capture) seçiliyken **GAIN** kaydı ne kadar sert sürdüğünü, BASS/MIDDLE/TREBLE/PRESENCE amfi sonrası
  EQ'yu, **MASTER** çıkış seviyesini ayarlar.
- **Kendi kayıtların:** TONE3000'den indirdiğin .nam dosyalarını **Belgeler\Velvet Amp\Captures** klasörüne koy
  (tarayıcıdaki OPEN MY CAPTURES FOLDER), sonra **RESCAN**. "User" sekmesinde çıkarlar.

## Gereksinimler
Windows 10/11 64-bit, **AVX2 destekli işlemci** (Intel 4. nesil / 2013 ve sonrası, AMD Ryzen ve sonrası).
Kayıt başına işlemci kullanımı genelde %2–5.

## Lisanslar
AmpRig'in yapımında kullanılan parçaların lisansları kurulumdaki **Lisanslar** klasöründe ve Velvet Hub menüsündeki
**Lisanslar** satırındadır. Kayıt Paketi ayrıdır ve GNU GPL v3 ile dağıtılır (paketteki COPYING.txt, CREDITS.txt); amfi ve pedal
adları yalnızca kaydedilen cihazı tanımlar, markaların sahipleri bu ürünle ilişkili değildir.

## Kayıt Paketi ve projelerin
- AmpRig 2.1.0 ya da daha eskisini kullandıysan kayıtlar bilgisayarında zaten var ve güncellemede silinmez; projelerin aynı sesle açılır.
- Kayıt kullanan bir projeyi paketin olmadığı bir bilgisayarda açarsan AmpRig eksik kaydın adını yazar ve o amfi susar.
  Paketi Velvet Hub'dan kurup tarayıcıdaki **RESCAN**'e bas, ses geri gelir. Projeyi bu haldeyken kaydetmen kaydın adını silmez.
- AmpRig'i kaldırırsan paket de kalkar.

## BassPick bas amfisi
- AMP bölümünde **BassPick**'i seç (ya da tarayıcıda Velvet / Bass sekmesi). Kabin kendiliğinden **8x10 Bass**'a geçer; **1x15 Bass** da var.
- **Vintage**: sıcak tüplü kafa, dolgun alt-orta. **Modern**: temiz, sıkı ve parlak (slap için). **Grit**: yalnızca 160 Hz üstü bozulur, bas temiz kalır.
- MID frekansı 220 Hz / 450 Hz / 800 Hz / 1.6 kHz / 3 kHz arasında seçilir. **DI BLEND** temiz bas sinyalini karıştırır. ULTRA HI en üst tizleri açar.
- Hazır ayarlar: BassPick Vintage, BassPick Modern Slap, BassPick Grit, BassPick 1x15 Dub.

## Kendi setupların (uygulamada ve FL Studio'da aynı)
- Üstteki preset çubuğunda isme tıkla: **Save Setup...** ile o anki ayarı adını vererek kaydet. Kayıtlar
  `Belgeler\Velvet Amp\Setups` klasörüne `.vasetup` olarak gider; hem Velvet Amp.exe'de hem DAW'daki eklentide
  **MY SETUPS** altında listelenir. Oklar önce hazır ayarları, sonra kendi setuplarını gezer.
- **Load Setup File...**: başka yerdeki bir setup dosyasını açar. Eski sürümde uygulamanın *Options > Save current state...*
  menüsüyle kaydettiğin dosyalar da açılır; açılan dosya bir kez Setups klasörüne kopyalanır, sonra listede görünür.
- **Load Last Standalone Setup**: Velvet Amp.exe'yi en son kapattığındaki ayarı eklentiye getirir.
- 1.3.1'den itibaren eski setupların kendiliğinden gelir: Amp ilk açıldığında, uygulamanın *Save current state...* ile
  kaydettiğin klasördeki setuplar ve uygulamanın son ayarı (**Uygulamadaki son ayar**) bir kez MY SETUPS'a eklenir.
  Sonradan tekrar aratmak için menüde **Find Old Setups** var.
- FL Studio projesini açınca eklenti kayıtlı ayarıyla açılır; hazır ayara geri dönmez.

## Tweed 50 amfisi ve Anadolu rock tonları (1.4.0)
- **Tweed 50**: dört EL84'lü, 50 W'lık, üç kademeli lead kanallı tweed kaplı kombo tarzı. Erken bozulur, vuruşa duyarlı kalır,
  üst ortalarda parlaklık; güç lambaları zorlanınca sıkışır. Kabin: **4x10 Tweed**.
- Hazır ayarlar: **Anadolu Rock Clean**, **Anadolu Rock Crunch**, **Anadolu Rock Solo**, **Anadolu Rock Vibe**. Tek bobinli köprü
  manyetiği için ayarlandı; Comp, TS tarzı itiş, Germanium OD, analog delay, vibe ve tremolo pedalları kullanılır.

## Açık akorlar (1.4.1)
- **Ringing Chords Clean** ve **Ringing Chords Drive**: temize yakın Clean amfi, 180-250 Hz gövde, 4-5 kHz üstü yumuşak düşüş,
  hafif oda. İki kez kaydedip sola ve sağa açarak çalın. Drive, şarkının yüksek bölümleri için hafif overdrive ekler.

## Süzülen fuzz soloları ve arena rock leadleri (1.5.0)
- Yeni amfiler: **Custom 100** (70'lerin İngiliz 100 W kafası, büyük temiz alan), **Blue Lead** (Amerikan butik lead kanalı,
  yumuşak ve uzun sustain), **German Lead** (Alman 4 kanallı kafanın lead kanalı, sıkı alt, kalın orta). Kabin: **4x12 Hi-Power**.
- Yeni pedallar: **Wah** (pedalbordun başında, Pedal ya da Auto) ve **Rotary** (FX loop'ta, Slow/Fast).
- **Floating Solo Warm / Bright**: Muff tarzı fuzz + sustainer, temiz 100 W kafa, düşük karışımlı rotary ve uzun delay.
- **Arena Rock Lead / Lead Smooth**: köprü humbucker için, German Lead ve Blue Lead amfileriyle.

## Velvet Citadel 2.0.0 (eski adı Velvet Amp)
- Program artık **Velvet Citadel** adıyla görünür. Dosya adları değişmedi (Velvet Amp.exe, Velvet Amp.vst3, Belgeler\Velvet Amp\...),
  eski FL Studio projeleri ve kayıtlı setuplar aynen açılır ve aynı sesi verir.
- **Üç yeni yüksek kazançlı amfi**: **Iron Dual** (çift doğrultmaçlı modern kanal tarzı: gevşek, dev alt, derin orta çukuru,
  kremsi doyum), **Red Thrash** (beş kademe, iki soğuk bias'lı kademe: palm-mute'lar anında durur, üst ortalar ısırır, alt sıkı),
  **Steel Modern** (düşük akort için çağdaş, çok sıkı yüksek kazanç, daha net tizler).
- **Yeni kabin: 4x12 Oversize V** (modern metalin klasik büyük kapalı 4x12 kabini: derin ama gümbürdemeyen alt, 2-3 kHz netlik).
- **DEPTH** (amfi bölümü): güç amfisinin alt "göğüs" vuruşu. 5 = amfinin kendi değeri; açınca alt dolgunlaşır, kısınca sıkılaşır.
- **Çift mikrofon**: MIC 2 seçimi ve **MIC 2 BLEND** (ör. dinamik + ribbon, stüdyodaki gibi). Karışım ses seviyesini değiştirmez.
- **LOW CUT / HIGH CUT** (kabin bölümü): kayıt sonrası temizlik. Metal ritimler için yaklaşık 90 Hz ve 9 kHz iyi bir başlangıç.
- **Tıksız geçiş**: amfi modeli, drive pedal türü ve kalite değiştirilince ses artık tık yapmaz (çok kısa, 15 ms'lik bir geçiş).
- **Aynı seviyede presetler**: bütün hazır ayarlar ölçülerek eşitlendi (aynı çalışta yaklaşık -16 LUFS, aralarında 0,5 dB'den az fark).
- **16 yeni hazır ayar**: Tight Thrash Rhythm, Modern Metal Wall, Low Tuned Djent, Metalcore Lead, Classic Thrash Scoop, Doom Sludge,
  Arena Rock Rhythm, Hard Rock Crunch, Nu Metal Drop, Shred Lead, Post Rock Swell, Indie Jangle Clean, Funk Rhythm Clean,
  Blues Rock Lead, Grunge Wall, Stoner Fuzz. Hazır ayar adlarında sanatçı ya da şarkı adı yok, tarz adları var.
- Küçük ses bloklarında (FL Studio otomasyon sırasında bloğu böler) işlemci yükü 10 kat azaldı.

## Velvet AmpRig 2.1.0 (eski adlar: Velvet Amp, Velvet Citadel)
- Program artık **Velvet AmpRig** adıyla görünür. Dosya adları yine değişmedi, eski projeler ve setuplar aynı sesle açılır.
- **Akustik gitar için üç amfi**: **Acoustic Clear** (şeffaf, çok yüksek headroom, düz ses), **Acoustic Wood** (sıcak, biraz
  dolgun alt orta, yumuşak tiz), **Acoustic Tube** (tüp ön amfili akustik amfi: hafif doygunluk ve sıkıştırma, GAIN'i açınca
  yumuşakça kırılır). Bu amfilerde PRESENCE düğmesi **AIR** (11 kHz üstü hava), SAG düğmesi **COMP** (kompresör miktarı),
  DEPTH düğmesi **BODY RES** olur: 120 Hz civarındaki gövde gümlemesini artırır ya da kısar (sahnede feedback ve gümleme için kısın).
- **Pickup düzeltmesi (Input bölümü)**: akustik gitarın eşik altı **piezo** manyetiği gövdenin sesini ve havasını almaz, ortada
  burundan gelen bir "vak" sesi verir. Gitarının gövde tipini seç: **Piezo Dread**, **Piezo Small**, **Piezo Jumbo**, **Piezo Nylon**
  (klasik gitar). AmpRig gövde rezonanslarını ekler, vak sesini ve sert tizleri yumuşatır, telin havasını geri getirir.
  **Magnetic > Acoustic** elektro gitarı akustik gitar gibi çaldırır. **BODY** düğmesi düzeltmenin ne kadar uygulanacağını
  ayarlar (0 = hiç, 100 = tamamı); ses seviyesi değişmez. Kapalıyken (No Pickup Fix) eski ses birebir aynıdır.
- **İki akustik kabin**: **Acoustic 1x8 + Tweeter** ve **Acoustic 2x8 Wide** (tam aralık, düz). En iyisi kondansatör mikrofonla;
  kabini kapatırsan doğrudan DI sesi alırsın.
- Akustik amfi seçince kabin kendiliğinden akustik kabine geçer (elektro amfiye dönünce gitar kabinine).
- **12 akustik hazır ayar**: Studio Strum Acoustic, Fingerstyle Intimate, Big Jumbo Strum, Nylon Bossa Warm, Live Stage Acoustic,
  Tube Acoustic Warmth, Folk Ballad Fingerpick, Ambient Acoustic Shimmer, Electric To Acoustic, Pop Ballad Acoustic DI,
  Campfire Wood, Slide Acoustic Blues. Hepsi diğerleriyle aynı seviyede (yaklaşık -16 LUFS).
- Kayıtlı bir proje açılınca kabin artık kendiliğinden değişmez (projedeki kabin aynen kalır).
