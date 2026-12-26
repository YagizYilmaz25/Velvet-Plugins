# Velvet Contour (eski adı: Velvet EQ) – 8 bantlı parametrik EQ

Mix ve master için 8 bantlı EQ. Canlı analizör, M/S, dinamik bantlar, bant solo ve otomatik seviye eşitleme var.
FL Studio'da eklenti listesinde **Velvet Contour** adıyla görünür; dosya adı (`Velvet EQ.vst3`) aynı kaldığı için eski projeler açılır.

## Kurulum
Velvet Hub → **Velvet Contour** → Kur. FL Studio'da **Options → Manage plugins → Find installed plugins**, sonra mixer insert'ine ekle.

## Kullanım
- Grafikte boş bir yere çift tıkla: yeni bant. Noktayı sürükle: frekans ve kazanç. Fare tekerleği: Q (genişlik).
- Sağ tık menüsü: filtre tipi, eğim, Stereo / Mid / Side, **Dynamic**.
- **SOLO** (basılı tut): sadece o bandın etkilediği bölgeyi dinletir. Rahatsız eden frekansı bulmanın en hızlı yolu.

## Kontroller
- **TYPE**: Bell, Low Shelf, High Shelf, Low Cut, High Cut, Notch, Band Pass, **Tilt Shelf** (altı ve üstü ters yöne eğer).
- **SLOPE** (cut filtreleri): 6, 12, 24, 36, 48, 72, 96 dB/oct.
- **FREQ / GAIN / Q**: frekans (10 Hz-22 kHz), kazanç (±30 dB), genişlik (Q 0.1-18).
- **DYN** (dinamik bant): bant yalnız ses THRESHOLD'u geçtiğinde çalışır. **RANGE** ne kadar kısılacağını (eksi) ya da açılacağını (artı) belirler, **ATTACK / RELEASE** hızı. Sert s sesleri, ara sıra patlayan bas notası, sadece yüksek yerlerde batan gitar için.
- **NATURAL**: analog EQ gibi tiz bölgede bozulmayan (Nyquist'e yakın sıkışmayan) eğriler. Yeni projelerde açık; eski projeler eski sesleriyle açılır.
- **AUTO GAIN**: EQ'nun eklediği ya da azalttığı ses yüksekliğini telafi eder; "daha yüksek = daha iyi" yanılgısı olmadan karşılaştırırsın.
- **OUTPUT / GAIN SCALE**: çıkış seviyesi; GAIN SCALE bütün bantların kazancını birlikte büyütür ya da küçültür.
- **UNDO / REDO**, pencere köşesinden büyütme (%55-160).

## Notlar
- Gecikme yok (latency 0).
- Dinamik bantlar ve solo dinleme gerçek zamanlıdır; FL Studio'da kulakla test edilmedi, sentetik sinyallerle ölçüldü.
