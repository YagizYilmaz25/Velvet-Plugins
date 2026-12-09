# Velvet Reverb & Velvet EQ – Kurulum (Windows + FL Studio)

Bu klasördeki kod, derlenince FL Studio'da kullanabileceğin bir **.vst3** eklentisine dönüşür.
Derlemenin iki yolu var. Bilgisayarına hiçbir şey kurmak istemiyorsan **Yol A**'yı seç.

---

## Yol A — GitHub ile otomatik derleme (kurulum gerektirmez)

1. https://github.com adresinde ücretsiz bir hesap aç.
2. Sağ üstteki **+** → **New repository** → adını `VelvetReverb` koy → **Create repository**.
3. Açılan sayfada **uploading an existing file** bağlantısına tıkla.
4. ZIP'ten çıkardığın `VelvetReverb` klasörünün **içindeki her şeyi** sürükle-bırak yap
   (`CMakeLists.txt`, `Source` klasörü ve `.github` klasörü).
   - Not: `.github` klasörü Windows'ta gizli görünebilir. Görünmüyorsa Gezgin'de
     **Görünüm → Gizli öğeler**'i aç.
5. **Commit changes**'e bas.
   - `.github` klasörü yüklenmediyse: **Actions** → **set up a workflow yourself** de,
     `.github/workflows/build.yml` dosyasının içeriğini yapıştır ve **Commit** et.
6. Üstteki **Actions** sekmesine gir. Derleme kendiliğinden başlar (yaklaşık 10–15 dk).
7. Yeşil tik çıkınca o çalıştırmaya tıkla, en altta **Artifacts** bölümünden
   `VelvetReverb-VST3` dosyasını indir ve ZIP'ten çıkar.

Aynısını `VelvetEQ` için ayrı bir repository açarak tekrarla.

---

## Yol B — Kendi bilgisayarında derleme

1. **Visual Studio 2022 Community**'yi kur (ücretsiz). Kurulumda
   **"Desktop development with C++"** iş yükünü seç.
2. **CMake** (https://cmake.org/download) ve **Git** (https://git-scm.com) kur.
3. `VelvetReverb` klasöründe adres çubuğuna `cmd` yazıp Enter'a bas, sonra:

   ```
   cmake -B build
   cmake --build build --config Release --target VelvetReverb_VST3
   ```

   İlk seferde JUCE indirildiği için birkaç dakika sürer.
4. Eklenti şurada oluşur:
   `build\VelvetReverb_artefacts\Release\VST3\Velvet Reverb.vst3`

EQ için aynı adımları `VelvetEQ` klasöründe, hedef adını `VelvetEQ_VST3` yaparak uygula.

---

## FL Studio'ya ekleme

1. `Velvet Reverb.vst3` ve `Velvet EQ.vst3` klasörlerini şuraya kopyala:
   `C:\Program Files\Common Files\VST3`
2. FL Studio → **Options → Manage plugins** → **Find installed plugins** (tara).
3. Mixer'da bir kanal seç → boş bir efekt slotuna tıkla → listede **Velvet Reverb** /
   **Velvet EQ**'yu bul.

---

## Kontroller

**Velvet Reverb**

Üst bar:
- **Preset**: ortadaki isim. Oklarla gezin ya da isme tıklayıp listeden seç: Vocal Plate, Drum Room, Tight Ambience,
  Big Hall, Cathedral, 70s Chamber, 80s Snare Plate, Ducked Vocal Hall, Ambient Wash, Infinite Pad, Lo-Fi Room.
  FL Studio'nun kendi preset menüsünde de görünürler.
- **Mode**: Room (küçük oda), Chamber (yankı odası), Hall (konser salonu), Plate (çok yoğun, parlak plaka reverb; vokal ve trampet için)
- **Color**: Modern (temiz, geniş), 1970s (karanlık, sıcak, hafif doygun), 1980s (parlak, geniş, chorus'lu), Lo-Fi (dar bantlı, kirli)
- **Freeze**: yankıyı sonsuza kadar dondurur, üstüne yeni ses eklenmez
- **Pre-Delay Sync**: **Free** = Pre-Delay düğmesindeki ms değeri; 1/64…1/4 = proje temposuna kilitli nota değeri

Ortadaki ekran yankının canlı şeklini gösterir: beyaz noktalar ilk yansımalar, dolgulu eğri kuyruk. Ses geçtikçe dalgalar yayılır, sağdaki çubuk yankı seviyesidir. Color modunu değiştirince bütün arayüzün rengi de değişir.

Üst sıra:
- **Decay**: yankının sönme süresi, saniye cinsinden
- **Size**: odanın boyutu. Çevirirken hafif bir pitch kayması olur, bu normal.
- **Pre-Delay**: kuru ses ile yankının başlaması arasındaki süre (vokalde 20–60 ms netlik kazandırır)
- **Diffusion**: yankının ne kadar yoğun/pürüzsüz olduğu (düşük = daha "tık tık" yansımalar)
- **Early/Late**: ilk yansımalar ile kuyruk arasındaki denge
- **Mod Depth / Mod Rate**: kuyruktaki dalgalanma. Metalik çınlamayı yok eder, chorus hissi verir.

Alt sıra:
- **Bass Mult**: basların decay çarpanı (1'in üstü = bas daha uzun sürer, 1'in altı = daha temiz)
- **Bass X**: Bass Mult'un etki ettiği frekans sınırı (bunun altı "bas" sayılır)
- **High Damp**: kuyruğun içinde tizlerin sönümlendiği frekans (düşük = daha karanlık)
- **Low Cut / High Cut**: yankının bas ve tizini keser (miksin çamurlaşmasını önler)
- **Width**: stereo genişlik
- **Ducking**: kuru ses çalarken yankıyı kısar, ses durunca yankı açılır (vokalde netlik için ideal; 30–60 iyi başlangıç)
- **Duck Rel**: ses durduktan sonra yankının ne kadar sürede geri geleceği
- **Mix**: kuru/ıslak oranı. Mixer'da send kanalına koyacaksan %100 yap.

**Velvet EQ**

Grafikte fareyle:
- **Boş yere çift tık**: o noktaya yeni bant ekler (en solda Low Cut, en sağda High Cut, arada Bell)
- **Noktayı sürükle**: frekans (sağ-sol) ve gain (yukarı-aşağı). **Shift** basılıyken hassas ayar.
- **Fare tekerleği**: noktanın üstündeyken Q'yu (genişliği) değiştirir
- **Noktaya çift tık**: bandı kaldırır
- **Sağ tık**: filtre tipi, eğim, Mid/Side ve sıfırlama menüsü

Bant tipleri: **Bell** (belli bir frekansı yükselt/düşür), **Low/High Shelf** (bası/tizi toptan), **Low/High Cut** (altını/üstünü kes, 12–48 dB/okt), **Notch** (dar bir frekansı tamamen yok et, uğultu/çınlama için), **Band Pass** (sadece bir bölgeyi bırak).

Alt panel:
- **BAND 1–8** şeridi: tıkla = bandı seç, çift tık = aç/kapat
- **Güç düğmesi**: seçili bandı açar/kapatır
- **Frequency / Gain / Q**: seçili bandın ayarları
- **Slope**: kesme eğimi (sadece Low/High Cut'ta)
- **Stereo Placement**: bant sadece ortadaki sese (**Mid**: vokal, bas, kick) ya da sadece kenarlara (**Side**: genişlik, reverb) etki etsin. Grafikte M/S rozetiyle görünür.
- **Output**: çıkış seviyesi
- **Gain Scale**: bütün bantların etkisini topluca büyütür/küçültür (%0 = EQ yok, %200 = iki katı)

Üst bar:
- **Analyzer**: spektrum analizörü. Pre = EQ'dan önceki ses, Post = sonraki, Both = ikisi üst üste
- **Range**: grafiğin dikey ölçeği (±6 / 12 / 24 / 30 dB)

İpucu: Herhangi bir düğmeye **çift tıklarsan** varsayılan değerine döner.
