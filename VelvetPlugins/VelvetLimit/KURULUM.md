# Velvet Limit – Master limiter ve LUFS ölçer

Şarkının son halini (master) yükseltir ve tepeleri seçtiğin tavanın (true peak, dBTP) altında tutar.
Yanında EBU R128 / ITU-R BS.1770 LUFS ölçer var: Spotify, Apple Music, YouTube gibi platformların şarkını
ne kadar kısacağını gösterir. **AUTO** düğmesi şarkını dinler ve GAIN'i hedefe göre kendisi ayarlar.

## Kurulum
Velvet Hub → **Velvet Limit** → Kur. FL Studio'da **Options → Manage plugins → Find installed plugins**,
sonra **Master** kanalının mixer insert'lerinde en sona (son eklenti olarak) ekle.

## Hızlı kullanım (Spotify seviyesine getirmek)
1. TARGET menüsünden platformu seç (ör. **Spotify (-14 LUFS)**).
2. Şarkıyı çal (en yüksek bölümü ya da tamamını), **AUTO**'ya bas.
3. En az 5 saniye (ideali şarkının tamamı, en fazla 3 dakika) dinlettikten sonra **FINISH**'e bas.
4. Velvet Limit dinlediği sesi arka planda limiter'dan geçirerek dener ve GAIN'i hedef LUFS'a göre ayarlar.
   Platform daha düşük bir tavan öneriyorsa (Spotify Loud: -2 dBTP) CEILING'i de indirir. Sonucu altta yazar.
5. Şarkıyı baştan sona çal: büyük **INTEGRATED** değeri hedefe 1 LU yakınsa yeşil olur.

## Hedefler
| Hedef | LUFS | Önerilen tavan |
|---|---|---|
| Spotify | -14 | -1 dBTP |
| Spotify Loud | -11 | -2 dBTP |
| Apple Music | -16 | -1 dBTP |
| YouTube, Amazon Music, Tidal | -14 | -1 dBTP |
| Deezer | -15 | -1 dBTP |
| Club / Loud (platform hedefi değil, yüksek master) | -9 | -1 dBTP |
| Podcast | -16 | -1 dBTP |

Spotify kendi sayfasında: normal ayar -14 LUFS, Loud -11, Quiet -19; true peak -1 dBTP'nin altında,
şarkı -14 LUFS'tan yüksekse -2 dBTP'nin altında olsun diyor. Diğer platformların değerleri iZotope'un platform tablosundan.
Hedeften yüksek bir şarkıyı platform kısar: daha yüksek duyulmaz, sadece daha sıkıştırılmış duyulur.

## Kontroller
- **GAIN**: limiter'a giren ses (-12 … +24 dB). Ses yükseldikçe limiter daha çok bastırır.
- **CEILING**: çıkışın aşamayacağı tepe, -3 … 0 dBTP (varsayılan -1).
- **RELEASE**: bastırmanın ne hızla bırakılacağı. **AUTO RELEASE** açıkken kısa vuruşlarda hızlı, uzun bölümlerde yavaş bırakır (pompalama azalır).
- **STYLE**: Transparent (5 ms önden bakma, en temiz), Balanced (3 ms), Punchy (1.5 ms, vuruşlar daha canlı), Aggressive (0.7 ms, en yüksek ses).
- **CLIP**: limiter'dan önce 4 kat örneklemeli yumuşak clipper. Davul vuruşlarının en sivri ucunu traşlar; daha yüksek, yoğun master için. 0 = kapalı.
- **STEREO LINK**: %100'de iki kanal birlikte bastırılır (stereo görüntü kaymaz). Düşürünce kanallar ayrı bastırılır.
- **TRUE PEAK**: açıkken tepeler örneklerin arasında da (8 kat) aranır. Kapalıysa sadece örnek tepeleri.
- **LEVEL MATCH**: sonucu girişle aynı yükseklikte dinletir (kısa süreli LUFS'a göre). Böylece "daha yüksek = daha iyi" yanılgısı olmadan limiter'ın sese etkisini duyarsın. Dinledikten sonra kapat.
- **DELTA**: sadece limiter ve clipper'ın kestiği kısmı dinletir. Burada müzik net duyuluyorsa fazla bastırıyorsun.

Ekranın solunda: limiter'a giren ses (soluk), çıkış (sarı), yukarıdan sarkan kırmızı alan bastırma miktarı, kesikli çizgi tavan.
Sağda: INTEGRATED (tüm şarkı), SHORT-TERM (3 sn), MOMENTARY (0.4 sn), RANGE (LRA), TRUE PEAK. **RESET** ölçümü sıfırlar.

## Hazır ayarlar
Spotify Pop, Rap Loud, Trap 808, Club / EDM, Rock Master, Acoustic / Jazz, Lo-fi Chill, Classical / Film,
YouTube Video, Podcast Voice, Safety Limiter. Hazır ayarlar GAIN'e dokunmaz (şarkıya göre değişir, AUTO kullan).

## Notlar
- Gecikme yaklaşık 6 ms; FL Studio bunu otomatik telafi eder (PDC).
- INTEGRATED ölçümü şarkı baştan sona çalınınca doğrudur. Yeni bir çalıştan önce RESET'e bas.
- 20 kHz üstünde çok güçlü içerik olan seslerde (filtresiz dijital testere dalgası gibi) bazı ölçerler true peak'i birkaç onda bir dB yüksek okuyabilir. Emin olmak için CEILING'i -1.2 yap.
