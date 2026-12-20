#pragma once

// Velvet Vox – artist presets: for each style, the 10 most-streamed artists (Spotify all-time list,
// December 2026, plus Yeat, Portishead and Radiohead, asked for by name). Each preset is a style target (tone balance, compression,
// saturation, space) that the chain is built toward, so it still adapts to the singer's own voice.
//
// documented = based on engineer interviews / articles (see notes); everything else is an estimate
// from how the released records sound. Since 1.2 the chain starts with pitch correction (Velvet Tune
// engine): the artists known for an audible tuned sound switch it on with their own retune speed.

#include "VoxAnalysis.h"
#include <string>

namespace vox
{

// pitch correction an artist preset turns on (speed in ms, humanize and amount 0..1)
struct TuneRef { bool on = false; float speedMs = 20.0f, humanize = 0.2f, amount = 1.0f; };

struct Artist
{
    const char* name;
    int style;
    bool documented;
    StyleRef ref;
    const char* note;      // what the preset is based on (shown in the plugin)
};

// estimates from the records: hard, fast tuning for melodic trap, light tuning where it is only polish
inline TuneRef artistTune (const Artist& a)
{
    const std::string n (a.name);
    if (n == "Yeat")         return { true, 0.0f,  0.00f, 1.00f };
    if (n == "Travis Scott") return { true, 2.0f,  0.05f, 1.00f };
    if (n == "Future")       return { true, 4.0f,  0.10f, 1.00f };
    if (n == "Juice WRLD")   return { true, 12.0f, 0.20f, 1.00f };
    if (n == "Post Malone")  return { true, 18.0f, 0.30f, 1.00f };
    if (n == "21 Savage")    return { true, 25.0f, 0.35f, 0.80f };
    if (n == "Drake")        return { true, 35.0f, 0.45f, 0.80f };
    return {};
}

// StyleRef order: presence, air, body, hpfScale, mudBase, ratio, attack, release, GR, leveler, deEss, sat,
//                 verbType (0 Plate 1 Room 2 Chamber 3 Hall), verbMix, decay, pre, delayOn, div (0 1/16 1 1/8 2 1/8. 3 1/4 4 1/4. 5 1/2), dlyMix, dlyFb, gate
inline const std::vector<Artist>& artists()
{
    static const std::vector<Artist> a {
        // ---- Pop ----
        { "Taylor Swift",      Pop, false, { -9.5f, -8.5f, -1.5f, 1.0f, 1.0f, 4.0f, 5, 80, 5.0f, .40f, 6, .20f, 0, .28f, 1.8f, 40, true, 3, .20f, .20f, 0 }, "Parlak, cilalı pop vokal; plate + 1/4 delay (tahmin)" },
        { "Ed Sheeran",        Pop, false, { -10.5f, -10.f, -0.5f, 0.9f, 0.5f, 3.0f, 10, 120, 4.0f, .40f, 5, .15f, 1, .18f, 1.0f, 20, true, 2, .12f, .15f, 0 }, "Sıcak, yakın, doğal; kısa oda (tahmin)" },
        { "Ariana Grande",     Pop, false, { -9.5f, -7.0f, -2.0f, 1.0f, 1.0f, 4.0f, 8, 100, 6.0f, .50f, 7, .15f, 3, .32f, 2.4f, 50, true, 3, .22f, .25f, 0 }, "Çok havalı, parlak; büyük hall (tahmin)" },
        { "Justin Bieber",     Pop, false, { -10.f, -8.5f, -1.0f, 1.0f, 1.0f, 4.0f, 6, 90, 5.0f, .45f, 6, .20f, 0, .24f, 1.6f, 35, true, 2, .16f, .20f, 0 }, "Yumuşak modern pop; plate (tahmin)" },
        { "Post Malone",       Pop, false, { -10.f, -9.5f, -0.5f, 1.0f, 1.0f, 4.0f, 5, 80, 6.0f, .40f, 6, .40f, 3, .30f, 2.2f, 30, true, 3, .22f, .28f, 0 }, "Sıcak, doygun, geniş reverb, orta hızda tune (tahmin)" },
        { "Billie Eilish",     Pop, true,  { -10.5f, -8.5f, -0.5f, 1.0f, 2.5f, 2.5f, 20, 200, 3.0f, .60f, 6, .10f, 1, .00f, 1.0f, 10, false, 3, .0f, .0f, 0 }, "Kuru (reverb yok), hafif 670 kompresör, 6.5 kHz de-esser, 200 Hz-2 kHz azaltma, vocal rider (Sound On Sound, Bad Guy)" },
        { "Dua Lipa",          Pop, false, { -9.5f, -9.0f, -1.0f, 1.0f, 1.0f, 4.5f, 4, 70, 6.0f, .40f, 6, .25f, 0, .22f, 1.4f, 30, true, 1, .14f, .18f, 0 }, "Vurucu, koyu tınılı dans pop; plate (tahmin)" },
        { "Bruno Mars",        Pop, false, { -9.0f, -9.0f, -1.5f, 1.0f, 1.0f, 5.0f, 3, 60, 7.0f, .40f, 6, .35f, 1, .20f, 1.0f, 15, true, 1, .10f, .12f, 0 }, "Retro, vurucu, parlak; kısa oda (tahmin)" },
        { "Lady Gaga",         Pop, false, { -9.0f, -9.0f, -1.5f, 1.0f, 1.0f, 4.5f, 4, 80, 6.0f, .50f, 6, .30f, 3, .26f, 2.0f, 40, true, 3, .18f, .22f, 0 }, "Güçlü, büyük; hall + delay (tahmin)" },
        { "Sabrina Carpenter", Pop, false, { -9.5f, -7.5f, -2.0f, 1.0f, 1.0f, 3.5f, 8, 100, 5.0f, .45f, 7, .15f, 0, .26f, 1.6f, 40, true, 3, .16f, .20f, 0 }, "Hafif, havalı; plate (tahmin)" },
        // ---- Rap ----
        { "Drake",             Rap, true,  { -11.f, -9.5f, 0.5f, 0.85f, 0.5f, 3.0f, 10, 120, 4.0f, .50f, 6, .15f, 1, .12f, 1.0f, 15, true, 3, .10f, .15f, 0 }, "Sony C800G / SM57, Neve 1073, hafif LA-2A, Pultec, hafif Auto-Tune, de-esser, çoğunlukla kuru (Sound On Sound, Headlines)" },
        { "Eminem",            Rap, false, { -9.0f, -10.f, 0.0f, 0.85f, 0.5f, 6.0f, 2, 50, 8.0f, .40f, 7, .35f, 1, .08f, 0.7f, 5, false, 1, .0f, .0f, 0 }, "Agresif, kuru, sıkı kompresyon (tahmin)" },
        { "Kanye West",        Rap, true,  { -10.f, -10.f, 0.5f, 0.85f, 0.5f, 4.0f, 5, 80, 6.0f, .50f, 6, .30f, 1, .00f, 0.8f, 10, false, 1, .0f, .0f, 0 }, "Late Registration'da vokalde hiç reverb yok, seviye kompresörle (Sound On Sound); ton tahmin" },
        { "Travis Scott",      Rap, false, { -10.5f, -9.f, 0.0f, 0.85f, 0.5f, 4.0f, 4, 70, 6.0f, .40f, 7, .30f, 3, .34f, 2.8f, 30, true, 4, .26f, .35f, 0 }, "Karanlık, uzaysı; sert ve hızlı tune, büyük reverb + delay (tahmin)" },
        { "Juice WRLD",        Rap, false, { -10.f, -9.0f, -0.5f, 0.85f, 0.5f, 4.0f, 5, 80, 6.0f, .40f, 6, .25f, 3, .26f, 2.0f, 25, true, 3, .20f, .25f, 0 }, "Melodik emo rap; hızlı tune, reverb + delay (tahmin)" },
        { "Kendrick Lamar",    Rap, false, { -9.5f, -9.5f, 0.0f, 0.85f, 0.5f, 4.5f, 3, 60, 6.0f, .40f, 6, .25f, 1, .10f, 0.8f, 10, true, 1, .08f, .10f, 0 }, "Net, öne çıkan, kuruya yakın (tahmin)" },
        { "Future",            Rap, false, { -10.5f, -10.f, 0.5f, 0.85f, 0.5f, 4.0f, 4, 70, 6.0f, .40f, 7, .40f, 0, .24f, 1.6f, 20, true, 3, .18f, .25f, 0 }, "Koyu, doygun; çok hızlı tune, plate (tahmin)" },
        { "21 Savage",         Rap, false, { -11.f, -10.5f, 1.0f, 0.85f, 0.5f, 4.0f, 5, 80, 6.0f, .50f, 6, .30f, 1, .10f, 0.8f, 10, true, 1, .08f, .10f, 0 }, "Kalın, koyu, kuru; hafif tune (tahmin)" },
        { "Yeat",              Rap, false, { -9.0f, -8.0f, 0.0f, 0.85f, 0.5f, 4.0f, 2, 50, 7.0f, .30f, 7, .60f, 1, .16f, 0.8f, 10, true, 1, .14f, .12f, 0 }, "Doygun, parlak, kısa reverb, 1/8 delay; tam sert tune (tahmin, taklit rehberlerine göre)" },
        { "J. Cole",           Rap, false, { -10.5f, -10.f, 0.5f, 0.85f, 0.5f, 3.5f, 6, 90, 5.0f, .45f, 6, .20f, 1, .12f, 0.9f, 15, false, 1, .0f, .0f, 0 }, "Sıcak, doğal, hafif oda (tahmin)" },
        // ---- Rock ----
        { "Linkin Park",       Rock, false, { -8.5f, -10.f, -2.0f, 1.0f, 1.5f, 5.0f, 3, 60, 8.0f, .50f, 6, .45f, 0, .22f, 1.4f, 25, true, 1, .12f, .15f, 0 }, "Agresif, yoğun; plate (tahmin)" },
        { "Queen",             Rock, false, { -9.0f, -9.5f, -1.5f, 1.0f, 1.0f, 4.0f, 5, 80, 6.0f, .40f, 6, .30f, 3, .28f, 2.2f, 40, true, 3, .20f, .25f, 0 }, "Büyük, görkemli; hall + delay (tahmin)" },
        { "Arctic Monkeys",    Rock, false, { -9.5f, -11.f, -1.0f, 1.0f, 1.0f, 4.0f, 5, 80, 6.0f, .40f, 5, .40f, 1, .20f, 1.0f, 15, true, 0, .18f, .05f, 0 }, "Retro, slapback, oda (tahmin)" },
        { "Red Hot Chili Peppers", Rock, false, { -9.0f, -10.5f, -1.5f, 1.0f, 1.5f, 4.5f, 3, 60, 7.0f, .40f, 6, .35f, 1, .15f, 0.9f, 10, true, 1, .10f, .12f, 0 }, "Vurucu, kuruya yakın (tahmin)" },
        { "Nirvana",           Rock, false, { -8.5f, -11.f, -1.5f, 1.0f, 1.5f, 6.0f, 2, 50, 9.0f, .40f, 5, .65f, 1, .12f, 0.8f, 5, false, 1, .0f, .0f, 0 }, "Ham, distortion'lı, kuru (tahmin)" },
        { "AC/DC",             Rock, false, { -8.0f, -10.f, -2.5f, 1.0f, 1.5f, 4.0f, 3, 60, 6.0f, .30f, 5, .50f, 0, .20f, 1.3f, 20, true, 1, .08f, .10f, 0 }, "Parlak, hırıltılı; plate (tahmin)" },
        { "Metallica",         Rock, true,  { -8.5f, -11.f, -2.0f, 1.0f, 1.5f, 5.0f, 3, 60, 8.0f, .50f, 6, .45f, 0, .16f, 1.2f, 20, true, 1, .08f, .10f, 0 }, "Hetfield Black Album'da SM57 ile kaydetti (Mix); sıkı, orta frekanslı ton tahmin" },
        { "Guns N' Roses",     Rock, false, { -8.5f, -9.5f, -2.5f, 1.0f, 1.5f, 4.5f, 3, 70, 7.0f, .40f, 6, .40f, 0, .24f, 1.6f, 30, true, 3, .20f, .25f, 0 }, "Tiz, parlak; plate + delay (tahmin)" },
        { "Coldplay",          Rock, false, { -10.f, -9.5f, -1.5f, 1.0f, 1.0f, 3.5f, 8, 120, 5.0f, .50f, 6, .20f, 3, .32f, 2.6f, 40, true, 4, .20f, .30f, 0 }, "Havalı, geniş hall + delay (tahmin)" },
        { "Imagine Dragons",   Rock, false, { -9.0f, -9.5f, -1.5f, 1.0f, 1.5f, 5.0f, 3, 70, 7.0f, .50f, 6, .35f, 3, .26f, 2.0f, 30, true, 3, .16f, .20f, 0 }, "Büyük, vurucu; hall (tahmin)" },
        // ---- R&B ----
        { "The Weeknd",        RnB, false, { -10.f, -8.0f, -1.0f, 0.9f, 0.5f, 4.0f, 6, 90, 5.0f, .50f, 7, .20f, 3, .34f, 2.6f, 45, true, 3, .26f, .30f, 0 }, "Havalı, 80'ler hall + delay (tahmin)" },
        { "Rihanna",           RnB, false, { -9.5f, -8.5f, -1.0f, 0.9f, 0.5f, 4.5f, 4, 70, 6.0f, .45f, 6, .25f, 0, .24f, 1.6f, 35, true, 2, .16f, .20f, 0 }, "Parlak, vurucu; plate (tahmin)" },
        { "Chris Brown",       RnB, false, { -9.5f, -8.0f, -1.0f, 0.9f, 0.5f, 4.0f, 5, 80, 6.0f, .50f, 7, .20f, 0, .26f, 1.8f, 35, true, 3, .18f, .22f, 0 }, "Cilalı, parlak; plate (tahmin)" },
        { "SZA",               RnB, false, { -10.5f, -8.5f, 0.0f, 0.9f, 0.5f, 3.0f, 10, 120, 4.5f, .50f, 6, .20f, 3, .30f, 2.4f, 40, true, 3, .20f, .25f, 0 }, "Sıcak, yakın, havalı reverb (tahmin)" },
        { "Frank Ocean",       RnB, false, { -11.f, -9.5f, 0.0f, 0.9f, 0.5f, 3.0f, 12, 150, 4.0f, .50f, 5, .15f, 1, .14f, 1.0f, 15, false, 3, .0f, .0f, 0 }, "Yakın, sıcak, kuruya yakın (tahmin)" },
        { "Beyonce",           RnB, false, { -9.0f, -8.5f, -1.0f, 0.9f, 0.5f, 4.5f, 4, 80, 6.0f, .50f, 6, .25f, 0, .26f, 1.8f, 35, true, 3, .16f, .20f, 0 }, "Güçlü, parlak; plate (tahmin)" },
        { "Usher",             RnB, false, { -10.f, -8.5f, -0.5f, 0.9f, 0.5f, 4.0f, 6, 90, 5.0f, .50f, 6, .20f, 0, .26f, 1.8f, 35, true, 3, .18f, .22f, 0 }, "Yumuşak, cilalı; plate (tahmin)" },
        { "Daniel Caesar",     RnB, false, { -11.f, -9.5f, 0.5f, 0.9f, 0.5f, 2.5f, 15, 150, 3.5f, .40f, 5, .15f, 3, .30f, 2.4f, 30, false, 3, .0f, .0f, 0 }, "Sıcak, yumuşak; hall (tahmin)" },
        { "Brent Faiyaz",      RnB, false, { -11.f, -10.f, 0.5f, 0.9f, 0.5f, 3.0f, 10, 120, 4.5f, .50f, 6, .25f, 3, .30f, 2.4f, 35, true, 3, .18f, .25f, 0 }, "Koyu, yumuşak, bol reverb (tahmin)" },
        { "Giveon",            RnB, false, { -11.f, -10.f, 1.0f, 0.9f, 0.5f, 3.0f, 10, 130, 4.5f, .50f, 5, .20f, 0, .26f, 2.0f, 30, true, 3, .14f, .20f, 0 }, "Derin bariton, sıcak; plate (tahmin)" },
        // ---- Akustik ----
        { "Lewis Capaldi",     Acoustic, false, { -11.f, -10.f, -1.0f, 0.85f, 0.5f, 3.0f, 10, 120, 4.5f, .50f, 5, .25f, 3, .30f, 2.2f, 30, true, 3, .12f, .20f, 0 }, "Güçlü, hırıltılı; hall (tahmin)" },
        { "Hozier",            Acoustic, false, { -12.f, -10.5f, 0.0f, 0.85f, 0.5f, 2.5f, 15, 150, 3.5f, .40f, 5, .20f, 2, .28f, 2.0f, 25, false, 3, .0f, .0f, 0 }, "Derin, sıcak; chamber (tahmin)" },
        { "Noah Kahan",        Acoustic, false, { -11.5f, -10.f, -1.0f, 0.85f, 0.5f, 2.5f, 12, 130, 3.5f, .40f, 5, .15f, 1, .20f, 1.2f, 20, false, 3, .0f, .0f, 0 }, "Doğal; oda (tahmin)" },
        { "Jason Mraz",        Acoustic, false, { -11.f, -9.0f, -1.5f, 0.85f, 0.5f, 3.0f, 10, 120, 4.0f, .40f, 6, .12f, 0, .22f, 1.6f, 25, true, 2, .10f, .15f, 0 }, "Parlak, temiz; plate (tahmin)" },
        { "Vance Joy",         Acoustic, false, { -11.5f, -9.0f, -1.0f, 0.85f, 0.5f, 2.5f, 12, 140, 3.5f, .40f, 5, .12f, 3, .28f, 2.2f, 35, true, 3, .12f, .20f, 0 }, "Yumuşak, havalı; hall (tahmin)" },
        { "Passenger",         Acoustic, false, { -11.f, -9.5f, -1.5f, 0.85f, 0.5f, 2.5f, 12, 130, 3.5f, .40f, 5, .12f, 1, .20f, 1.2f, 20, false, 3, .0f, .0f, 0 }, "İnce, parlak; oda (tahmin)" },
        { "James Arthur",      Acoustic, false, { -10.5f, -9.5f, -1.0f, 0.85f, 0.5f, 3.5f, 8, 110, 5.0f, .50f, 6, .30f, 3, .30f, 2.4f, 35, true, 3, .14f, .22f, 0 }, "Hırıltılı, güçlü; hall (tahmin)" },
        { "Jack Johnson",      Acoustic, false, { -12.5f, -11.f, 0.0f, 0.85f, 0.5f, 2.0f, 20, 200, 3.0f, .30f, 4, .10f, 1, .12f, 0.8f, 10, false, 3, .0f, .0f, 0 }, "Çok doğal, kuru, sıcak (tahmin)" },
        { "Tracy Chapman",     Acoustic, false, { -12.f, -10.5f, 0.0f, 0.85f, 0.5f, 2.0f, 20, 200, 3.0f, .40f, 4, .10f, 1, .15f, 1.0f, 15, false, 3, .0f, .0f, 0 }, "Doğal, sıcak; oda (tahmin)" },
        { "Norah Jones",       Acoustic, false, { -12.5f, -10.f, 0.0f, 0.85f, 0.5f, 2.0f, 20, 200, 3.0f, .40f, 4, .12f, 2, .24f, 1.8f, 20, false, 3, .0f, .0f, 0 }, "Yumuşak, sıcak, caz; chamber (tahmin)" },
        // ---- added in 1.2.1 (asked for by name; appended so saved projects keep their artist) ----
        { "Portishead",        RnB, true,  { -10.f, -11.f, 0.0f, 0.9f, 0.5f, 4.0f, 6, 90, 5.5f, .50f, 6, .40f, 0, .26f, 1.5f, 10, false, 3, .0f, .0f, 0 },
          "Beth Gibbons: AKG C414 (yıllarca), Third'de Rode NTK lambalı mikrofon; vokal yankısının çoğu yaylı (spring) reverb (Adrian Utley, Sound On Sound). Vox'ta spring yok, en yakını kısa plate. Karanlık, eski kayıt tınısı ve kompresyon tahmin" },
        { "Radiohead",         Rock, true, { -9.5f, -9.0f, -0.5f, 0.85f, 1.0f, 5.0f, 2, 60, 7.0f, .40f, 6, .25f, 2, .24f, 1.8f, 15, false, 1, .0f, .0f, 0 },
          "Thom Yorke, OK Computer: lambalı Neumann U47 ya da Rode lambalı mikrofon, Urei 1176, Pultec EQ (Nigel Godrich, The Mix 1997); Exit Music'te taş merdiven yankısı. Bol alt, açık tiz, sıkı kompresyon (Sound On Sound dinleme analizi); reverb türü tahmin" },
    };
    return a;
}

// the first 50 entries are the top-10 lists (5 styles); later ones were added on request
constexpr int kTopListSize = 50;

// artist parameter value: 0 = the style's own settings, 1..N = artists()[value - 1]
inline const Artist* artistFor (int value, int style)
{
    const auto& a = artists();
    if (value <= 0 || value > (int) a.size()) return nullptr;
    const auto& x = a[(size_t) value - 1];
    return x.style == style ? &x : nullptr;
}

} // namespace vox
