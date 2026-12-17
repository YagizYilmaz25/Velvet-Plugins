# Velvet Hub – kurulum ve yayınlama

Velvet Hub, Spitfire / Native Access gibi çalışan başlatıcıdır. İnsanlar yalnızca **Velvet-Hub-Setup.exe**'yi indirir;
eklentileri Hub'dan tek tıkla kurar, günceller ya da kaldırır. Her şey ücretsizdir.

## Nasıl çalışır
- GitHub Actions her derlemede şunları üretir:
  - her eklenti için küçük bir kurulum dosyası (`VelvetReverb-Setup.exe`, `VelvetAmp-Setup.exe` ...),
  - `Velvet-Hub-Setup.exe`,
  - tek dosyada hepsi (`Velvet Plugins Setup.exe`, internetsiz kurulum için),
  - `manifest.json`: sürümler, indirme adresleri, SHA-256 özetleri.
- Hub, `https://github.com/YagizYilmaz25/Velvet-Audio/releases/latest/download/manifest.json` adresini okur.
- Kurulumlar tek bir yönetici izniyle (tek UAC penceresi) art arda sessizce yapılır.
- İndirilen her dosya SHA-256 ile doğrulanır; bozuk inen dosya kurulmaz.

## Bir kerelik ayar (5 dakika)
Ana depo (Velvet-Plugins) gizli olduğu için Hub oradan dosya indiremez. İndirmeler için **herkese açık** ikinci bir depo gerekir:

1. GitHub → **+** → **New repository** → adı `Velvet-Audio` → **Public** → **Add a README file** işaretli → **Create repository**.
2. Sağ üstte profil → **Settings** → en altta **Developer settings** → **Personal access tokens → Fine-grained tokens** → **Generate new token**.
   - Repository access: **Only select repositories** → `Velvet-Audio`
   - Permissions → Repository permissions → **Contents: Read and write**
   - **Generate token** → çıkan kodu kopyala.
3. `Velvet-Plugins` deposu → **Settings → Secrets and variables → Actions → New repository secret**
   - Name: `RELEASES_TOKEN`, Secret: kopyaladığın kod → **Add secret**.
4. `Velvet-Plugins` → **Actions** → son çalışmayı **Re-run all jobs** (ya da yeni bir commit at).

Bundan sonra her derleme dosyaları otomatik olarak `Velvet-Audio` deposunun Releases bölümüne koyar.
Sitedeki "Velvet Hub'ı indir" düğmesi: `https://github.com/YagizYilmaz25/Velvet-Audio/releases/latest/download/Velvet-Hub-Setup.exe`

## Yeni sürüm çıkarmak
`installer/versions.json` içinde değişen eklentinin sürümünü artır (ör. `"amp": "1.1.0"` → `"1.2.0"`). Hub o eklentide
**Güncelle** düğmesi gösterir; değişmeyen eklentiler yeniden indirilmez. Hub'ın kendisini güncellerken hem
`versions.json` içindeki `"hub"` değerini hem `HubModel.h` içindeki `hubVersion()` değerini artır.

## Yeni eklenti eklemek
1. `HubModel.h` → `catalogue()` listesine bir satır,
2. `installer/Product.iss` → yeni bir `#elif Prod == "..."` bloğu,
3. `installer/versions.json`, `installer/make_manifest.ps1` (`$dirs`) ve workflow'daki `$ids` listesine kimliği ekle.

## Performans (1.3.1)
- Hub az kaynak harcasın diye pahalı çizimler bir kez resme çevrilip saklanır: pencere arka planı, her kartın üst görseli.
  Kaydırmada, fareyle gezinirken ve indirirken sadece değişen küçük parçalar yeniden çizilir.
- İlerleme çubuğu zamanlayıcısı yalnızca bir şey inerken çalışır; boşta Hub hiç çizim yapmaz.
- Windows'ta yazılım çizicisi kullanılır (JUCE 8.0.4'ün Direct2D çizicisi bu uygulama için gereğinden ağırdı).
  Karşılaştırmak için `VELVET_HUB_GPU=1` ortam değişkeniyle Direct2D'ye geri dönülebilir.
- Hub ikinci kez açılınca yeni kopya başlamaz, açık olan pencere öne gelir.
- İndirilen dosyanın SHA-256 kontrolü 1 MB'lık bloklarla okunur (eskiden 64 baytlık okumalar işlemciyi saniyelerce meşgul ediyordu).
