# Velvet MixCheck

Şarkını (mix ya da master) dinler, eksiklerini bulur ve nasıl düzelteceğini anlatır.

## Kullanım
1. **Şarkı aç**'a bas ya da şarkıyı pencereye sürükle (WAV, MP3, FLAC, AIFF, OGG). En doğru sonuç için WAV ya da FLAC kullan.
2. **Tür** seç: Pop, Hip-hop / Trap, Rock, Elektronik, Trip-Hop / Lo-fi, Akustik / Jazz, Türkçe Pop / Arabesk. Frekans dengesi ve ses yüksekliği bu türün tipik değerleriyle karşılaştırılır.
3. **Dosya**: Otomatik (program kendisi tahmin eder), Mix (master öncesi) ya da Master.
4. İstersen **Referans ekle** ile beğendiğin bir şarkıyı yanına koy: farklar ses seviyeleri eşitlenerek gösterilir.
   İki dosyayı birlikte sürüklersen ilki şarkın, ikincisi referans olur.

## Ne ölçer
- **Ses yüksekliği**: LUFS (EBU R128 / ITU BS.1770), true peak (8 kat örnekleme), clipping. Spotify, YouTube ve Apple Music'in şarkıyı ne kadar kısacağını söyler; -14 LUFS'tan yüksek masterlarda Spotify'ın -2 dBTP önerisini kontrol eder.
- **Dinamik**: PLR (tepe ile ortalama farkı), **PSR** (en yoğun bölümlerdeki vuruş payı), LRA, nakarat ile kıta arasındaki fark, en yüksek 3 saniyelik bölüm.
- **Frekans dengesi**: 10 bölge, türün hedefiyle; alt-orta çınlamaları, sert s sesleri.
- **Stereo**: korelasyon (mono uyumu), genişlik, basın ortada olup olmadığı, sol-sağ dengesi.
- **Temizlik**: DC offset, baştaki/sondaki hışırtı.

Her bulgunun altında **Ne yapmalı** kısmı var (Velvet MixEQ, Velvet MasterLimiter, Velvet SidePump ve FL Studio'nun kendi efektleri ile somut ayarlar).
Bir bulguya tıklayınca grafikte ilgili frekans ya da zaman işaretlenir.

## Dinleme
- **Çal** (ya da boşluk tuşu). Ses yüksekliği grafiğine tıklayarak şarkının istediğin yerine git.
- **A/B**: "Dinlenen" düğmesi (ya da A tuşu) şarkın ile referans arasında geçiş yapar; **Ses seviyelerini eşitle** açıkken ikisi aynı yükseklikte çalar.
- **Spotify'daki gibi dinle**: şarkının -14 LUFS'a ayarlanmış halini çalar.
- **Raporu kaydet**: bütün bulguları bir metin dosyasına yazar.

Not: Hedefler türün ortalamasıdır. Bilerek yaptığın bir karakter (ör. lo-fi boğukluk) "sorun" görünebilir; o zaman görmezden gel ya da referans kullan.
- Dosyayı programın simgesinin üstüne sürükleyerek ya da "Birlikte aç → Velvet MixCheck" ile de açabilirsin; ikinci dosya referans olur. Windows bu listede programı dosya adıyla, Velvet Lens olarak gösterebilir.

## Doğruluk
LUFS, LRA ve true peak EBU Tech 3341 / 3342 test sinyallerinde ve ffmpeg'in ebur128 ölçeriyle karşılaştırıldı (fark 0.1 LU / 0.1 dB içinde).
