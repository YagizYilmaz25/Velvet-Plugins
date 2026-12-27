# Velvet SidePump (eski adı: Velvet Sidechain) – Sidechain ve hacim şekillendirici

Eğri çizerek sidechain pompası (Shape) ya da frekansa göre ducking (Spectral).
FL Studio'da **Velvet SidePump** adıyla görünür; dosya adı (`Velvet Sidechain.vst3`) aynı kaldığı için eski projeler açılır.

## Kurulum
Velvet Hub → **Velvet SidePump** → Kur. FL Studio'da ducking uygulanacak kanalın (bas, pad, synth…) insert'ine ekle.

## Tetikleme (TRIGGER)
- **Sync**: tempoya kilitli, yönlendirme gerekmez. 2.0'da **gecikmesiz** (latency 0).
- **MIDI**: her nota eğriyi baştan başlatır. FL'de bir kanala MIDI Out koy, portunu eklentinin MIDI Input portuyla aynı yap.
- **Audio**: gerçek kick'e göre. Kick kanalını bu kanala **Sidechain to this track** ile yönlendir, eklentinin dişli menüsünde Processing → **Auto map inputs**. SC ışığı yanmalı.

## Kontroller
- **RATE / LENGTH**: 4 Bar … 1/32, noktalı ve triplet dahil.
- **CURVE**: DEPTH (ne kadar kısılır), OFFSET (zamanda kaydırma), **SWING** (her ikinci pompayı geciktirir), ATTACK (vuruştan önce yumuşak iniş, klik önler), SMOOTH.
- **TRIGGER**: THRESHOLD, HOLD, SC LOW / HIGH CUT (Audio için), **NUDGE** (pompanın başlama anını -5…+20 ms kaydırır), **VELOCITY** (MIDI şiddeti kısma miktarını belirler), **MIDI NOTE** (sadece seçilen nota tetikler, ör. C).
- **MULTIBAND**: 3 bant (LOW X, HIGH X, LOW / MID / HIGH derinlik): sadece basları kısmak için.
- **SC LISTEN**: tetikleyen sesi filtrelerden sonra dinletir.
- **Spectral**: AMOUNT, RANGE, ATTACK, RELEASE, **SENSITIVITY** (sessiz sidechain için artır), SC LOW / HIGH CUT.
- **MIX, OUTPUT, UNDO / REDO**; pencere köşeden büyütülür.

## Hazır ayarlar (33)
Genel, Trap, House, Groove, FX, Spectral grupları. Yeni: Lo-fi Swing Duck, Afro House Swing Pump, Drum & Bass Roll 1/8,
Techno Rumble Duck (Kick In), Synthwave Pad Pump, Velocity Duck (MIDI), Slow Swell 2 Bars, Stutter Gate 1/32,
Podcast Music Bed (Spectral), Mix Bus Kick Space (Spectral).

## Notlar
- Gecikme: Sync 0, MIDI ve Audio 5 ms, Spectral ~21 ms (48 kHz). FL otomatik telafi eder.
- 1.x'te örnekleme hızı değişince (44.1 → 96 kHz) Audio tetikleyicinin filtreleri eski hızda kalıyordu; düzeltildi.
