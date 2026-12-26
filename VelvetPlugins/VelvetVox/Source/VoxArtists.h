#pragma once

// Velvet Vox – tone presets ("Ton" menu). Each preset is a style target (tone balance, compression,
// character, saturation, space, pitch correction) that the chain is built toward, so it still adapts
// to the singer's own voice after LEARN.
//
// 1.4: presets are named after the sound, not after people. The ORDER never changes: the "artist"
// parameter stores the index, so projects saved with 1.0-1.3 open with the same preset (now under
// its new name). New presets are only ever appended.

#include "VoxAnalysis.h"
#include <string>

namespace vox
{

// pitch correction a preset turns on (speed in ms, humanize and amount 0..1)
struct TuneRef { bool on = false; float speedMs = 20.0f, humanize = 0.2f, amount = 1.0f; };

struct Artist   // a tone preset (the name is kept so older code / docs still read)
{
    const char* name;
    int style;
    StyleRef ref;
    TuneRef tune;
    const char* note;      // what the preset aims for (shown in the plugin)
};

inline TuneRef artistTune (const Artist& a) { return a.tune; }

// StyleRef order: presence, air, body, hpfScale, mudBase, ratio, attack, release, GR, leveler, deEss, sat,
//                 verbType (0 Plate 1 Room 2 Chamber 3 Hall), verbMix, decay, pre, delayOn, div (0 1/16 1 1/8 2 1/8. 3 1/4 4 1/4. 5 1/2), dlyMix, dlyFb, gate
// withCharacter (ref, compStyle 0 Clean 1 FET 2 Opto, parallel mix, saturation 0 Tube 1 Tape 2 Console, dynamic harshness, doubler, doubler width)
inline const std::vector<Artist>& artists()
{
    static const std::vector<Artist> a {
        { "Polished Pop Lead", Pop, { -9.5f, -8.5f, -1.5f, 1.0f, 1.0f, 4.0f, 5, 80, 5.0f, .40f, 6, .20f, 0, .28f, 1.8f, 40, true, 3, .20f, .20f, 0 },
          {}, "Parlak, cilalı modern pop: hızlı FET + leveler, plate ve 1/4 delay" },
        { "Warm Intimate Pop", Pop, withCharacter ({ -10.5f, -10.f, -0.5f, 0.9f, 0.5f, 3.0f, 10, 120, 4.0f, .40f, 5, .15f, 1, .18f, 1.0f, 20, true, 2, .12f, .15f, 0 }, 2, 1.00f, 1, 0.50f, 0.00f, 0.80f),
          {}, "Sıcak, yakın, doğal: yumuşak opto, kısa oda" },
        { "Airy Pop Diva", Pop, withCharacter ({ -9.5f, -7.0f, -2.0f, 1.0f, 1.0f, 4.0f, 8, 100, 6.0f, .50f, 7, .15f, 3, .32f, 2.4f, 50, true, 3, .22f, .25f, 0 }, 1, 1.00f, 0, 0.60f, 0.18f, 0.90f),
          {}, "Bol hava, parlak üst; büyük hall, hafif doubler" },
        { "Smooth Modern Pop", Pop, { -10.f, -8.5f, -1.0f, 1.0f, 1.0f, 4.0f, 6, 90, 5.0f, .45f, 6, .20f, 0, .24f, 1.6f, 35, true, 2, .16f, .20f, 0 },
          {}, "Yumuşak modern pop; plate, ılık saturasyon" },
        { "Melodic Pop-Rap", Pop, withCharacter ({ -10.f, -9.5f, -0.5f, 1.0f, 1.0f, 4.0f, 5, 80, 6.0f, .40f, 6, .40f, 3, .30f, 2.2f, 30, true, 3, .22f, .28f, 0 }, 1, 1.00f, 1, 0.60f, 0.15f, 0.80f),
          { true, 18.0f, 0.30f, 1.00f }, "Sıcak, doygun, geniş reverb; orta hızda tune" },
        { "Whisper Close-Up", Pop, withCharacter ({ -10.5f, -8.5f, -0.5f, 1.0f, 2.5f, 2.5f, 20, 200, 3.0f, .60f, 6, .10f, 1, .00f, 1.0f, 10, false, 3, .0f, .0f, 0 }, 2, 1.00f, 1, 0.60f, 0.00f, 0.80f),
          {}, "Kuru (reverb yok), çok yakın: yumuşak opto, 200 Hz-2 kHz arası hafif azaltma, belirgin de-esser" },
        { "Dance Pop Punch", Pop, withCharacter ({ -9.5f, -9.0f, -1.0f, 1.0f, 1.0f, 4.5f, 4, 70, 6.0f, .40f, 6, .25f, 0, .22f, 1.4f, 30, true, 1, .14f, .18f, 0 }, 1, 1.00f, 2, 0.60f, 0.00f, 0.80f),
          {}, "Vurucu, koyu tınılı dans pop; FET, plate" },
        { "Retro Funk Pop", Pop, withCharacter ({ -9.0f, -9.0f, -1.5f, 1.0f, 1.0f, 5.0f, 3, 60, 7.0f, .40f, 6, .35f, 1, .20f, 1.0f, 15, true, 1, .10f, .12f, 0 }, 1, 0.90f, 2, 0.50f, 0.00f, 0.80f),
          {}, "Retro, vurucu, parlak; kısa oda, konsol rengi" },
        { "Big Stage Pop", Pop, withCharacter ({ -9.0f, -9.0f, -1.5f, 1.0f, 1.0f, 4.5f, 4, 80, 6.0f, .50f, 6, .30f, 3, .26f, 2.0f, 40, true, 3, .18f, .22f, 0 }, 1, 1.00f, 0, 0.60f, 0.20f, 0.85f),
          {}, "Güçlü, büyük; hall + delay, doubler" },
        { "Light Bubblegum Pop", Pop, { -9.5f, -7.5f, -2.0f, 1.0f, 1.0f, 3.5f, 8, 100, 5.0f, .45f, 7, .15f, 0, .26f, 1.6f, 40, true, 3, .16f, .20f, 0 },
          {}, "Hafif, havalı, tatlı; plate" },
        { "Moody Melodic Rap", Rap, withCharacter ({ -11.f, -9.5f, 0.5f, 0.85f, 0.5f, 3.0f, 10, 120, 4.0f, .50f, 6, .15f, 1, .12f, 1.0f, 15, true, 3, .10f, .15f, 0 }, 2, 1.00f, 1, 0.60f, 0.00f, 0.80f),
          { true, 35.0f, 0.45f, 0.80f }, "Sıcak, yakın, çoğunlukla kuru; hafif opto, hafif tune" },
        { "Aggressive Rap Lead", Rap, withCharacter ({ -9.0f, -10.f, 0.0f, 0.85f, 0.5f, 6.0f, 2, 50, 8.0f, .40f, 7, .35f, 1, .08f, 0.7f, 5, false, 1, .0f, .0f, 0 }, 1, 1.00f, 2, 0.60f, 0.00f, 0.80f),
          {}, "Agresif, kuru, sıkı FET; konsol rengi" },
        { "Dry Soul Rap", Rap, withCharacter ({ -10.f, -10.f, 0.5f, 0.85f, 0.5f, 4.0f, 5, 80, 6.0f, .50f, 6, .30f, 1, .00f, 0.8f, 10, false, 1, .0f, .0f, 0 }, 1, 1.00f, 0, 0.60f, 0.00f, 0.80f),
          {}, "Vokalde reverb yok, seviyeyi kompresör taşır; sıcak tüp" },
        { "Dark Space Trap", Rap, withCharacter ({ -10.5f, -9.f, 0.0f, 0.85f, 0.5f, 4.0f, 4, 70, 6.0f, .40f, 7, .30f, 3, .34f, 2.8f, 30, true, 4, .26f, .35f, 0 }, 1, 1.00f, 2, 0.60f, 0.22f, 0.90f),
          { true, 2.0f, 0.05f, 1.00f }, "Karanlık, uzaysı; sert ve hızlı tune, büyük reverb + delay, doubler" },
        { "Emo Melodic Trap", Rap, withCharacter ({ -10.f, -9.0f, -0.5f, 0.85f, 0.5f, 4.0f, 5, 80, 6.0f, .40f, 6, .25f, 3, .26f, 2.0f, 25, true, 3, .20f, .25f, 0 }, 1, 1.00f, 1, 0.60f, 0.12f, 0.80f),
          { true, 12.0f, 0.20f, 1.00f }, "Melodik, duygulu trap; hızlı tune, reverb + delay" },
        { "Clear Conscious Rap", Rap, withCharacter ({ -9.5f, -9.5f, 0.0f, 0.85f, 0.5f, 4.5f, 3, 60, 6.0f, .40f, 6, .25f, 1, .10f, 0.8f, 10, true, 1, .08f, .10f, 0 }, 1, 1.00f, 2, 0.60f, 0.00f, 0.80f),
          {}, "Net, öne çıkan, kuruya yakın; FET" },
        { "Dark Auto Trap", Rap, withCharacter ({ -10.5f, -10.f, 0.5f, 0.85f, 0.5f, 4.0f, 4, 70, 6.0f, .40f, 7, .40f, 0, .24f, 1.6f, 20, true, 3, .18f, .25f, 0 }, 1, 1.00f, 2, 0.60f, 0.15f, 0.80f),
          { true, 4.0f, 0.10f, 1.00f }, "Koyu, doygun; çok hızlı tune, plate" },
        { "Deep Dry Trap", Rap, withCharacter ({ -11.f, -10.5f, 1.0f, 0.85f, 0.5f, 4.0f, 5, 80, 6.0f, .50f, 6, .30f, 1, .10f, 0.8f, 10, true, 1, .08f, .10f, 0 }, 1, 1.00f, 2, 0.60f, 0.00f, 0.80f),
          { true, 25.0f, 0.35f, 0.80f }, "Kalın, koyu, kuru; hafif tune" },
        { "Hyper Robot Trap", Rap, withCharacter ({ -9.0f, -8.0f, 0.0f, 0.85f, 0.5f, 4.0f, 2, 50, 7.0f, .30f, 7, .60f, 1, .16f, 0.8f, 10, true, 1, .14f, .12f, 0 }, 1, 1.00f, 2, 0.60f, 0.15f, 0.90f),
          { true, 0.0f, 0.00f, 1.00f }, "Doygun, parlak, kısa reverb, 1/8 delay; tam sert tune (0 ms)" },
        { "Warm Boom Bap", Rap, withCharacter ({ -10.5f, -10.f, 0.5f, 0.85f, 0.5f, 3.5f, 6, 90, 5.0f, .45f, 6, .20f, 1, .12f, 0.9f, 15, false, 1, .0f, .0f, 0 }, 2, 1.00f, 0, 0.50f, 0.00f, 0.80f),
          {}, "Sıcak, doğal, hafif oda; tüp" },
        { "Nu-Metal Power", Rock, withCharacter ({ -8.5f, -10.f, -2.0f, 1.0f, 1.5f, 5.0f, 3, 60, 8.0f, .50f, 6, .45f, 0, .22f, 1.4f, 25, true, 1, .12f, .15f, 0 }, 1, 0.80f, 2, 0.50f, 0.25f, 0.90f),
          {}, "Agresif, yoğun; FET + paralel, konsol, plate, doubler" },
        { "Epic Arena Rock", Rock, withCharacter ({ -9.0f, -9.5f, -1.5f, 1.0f, 1.0f, 4.0f, 5, 80, 6.0f, .40f, 6, .30f, 3, .28f, 2.2f, 40, true, 3, .20f, .25f, 0 }, 1, 0.85f, 0, 0.50f, 0.22f, 0.90f),
          {}, "Büyük, görkemli; hall + delay, doubler" },
        { "Indie Slapback", Rock, withCharacter ({ -9.5f, -11.f, -1.0f, 1.0f, 1.0f, 4.0f, 5, 80, 6.0f, .40f, 5, .40f, 1, .20f, 1.0f, 15, true, 0, .18f, .05f, 0 }, 1, 0.90f, 1, 0.50f, 0.00f, 0.80f),
          {}, "Retro, kısa slapback delay, oda; bant" },
        { "Funk Rock Punch", Rock, withCharacter ({ -9.0f, -10.5f, -1.5f, 1.0f, 1.5f, 4.5f, 3, 60, 7.0f, .40f, 6, .35f, 1, .15f, 0.9f, 10, true, 1, .10f, .12f, 0 }, 1, 0.85f, 2, 0.50f, 0.00f, 0.80f),
          {}, "Vurucu, kuruya yakın; FET" },
        { "Raw Grunge", Rock, withCharacter ({ -8.5f, -11.f, -1.5f, 1.0f, 1.5f, 6.0f, 2, 50, 9.0f, .40f, 5, .65f, 1, .12f, 0.8f, 5, false, 1, .0f, .0f, 0 }, 1, 0.80f, 2, 0.40f, 0.00f, 0.80f),
          {}, "Ham, distortion'lı, kuru; çok sıkı FET, sert konsol" },
        { "Hard Rock Scream", Rock, withCharacter ({ -8.0f, -10.f, -2.5f, 1.0f, 1.5f, 4.0f, 3, 60, 6.0f, .30f, 5, .50f, 0, .20f, 1.3f, 20, true, 1, .08f, .10f, 0 }, 1, 0.85f, 2, 0.50f, 0.00f, 0.80f),
          {}, "Parlak, hırıltılı; plate" },
        { "Heavy Metal Lead", Rock, withCharacter ({ -8.5f, -11.f, -2.0f, 1.0f, 1.5f, 5.0f, 3, 60, 8.0f, .50f, 6, .45f, 0, .16f, 1.2f, 20, true, 1, .08f, .10f, 0 }, 1, 0.80f, 2, 0.50f, 0.30f, 0.95f),
          {}, "Sıkı, orta frekansları öne çıkan; paralel FET, konsol, doubler" },
        { "80s Hard Rock", Rock, withCharacter ({ -8.5f, -9.5f, -2.5f, 1.0f, 1.5f, 4.5f, 3, 70, 7.0f, .40f, 6, .40f, 0, .24f, 1.6f, 30, true, 3, .20f, .25f, 0 }, 1, 0.85f, 0, 0.50f, 0.15f, 0.85f),
          {}, "Tiz, parlak; plate + delay" },
        { "Stadium Ambient Rock", Rock, withCharacter ({ -10.f, -9.5f, -1.5f, 1.0f, 1.0f, 3.5f, 8, 120, 5.0f, .50f, 6, .20f, 3, .32f, 2.6f, 40, true, 4, .20f, .30f, 0 }, 2, 1.00f, 1, 0.50f, 0.18f, 0.90f),
          {}, "Havalı, geniş hall + delay, opto" },
        { "Modern Anthem Rock", Rock, withCharacter ({ -9.0f, -9.5f, -1.5f, 1.0f, 1.5f, 5.0f, 3, 70, 7.0f, .50f, 6, .35f, 3, .26f, 2.0f, 30, true, 3, .16f, .20f, 0 }, 1, 0.85f, 2, 0.50f, 0.25f, 0.90f),
          {}, "Büyük, vurucu; hall, doubler" },
        { "80s Synthwave R&B", RnB, withCharacter ({ -10.f, -8.0f, -1.0f, 0.9f, 0.5f, 4.0f, 6, 90, 5.0f, .50f, 7, .20f, 3, .34f, 2.6f, 45, true, 3, .26f, .30f, 0 }, 2, 1.00f, 1, 0.60f, 0.15f, 0.90f),
          {}, "Havalı, 80'ler tadında hall + delay, hafif doubler" },
        { "Bright Pop R&B", RnB, withCharacter ({ -9.5f, -8.5f, -1.0f, 0.9f, 0.5f, 4.5f, 4, 70, 6.0f, .45f, 6, .25f, 0, .24f, 1.6f, 35, true, 2, .16f, .20f, 0 }, 1, 1.00f, 0, 0.60f, 0.00f, 0.80f),
          {}, "Parlak, vurucu; plate" },
        { "Glossy Dance R&B", RnB, withCharacter ({ -9.5f, -8.0f, -1.0f, 0.9f, 0.5f, 4.0f, 5, 80, 6.0f, .50f, 7, .20f, 0, .26f, 1.8f, 35, true, 3, .18f, .22f, 0 }, 1, 1.00f, 0, 0.60f, 0.10f, 0.80f),
          {}, "Cilalı, parlak; plate" },
        { "Dreamy Neo-Soul", RnB, withCharacter ({ -10.5f, -8.5f, 0.0f, 0.9f, 0.5f, 3.0f, 10, 120, 4.5f, .50f, 6, .20f, 3, .30f, 2.4f, 40, true, 3, .20f, .25f, 0 }, 2, 1.00f, 1, 0.60f, 0.18f, 0.90f),
          {}, "Sıcak, yakın, havalı reverb, opto, doubler" },
        { "Intimate Alt R&B", RnB, { -11.f, -9.5f, 0.0f, 0.9f, 0.5f, 3.0f, 12, 150, 4.0f, .50f, 5, .15f, 1, .14f, 1.0f, 15, false, 3, .0f, .0f, 0 },
          {}, "Yakın, sıcak, kuruya yakın; opto, bant" },
        { "Power Diva R&B", RnB, withCharacter ({ -9.0f, -8.5f, -1.0f, 0.9f, 0.5f, 4.5f, 4, 80, 6.0f, .50f, 6, .25f, 0, .26f, 1.8f, 35, true, 3, .16f, .20f, 0 }, 1, 1.00f, 0, 0.60f, 0.00f, 0.80f),
          {}, "Güçlü, parlak; plate" },
        { "Smooth Classic R&B", RnB, { -10.f, -8.5f, -0.5f, 0.9f, 0.5f, 4.0f, 6, 90, 5.0f, .50f, 6, .20f, 0, .26f, 1.8f, 35, true, 3, .18f, .22f, 0 },
          {}, "Yumuşak, cilalı; plate" },
        { "Soft Soul Hall", RnB, { -11.f, -9.5f, 0.5f, 0.9f, 0.5f, 2.5f, 15, 150, 3.5f, .40f, 5, .15f, 3, .30f, 2.4f, 30, false, 3, .0f, .0f, 0 },
          {}, "Sıcak, yumuşak; hall" },
        { "Dark Slow R&B", RnB, withCharacter ({ -11.f, -10.f, 0.5f, 0.9f, 0.5f, 3.0f, 10, 120, 4.5f, .50f, 6, .25f, 3, .30f, 2.4f, 35, true, 3, .18f, .25f, 0 }, 2, 1.00f, 1, 0.60f, 0.12f, 0.80f),
          {}, "Koyu, yumuşak, bol reverb" },
        { "Deep Baritone Soul", RnB, { -11.f, -10.f, 1.0f, 0.9f, 0.5f, 3.0f, 10, 130, 4.5f, .50f, 5, .20f, 0, .26f, 2.0f, 30, true, 3, .14f, .20f, 0 },
          {}, "Derin bariton, sıcak; plate" },
        { "Powerful Ballad", Acoustic, { -11.f, -10.f, -1.0f, 0.85f, 0.5f, 3.0f, 10, 120, 4.5f, .50f, 5, .25f, 3, .30f, 2.2f, 30, true, 3, .12f, .20f, 0 },
          {}, "Güçlü, hırıltılı; hall" },
        { "Deep Soul Folk", Acoustic, { -12.f, -10.5f, 0.0f, 0.85f, 0.5f, 2.5f, 15, 150, 3.5f, .40f, 5, .20f, 2, .28f, 2.0f, 25, false, 3, .0f, .0f, 0 },
          {}, "Derin, sıcak; chamber" },
        { "Natural Folk", Acoustic, { -11.5f, -10.f, -1.0f, 0.85f, 0.5f, 2.5f, 12, 130, 3.5f, .40f, 5, .15f, 1, .20f, 1.2f, 20, false, 3, .0f, .0f, 0 },
          {}, "Doğal; oda" },
        { "Bright Acoustic Pop", Acoustic, withCharacter ({ -11.f, -9.0f, -1.5f, 0.85f, 0.5f, 3.0f, 10, 120, 4.0f, .40f, 6, .12f, 0, .22f, 1.6f, 25, true, 2, .10f, .15f, 0 }, 2, 1.00f, 0, 0.50f, 0.00f, 0.80f),
          {}, "Parlak, temiz; plate" },
        { "Airy Indie Folk", Acoustic, { -11.5f, -9.0f, -1.0f, 0.85f, 0.5f, 2.5f, 12, 140, 3.5f, .40f, 5, .12f, 3, .28f, 2.2f, 35, true, 3, .12f, .20f, 0 },
          {}, "Yumuşak, havalı; hall" },
        { "Street Busker", Acoustic, { -11.f, -9.5f, -1.5f, 0.85f, 0.5f, 2.5f, 12, 130, 3.5f, .40f, 5, .12f, 1, .20f, 1.2f, 20, false, 3, .0f, .0f, 0 },
          {}, "İnce, parlak; oda" },
        { "Raspy Big Ballad", Acoustic, withCharacter ({ -10.5f, -9.5f, -1.0f, 0.85f, 0.5f, 3.5f, 8, 110, 5.0f, .50f, 6, .30f, 3, .30f, 2.4f, 35, true, 3, .14f, .22f, 0 }, 1, 0.90f, 1, 0.50f, 0.00f, 0.80f),
          {}, "Hırıltılı, güçlü; hall" },
        { "Laid-back Beach", Acoustic, { -12.5f, -11.f, 0.0f, 0.85f, 0.5f, 2.0f, 20, 200, 3.0f, .30f, 4, .10f, 1, .12f, 0.8f, 10, false, 3, .0f, .0f, 0 },
          {}, "Çok doğal, kuru, sıcak" },
        { "Honest Singer-Songwriter", Acoustic, { -12.f, -10.5f, 0.0f, 0.85f, 0.5f, 2.0f, 20, 200, 3.0f, .40f, 4, .10f, 1, .15f, 1.0f, 15, false, 3, .0f, .0f, 0 },
          {}, "Doğal, sıcak; oda" },
        { "Jazz Lounge", Acoustic, { -12.5f, -10.f, 0.0f, 0.85f, 0.5f, 2.0f, 20, 200, 3.0f, .40f, 4, .12f, 2, .24f, 1.8f, 20, false, 3, .0f, .0f, 0 },
          {}, "Yumuşak, sıcak, caz; chamber" },
        { "Trip-Hop Noir", RnB, withCharacter ({ -10.f, -11.f, 0.0f, 0.9f, 0.5f, 4.0f, 6, 90, 5.5f, .50f, 6, .40f, 0, .26f, 1.5f, 10, false, 3, .0f, .0f, 0 }, 2, 1.00f, 1, 0.40f, 0.00f, 0.80f),
          {}, "Karanlık, eski kayıt tınısı; lambalı mikrofon ve yaylı yankı fikri (Vox'ta en yakını kısa plate), bant rengi" },
        { "Alt Rock Melancholy", Rock, withCharacter ({ -9.5f, -9.0f, -0.5f, 0.85f, 1.0f, 5.0f, 2, 60, 7.0f, .40f, 6, .25f, 2, .24f, 1.8f, 15, false, 1, .0f, .0f, 0 }, 1, 1.00f, 0, 0.50f, 0.00f, 0.80f),
          {}, "Bol alt, açık tiz, sıkı FET kompresyon, lambalı mikrofon ve pultec tipi EQ fikri; chamber" },
        { "Broadcast Voice", Podcast, withCharacter ({ -11.f, -11.f, 0.5f, 1.10f, 1.0f, 3.5f, 5, 100, 6.0f, .60f, 6, .10f, 1, .00f, 0.6f, 5, false, 1, .0f, .0f, 6.0f }, 0, 1.00f, 0, 0.60f, 0.00f, 0.80f),
          {}, "Radyo / yayın sesi: sıkı ama doğal, kuru, belirgin alt ve net orta" },
        { "Warm Storyteller", Podcast, withCharacter ({ -12.f, -11.5f, 1.0f, 1.00f, 1.0f, 2.5f, 15, 200, 4.0f, .60f, 5, .15f, 1, .00f, 0.6f, 5, false, 1, .0f, .0f, 6.0f }, 2, 1.00f, 1, 0.50f, 0.00f, 0.80f),
          {}, "Sesli kitap / anlatıcı: sıcak, yumuşak opto, kuru" },
        { "Clear Interview", Podcast, withCharacter ({ -10.f, -10.5f, -0.5f, 1.15f, 1.5f, 3.0f, 5, 90, 5.0f, .65f, 6, .08f, 1, .00f, 0.6f, 5, false, 1, .0f, .0f, 8.0f }, 0, 1.00f, 0, 0.60f, 0.00f, 0.80f),
          {}, "Röportaj / konuşma: anlaşılırlık önde, gürültü kapısı biraz daha sıkı" },
        { "UK Drill Edge", Rap, withCharacter ({ -9.5f, -9.5f, 0.0f, 0.85f, 0.5f, 5.0f, 2, 50, 7.0f, .40f, 7, .40f, 1, .08f, 0.7f, 5, true, 0, .10f, .10f, 0 }, 1, 1.00f, 2, 0.60f, 0.00f, 0.80f),
          {}, "Sert, kuru, öne itilmiş; FET + konsol, 1/16 kısa delay" },
        { "Lo-fi Bedroom", Pop, withCharacter ({ -11.f, -12.f, 0.5f, 1.10f, 0.5f, 3.0f, 10, 150, 4.0f, .40f, 5, .45f, 2, .22f, 1.4f, 15, true, 3, .14f, .25f, 0 }, 2, 1.00f, 1, 0.40f, 0.12f, 0.70f),
          {}, "Yatak odası lo-fi: karanlık üst, belirgin bant rengi, chamber" },
        { "Vintage Soul Tape", RnB, withCharacter ({ -10.5f, -11.f, 0.5f, 0.95f, 0.5f, 3.5f, 12, 140, 5.0f, .50f, 6, .40f, 0, .24f, 1.6f, 30, true, 2, .14f, .20f, 0 }, 2, 1.00f, 1, 0.50f, 0.00f, 0.80f),
          {}, "60'lar soul tadı: opto + bant saturasyonu, plate, 1/8. delay" },
    };
    return a;
}

// the first 50 entries are the five style lists (10 each); later ones were appended
constexpr int kTopListSize = 50;

// preset parameter value: 0 = the style's own settings, 1..N = artists()[value - 1]
inline const Artist* artistFor (int value, int style)
{
    const auto& a = artists();
    if (value <= 0 || value > (int) a.size()) return nullptr;
    const auto& x = a[(size_t) value - 1];
    return x.style == style ? &x : nullptr;
}

} // namespace vox
