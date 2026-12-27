# Velvet ReverseVerb – Ters reverb (reverse reverb / pre-verb)

Sesin yankısını ters çevirir: yankı notadan **önce** yükselir ve tam notanın başladığı anda ona bağlanır
(vokal girişleri, gitar swell'leri, snare öncesi "çekme", geçiş efektleri). Yankının dokusu Velvet Reverb motorundan gelir.

## Kurulum
Velvet Hub → **Velvet ReverseVerb** → Kur. FL Studio'da **Options → Manage plugins → Find installed plugins**,
sonra kanalın mixer insert'ine ekle (ya da bir send kanalına, MIX %100).

## Modlar
- **PRE-VERB**: yankı notanın önünde yükselir. Bunun için eklenti sesi swell uzunluğu kadar geciktirir ve bu gecikmeyi
  FL Studio'ya bildirir; FL bunu otomatik telafi eder (PDC), şarkı kaymaz. LENGTH ya da tempo değişince gecikme de değişir.
  Canlı mikrofonla çalarken bu gecikme duyulur: kayıttan sonra kullan.
- **REVERSE**: gecikme yok. Klasik 80'ler ters reverb: notadan sonra yükselen ve aniden kesilen yankı.

## Kontroller
- **SPACE**: Room / Chamber / Hall / Plate (Velvet Reverb'ün odaları). **COLOR**: Modern / 1970s / 1980s / Lo-Fi.
- **LENGTH SYNC**: swell uzunluğu FL temposuna kilitli (1/16 … 2 Bars) ya da **Free** (LENGTH düğmesi, 50–4000 ms). En fazla 4 sn.
- **SHAPE**: swell eğrisi. Düşük: erken ve yumuşak yükselir. Yüksek: uzun süre sessiz kalır, son anda patlar.
- **SIZE / DIFFUSION / MOTION / DAMP**: yankının odası, yoğunluğu, hareketi ve tizlerin sönmesi.
- **TAIL**: notadan sonra normal (ileri) yankı da gelsin. 0 = sadece ters swell.
- **DUCKING**: nota çalarken yankıyı kısar (en fazla 18 dB), vokal net kalır.
- **LOW CUT / HIGH CUT / WIDTH / MIX**: yankının tonu, stereo genişliği ve kuru/ıslak dengesi.

Ekranda swell eğrisi, notanın yeri (NOTE) ve bildirilen gecikme görünür.

## Hazır ayarlar
Vocal Pre-Verb, Ghost Vocal, Whisper Intro, Guitar Swell, Ambient Guitar Bloom, Piano Swell, Snare Pre-Swell,
80s Reverse Snare, 70s Reverse Gate, Transition Riser, Drop Build 2 Bars, Tape Rewind.

## Notlar
- Düğmeyi çevirdiğinde ters yankı arka planda yeniden hesaplanır ve yumuşak geçişle değişir (çevirirken yankı bir an yeniden dolar).
- Dışa aktarmada (Export) ilk notadan itibaren doğru uzunlukta çalışır.
