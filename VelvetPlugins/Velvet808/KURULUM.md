# Velvet 808 – 808 bas synth'i

Rap, trap ve drill için 808 bas: tek ses (mono), kayan notalar (glide / slide), başta pitch "punch"ı, click,
beş tip distortion ve distortion'dan sonra bile kaybolmayan sub. 14 hazır ses var.

## Kurulum
Velvet Hub → **Velvet 808** → Kur. FL Studio'da **Options → Manage plugins → Find installed plugins**,
sonra Channel Rack'e **Velvet 808**'i ekle ve piano roll'da çal.

## Slide (glide) nasıl yapılır
- **GLIDE: Legato** (varsayılan): bir nota çalarken ikinci notaya basarsan ses kayarak oraya gider ve yeniden vurmaz.
  FL Studio piano roll'da iki notayı biraz **üst üste bindir**: ikinci nota kayar. Ayrı duran notalar normal vurur.
- **Always**: önceki nota hâlâ çınlıyorsa her yeni nota oradan kayarak başlar.
- **Off**: kayma yok.
- **GLIDE** düğmesi kaymanın süresidir (ms). **BEND RANGE**: pitch bend tekerleğinin aralığı (varsayılan 12 yarım ses).

## Kontroller
- **TUNE / FINE**: akort (yarım ses / cent).
- **PUNCH / PUNCH TIME**: nota tizden başlayıp asıl perdesine düşer; 808'in vuruşu buradan gelir. Çok yüksek PUNCH kick davulu gibi çalar.
- **CLICK**: notanın başına kısa bir tık ekler, küçük hoparlörde 808'in duyulmasına yardım eder.
- **TAIL DROP**: nota sönerken perdesi yavaşça aşağı iner.
- **ATTACK / DECAY / SUSTAIN / RELEASE**: ses zarfı. SUSTAIN 0 ise klasik 808 gibi kendi kendine söner (DECAY süresi);
  SUSTAIN yüksekse tuşa bastığın sürece çalar.
- **DRIVE TYPE**: Soft (yumuşak), Tape (bant, sıcak), Hard (sert clip), Fold (parlak, agresif), Tube (lamba). Renkler de buna göre değişir.
- **DRIVE**: distortion miktarı. Ses seviyesi otomatik dengelenir, çevirince patlamaz.
- **TONE**: distortion'dan sonraki tizleri kısar. **SUB**: temiz sinüs alt bas ekler, distortion'da bile 808'in gövdesi kalır.
- **VELOCITY**: vuruş gücünün sese etkisi. **OUTPUT**: çıkış seviyesi.
- Sustain pedalı (CC64) ve pitch bend desteklenir. Ekrandaki klavyeyle de çalabilirsin.

Ekranda distortion eğrisi, dalga şekli, perdenin zaman içindeki yolu (glide ve punch görünür) ve çalan nota görünür.

## Hazır sesler
Init 808, Trap Slide, Long Trap 808, Drill Slide, Hard Clipped 808, Rage Distorted 808, Clean Sub, Classic 808 Short,
Boom Bap 808, Punchy Kick 808, Phonk 808, Tape 808, 808 Tail Drop, Detroit 808.

## Notlar
- 808'i şarkının tonuna akort et: kick ile çakışıyorsa TUNE ya da nota ile oyna.
- Distortion 4 kat oversampling ile çalışır; gecikme çok küçüktür ve FL Studio'ya bildirilir.
