#pragma once
// Velvet MixCheck – turns measurements into findings with plain-language fixes (Turkish, UTF-8).

#include "Measure.h"
#include <sstream>
#include <iomanip>

namespace vmd
{
enum class Cat { Loudness, Dynamics, Tone, Stereo, Clean };
inline const char* catName (Cat c)
{
    switch (c) { case Cat::Loudness: return "Ses yüksekliği"; case Cat::Dynamics: return "Dinamik"; case Cat::Tone: return "Frekans dengesi"; case Cat::Stereo: return "Stereo"; default: return "Temizlik"; }
}

struct Finding
{
    Cat cat;
    int severity = 0;          // 0 = fine / info, 1 = worth a look, 2 = problem
    std::string title, detail, fix;
    float freqHz = 0;          // where to look on the spectrum (0 = none)
    float timeSec = -1;        // where to look in the song (-1 = none)
};

struct GenreTarget
{
    const char* name;
    std::array<float, 10> octave;      // dB relative to the 1 kHz octave
    float masterLo, masterHi;          // integrated LUFS range for a finished master
    float plrMin, plrMax;              // healthy peak-to-loudness range for the style
};

inline const std::vector<GenreTarget>& genreTargets()
{
    //                                   31.5   63   125   250   500   1k    2k    4k    8k    16k
    static const std::vector<GenreTarget> g {
        { "Pop",                        { { 2.0f, 6.0f, 5.0f, 2.5f, 1.0f, 0.0f, -2.5f, -5.0f, -8.0f, -15.0f } },  -10.0f, -7.5f, 7.5f, 13.0f },
        { "Hip-hop / Trap",             { { 7.0f, 9.0f, 5.0f, 1.5f, 0.0f, 0.0f, -3.0f, -6.0f, -9.0f, -16.0f } },  -10.0f, -7.0f, 7.0f, 13.0f },
        { "Rock",                       { { -2.0f, 4.0f, 5.0f, 3.0f, 1.5f, 0.0f, -1.5f, -4.0f, -8.0f, -16.0f } }, -11.0f, -8.0f, 7.5f, 13.0f },
        { "Elektronik",                 { { 5.0f, 8.0f, 5.0f, 1.0f, 0.0f, 0.0f, -2.0f, -4.5f, -7.0f, -13.0f } },  -9.5f, -6.5f, 7.0f, 12.0f },
        { "Trip-Hop / Lo-fi",           { { 2.0f, 6.0f, 5.0f, 3.0f, 1.5f, 0.0f, -3.0f, -6.5f, -11.0f, -20.0f } }, -14.0f, -10.0f, 9.0f, 16.0f },
        { "Akustik / Jazz",             { { -6.0f, 1.0f, 3.5f, 3.0f, 1.5f, 0.0f, -2.0f, -4.5f, -8.0f, -15.0f } }, -16.0f, -11.0f, 10.0f, 18.0f },
        { "Türkçe Pop / Arabesk",       { { 0.0f, 5.0f, 4.5f, 2.5f, 1.5f, 0.0f, -2.0f, -4.5f, -8.0f, -15.0f } },  -10.5f, -7.5f, 7.5f, 13.0f },
    };
    return g;
}

inline const char* octaveName (size_t o)
{
    static const char* n[] = { "sub bas (20-45 Hz)", "bas (45-90 Hz)", "üst bas (90-180 Hz)", "çamur bölgesi (180-350 Hz)", "alt orta (350-700 Hz)",
                               "orta (700 Hz-1.4 kHz)", "üst orta (1.4-2.8 kHz)", "sertlik / varlık bölgesi (2.8-5.6 kHz)", "parlaklık (5.6-11 kHz)", "hava (11-20 kHz)" };
    return n[std::min<size_t> (o, 9)];
}

inline std::string fmt1 (double v) { std::ostringstream s; s << std::fixed << std::setprecision (1) << (std::abs (v) < 0.05 ? 0.0 : v); return s.str(); }
inline std::string fmt2 (double v) { std::ostringstream s; s << std::fixed << std::setprecision (2) << v; return s.str(); }
inline std::string fmtTime (double t) { const int m = (int) (t / 60); const int s = (int) t % 60; std::ostringstream o; o << m << ":" << std::setw (2) << std::setfill ('0') << s; return o.str(); }
inline std::string noteName (double hz)
{
    static const char* n[] = { "Do", "Do#", "Re", "Re#", "Mi", "Fa", "Fa#", "Sol", "Sol#", "La", "La#", "Si" };
    const int m = (int) std::lround (69 + 12 * std::log2 (hz / 440.0));
    return std::string (n[((m % 12) + 12) % 12]) + std::to_string (m / 12 - 1);
}

struct Report
{
    std::vector<Finding> findings;
    int score = 100;                       // 0..100
    std::array<int, 5> catSeverity {};     // worst severity per category
    bool looksLikeMix = false;
    std::string summary;
};

//==============================================================================
inline Report makeReport (const Measurements& M, int genre, int mode /*0 auto, 1 mix, 2 master*/, const Measurements* ref = nullptr)
{
    Report R;
    const auto& G = genreTargets()[(size_t) std::clamp (genre, 0, (int) genreTargets().size() - 1)];
    auto add = [&] (Cat c, int sev, std::string t, std::string d, std::string f, float hz = 0, float tm = -1) {
        R.findings.push_back ({ c, sev, std::move (t), std::move (d), std::move (f), hz, tm });
    };
    const bool autoMix = M.truePeakDb < -2.5 && M.integratedLufs < -15.0;
    const bool isMix = mode == 1 || (mode == 0 && autoMix);
    R.looksLikeMix = isMix;

    // ---------------------------------------------------------------- loudness
    const double I = M.integratedLufs;
    if (isMix)
    {
        if (I > -12.0)
            add (Cat::Loudness, 1, "Mix fazla yüksek", "Mix " + fmt1 (I) + " LUFS. Master öncesi bir mix için bu yüksek; mastering'de limiter'a çalışacak yer kalmaz.",
                 "Master kanalındaki limiter/maximizer'ı kapat ya da kanalların fader'larını eşit oranda kıs. Mix için -18 ile -14 LUFS arası ve en az 3 dB boşluk (peak -3 dBFS) iyi bir başlangıç.");
        else if (I < -28.0)
            add (Cat::Loudness, 1, "Mix çok sessiz", "Mix " + fmt1 (I) + " LUFS. Bu kadar düşük seviyede gürültü ve hassasiyet kaybı olabilir.",
                 "Kanalları biraz yükselt; mix için -18 ile -14 LUFS arası rahat bir seviye.");
        else
            add (Cat::Loudness, 0, "Mix seviyesi uygun", "Mix " + fmt1 (I) + " LUFS: mastering için yeterli alan var.", "");
        if (M.truePeakDb > -3.0)
            add (Cat::Loudness, 1, "Mix'te boşluk az", "En yüksek tepe " + fmt1 (M.truePeakDb) + " dBTP. Mastering için genelde -3 ile -6 dB boşluk bırakılır.",
                 "Master fader'ı ya da master'a gelen grupları 3-4 dB kıs.");
    }
    else
    {
        const double mid = 0.5 * (G.masterLo + G.masterHi);
        if (I > G.masterHi + 1.0)
            add (Cat::Loudness, I > G.masterHi + 3.0 ? 2 : 1, "Master çok yüksek",
                 "Şarkı " + fmt1 (I) + " LUFS; " + std::string (G.name) + " için genelde " + fmt1 (G.masterLo) + " ile " + fmt1 (G.masterHi) + " LUFS arası yeterli. "
                 "Spotify ve YouTube zaten -14 LUFS civarına kısıyor: şarkın orada " + fmt1 (I + 14.0) + " dB kısılacak ve fazladan ezdiğin dinamik geri gelmeyecek.",
                 "Limiter/maximizer'da gain'i " + fmt1 (I - mid) + " dB azalt (Velvet MasterLimiter'da GAIN, Fruity Limiter'da GAIN, Maximus'ta master THRES/GAIN). Ceiling -1 dB kalsın.");
        else if (I < G.masterLo - 2.0)
            add (Cat::Loudness, 1, "Master sessiz kalıyor",
                 "Şarkı " + fmt1 (I) + " LUFS; " + std::string (G.name) + " için " + fmt1 (G.masterLo) + " ile " + fmt1 (G.masterHi) + " LUFS arası bekleniyor. Diğer şarkıların yanında cılız duyulabilir.",
                 "Master'ın sonuna bir limiter koy (Velvet MasterLimiter, Fruity Limiter ya da Maximus), ceiling -1 dB, gain'i yaklaşık " + fmt1 (mid - I) + " dB artır; ezme sesi gelirse önce bir kompresörle 2-3 dB toparla.");
        else
            add (Cat::Loudness, 0, "Ses yüksekliği hedefte", "Şarkı " + fmt1 (I) + " LUFS: " + std::string (G.name) + " için uygun. Spotify'da " + (I > -14 ? fmt1 (I + 14.0) + " dB kısılacak." : fmt1 (-14.0 - I) + " dB'e kadar yükseltilebilir."), "");
        if (M.truePeakDb > -1.0)
            add (Cat::Loudness, M.truePeakDb > -0.1 ? 2 : 1, "Tepeler çok yüksek (true peak)",
                 "True peak " + fmt1 (M.truePeakDb) + " dBTP. MP3/AAC'ye çevrilince (Spotify, YouTube, Instagram) tepeler taşıp çıtırdayabilir.",
                 "Limiter'ın ceiling'ini -1.0 dBTP yap ve varsa \"true peak\" modunu aç (Velvet MasterLimiter'da TRUE PEAK).");
        else if (I > -14.0 && M.truePeakDb > -2.0)
            add (Cat::Loudness, 1, "Yüksek master için tepe payı az",
                 "Şarkı -14 LUFS'tan yüksek ve true peak " + fmt1 (M.truePeakDb) + " dBTP. Spotify, -14'ten yüksek masterlar için -2 dBTP öneriyor: yüksek masterlar AAC/Ogg'a çevrilirken daha çok taşar.",
                 "Limiter ceiling'ini -2.0 dBTP yap; ses yüksekliğindeki kayıp 1 dB, Spotify zaten kısacak.");
        if (M.maxShortTerm > -6.0)
            add (Cat::Loudness, 1, "En yoğun yer aşırı yüksek",
                 "En yüksek 3 saniyelik bölüm " + fmt1 (M.maxShortTerm) + " LUFS. -6 LUFS'un üstü neredeyse her zaman ezilmiş, yorucu bir ses demek.",
                 "Limiter gain'ini o bölüm -8 LUFS civarına inene kadar azalt; yüksek hissi daha çok düzenlemeden ve dengeli bir mix'ten gelir.", 0, -1);
    }
    if (M.clippedRuns > 0)
    {
        const int sev = M.clippedRuns > 40 ? 2 : 1;
        add (Cat::Clean, sev, "Dijital clipping var", std::to_string (M.clippedRuns) + " yerde ses tavana (0 dBFS) yapışmış; toplam " + fmt1 (M.clippedSeconds) + " saniye. Bu sert, kırık bir bozulma olarak duyulur.",
             "Clipping bir kanalda mı master'da mı, bul: mixer'da kırmızı yanan kanalın fader'ını kıs. Master'da ise limiter'ı en sona koy ve ceiling -1 dB yap; dışa aktarırken 24-bit ya da 32-bit float kullan.");
    }

    // ---------------------------------------------------------------- dynamics
    if (! isMix)
    {
        if (M.plr < G.plrMin - 0.5)
            add (Cat::Dynamics, M.plr < G.plrMin - 2.5 ? 2 : 1, "Dinamik fazla ezilmiş",
                 "Tepe ile ortalama ses arasındaki fark (PLR) " + fmt1 (M.plr) + " dB; " + std::string (G.name) + " için " + fmt1 (G.plrMin) + " dB'in altı yorucu ve düz duyulur, vuruşlar (kick, trampet) güç kaybeder.",
                 "Limiter'daki gain'i azalt ya da önüne yavaş attack'lı (20-30 ms) bir kompresör koyup yükü paylaştır. Bateri grubunda paralel kompresyon da vuruşu korur.");
        else if (M.plr > G.plrMax + 1.0)
            add (Cat::Dynamics, 1, "Dinamik bu tür için fazla geniş",
                 "PLR " + fmt1 (M.plr) + " dB; " + std::string (G.name) + " için biraz dağınık duyulabilir, sessiz yerler kaybolur.",
                 "Master'a hafif bir kompresör (oran 2:1, 2-3 dB kazanç düşüşü, attack 30 ms, release 100-200 ms) ve ardından limiter.");
        else
            add (Cat::Dynamics, 0, "Dinamik dengeli", "PLR " + fmt1 (M.plr) + " dB: vuruşlar nefes alıyor, aşırı ezilmemiş.", "");

        // PSR: punch of the loudest passages (PLR above is the average over the whole song)
        if (M.psrLoudest > 0.1 && M.psrLoudest < 8.0 && M.plr >= G.plrMin - 0.5)
            add (Cat::Dynamics, M.psrLoudest < 6.0 ? 2 : 1, "Nakarat/drop'ta vuruş kayboluyor",
                 "En yoğun bölümlerde tepe ile kısa süreli ses farkı (PSR) " + fmt1 (M.psrLoudest) + " dB. Şarkının geneli dengeli ama en yüksek yerlerde limiter vuruşları ezmiş; 8 dB'in altı düz duyulur.",
                 "Limiter'ı o bölümlerde daha az çalıştır: gain'i 1-2 dB azalt ya da limiter'dan önce bir clipper (Velvet MasterLimiter'da CLIP) ile tepeleri yumuşat. Velvet MasterLimiter'ın PSR göstergesi 8 dB'in üstünde kalsın.");
    }
    if (M.lra > 0.1 && M.lra < 3.0 && M.duration > 60)
        add (Cat::Dynamics, 1, "Şarkı baştan sona aynı yükseklikte", "Ses yüksekliği aralığı (LRA) " + fmt1 (M.lra) + " LU. Bölümler arasında yükselip alçalma neredeyse yok, şarkı tek düze gelebilir.",
             "Kıtaları biraz kıs ya da sadeleştir, nakaratta katman ekle; otomasyonla 1-3 dB'lik farklar bile işe yarar.");
    // chorus vs verse
    {
        double chorus = 0, verse = 0; int nc = 0, nv = 0; double chorusT = -1;
        for (size_t i = 0; i < M.song.sections.size() && i < M.sectionLufs.size(); ++i)
        {
            const auto& S = M.song.sections[i];
            if (S.label == "Chorus") { chorus += std::pow (10.0, M.sectionLufs[i] / 10.0); ++nc; if (chorusT < 0) chorusT = M.song.barStart (S.startBar); }
            if (S.label == "Verse") { verse += std::pow (10.0, M.sectionLufs[i] / 10.0); ++nv; }
        }
        if (nc && nv)
        {
            const double d = 10.0 * std::log10 (chorus / nc) - 10.0 * std::log10 (verse / nv);
            if (d < 1.0)
                add (Cat::Dynamics, 1, "Nakarat kıtadan yüksek gelmiyor",
                     "Nakarat ile kıta arasındaki fark " + fmt1 (d) + " dB. Nakaratın \"açılması\" için genelde 1.5-4 dB fark olur.",
                     "Nakaratta kıtaya göre 1-2 dB yükselt (otomasyon) ya da katman ekle: ikinci vokal, geniş bir pad, crash/ride, daha dolu bir bas.", 0, (float) chorusT);
            else if (d > 7.0)
                add (Cat::Dynamics, 1, "Kıta nakarata göre çok sessiz", "Fark " + fmt1 (d) + " dB; kıtalarda dinleyici sesi açmak zorunda kalabilir.",
                     "Kıtaları 2-3 dB yükselt ya da nakaratı biraz geri çek.", 0, (float) chorusT);
            else
                add (Cat::Dynamics, 0, "Nakarat yerinde açılıyor", "Nakarat kıtadan " + fmt1 (d) + " dB yüksek.", "");
        }
    }

    // ---------------------------------------------------------------- tone
    int toneIssues = 0;
    struct Cand { size_t o; float diff, tol; std::string t, d, f; float hz; };
    std::vector<Cand> cands;
    for (size_t o = 0; o < 10; ++o)
    {
        if (o == 5) continue;
        if (octaveCentres()[o] > M.sampleRate / 2 * 0.9) continue;
        const float diff = M.octaveDb[o] - G.octave[o];
        const float tol = (o == 0 || o == 9) ? 4.5f : 3.0f;
        if (std::abs (diff) <= tol) continue;
        const bool much = diff > 0;
        const float amt = std::min (6.0f, std::abs (diff) - tol * 0.5f);
        const float hz = octaveCentres()[o];
        std::string t, d, f;
        if (much)
        {
            switch (o)
            {
                case 0: t = "Sub bas fazla"; f = "Velvet MixEQ'da 30-35 Hz altına low-cut (24 dB/oct) ya da 40 Hz'e " + fmt1 (amt) + " dB'lik low-shelf kısma. Sub'u en çok kick ve 808 üretir: onların kanalında da kontrol et."; break;
                case 1: t = "Bas fazla, boğuk"; f = "Velvet MixEQ'da 60-80 Hz'e " + fmt1 (amt) + " dB kısma (Q 1). Kick ile bas çakışıyorsa basa kick'ten sidechain (Velvet SidePump) uygula."; break;
                case 2: t = "Üst bas kalabalık"; f = "Velvet MixEQ'da 120-160 Hz'e " + fmt1 (amt) + " dB kısma; gitar, piyano ve pad gibi bas olmayan kanallara 100-150 Hz low-cut."; break;
                case 3: t = "Çamur: alt orta şişkin"; f = "Velvet MixEQ'da 250-350 Hz'e " + fmt1 (amt) + " dB kısma (Q 1-1.5). En çok gitarlar, piyano ve vokal burayı doldurur: önce tek tek kanallarda dene."; break;
                case 4: t = "Alt orta fazla, kutu gibi"; f = "Velvet MixEQ'da 450-600 Hz'e " + fmt1 (amt) + " dB kısma (Q 1.2). Kutu sesi çoğu zaman trampette ve vokalde."; break;
                case 6: t = "Üst orta öne çıkıyor"; f = "Velvet MixEQ'da 1.8-2.5 kHz'e " + fmt1 (amt) + " dB kısma; yüksek seste kulak yorar."; break;
                case 7: t = "Sert ve yorucu (2.8-5.6 kHz)"; f = "Velvet MixEQ'da 3-4 kHz'e " + fmt1 (amt) + " dB geniş kısma (Q 0.8). Kaynağı genelde distortion'lı gitar, zil ya da vokal; dinamik EQ (ücretsiz TDR Nova) sadece sert anlarda kısar."; break;
                case 8: t = "Fazla parlak / cızırtılı"; f = "Velvet MixEQ'da 7-9 kHz'e " + fmt1 (amt) + " dB kısma ya da 8 kHz high-shelf; s sesleri sertse de-esser."; break;
                default: t = "Tizler (hava) fazla"; f = "Velvet MixEQ'da 12 kHz üstüne " + fmt1 (amt) + " dB high-shelf kısma."; break;
            }
            d = std::string (octaveName (o)) + " " + std::string (G.name) + " hedefinden " + fmt1 (diff) + " dB fazla.";
        }
        else
        {
            switch (o)
            {
                case 0: t = "Sub bas eksik"; f = "Kick ya da basta 40-50 Hz'e " + fmt1 (amt) + " dB yükseltme dene; küçük hoparlörde duymasan da büyük sistemde eksik hissedilir. Kulaklıkla kontrol et."; break;
                case 1: t = "Bas zayıf"; f = "Bas ve kick'te 60-90 Hz'e " + fmt1 (amt) + " dB yükseltme ya da bası Velvet Overdrive'ın hafif drive ayarından hafifçe geçirip doyur (harmonikler küçük hoparlörde de duyulur)."; break;
                case 2: t = "Üst bas eksik, ince"; f = "Bas, trampet ve vokalde 120-180 Hz'e " + fmt1 (amt) + " dB yükseltme; sesler ısınır."; break;
                case 3: t = "Alt orta eksik, boş"; f = "250-350 Hz'e " + fmt1 (amt) + " dB yükseltme (gitar, piyano, vokal); fazla low-cut yapılmış olabilir."; break;
                case 4: t = "Alt orta eksik"; f = "450-600 Hz'e " + fmt1 (amt) + " dB yükseltme; enstrümanlar daha \"dolu\" duyulur."; break;
                case 6: t = "Üst orta eksik, geride"; f = "Vokal ve ana enstrümanlarda 1.5-2.5 kHz'e " + fmt1 (amt) + " dB yükseltme; anlaşılırlık artar."; break;
                case 7: t = "Varlık eksik, uzak duyuluyor"; f = "Vokal ve trampette 3-5 kHz'e " + fmt1 (amt) + " dB geniş yükseltme; mix öne gelir."; break;
                case 8: t = "Parlaklık eksik, boğuk"; f = "Master'da 8-10 kHz'e " + fmt1 (amt) + " dB high-shelf yükseltme ya da hi-hat/zil ve vokalin tizlerini aç. Bilerek boğuk istiyorsan (lo-fi) bunu boşver."; break;
                default: t = "Hava eksik"; f = "12-16 kHz'e " + fmt1 (amt) + " dB yumuşak high-shelf (Velvet MixEQ, Q 0.7)."; break;
            }
            d = std::string (octaveName (o)) + " " + std::string (G.name) + " hedefinden " + fmt1 (-diff) + " dB eksik.";
        }
        cands.push_back ({ o, diff, tol, t, d, f, hz });
    }
    // neighbouring octaves that lean the same way are one problem ("the whole top end is dull")
    for (size_t i = 0; i < cands.size();)
    {
        size_t j = i + 1;
        while (j < cands.size() && cands[j].o == cands[j - 1].o + 1 && (cands[j].diff > 0) == (cands[i].diff > 0)) ++j;
        size_t worst = i;
        for (size_t k = i; k < j; ++k) if (std::abs (cands[k].diff) - cands[k].tol > std::abs (cands[worst].diff) - cands[worst].tol) worst = k;
        const auto& W = cands[worst];
        std::string d = W.d;
        if (j - i > 1)
        {
            d = "Birbirine komşu bölgeler aynı yöne sapıyor:\n";
            for (size_t k = i; k < j; ++k) d += std::string ("• ") + octaveName (cands[k].o) + ": " + fmt1 (std::abs (cands[k].diff)) + " dB " + (cands[k].diff > 0 ? "fazla" : "eksik") + "\n";
        }
        add (Cat::Tone, std::abs (W.diff) > W.tol + 3.0f ? 2 : 1, W.t, d + " (Hedef, " + std::string (G.name) + " şarkılarının ortalaması; bilerek yaptığın bir karakterse görmezden gel.)", W.f, W.hz);
        ++toneIssues;
        i = j;
    }
    if (toneIssues == 0) add (Cat::Tone, 0, "Frekans dengesi " + std::string (G.name) + " için uygun", "Hiçbir bölge türün tipik dengesinden belirgin şekilde sapmıyor.", "");
    // resonances in the low mids (a single note or room mode sticking out)
    {
        std::vector<std::pair<float, float>> res;
        for (size_t i = 0; i < M.fineHz.size(); ++i)
        {
            const float hz = M.fineHz[i];
            if (hz < 55 || hz > 260) continue;   // the boomy range, where one loud note or a room mode really hurts
            double s = 0; int c = 0;
            for (size_t j = (i >= 12 ? i - 12 : 0); j < std::min (M.fineHz.size(), i + 13); ++j) { if (std::abs ((long) j - (long) i) <= 1) continue; s += M.fineDb[j]; ++c; }
            const float excess = M.fineDb[i] - (float) (s / c);
            const bool localMax = i > 0 && i + 1 < M.fineDb.size() && M.fineDb[i] >= M.fineDb[i - 1] && M.fineDb[i] >= M.fineDb[i + 1];
            if (localMax && excess > 10.0f) res.push_back ({ excess, hz });
        }
        std::sort (res.rbegin(), res.rend());
        if (! res.empty())
        {
            const float hz = res[0].second;
            add (Cat::Tone, 1, "Bir frekans çınlıyor: ~" + std::to_string ((int) std::lround (hz)) + " Hz (" + noteName (hz) + ")",
                 "Bu frekans çevresinden " + fmt1 (res[0].first) + " dB fazla. Genelde bir bas notasının diğerlerinden yüksek çıkması ya da kick/808'in kuyruğu.",
                 "Velvet MixEQ'da " + std::to_string ((int) std::lround (hz)) + " Hz'e dar (Q 4-6) 3-4 dB kısma. Şarkının tonunun ana notasıysa daha az kıs; basta bir kompresör de notaları eşitler.", hz);
        }
    }
    // sibilance
    if (M.duration > 20)
    {
        const double perMin = M.sibilantEvents.size() / (M.duration / 60.0);
        if (perMin > 10)
        {
            const float t = M.sibilantEvents.size() > 3 ? M.sibilantEvents[M.sibilantEvents.size() / 3] : -1.0f;
            add (Cat::Tone, perMin > 25 ? 2 : 1, "S/Ş sesleri sert", "Dakikada yaklaşık " + std::to_string ((int) perMin) + " keskin 5-9 kHz patlaması var; vokaldeki s, ş, ç sesleri ya da hi-hat batabilir.",
                 "Vokal kanalına de-esser (FL'de Maximus'un üst bandı ya da ücretsiz TDR Nova, 6-8 kHz) koy; hi-hat ise onu 1-2 dB kıs ya da 8 kHz'i yumuşat.", 7000, t);
        }
    }

    // ---------------------------------------------------------------- stereo
    if (M.correlation < 0.0)
        add (Cat::Stereo, 2, "Faz sorunu: mono'da ses kayboluyor", "Sol ve sağ kanal büyük ölçüde zıt fazda (korelasyon " + fmt2 (M.correlation) + "). Telefon hoparlöründe ya da mono sistemde enstrümanlar kaybolur.",
             "Hangi kanal olduğunu bul: kanalları tek tek mono dinle. Stereo genişletici, tek kanalı ters çevrilmiş (phase invert) bir sinyal ya da iki mikrofon arasındaki faz farkı olabilir.");
    else if (M.correlation < 0.3)
        add (Cat::Stereo, 1, "Mono uyumluluğu zayıf", "Korelasyon " + fmt2 (M.correlation) + "; mono'da bazı sesler zayıflayabilir.", "Stereo genişleticileri azalt, özellikle bas ve vokalde.");
    {
        float lowCorr = 1, lowSide = -60;
        for (size_t o = 0; o < 3 && o < M.bandStereo.size(); ++o) { lowCorr = std::min (lowCorr, M.bandStereo[o].corr); lowSide = std::max (lowSide, M.bandStereo[o].sideToMidDb); }
        if (lowCorr < 0.6f || lowSide > -8.0f)
            add (Cat::Stereo, lowCorr < 0.2f ? 2 : 1, "Bas ortada değil", "180 Hz altında sol-sağ farkı büyük (korelasyon " + fmt2 (lowCorr) + ", yan kanal " + fmt1 (lowSide) + " dB). Bas ve kick ortada olmazsa güçsüz ve dengesiz duyulur, plakta/mono'da sorun çıkarır.",
                 "Velvet MixEQ'yu M/S modunda kullanıp Side kanalına 120 Hz low-cut koy (bası mono yapar). FL'de Fruity Stereo Shaper ya da bas kanallarının panını ortala ve stereo genişleticiyi kaldır.", 80);
    }
    if (M.sideToMidDb < -25.0)
        add (Cat::Stereo, 1, "Neredeyse mono", "Stereo genişlik çok dar (yan kanal " + fmt1 (std::max (-60.0, M.sideToMidDb)) + " dB). Kulaklıkta düz ve sıkışık duyulabilir.",
             "Gitar, pad ve arka vokalleri sola-sağa panla (çift kayıt varsa biri %70 sol, diğeri %70 sağ). Bir chorus'un geniş (wide) modu ya da reverb'ün stereo kuyruğu da genişlik verir; bası ortada bırak.");
    else if (M.sideToMidDb > -4.0)
        add (Cat::Stereo, 1, "Stereo çok geniş", "Yan kanal ortaya çok yakın (" + fmt1 (M.sideToMidDb) + " dB). Ortadaki vokal ve bas zayıf kalabilir, mono'da sorun çıkabilir.",
             "Genişleticileri azalt; master'da Velvet MixEQ'nun M/S modunda Side'ı 1-2 dB kıs.");
    else if (M.correlation >= 0.3)
        add (Cat::Stereo, 0, "Stereo genişlik uygun", "Korelasyon " + fmt2 (M.correlation) + ", yan kanal " + fmt1 (M.sideToMidDb) + " dB: hem geniş hem mono uyumlu.", "");
    if (M.monoLossDb < -3.0 && M.correlation >= 0.0)
        add (Cat::Stereo, 1, "Mono'da ses düşüyor", "Mono'ya çevrilince ses " + fmt1 (-M.monoLossDb) + " dB azalıyor.", "Stereo genişleticileri ve haas (kısa gecikme) efektlerini azalt.");
    if (std::abs (M.balanceDb) > 1.5)
        add (Cat::Stereo, 1, std::string ("Mix ") + (M.balanceDb > 0 ? "sola" : "sağa") + " kaymış", "Sol-sağ farkı " + fmt1 (std::abs (M.balanceDb)) + " dB.",
             "Panları kontrol et; tek tarafa panlanmış güçlü bir enstrümanı karşı tarafta başka bir sesle dengele.");

    // ---------------------------------------------------------------- clean
    if (M.dcOffset > 0.002)
        add (Cat::Clean, 1, "DC offset var", "Dalga formu sıfır çizgisinin " + fmt1 (M.dcOffset * 100) + "% kadar dışında; boşa harcanan headroom.", "Master'a 20 Hz low-cut koy (Velvet MixEQ ya da Fruity Parametric EQ 2).");
    if (M.song.musicStart > 0.5 && M.noiseFloorStartDb > -72 && M.noiseFloorStartDb < -40)
        add (Cat::Clean, 1, "Başta hışırtı var", "Müzik başlamadan önce " + fmt1 (M.noiseFloorStartDb) + " dB seviyesinde gürültü var.", "Başı kırp ya da kısa bir fade-in ver; kayıttaki gürültüyse gate/noise reduction.", 0, 0.0f);
    if (M.noiseFloorEndDb > -72 && M.noiseFloorEndDb < -40 && M.song.musicEnd < M.duration - 1.0)
        add (Cat::Clean, 1, "Sonda hışırtı var", "Şarkı bittikten sonra " + fmt1 (M.noiseFloorEndDb) + " dB seviyesinde gürültü kalıyor.", "Sona fade-out ekle ya da sessiz kısmı kırp.", 0, (float) (M.duration - 1));

    // ---------------------------------------------------------------- reference
    if (ref != nullptr && ref->valid)
    {
        std::vector<std::pair<float, size_t>> d;
        for (size_t o = 0; o < 10; ++o) if (o != 5 && octaveCentres()[o] < std::min (M.sampleRate, ref->sampleRate) / 2 * 0.9) d.push_back ({ M.octaveDb[o] - ref->octaveDb[o], o });
        std::sort (d.begin(), d.end(), [] (auto& a, auto& b) { return std::abs (a.first) > std::abs (b.first); });
        std::string lines;
        int cnt = 0;
        for (auto& [v, o] : d)
        {
            if (std::abs (v) < 2.5f || cnt >= 3) continue;
            lines += std::string ("• ") + octaveName (o) + ": referanstan " + fmt1 (std::abs (v)) + " dB " + (v > 0 ? "fazla" : "eksik") + "\n";
            ++cnt;
        }
        if (cnt)
            add (Cat::Tone, 1, "Referansa göre frekans farkları", "Ses seviyeleri eşitlenerek karşılaştırıldı:\n" + lines,
                 "En büyük farktan başla ve Velvet MixEQ'da o bölgeyi farkın yarısı kadar düzelt; sonra A/B ile tekrar dinle. Birebir aynı olmak zorunda değil.", octaveCentres()[d[0].second]);
        else
            add (Cat::Tone, 0, "Frekans dengesi referansa çok yakın", "Hiçbir bölgede 2.5 dB'den büyük fark yok.", "");
        const double dl = M.integratedLufs - ref->integratedLufs;
        if (std::abs (dl) > 1.5)
            add (Cat::Loudness, 1, std::string ("Referanstan ") + fmt1 (std::abs (dl)) + " dB " + (dl > 0 ? "yüksek" : "sessiz"),
                 "Senin şarkın " + fmt1 (M.integratedLufs) + " LUFS, referans " + fmt1 (ref->integratedLufs) + " LUFS.", dl < 0 ? "Limiter gain'ini yaklaşık " + fmt1 (-dl) + " dB artır." : "Limiter gain'ini yaklaşık " + fmt1 (dl) + " dB azalt.");
        const double dp = M.plr - ref->plr;
        if (std::abs (dp) > 2.5)
            add (Cat::Dynamics, 1, std::string ("Referanstan ") + (dp < 0 ? "daha ezik" : "daha dinamik"),
                 "PLR sende " + fmt1 (M.plr) + " dB, referansta " + fmt1 (ref->plr) + " dB.", dp < 0 ? "Limiter'a daha az bas; kompresörlerin oranını düşür." : "Master'a hafif bir kompresör ekleyip limiter'a biraz daha bas.");
        const double dw = M.sideToMidDb - ref->sideToMidDb;
        if (std::abs (dw) > 3.0)
            add (Cat::Stereo, 1, std::string ("Referanstan ") + (dw < 0 ? "daha dar" : "daha geniş"), "Yan kanal sende " + fmt1 (M.sideToMidDb) + " dB, referansta " + fmt1 (ref->sideToMidDb) + " dB.",
                 dw < 0 ? "Pan'ları aç, stereo efektleri (chorus, reverb) biraz artır." : "Genişleticileri azalt, Side'ı 1-2 dB kıs.");
    }

    // ---------------------------------------------------------------- score / summary
    int penalty = 0;
    for (auto& f : R.findings)
    {
        penalty += f.severity == 2 ? 14 : f.severity == 1 ? 5 : 0;
        R.catSeverity[(size_t) f.cat] = std::max (R.catSeverity[(size_t) f.cat], f.severity);
    }
    R.score = std::max (5, 100 - penalty);
    std::stable_sort (R.findings.begin(), R.findings.end(), [] (const Finding& a, const Finding& b) { return a.severity > b.severity; });
    int problems = 0, looks = 0;
    for (auto& f : R.findings) { problems += f.severity == 2; looks += f.severity == 1; }
    if (problems == 0 && looks == 0) R.summary = "Teknik olarak temiz görünüyor. Bundan sonrası zevk meselesi.";
    else if (problems == 0) R.summary = std::to_string (looks) + " konuda iyileştirme önerisi var, ciddi bir sorun yok.";
    else R.summary = std::to_string (problems) + " sorun ve " + std::to_string (looks) + " öneri var. Önce kırmızı olanlardan başla.";
    return R;
}
} // namespace vmd
