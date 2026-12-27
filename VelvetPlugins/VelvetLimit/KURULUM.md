# Velvet MasterLimiter (eski adı: Velvet Limit) – Master limiter ve LUFS ölçer

Şarkının son halini yükseltir, tepeleri seçtiğin tavanın (true peak, dBTP) altında tutar. EBU R128 / ITU-R BS.1770 LUFS ölçer,
PSR / PLR dinamik göstergeleri, AUTO kazanç ve son dışa aktarım için dither var.
FL Studio'da **Velvet MasterLimiter** adıyla görünür; dosya adı (`Velvet Limit.vst3`) aynı kaldığı için eski projeler aynı sesle açılır.

## Kurulum
Velvet Hub → **Velvet MasterLimiter** → Kur. FL Studio'da **Master** kanalının insert'lerinde en sona ekle.

## Hızlı kullanım
1. TARGET'tan platformu seç (Spotify -14, Apple Music -16, YouTube -14…).
2. Şarkıyı çal, **AUTO**'ya bas, en az 5 saniye (ideali tamamı) sonra **FINISH**. GAIN hedefe göre ayarlanır.
3. Şarkıyı baştan sona çal: INTEGRATED hedefe 1 LU yakınsa yeşil olur. **PSR** 8 dB'in üstünde kalsın.

## Kontroller
- **STYLE**: Transparent (en temiz), Balanced, Punchy, Aggressive, **Modern** (iki aşamalı bırakma, yüksek ama pompalamayan), **Safe** (en az bozulma; akustik, klasik).
- **GAIN**: limiter'a giren ses. **CEILING**: tavan (streaming -1.0, -14'ten yüksek master için Spotify -2.0, CD -0.3).
- **RELEASE**, **AUTO RELEASE**: bırakma hızı.
- **CLIP**: limiter'dan önce yumuşak clipper.
- **STEREO LINK**: vuruş anında kanalların birlikte kısılması. **REL LINK**: bırakma aşamasındaki bağlantı; düşürmek geniş mix'te kenarların nefes almasını sağlar.
- **TRUE PEAK, DC FILTER, LEVEL MATCH, DELTA**: örnekler arası tepe kontrolü, 5 Hz altı DC temizliği, eşit seviyede karşılaştırma, sadece kesilen kısmı dinleme.
- **DITHER** (Off, 24, 20, 18, 16 bit) ve **SHAPING** (None, Basic, Optimized): son dışa aktarım. 16 bit WAV/CD için 16 bit + Optimized. Başka işlem gelecekse kapalı bırak. DELTA ve LEVEL MATCH açıkken dither devre dışıdır.
- Ölçer: INTEGRATED, SHORT-TERM, MOMENTARY, RANGE (LRA), TRUE PEAK, **PSR** (son 3 saniyenin tepe-yükseklik farkı), **PLR** (bütün şarkı).

## Hazır ayarlar (20)
Init, Spotify Pop, Rap Loud, Trap 808, Club / EDM, Rock Master, Acoustic / Jazz, Lo-fi Chill, Classical / Film, YouTube Video,
Podcast Voice, Safety Limiter, Modern Master, Streaming Safe, CD Master 16-bit, Hip-Hop Punch, EDM Max Loud, Acoustic Transparent,
Metal Wall, Synthwave Gloss. Hazır ayarlar GAIN'e dokunmaz (AUTO kullan).

## Notlar
- Gecikme yaklaşık 6.6 ms (48 kHz); FL Studio otomatik telafi eder.
- True peak, bağımsız 16 kat örneklemeli bir ölçümle bütün stillerde tavanın altında doğrulandı.
