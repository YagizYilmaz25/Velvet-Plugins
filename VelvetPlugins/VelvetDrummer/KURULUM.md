# Velvet BeatMaker (eski adı: Velvet Drummer)

Şarkını dinler, seçtiğin türde bateri yazar. Ses değil **MIDI** üretir: FL Studio'ya sürükleyip istediğin bateri eklentisiyle çaldırırsın.

## Kullanım
1. **Şarkı aç**'a bas ya da şarkıyı pencereye sürükle (WAV, MP3, FLAC, AIFF, OGG).
2. Program tempoyu, ölçüleri ve bölümleri (giriş, kıta, nakarat, köprü, bitiş) kendisi bulur.
   - Tempoyu biliyorsan **BPM** kutusuna yaz (ör. 85) ve Enter'a bas.
   - Tempo yarı ya da iki katı bulunduysa **÷2** / **x2**.
3. **Tür** seç: Jazz Swing, Jazz Ballad, Pop, Rock, Metal, Punk, Boom Bap, Trap, Drill, Trip-Hop, Lo-Fi Hip-Hop, Phonk, Funk, Neo-Soul, Shuffle, House, Drum & Bass, Bossa Nova, Reggaeton, Afrobeats, Reggae One Drop, Roman 9/8, Çiftetelli, Anadolu Rock, Halay.
   - **Trip-Hop**: yavaş, trampet ritmin biraz arkasında, seyrek ve yumuşak. Crash yalnızca nakarata girerken.
   - **Reggae One Drop**: birinci vuruş boş kalır; kick ve trampet üçüncü vuruşta birlikte.
4. **Çal** ile şarkıyla birlikte dinle (programın içindeki basit bateri sesiyle).
5. Beğenince **MIDI'yi FL Studio'ya sürükle** alanından tutup FL'nin playlist'ine ya da bir kanalın piano roll'una bırak; ya da **MIDI kaydet**.

## Ayarlar
- **Karmaşıklık**: ghost note, ek kick ve hi-hat yoğunluğu.
- **Atak / Fill**: bölüm geçişlerindeki ataklar; nakarata girerken büyük atak.
- **İnsan hissi**: zamanlama ve vuruş gücündeki küçük oynamalar. Gerçek davulcu gibi yavaş yavaş kayar (rastgele titreme değil); en üstte yaklaşık ±8 ms.
- **Şarkıyı takip**: şarkıdaki bas ve vuruşların olduğu yerlere kick koyar.
- **Swing**: "Türe göre" ya da elle.
- **Plak sesi (lo-fi önizleme)**: önizleme bateriye plak tozu, boğuk tizler ve çıtırtı katar (Trip-Hop'ta kendiliğinden açılır). MIDI'yi etkilemez; WAV kaydına da işlenir.
- **Başka bir varyasyon**: aynı ayarlarla farklı bir çalım.
- Zaman çizelgesinde bir **bölüme tıkla**: türünü (kıta/nakarat...) ve bateri yoğunluğunu değiştir, ikiye böl ya da birleştir.

## FL Studio'da
- MIDI dosyası şarkıyla aynı tempoda yazılır. Şarkıyı ve MIDI'yi playlist'te aynı noktadan (1. ölçü) başlat.
- FL'nin tempo ayarını programın bulduğu BPM'e eşitle.
- Notalar General MIDI bateri düzeninde (36 kick, 38 trampet, 42 hi-hat, 49 crash, 51 ride...). FPC ve çoğu bateri eklentisi bunu doğrudan çalar.
