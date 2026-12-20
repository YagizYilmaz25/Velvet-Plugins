# Velvet Tune – Autotune

Vokalin perdesini dinler ve en yakın doğru notaya çeker. Doğal, fark edilmeyen düzeltmeden sert "robot" sesine kadar.

## Kurulum
Velvet Hub → **Velvet Tune** → Kur. FL Studio'da **Options → Manage plugins → Find installed plugins**, sonra vokal kanalının
mixer insert'ine ekle. Zincirde en başa koy (kompresör, reverb vb. ondan sonra gelsin).

## Kullanım
1. **TON**: **Oto** bırakırsan söylediğin notalardan tonu kendisi bulur (birkaç saniye; o zamana kadar kromatik çalışır).
   Gamı seç: Majör / Minör seçiliyse duyduğu moda (majör ya da minör) kendisi geçer. "Duyduğum tonu sabitle" bulduğu tonu yazar.
   Gamlar: Kromatik, Majör, Minör, Armonik / Melodik minör, Majör / Minör pentatonik, Blues, Dorian, Frigyen (Kürdi),
   Lidyen, Miksolidyen, Hicaz (Türk makamlarının 12 perdeli yaklaşığı; koma sesleri yok).
2. **HIZ**: notaya ne kadar çabuk çekeceği. 0 ms = sert, robotik (T-Pain, Yeat tarzı). 10–25 ms pop. 40 ms üstü doğal.
3. **İNSANSI**: uzun tutulan notalarda düzeltmeyi yumuşatır, vibrato kalır; kısa notalar yine hızlı düzelir.
4. **MİKTAR**: düzeltmenin yüzde kaçı uygulanacak.
5. **SES**: İnce ses / Orta / Kalın ses. Sesine uyanı seç; algılama daha sağlam olur.
6. **MIDI ile nota seç**: kanala MIDI gönderirsen (FL'de piano roll + Send to), basılı notalar tek izinli notalar olur.

## Diğer düğmeler
- **TRANSPOZE** (±12 yarım ses) ve **İNCE AYAR** (±100 cent).
- **FORMANT**: sesin tınısını kalınlaştırır / inceltir (perde değişmez). **Formantı koru** kapalıysa transpoze edince tını da
  kayar (çizgi film sesi).
- **A4**: referans akort (430–450 Hz, normalde 440).
- **Stüdyo / Canlı**: Stüdyo en iyi kalite, ~39 ms gecikme (FL otomatik telafi eder). Canlı ~25 ms, kayıt sırasında
  kulaklıktan dinlemek için.
- Hazır ayarlar (üstte): Doğal, Pop parlatma, Melodik rap / trap, Robot, R&B yumuşak, Canlı sahne, Bir oktav kalın,
  Çizgi film sesi, Kalın tını. Hazır ayar tonu, gamı ve ses aralığını değiştirmez.

## Nasıl çalışıyor
- Perde algılama: McLeod (NSDF) yöntemi, FFT ile; oktav hatalarına karşı önceki notayla karşılaştırma.
- Perde kaydırma: dalga formunu periyot periyot keserek (PSOLA). Formantlar yerinde kalır, ses "sincap" olmaz.
- "s", "ş", nefes gibi perdesiz sesler ve sessizlik hiç değişmeden geçer. Çıkış seviyesi girişle eşit tutulur.
- Aynı motor Velvet Vox'un TUNE modülünde de var.
