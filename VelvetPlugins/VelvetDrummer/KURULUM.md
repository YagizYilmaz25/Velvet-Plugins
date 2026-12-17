# Velvet Drummer

Şarkını dinler, seçtiğin türde bateri yazar. Ses değil **MIDI** üretir: FL Studio'ya sürükleyip istediğin bateri eklentisiyle çaldırırsın.

## Kullanım
1. **Şarkı aç**'a bas ya da şarkıyı pencereye sürükle (WAV, MP3, FLAC, AIFF, OGG).
2. Program tempoyu, ölçüleri ve bölümleri (giriş, kıta, nakarat, köprü, bitiş) kendisi bulur.
   - Tempoyu biliyorsan **BPM** kutusuna yaz (ör. 85) ve Enter'a bas.
   - Tempo yarı ya da iki katı bulunduysa **÷2** / **x2**.
   - **Ölçü** düğmesinden şarkının ölçüsünü seç (aşağıya bak).
3. **Tür** seç: Jazz Swing, Jazz Ballad, Pop, Rock, Boom Bap, Trap, Trip-Hop, Funk, Bossa Nova, Roman 9/8, Çiftetelli.
   - **Trip-Hop** (Portishead, Massive Attack tarzı): yavaş, trampet ritmin biraz arkasında, seyrek ve yumuşak. Crash yalnızca nakarata girerken.
4. **Çal** ile şarkıyla birlikte dinle (programın içindeki basit bateri sesiyle).
5. Beğenince **MIDI'yi FL Studio'ya sürükle** alanından tutup FL'nin playlist'ine ya da bir kanalın piano roll'una bırak; ya da **MIDI kaydet**.

## Ölçü
**Ölçü** düğmesi bateri partisinin hangi ölçüde yazılacağını belirler. Seçtiğin ölçü her zaman geçerlidir.
- **Oto (şarkıdan bul)**: program 4/4, 3/4 ve 6/8'i şarkıdan bulmaya çalışır; emin olmadığında 4/4 kalır. Roman 9/8 türü seçiliyken Oto, 9/8 (2+2+2+3) kullanır. 5/4, 7/8 gibi aksak ölçüleri kendisi bulmaz, onları menüden seç.
- **Düz ölçüler**: 2/4, 3/4, 4/4, 5/4 (3+2 ya da 2+3), 6/4, 7/4, 2/2.
- **Bileşik ölçüler**: 6/8, 9/8 (3+3+3), 12/8.
- **Aksak / Türk ölçüleri**: 5/8 Türk aksağı (2+3), 7/8 (2+2+3), Devr-i Hindî 7/8 (3+2+2), 8/8 (3+3+2), Aksak 9/8 (2+2+2+3), Aksak semâî 10/8 (3+2+2+3), 11/8, Curcuna 10/16 (3+2+2+3).
- **Özel ölçü yaz...**: istediğin ölçüyü yaz, istersen vuruş gruplarını da: `7/8 2+2+3`, `11/8 3+3+2+3`, `15/16`. Payda 2, 4, 8 ya da 16 olabilir, grupların toplamı paya eşit olmalı.

Her tür her ölçüde çalınır: türün kendi ölçüsünde (çoğu 4/4, Roman 9/8) elle yazılmış kalıplar, başka ölçülerde aynı tarzda (kick, trampet, hi-hat, ride, ghost note ve ataklar) ölçünün vuruş gruplarına göre kurulan kalıplar kullanılır. Kick grupların başına, trampet grubun son vuruşuna düşer; ataklar son vuruşa ya da son gruba yayılır. MIDI dosyasına doğru ölçü (zaman imzası) yazılır, FL Studio onu kendisi okur. Dosya adına 4/4 dışındaki ölçü eklenir (ör. `Rock 7-8 110 BPM`).

## Ayarlar
- **Karmaşıklık**: ghost note, ek kick ve hi-hat yoğunluğu.
- **Atak / Fill**: bölüm geçişlerindeki ataklar; nakarata girerken büyük atak.
- **İnsan hissi**: zamanlama ve vuruş gücündeki küçük oynamalar.
- **Şarkıyı takip**: şarkıdaki bas ve vuruşların olduğu yerlere kick koyar.
- **Swing**: "Türe göre" ya da elle.
- **Plak sesi (lo-fi önizleme)**: önizleme bateriye plak tozu, boğuk tizler ve çıtırtı katar (Trip-Hop'ta kendiliğinden açılır). MIDI'yi etkilemez; WAV kaydına da işlenir.
- **Başka bir varyasyon**: aynı ayarlarla farklı bir çalım.
- Zaman çizelgesinde bir **bölüme tıkla**: türünü (kıta/nakarat...) ve bateri yoğunluğunu değiştir, ikiye böl ya da birleştir.

## FL Studio'da
- MIDI dosyası şarkıyla aynı tempoda yazılır. Şarkıyı ve MIDI'yi playlist'te aynı noktadan (1. ölçü) başlat.
- FL'nin tempo ayarını programın bulduğu BPM'e eşitle. BPM her ölçüde dörtlük nota üzerindendir (FL Studio da öyle sayar): 6/8'de 100 BPM, noktalı dörtlükle 66,7 vuruş demektir.
- Notalar General MIDI bateri düzeninde (36 kick, 38 trampet, 42 hi-hat, 49 crash, 51 ride...). FPC ve çoğu bateri eklentisi bunu doğrudan çalar.
