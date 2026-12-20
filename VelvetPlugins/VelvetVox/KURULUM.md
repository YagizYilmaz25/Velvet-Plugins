# Velvet Vox – Otomatik vokal zinciri

Vokalini birkaç saniye dinler ve bir vokal zincirini sesine göre kendisi kurar:
**Gate → Clean EQ → De-Esser → Compressor (+ Leveler) → Saturation → Tone EQ → Reverb / Delay → Limiter**.
Her modülü sonra elle de değiştirebilirsin.

## Kurulum
Velvet Hub → **Velvet Vox** → Kur. FL Studio'da **Options → Manage plugins → Find installed plugins**, sonra vokal kanalının
mixer insert'ine ekle.

## Kullanım
1. Üstten **STYLE** seç: Pop, Rap, Rock, R&B, Akustik, Podcast.
2. **LEARN**'e bas ve vokali çal (kayıtlı vokal ya da canlı mikrofon). 8 saniye şarkı duyunca kendisi durur;
   daha erken bitirmek için tekrar bas (en az 2 sn).
3. Bir iki saniye analiz eder ve zinciri kurar. Ne bulduğunu ve ne yaptığını yazının olduğu kutuda görürsün
   (ses kalın / ince, gürültü, çamur, nazal, sertlik, sibilans frekansı, ton).
4. **INTENSITY**: zincirin ne kadar sert çalışacağı (%0–150). Stil ya da yoğunluk değişince zincir öğrendiği sesten yeniden kurulur.
5. Çıkış seviyesi girişle eşitlenir, böylece bypass ile karşılaştırma adil olur.

Kartlardan birine tıklayınca altta o modülün düğmeleri açılır. Kartın solundaki nokta modülü açıp kapatır (tıksız).

## Modüller
- **GATE**: aradaki gürültüyü kısar (1:3 expander, 60 ms hold). THRESHOLD, RANGE.
- **CLEAN EQ**: LOW CUT (sesin en pes notasına göre), MUD (150–500 Hz), NASAL (600–1600 Hz), HARSH (2–5 kHz) kesimleri.
  Sadece senin sesinde gerçekten öne çıkan bölgeleri keser.
- **DE-ESSER**: "s" seslerinin frekansını bulur; sadece sibilans bandını, sesin geri kalanına göre fazla çıktığında kısar.
- **COMPRESSOR**: THRESHOLD, RATIO, ATTACK, RELEASE; stilin istediği kadar sıkıştırma için eşik senin kaydında denenerek ayarlanır.
  **LEVELER**: arkada yavaş, opto tarzı ikinci kompresör (cümleleri dengeler).
- **SATURATION**: hafif tüp sıcaklığı (asimetrik, aliasing'e karşı korumalı).
- **TONE EQ**: BODY (180 Hz), PRESENCE (3–5 kHz), AIR (11 kHz); stile göre hedef dengeye getirir.
- **REVERB**: Plate / Room / Chamber / Hall (Velvet Reverb motoru), vokal çalarken hafifçe kısılır.
- **DELAY**: FL temposuna kilitli ping-pong tape delay (Velvet Delay motoru), vokal çalarken kısılır.
- **OUTPUT**: INPUT, OUTPUT, LIMIT (–1 dBFS güvenlik limitörü, 1,5 ms gecikme bildirir).

## Notlar
- Öğrenilen profil projeyle birlikte kaydedilir. Projeyi açıp stil değiştirirsen zincir profilden kurulur; seviye eşitleme
  için LEARN'e bir kez daha basman daha iyi sonuç verir.
- LEARN'e basmadan da çalışır: o zaman tipik bir vokal için genel ayarlar kullanılır.
