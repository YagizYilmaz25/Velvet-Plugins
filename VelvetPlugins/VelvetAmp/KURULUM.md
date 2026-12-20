# Velvet Amp – Kurulum ve Kullanım

Gitarını ses kartına tak, bilgisayarın amfi olsun. Hem **tek başına çalışan program** (Velvet Amp.exe) hem de
FL Studio içinde **VST3 eklenti** olarak çalışır.

## İçinde ne var
- **239 ton:** 231 gerçek amfi ve pedal kaydı (Neural Amp Modeler) ve 8 Velvet gitar amfi modeli. Kayıtlar NAM topluluğundan,
  otomatik kalite taramasından geçirildi (kararlılık, gürültü, tekrarlar elendi). Her kaydın sesi aynı seviyeye
  getirildi; tarayıcıda gezerken ses patlamaz.
- **Pedalbord (amfiden önce):** Velvet Wah, Velvet Comp (sustainer), Drive pedalı (Velvet Overdrive / Distortion / Fuzz ya da Klon, TS9, HM-2, SD-1, OD808... pedal kayıtları), Germanium OD, Velvet Vibe ve 7 bantlı Velvet grafik EQ pedalı.
- **FX loop (kabinden sonra, stereo):** Velvet Chorus, Velvet Rotary, Velvet Tremolo, Velvet Delay ve Velvet Reverb pedalları. Her pedal gerçek bir pedal gibi görünür: knoblar, LED ve basılan ayak anahtarı.
- **Kabin:** 6 gitar kabini (4x10 Tweed ve 4x12 Hi-Power dahil), 3 mikrofon, konum ve uzaklık; ya da kendi IR dosyan. Kabini zaten içinde olan kayıtlarda
  kabin bölümü otomatik kapanır (AUTO BYPASS).
- **Gate, akort aleti (TUNER), Delay, Reverb.** 31 hazır rig.

## İlk açılış (Velvet Amp.exe)
1. Başlat menüsü → **Velvet Amp**. İlk açılışta ses ayarları penceresi açılır.
2. **Audio device type:** ses kartının **ASIO** sürücüsünü seç (Focusrite USB ASIO, Behringer UMC ASIO vb.).
   ASIO yoksa **Windows Audio (Exclusive Mode)** seç.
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
Kayıtlar GPL v3 ile dağıtılır (Captures\COPYING.txt, CREDITS.txt). Amfi/pedal adları yalnızca kaydedilen cihazı
tanımlar; markaların sahipleri bu ürünle ilişkili değildir. Diğer bileşenler: THIRD-PARTY-NOTICES.txt.
ASIO is a registered trademark of Steinberg Media Technologies GmbH.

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

## Tweed 50 amfisi ve Batuhan Mutlugil tonları (1.4.0)
- **Tweed 50**: 4 adet EL84 lambalı, 50 watt'lık tweed kaplı combo tarzı yeni Velvet amfi modeli. Erken ve dokunuşa duyarlı
  kırılır, üst ortaları parlaktır; MASTER açıldıkça güç lambaları sıkışıp sesi doldurur. Yanına **4x10 Tweed** kabini geldi.
- Yeni pedallar: **Comp** (SUSTAIN, TONE, BLEND, LEVEL; BLEND temiz sesi geri karıştırır), **Germanium OD** (germanyum
  transistör ve diyotlu, yumuşak ve sıcak overdrive), **Vibe** (univibe tarzı; Chorus ya da Vibrato modu) ve FX loop'ta **Tremolo**
  (SHAPE yumuşak dalgadan sert kesmeye gider). Tarayıcıdaki Velvet sekmesinden de açılıp kapatılırlar.
- Hazır ayarlar: **Batuhan Clean**, **Batuhan Crunch**, **Batuhan Solo**, **Batuhan Vibe**. Duman'dan Batuhan Mutlugil'in
  Telecaster + Peavey Classic 50 düzenini örnek alır: Tube Screamer amfiyi itmek için (Overdrive pedalı), solo için Germanium OD,
  kompresör, analog delay ve vibe. Telecaster'ın köprü manyetiği için ayarlandı; neck manyetiğinde TREBLE'ı biraz aç.
  Ekipman bilgisi röportajlardan ve hayran fotoğraflarından derlendi; marka adları yalnızca örnek alınan cihazı tanımlar.

## Sakin "Bu Defa" tonu (1.4.1)
- Hazır ayarlar: **Sakin Bu Defa** ve **Sakin Bu Defa Final**. Şarkının kaydı ölçülerek çıkarıldı: temize yakın Clean amfi,
  2x12 Blue kabin, gövde 180-250 Hz'de, tiz 5 kHz civarında yumuşar, hafif oda yankısı. **Final**, şarkının son bölümü için
  hafif bir Overdrive ekler.
- Kayıtta aynı parti iki kez çalınıp tam sola ve tam sağa açılmış; aynı sesi almak için partiyi iki kez kaydet.
- Grubun ekipmanı hiçbir yerde yazılı değil; amfi ve gitar seçimi ölçümden yapılan bir tahmindir.

## Comfortably Numb ve Blackbird solo tonları (1.5.0)
- Yeni Velvet amfi modelleri: **Custom 100** (70'lerin 100 watt'lık İngiliz kafası, 4 adet EL34; çok temiz ve yüksek kalır,
  bozmayı önündeki fuzz yapar), **Blue Lead** (butik Amerikan lead kanalı; pürüzsüz, sıkışmış ve uzun sustain) ve
  **German Lead** (Alman dört kanallı kafanın lead kanalı; çok sıkı bas, dolgun üst orta). Yanına **4x12 Hi-Power** kabini geldi
  (yüksek güçlü 12 inç hoparlörler; derin, düz ortalar, yumuşak tiz).
- Yeni pedallar: **Wah** (pedalbordun başında; PEDAL konumu, MODE ile Pedal ya da Auto, Auto'da SENS pena vuruşuna ne kadar
  açılacağını, WIDTH rezonansın genişliğini ayarlar. Pedal modunda PEDAL knobunu FL Studio'dan otomasyonla ya da MIDI ayak
  pedalıyla oynatabilirsin) ve FX loop'ta **Rotary** (dönen hoparlör kabini; Slow / Fast, hız değişince gerçek kabin gibi
  yavaş hızlanır, MIX ile kuru sese karışır).
- **Comfortably Numb Solo 1** ve **Solo 2**: David Gilmour'un The Wall kaydındaki düzenini örnek alır. Stratocaster, Muff tarzı
  fuzz (Fuzz pedalı), sustainer, Custom 100 ve 4x12 Hi-Power, düşük karışık dönen hoparlör, 370 ms civarında sessiz bir delay.
  Solo 1 neck + köprü manyetik birlikte, Solo 2 yalnız köprü manyetiği için ayarlandı.
- **Blackbird Kennedy Solo** ve **Blackbird Tremonti Solo**: Alter Bridge'in Blackbird solosunda önce Myles Kennedy (German Lead),
  sonra Mark Tremonti (Blue Lead) çalar. İkisi de humbucker köprü manyetiği için ayarlandı. Tremonti'de Wah hazır ama kapalı;
  istersen ayak anahtarıyla aç.
- Ekipman röportajlardan ve gitar sitelerinden derlendi. Blackbird'deki delay, boost ve wah ayarları onların canlı düzenlerinden
  yapılan tahmindir, şarkı için yazılı değil. Marka adları yalnızca örnek alınan cihazı tanımlar.
