# Velvet Sidechain – Kurulum (Windows + FL Studio)

Sidechain / ducking eklentisi. İki modu var:
- **Shape**: çizilebilir hacim eğrisi. Tempoya, MIDI notalarına ya da bir kick'in sesine göre tetiklenir (Kickstart / LFOTool / VolumeShaper tarzı).
- **Spectral**: frekansa duyarlı ducking. Sidechain'deki sesin frekanslarını bu kanaldan 32 bantta oyar (Trackspacer tarzı).

## Derleme

### Yol A — GitHub ile otomatik (bilgisayara bir şey kurmadan)
1. github.com → **+** → **New repository** → adı `VelvetSidechain` → **Create repository**.
2. **uploading an existing file** → `VelvetSidechain` klasörünün **içindeki her şeyi** sürükle (`CMakeLists.txt`, `Source`, `.github`).
   `.github` görünmüyorsa Gezgin'de **Görünüm → Gizli öğeler**'i aç. Yüklenmezse: **Actions** → **set up a workflow yourself** →
   `.github/workflows/build.yml` içeriğini yapıştır → **Commit**.
3. **Actions** sekmesi → 10–15 dk → yeşil tik → **Artifacts** → `VelvetSidechain-VST3`'ü indir.

### Yol B — Kendi bilgisayarında
Visual Studio 2022 ("Desktop development with C++"), CMake ve Git kurulu olsun. `VelvetSidechain` klasöründe `cmd`:
```
cmake -B build
cmake --build build --config Release --target VelvetSidechain_VST3
```
Eklenti: `build\VelvetSidechain_artefacts\Release\VST3\Velvet Sidechain.vst3`

## FL Studio'ya ekleme
`Velvet Sidechain.vst3` klasörünü `C:\Program Files\Common Files\VST3` içine kopyala → **Options → Manage plugins → Find installed plugins**
→ Mixer'da ducking uygulanacak kanalın (bas, pad, synth…) insert slotuna **Velvet Sidechain**.

## Üç kullanım şekli

### 1) Sync — en hızlısı, yönlendirme gerekmez
Trigger: **Sync**, Rate: **1/4** → eğri her vuruşta (four-on-the-floor kick ile aynı anda) kendiliğinden çalışır.
Kick'in olduğu yer eğrinin başıdır. Kick tam vuruşta değilse **OFFSET** ile kaydır.

### 2) Audio — gerçek kick'e göre tetikleme
Kick'in düzensiz olduğu (trap, breakbeat, fill'ler) durumlar için.
1. Mixer'da **kick kanalını** seç.
2. Velvet Sidechain'in olduğu kanalın altındaki küçük oka sağ tıkla → **Sidechain to this track**.
3. Velvet Sidechain penceresinin sol üstündeki **dişli (wrapper ayarları)** → **Processing** sekmesi → **Connections** bölümünde
   **Auto map inputs**'a bas. FL, kick'ten gelen sidechain'i eklentinin ikinci girişine (Sidechain) bağlar.
   Olmazsa ikinci girişin numara kutusuna sağ tıkla ve listeden kick'i seç.
4. Eklentide Trigger: **Audio**, Source: **Sidechain**. Sağdaki **SC** ışığı yanıyorsa sinyal geliyor demektir.
5. **THRESHOLD**'u, her kick'te **TRIG** ışığı yanacak şekilde ayarla. **SC HIGH CUT**'ı 200–400 Hz'e çekersen hi-hat'ler tetiklemez.

Source: **Input** seçersen eklenti sidechain'e gerek duymadan kendi kanalındaki vuruşlarla tetiklenir (bir loop'un vuruşlarını şekillendirmek için).

### 3) MIDI — piyano rulosundan tetikleme
Trigger: **MIDI**. FL'de bir kanala **MIDI Out** koy, portunu (örn. 1) Velvet Sidechain'in wrapper ayarlarındaki MIDI **Input port** ile aynı yap.
O kanalın piyano rulosuna koyduğun her nota eğriyi baştan başlatır.

## Trap ve House hazır ayarları (1.1.0)
Üstteki preset menüsü artık **GENEL**, **TRAP** ve **HOUSE** başlıklarına ayrılmış durumda.

**Trap** (140 BPM civarı, kick her vuruşta değil):
- **Trap - 808 Duck (Kick In)**: 808'i kick'in altından çeker, sadece alt bantta (üst frekanslar sabit). Yukarıdaki Audio adımlarıyla
  kick'i sidechain'e bağla. THRESHOLD -12 dB; kick'lerin hepsinde **TRIG** yanmıyorsa THRESHOLD'u düşür.
- **Trap - 808 Duck (MIDI)**: aynısı, ama tetikleme piyano rulosundan (MIDI Out ile, yukarıdaki MIDI adımları).
- **Trap - Melody Duck (Kick In)**: melodiyi/pad'i kick'te hafifçe (%45) geri çeker, kick ve 808 öne çıkar.
- **Trap - Half-Time Pump**: yarım notada yumuşak pompa, half-time hissi.
- **Trap - Triplet Gate 1/8T**: triole kesik ses (stutter) efekti.

**House** (124 BPM civarı, four-on-the-floor):
- **House - Classic Pump 1/4**: klasik house pompası, sidechain bağlamadan tempoya göre çalışır.
- **House - Bass Off-Beat**: basın kick'te tamamen çekilip off-beat'te zirve yaptığı house bas hareketi (3 bant: alt %100, orta %70, üst %20).
- **House - Deep Pad Pump**: pad ve akorlar için derin, nefes alan pompa.
- **House - Mix Bus Pump**: tüm mix'e hafif (%35) French house pompası; Master'a ya da bir grup kanala koy.
- **House - Kick In (Audio)**: gerçek kick'e göre tetiklenen house pompası (kick'i sidechain'e bağla).

Yeni eğriler: **808**, **HOUSE**, **OFFBEAT** (alttaki eğri kutularının sonunda).

## Eğri editörü
- **Noktayı sürükle**: taşı. **Shift** ile ızgaraya oturur.
- **Çift tık (boş yer)**: nokta ekle. **Çift tık / sağ tık (nokta)**: sil.
- **Segment ortasındaki küçük elmas**: yukarı/aşağı sürükle → eğriyi bük. Çift tık → düzleştir.
- Alttaki 15 kutu hazır eğriler: Classic, Hard, Soft, Snap, Long, Pump, Half, Gate, Bounce, Trance, Swing, Wave, 808, House, Offbeat.
- Arkadaki dalga formu: gri = gelen ses, turkuaz = işlenmiş ses. Ducking'in sese ne yaptığını canlı gösterir.

## Kontroller (Shape)
- **DEPTH**: eğrinin ne kadar derin uygulanacağı. %50 = en çok −6 dB.
- **OFFSET**: (Sync) eğriyi zamanda ileri/geri kaydırır.
- **ATTACK**: tetiklemeden hemen *önce* başlayan yumuşak iniş (0–5 ms). Tık sesini önler, kick'in vuruşunu temiz bırakır. 1–2 ms ideal.
- **SMOOTH**: eğriyi yumuşatır. Sert eğrilerde (Gate, Trance) 1–3 ms tık'ı alır.
- **Rate / Length**: Sync'te döngü uzunluğu, MIDI/Audio'da eğrinin süresi. T = triole, nokta = noktalı.
- **AUDIO TRIGGER**: Threshold, Hold (iki tetikleme arası en kısa süre), SC Low/High Cut (tetikleyiciyi dinleyen filtre).
- **MULTIBAND → 3-Band**: sesi üç banda böler (Linkwitz-Riley). **LOW / MID / HIGH** her bandın ne kadar duck'lanacağı.
  Örn. LOW %100, MID %0, HIGH %0 = sadece bas duck'lanır, synth'in üstü sabit kalır.
- **MIX, OUTPUT**.

## Kontroller (Spectral)
Sidechain bağlantısı şart (yukarıdaki Audio adımları 1–3). Örn. vokali sidechain'e ver, eklentiyi müziğe koy:
vokal hangi frekansta konuşuyorsa müzik sadece orada çekilir.
- **AMOUNT**: ne kadar oyulacağı. **RANGE**: en fazla kaç dB kısılacağı.
- **ATTACK / RELEASE**: oyulmanın ne hızlı gelip gittiği.
- **SC LOW / HIGH CUT**: sidechain'in hangi aralığı dikkate alınacak (dışarısı ekranda karartılır).

## Gecikme
Shape modunda 5 ms, Spectral modunda ~21 ms (48 kHz). FL Studio bunu otomatik dengeler, senkron kaymaz.

## Ölçülen değerler
- Sync eğrisi hesaplanan eğriyle birebir: en büyük hata 0,00003
- Audio trigger: kick'in başlangıcından ≤1 örnek (0,02 ms) sapma
- ATTACK 1,5 ms ile örnekten örneğe en büyük kazanç sıçraması 0,014 (0 ms'de 1,0 → tık)
- 3-Band ayrım, DEPTH 0'da 40 Hz–15 kHz arası 0,001 dB düz
- Spectral, sidechain sessizken: girişin birebir aynısı (fark 9×10⁻⁸)
- 1 kHz sidechain sinüsünde müzik 1 kHz'de −11 dB, 300 Hz ve 3 kHz'de 0 dB
- CPU: Shape %0,1, 3-Band %0,3, Spectral %1,3 (tek çekirdek, 48 kHz stereo)
