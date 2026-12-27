# Velvet PitchFix (tune) 1.2.0

Autotune / perde düzeltme: hafif, fark edilmeyen düzeltmeden sert robot sesine kadar. Tonu kendisi bulur, formantı korur, MIDI ile nota seçilebilir, canlı kayıt için düşük gecikmeli mod vardır.
Eski adı: Velvet Tune (eski projeler aynı eklentiyi ve aynı ayarları açar).

## Sinyal akışı
Giriş -> perde algılama (McLeod yöntemi) -> hedef nota (ton / gam ya da MIDI) -> düzeltme eğrisi (Speed, Humanize, Flex, Vibrato) -> PSOLA perde kaydırma (formant korunur) -> Çıkış

## Kontroller
| Kontrol | Aralık / varsayılan | Ne yapar | Artırınca / değiştirince ses |
|---|---|---|---|
| Preset | 17 hazır ayar | Düzeltme karakterini kurar | Ton, gam, ses aralığı ve MIDI ayarın korunur |
| Stüdyo / Canlı | Stüdyo | Gecikme modu | Stüdyo: ~39 ms, en temiz ses (mix). Canlı: ~25 ms, kayıtta dinlemek için |
| TON (Oto, C-B) | Oto | Hangi tonda düzeltileceği | Oto: söylediğin notalardan tonu kendisi bulur (birkaç saniye sonra). "Duyduğum tonu sabitle" bulunanı kilitler |
| Gam | Majör | Hangi notalara izin verileceği | Kromatik: her yarım ton. 13 gam: majör, minör, armonik/melodik minör, pentatonikler, blues, modlar, Kürdi (Frigyen), Hicaz |
| SES (İnce / Orta / Kalın) | Orta | Algılama aralığı | Sesine uygun olanı seç: kalın erkek sesi için Kalın, çok ince ses için İnce |
| MIDI ile nota seç | açık | MIDI'den basılan notalar tek izinli notalar olur | Piyano rulosunda notaları çizersen ses tam o notalara gider |
| HIZ (Retune Speed) | 0-400 ms, 20 ms | Notaya ne kadar hızlı çekileceği | 0 ms: sert robot sesi. 10-50 ms: doğal düzeltme. 100 ms+: çok hafif, sadece yön verir |
| İNSANSI (Humanize) | %0-100, %25 | Uzun notalarda düzeltmeyi yavaşlatır | Artınca uzun tutulan notalar doğal kalır, kısa notalar yine hızlı düzelir |
| FLEX (Flex-Tune) | %0-100, kapalı | Sadece doğru notaya zaten yakın kısımları düzeltir | %0: her nota düzelir. Artınca kaymalar, süslemeler, bilerek kayan blues notaları serbest kalır; %40 civarı doğal, %100 neredeyse hiç düzeltmez |
| VİBRATO (Natural Vibrato) | -100/+100, doğal | Şarkıcının kendi vibratosu | Eksi: vibrato azalır (-100 düz nota). Artı: düzeltmenin sildiği vibrato geri gelir; sert tune'da +80/+100 robot ses + doğal vibrato verir |
| MİKTAR (Amount) | %0-100, %100 | Düzeltmenin ne kadarı uygulansın | %50: notaya yarı yolda bırakır |
| TRANSPOZE | -12/+12 st | Sesi yarım ton kaydırır | -12 / +12: bir oktav |
| İNCE AYAR | -100/+100 cent | İnce kaydırma | 100 cent = yarım ton |
| FORMANT | -12/+12 st | Tınıyı (gırtlak boyunu) perdeden bağımsız değiştirir | Eksi: kalın / büyük. Artı: ince / küçük, çizgi film gibi |
| Formantı koru | açık | Perde kayınca tını yerinde kalsın | Kapalı: perdeyle birlikte tını da kayar ("sincap" etkisi) |
| TAKİP (Tracking) | 0-100, 50 | Algılamanın seçiciliği | Düşük: sadece net notalar (tık / pop azalır). Yüksek: nefesli, fısıltılı ya da gürültülü seste de takip eder |
| A4 | 430-450 Hz, 440 | Referans akort | Çoğu şarkı 440 Hz; eski kayıtlar ya da enstrümanlar farklı olabilir |

## Türlere göre başlangıç ayarları
- **Trap / melodik rap:** preset "Trap melodi" ya da "Robot (sert tune)": HIZ 0-4 ms, İNSANSI %0-10, Kromatik ya da şarkının tonu. Robot ses + doğal titreşim için VİBRATO +80.
- **Pop:** "Pop parlatma": HIZ 15-25 ms, İNSANSI %25, FLEX %20-30.
- **R&B / soul:** "R&B yumuşak" ya da "Kaymalar serbest": HIZ 40-80 ms, FLEX %50-70 (melizmalar ve kaymalar korunur).
- **Rock / balad:** "Görünmez düzeltme" ya da "Balad (yavaş, doğal)": HIZ 35-80 ms, İNSANSI %50-60, MİKTAR %85.
- **Türk müziği / arabesk:** Gam Hicaz ya da Kürdi, HIZ 25-40 ms, FLEX %40 (süslemeler serbest kalır). Koma sesleri 12 ton sistemine yuvarlanır: bilerek koma söylenen yerlerde FLEX'i yükselt.
- **Canlı sahne / kayıt:** Canlı mod, HIZ 15-25 ms.

## Hazır ayarlar
Varsayılan, Doğal, Pop parlatma, Melodik rap / trap, Robot (sert tune), R&B yumuşak, Canlı sahne, Bir oktav kalın, Çizgi film sesi, Kalın tını (formant), Görünmez düzeltme (yavaş + flex), Kaymalar serbest (yüksek flex), Sert tune, vibrato kalsın, Düz notalar (vibratosuz), Nefesli ses (rahat takip), Balad (yavaş, doğal), Trap melodi.

## İpuçları ve sık hatalar
- Tonu bilmiyorsan Oto'da bırak, şarkıyı 5-10 saniye çal, "Duyduğum tonu sabitle"ye bas.
- Sert tune'da notalar arasında "pır pır" geçiş oluyorsa yanlış tondasındır ya da gam çok geniştir: tonu kontrol et, gerekirse MIDI ile notaları çiz.
- Vibrato düzeltilip ses "düz ve yapay" geliyorsa İNSANSI'yı artır ya da VİBRATO'yu +40/+60 yap.
- Fısıltı ve nefesli bölümlerde tık oluyorsa TAKİP'i düşür; nefesli seste notalar kaçıyorsa TAKİP'i artır.
- Mix'te Stüdyo modunu kullan; FL Studio gecikmeyi otomatik telafi eder. Kayıtta dinlerken Canlı moda geç.
- s, ş, t gibi ötümsüz sesler ve nefesler hiç değiştirilmeden geçer.
