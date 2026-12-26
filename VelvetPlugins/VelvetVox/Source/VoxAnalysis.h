#pragma once

// Velvet Vox – listens to a few seconds of the vocal and builds the chain from what it hears.
//
//   analyse()    : noise floor, singing level, pitch range (YIN), long-term spectrum (1/6 octave),
//                  sibilance band and how far it sticks out, compressor detector levels
//   buildChain() : turns that profile + a style + an intensity into module settings
//   fitChain()   : runs the real chain on the captured clip to hit the style's compression amount
//                  exactly and to match the output loudness to the input (fair A/B)
//
// Plain C++17 (the chain itself pulls in JUCE's audio basics through Velvet Delay's engine).

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdio>
#include <numeric>
#include <string>
#include <vector>
#include "VoxDsp.h"

namespace vox
{

constexpr int   kBands = 50;              // 1/6 octave from 50 Hz
constexpr float kBand0 = 50.0f;
inline float bandHz (int i) { return kBand0 * std::pow (2.0f, (float) i / 6.0f); }

enum Style { Pop = 0, Rap, Rock, RnB, Acoustic, Podcast, NumStyles };

struct StyleRef
{
    float presence, air, body;           // target band ratios (dB), see buildChain()
    float hpfScale, mudBase;
    float compRatio, compAtt, compRel, compGr, leveler;
    float dsDepth, sat;
    int   verbType; float verbMix, verbDecay, verbPre;
    bool  dlyOn; int dlyDiv; float dlyMix, dlyFb;
    float gateExtra;
    // added in 1.4: -1 = take the style's own value (see styleRef)
    int   compStyle = -1;   // 0 Clean, 1 FET, 2 Opto
    float compMix = -1.0f;  // 0..1 parallel
    int   satType = -1;     // 0 Tube, 1 Tape, 2 Console
    float harshDyn = -1.0f; // 0..1
    float dbl = -1.0f;      // doubler mix 0..1 (0 = off)
    float dblWidth = -1.0f;
};

// a copy of r with the 1.4 character fields set
inline StyleRef withCharacter (StyleRef r, int compStyle, float compMix, int satType, float harshDyn, float dbl, float dblWidth = 0.8f)
{
    r.compStyle = compStyle; r.compMix = compMix; r.satType = satType; r.harshDyn = harshDyn; r.dbl = dbl; r.dblWidth = dblWidth;
    return r;
}

inline const StyleRef& styleRef (int s)
{
    // verbType: 0 Plate, 1 Room, 2 Chamber, 3 Hall. dlyDiv: 0 1/16, 1 1/8, 2 1/8., 3 1/4, 4 1/4., 5 1/2
    // character (1.4): compressor style, parallel mix, saturation type, dynamic harshness, doubler.
    // Pop / Rap / Rock: fast FET-style peak control in front of the slow leveler (the classic
    // fast-then-slow serial chain); R&B / Acoustic: smooth opto; Podcast: clean.
    static const std::array<StyleRef, NumStyles> r {{
        //  pres   air   body  hpf   mud | ratio att  rel  GR   lev | ds   sat | verb            | delay                 | gate
        withCharacter ({ -10.0f, -9.0f, -1.5f, 1.00f, 1.0f, 4.0f, 5.0f,  80.0f, 5.0f, 0.40f, 6.0f, 0.25f, 0, 0.30f, 1.6f, 35.0f, true,  3, 0.24f, 0.22f, 0.0f }, 1, 1.00f, 0, 0.6f, 0.0f),  // Pop
        withCharacter ({ -10.5f,-9.5f,  0.0f, 0.85f, 0.5f, 4.5f, 3.0f,  60.0f, 6.0f, 0.30f, 7.0f, 0.30f, 1, 0.20f, 0.9f, 10.0f, false, 1, 0.18f, 0.12f, 0.0f }, 1, 1.00f, 2, 0.6f, 0.0f),  // Rap
        withCharacter ({  -9.0f,-10.5f,-2.0f, 1.00f, 1.5f, 5.0f, 3.0f,  70.0f, 7.0f, 0.50f, 6.0f, 0.45f, 0, 0.26f, 1.3f, 20.0f, true,  1, 0.20f, 0.12f, 0.0f }, 1, 0.85f, 2, 0.5f, 0.0f),  // Rock
        withCharacter ({ -10.5f,-9.0f, -0.5f, 0.90f, 0.5f, 3.0f, 10.0f, 120.0f, 4.5f, 0.50f, 6.0f, 0.20f, 3, 0.32f, 2.4f, 40.0f, true,  3, 0.24f, 0.30f, 0.0f }, 2, 1.00f, 1, 0.6f, 0.0f),  // R&B
        withCharacter ({ -12.0f,-10.0f,-1.0f, 0.85f, 0.5f, 2.5f, 15.0f, 150.0f, 3.5f, 0.40f, 5.0f, 0.12f, 3, 0.30f, 2.0f, 25.0f, false, 3, 0.15f, 0.20f, 0.0f }, 2, 1.00f, 1, 0.5f, 0.0f),  // Acoustic
        withCharacter ({ -11.0f,-11.0f, 0.0f, 1.10f, 1.0f, 3.0f, 5.0f, 100.0f, 5.0f, 0.60f, 5.0f, 0.10f, 1, 0.00f, 0.6f,  5.0f, false, 1, 0.00f, 0.10f, 6.0f }, 0, 1.00f, 0, 0.6f, 0.0f),  // Podcast
    }};
    return r[(size_t) std::clamp (s, 0, (int) NumStyles - 1)];
}

struct Profile
{
    bool  valid = false, learned = false;
    std::string message;
    float activeSec = 0.0f, noiseDb = -75.0f, levelDb = -20.0f, loudDb = -14.0f, activeThrDb = -60.0f;
    float f0Median = 0.0f, f0Low = 0.0f;
    std::array<float, kBands> spec {};     // dB, long-term average while singing
    float sibHz = 6500.0f, dsRelHigh = -4.0f, dsRelBase = -22.0f;
    float levP50 = -20.0f, levP90 = -14.0f;
};

//==============================================================================
namespace detail
{
inline float percentile (std::vector<float> v, float p)
{
    if (v.empty()) return 0.0f;
    const size_t k = (size_t) std::clamp ((double) p * (double) (v.size() - 1), 0.0, (double) (v.size() - 1));
    std::nth_element (v.begin(), v.begin() + (long) k, v.end());
    return v[k];
}

inline void fft (std::vector<std::complex<float>>& a)
{
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i)
    {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap (a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1)
    {
        const float ang = -6.28318530718f / (float) len;
        const std::complex<float> wl (std::cos (ang), std::sin (ang));
        for (size_t i = 0; i < n; i += len)
        {
            std::complex<float> w (1.0f, 0.0f);
            for (size_t j = 0; j < len / 2; ++j)
            {
                const auto u = a[i + j], v = a[i + j + len / 2] * w;
                a[i + j] = u + v; a[i + j + len / 2] = u - v;
                w *= wl;
            }
        }
    }
}

// energy sum of spectrum bands between f1 and f2, in dB
inline float bandEnergyDb (const std::array<float, kBands>& spec, float f1, float f2)
{
    double e = 0.0;
    for (int i = 0; i < kBands; ++i)
    {
        const float f = bandHz (i);
        if (f >= f1 && f <= f2) e += std::pow (10.0, spec[(size_t) i] / 10.0);
    }
    return (float) (10.0 * std::log10 (e + 1.0e-20));
}

// deviation of each band from the vocal's own smooth trend: the spectrum is first smoothed to
// ~1/2 octave (so single harmonics of a held note don't count), then compared with a +-1 octave
// average. Only 90 Hz - 12 kHz takes part, where a voice always has energy.
inline std::array<float, kBands> bumps (const std::array<float, kBands>& spec)
{
    std::array<float, kBands> sm {}, d {};
    for (int i = 0; i < kBands; ++i)
    {
        double e = 0.0; int c = 0;
        for (int j = std::max (0, i - 1); j <= std::min (kBands - 1, i + 1); ++j) { e += std::pow (10.0, spec[(size_t) j] / 10.0); ++c; }
        sm[(size_t) i] = (float) (10.0 * std::log10 (e / c + 1.0e-20));
    }
    for (int i = 0; i < kBands; ++i)
    {
        double s = 0.0; int c = 0;
        for (int j = std::max (0, i - 6); j <= std::min (kBands - 1, i + 6); ++j)
            if (bandHz (j) >= 90.0f && bandHz (j) <= 12000.0f) { s += sm[(size_t) j]; ++c; }
        d[(size_t) i] = c > 0 ? sm[(size_t) i] - (float) (s / c) : 0.0f;
    }
    return d;
}

inline float curveDb (const veq::BandParams& b, float f)
{
    return 20.0f * (float) std::log10 (veq::bandMagnitude (b, f, 48000.0));
}

inline veq::BandParams band (int type, float f, float g, float q, int slope = 1)
{
    veq::BandParams b; b.on = true; b.type = type; b.freq = f; b.gain = g; b.q = q; b.slope = slope; return b;
}
} // namespace detail

//==============================================================================
// Byrne et al. (1994) long-term average speech spectrum, 1/3 octave, used for the "unlearned" profile.
inline Profile defaultProfile()
{
    static const float f[] = { 63, 80, 100, 125, 160, 200, 250, 315, 400, 500, 630, 800, 1000, 1250, 1600, 2000, 2500, 3150, 4000, 5000, 6300, 8000, 10000, 12500, 16000 };
    static const float l[] = { 38.6f, 43.5f, 54.4f, 57.7f, 56.8f, 58.2f, 59.7f, 60.0f, 62.1f, 62.1f, 59.8f, 57.4f, 53.8f, 51.6f, 50.3f, 49.3f, 47.9f, 47.5f, 46.8f, 44.8f, 43.2f, 42.0f, 40.0f, 38.5f, 37.0f };
    Profile p;
    p.valid = true;
    for (int i = 0; i < kBands; ++i)
    {
        const float hz = bandHz (i);
        float v = l[0];
        if (hz >= f[24]) v = l[24];
        else for (int k = 0; k < 24; ++k)
            if (hz >= f[k] && hz < f[k + 1])
            {
                const float t = std::log (hz / f[k]) / std::log (f[k + 1] / f[k]);
                v = l[k] + t * (l[k + 1] - l[k]);
            }
        // 1/6 octave bands hold half the energy of 1/3 octave bands
        p.spec[(size_t) i] = v - 3.0f - 60.0f;
    }
    return p;
}

//==============================================================================
inline Profile analyse (const float* x, int n, double sr)
{
    using namespace detail;
    Profile p;
    const int hop = (int) (0.01 * sr), win = (int) (0.02 * sr);
    if (n < win * 10) { p.message = "Ses çok kısa."; return p; }

    // ---- frame levels ----
    std::vector<float> fr;
    for (int s = 0; s + win <= n; s += hop)
    {
        double e = 0.0;
        for (int i = 0; i < win; ++i) e += (double) x[s + i] * x[s + i];
        fr.push_back ((float) (10.0 * std::log10 (e / win + 1.0e-12)));
    }
    p.noiseDb = percentile (fr, 0.08f);
    p.activeThrDb = std::max (p.noiseDb + 12.0f, -62.0f);
    std::vector<float> act;
    for (float v : fr) if (v > p.activeThrDb) act.push_back (v);
    p.activeSec = (float) act.size() * (float) hop / (float) sr;
    if (p.activeSec < 1.5f)
    {
        p.message = act.empty() ? "Ses duyamadım. Kanalın girişine vokal geldiğinden emin ol." : "Yeterince şarkı duyamadım, biraz daha uzun çal.";
        return p;
    }
    p.levelDb = percentile (act, 0.5f);
    p.loudDb  = percentile (act, 0.9f);
    auto frameActive = [&] (int sampleCentre)
    {
        const int k = std::clamp ((sampleCentre - win / 2) / hop, 0, (int) fr.size() - 1);
        return fr[(size_t) k] > p.activeThrDb;
    };

    // ---- pitch (YIN on a ~12 kHz copy) ----
    {
        const int D = std::max (1, (int) std::lround (sr / 12000.0));
        const double dsr = sr / D;
        DetSvf lp; lp.set ((float) (dsr * 0.2), 0.707f, sr);
        std::vector<float> y;
        y.reserve ((size_t) (n / D + 1));
        for (int i = 0; i < n; ++i)
        {
            float l = 0.0f; lp.tick (x[i], &l);
            if (i % D == 0) y.push_back (l);
        }
        const int tauMin = (int) (dsr / 900.0), tauMax = (int) (dsr / 70.0), W = (int) (0.025 * dsr);
        const int step = (int) (0.02 * dsr);
        std::vector<float> f0s, d ((size_t) tauMax + 2);
        for (int s = 0; s + W + tauMax + 2 < (int) y.size(); s += step)
        {
            if (! frameActive ((s + W / 2) * D)) continue;
            for (int t = 1; t <= tauMax + 1; ++t)
            {
                double acc = 0.0;
                for (int j = 0; j < W; ++j) { const float v = y[(size_t) (s + j)] - y[(size_t) (s + j + t)]; acc += (double) v * v; }
                d[(size_t) t] = (float) acc;
            }
            double run = 0.0; int best = -1;
            std::vector<float> c ((size_t) tauMax + 2, 1.0f);
            for (int t = 1; t <= tauMax + 1; ++t) { run += d[(size_t) t]; c[(size_t) t] = run > 0 ? (float) (d[(size_t) t] * t / run) : 1.0f; }
            for (int t = tauMin; t <= tauMax; ++t)
                if (c[(size_t) t] < 0.15f) { while (t + 1 <= tauMax && c[(size_t) t + 1] < c[(size_t) t]) ++t; best = t; break; }
            if (best > 0)
            {
                const float a = c[(size_t) best - 1], b = c[(size_t) best], cc = c[(size_t) best + 1];
                const float den = a - 2.0f * b + cc;
                const float off = std::abs (den) > 1.0e-9f ? 0.5f * (a - cc) / den : 0.0f;
                f0s.push_back ((float) (dsr / ((float) best + std::clamp (off, -0.5f, 0.5f))));
            }
        }
        if (f0s.size() >= 10)
        {
            p.f0Median = percentile (f0s, 0.5f);
            p.f0Low = percentile (f0s, 0.1f);
        }
    }

    // ---- long-term spectrum + sibilance ----
    {
        const int N = sr > 60000.0 ? 8192 : 4096;
        std::vector<float> hann ((size_t) N);
        for (int i = 0; i < N; ++i) hann[(size_t) i] = 0.5f - 0.5f * std::cos (6.28318530718f * (float) i / (float) N);
        std::vector<double> sum ((size_t) N / 2, 0.0), sib ((size_t) N / 2, 0.0);
        std::vector<std::complex<float>> buf ((size_t) N);
        std::vector<std::vector<float>> frames;
        std::vector<float> hfRatio;
        const float binHz = (float) sr / (float) N;
        int count = 0;
        for (int s = 0; s + N <= n; s += N / 4)
        {
            // only frames that are mostly singing
            int a = 0, t = 0;
            for (int c = s; c < s + N; c += hop) { a += frameActive (c) ? 1 : 0; ++t; }
            if (a * 4 < t * 3) continue;
            for (int i = 0; i < N; ++i) buf[(size_t) i] = { x[s + i] * hann[(size_t) i], 0.0f };
            fft (buf);
            std::vector<float> pw ((size_t) N / 2);
            double hf = 0.0, all = 0.0;
            for (int k = 1; k < N / 2; ++k)
            {
                pw[(size_t) k] = std::norm (buf[(size_t) k]);
                sum[(size_t) k] += pw[(size_t) k];
                const float f = (float) k * binHz;
                if (f > 80.0f) all += pw[(size_t) k];
                if (f > 4500.0f && f < 11000.0f) hf += pw[(size_t) k];
            }
            hfRatio.push_back ((float) (10.0 * std::log10 ((hf + 1e-20) / (all + 1e-20))));
            frames.push_back (std::move (pw));
            ++count;
        }
        if (count == 0) { p.message = "Yeterince şarkı duyamadım, biraz daha uzun çal."; return p; }

        for (int b = 0; b < kBands; ++b)
        {
            const float lo = bandHz (b) * std::pow (2.0f, -1.0f / 12.0f), hi = bandHz (b) * std::pow (2.0f, 1.0f / 12.0f);
            double e = 0.0;
            for (int k = std::max (1, (int) (lo / binHz)); k < N / 2 && (float) k * binHz < hi; ++k)
                if ((float) k * binHz >= lo) e += sum[(size_t) k];
            p.spec[(size_t) b] = (float) (10.0 * std::log10 (e / count + 1.0e-20));
        }
        // floor empty bands (below the lowest note, above the mic's range) 70 dB under the loudest
        const float top = *std::max_element (p.spec.begin(), p.spec.end());
        for (auto& v : p.spec) v = std::max (v, top - 70.0f);
        // normalise so the 300 Hz - 3 kHz region averages 0 dB (only the shape matters)
        double m = 0.0; int mc = 0;
        for (int b = 0; b < kBands; ++b) if (bandHz (b) >= 300.0f && bandHz (b) <= 3000.0f) { m += p.spec[(size_t) b]; ++mc; }
        for (auto& v : p.spec) v -= (float) (m / std::max (1, mc));

        // sibilance: frames whose 4.5-11 kHz share is in the top 12 %
        const float thr = std::max (percentile (hfRatio, 0.88f), -20.0f);
        int sc = 0;
        for (size_t f = 0; f < frames.size(); ++f)
            if (hfRatio[f] >= thr) { for (size_t k = 0; k < sib.size(); ++k) sib[k] += frames[f][k]; ++sc; }
        if (sc > 0)
        {
            float best = -1.0e9f, bestHz = 6500.0f;
            for (float hz = 4500.0f; hz <= 10000.0f; hz *= 1.03f)
            {
                double e = 0.0;   // 1/3 octave around hz
                for (int k = (int) (hz * 0.89f / binHz); k <= (int) (hz * 1.12f / binHz) && k < N / 2; ++k) e += sib[(size_t) k];
                const float db = (float) (10.0 * std::log10 (e + 1e-20)) - 1.5f * std::log2 (hz / 4500.0f);   // slight tilt so a flat band picks its low end
                if (db > best) { best = db; bestHz = hz; }
            }
            p.sibHz = bestHz;
        }
    }

    // ---- de-esser detector + compressor detector statistics (same code as the plugin) ----
    {
        DeEssDetector ds; ds.prepare (sr, p.sibHz);
        LevelDetector lv; lv.prepare (sr);
        std::vector<float> rel, lev;
        const int every = (int) (0.005 * sr);
        for (int i = 0; i < n; ++i)
        {
            float full = 0.0f;
            const float r = ds.tick (x[i], full);
            const float l = lv.tick (x[i]);
            if (i % every == 0 && frameActive (i))
            {
                rel.push_back (r);
                if (i % (2 * every) == 0) lev.push_back (l);
            }
        }
        if (! rel.empty())
        {
            p.dsRelHigh = percentile (rel, 0.97f);
            p.dsRelBase = percentile (rel, 0.70f);
        }
        if (! lev.empty())
        {
            p.levP50 = percentile (lev, 0.5f);
            p.levP90 = percentile (lev, 0.9f);
        }
    }

    p.valid = p.learned = true;
    return p;
}

//==============================================================================
struct BuildResult
{
    Settings s;
    std::vector<std::string> notes;      // what was decided and why (shown in the plugin)
    float compGrTarget = 5.0f;
};

inline std::string fmt (float v, int dec = 0)
{
    char b[32]; std::snprintf (b, sizeof (b), dec == 0 ? "%.0f" : "%.1f", (double) v); return b;
}
inline std::string fmtHz (float hz) { return hz >= 1000.0f ? fmt (hz / 1000.0f, 1) + " kHz" : fmt (hz) + " Hz"; }
inline std::string fmtDb (float db) { return (db > 0.05f ? "+" : "") + fmt (db, 1) + " dB"; }

inline BuildResult buildChain (const Profile& p, int style, float intensity, const StyleRef* artistRef = nullptr)
{
    using namespace detail;
    const auto& r = artistRef != nullptr ? *artistRef : styleRef (style);
    // An artist's tone is a step away from its style's balance. The style target decides how far the
    // voice has to move; the artist's difference is then added on top, so it is always audible even
    // when the voice is far from the target and the correction runs into its limit.
    const auto& sr = styleRef (style);
    const float dPres = r.presence - sr.presence, dAir = r.air - sr.air, dBody = r.body - sr.body;
    const float I = std::clamp (intensity, 0.0f, 1.5f);
    BuildResult out;
    auto& s = out.s;
    auto& notes = out.notes;

    // ---- level ----
    const float trim = p.learned ? std::clamp (-20.0f - p.levelDb, -12.0f, 24.0f) : 0.0f;
    s.inputDb = trim;

    // ---- gate ----
    const float noiseT = p.noiseDb + trim, levelT = p.levelDb + trim;
    const float snr = levelT - noiseT;
    s.gateThrDb = std::clamp (std::min (noiseT + 10.0f, levelT - 18.0f), -80.0f, -30.0f);
    s.gateRangeDb = std::clamp ((p.learned ? std::clamp (50.0f - snr, 4.0f, 18.0f) : 8.0f) + r.gateExtra, 0.0f, 30.0f) * std::min (1.0f, I + 0.25f);

    // ---- low cut ----
    const float hpBase = p.f0Low > 0.0f ? std::clamp (0.8f * p.f0Low, 60.0f, 140.0f) : 90.0f;
    s.hpfHz = std::clamp (hpBase * r.hpfScale, 50.0f, 160.0f);

    // ---- clean-up: resonances that stick out of the vocal's own spectral trend ----
    std::array<float, kBands> spec = p.spec;
    auto applyCurve = [&] (const veq::BandParams& b) { for (int i = 0; i < kBands; ++i) spec[(size_t) i] += curveDb (b, bandHz (i)); };
    applyCurve (band (veq::LowCut, s.hpfHz, 0.0f, 0.707f, 1));
    const auto dev = bumps (spec);
    auto peakIn = [&] (float f1, float f2, float& hz)
    {
        float best = -100.0f;
        for (int i = 0; i < kBands; ++i)
            if (bandHz (i) >= f1 && bandHz (i) <= f2 && dev[(size_t) i] > best) { best = dev[(size_t) i]; hz = bandHz (i); }
        return best;
    };
    float mudHz = 300.0f, nasalHz = 1000.0f, harshHz = 3500.0f;
    const float mudDev = p.learned ? peakIn (160.0f, 500.0f, mudHz) : 0.0f;
    const float nasalDev = p.learned ? peakIn (600.0f, 1600.0f, nasalHz) : 0.0f;
    const float harshDev = p.learned ? peakIn (2000.0f, 5000.0f, harshHz) : 0.0f;
    s.mudHz = mudHz;
    s.mudDb = -std::clamp ((std::clamp (mudDev - 1.0f, 0.0f, 6.0f) * 0.7f + r.mudBase) * I, 0.0f, 6.0f);
    s.nasalHz = nasalHz;
    s.nasalDb = nasalDev > 1.5f ? -std::clamp ((nasalDev - 1.5f) * 0.7f * I, 0.0f, 4.0f) : 0.0f;
    s.harshHz = harshHz;
    s.harshDb = harshDev > 2.0f ? -std::clamp ((harshDev - 2.0f) * 0.7f * I, 0.0f, 4.0f) : 0.0f;
    applyCurve (band (veq::Bell, s.mudHz, s.mudDb, 1.3f));
    applyCurve (band (veq::Bell, s.nasalHz, s.nasalDb, 1.8f));
    applyCurve (band (veq::Bell, s.harshHz, s.harshDb, 2.5f));

    // ---- tone: bring the balance to the style's target ----
    const float B = bandEnergyDb (spec, 100.0f, 250.0f) - bandEnergyDb (spec, 500.0f, 2000.0f);
    float body = sr.body - B;
    s.bodyDb = std::clamp ((std::abs (body) < 0.75f ? 0.0f : std::clamp (body, -4.0f, 3.0f)) * I + dBody * I, -6.0f, 6.0f);
    applyCurve (band (veq::LowShelf, 180.0f, s.bodyDb, 0.7f));

    const float P = bandEnergyDb (spec, 2000.0f, 6000.0f) - bandEnergyDb (spec, 150.0f, 600.0f);
    float presHz = 4000.0f, dip = 100.0f;
    if (p.learned)
        for (int i = 0; i < kBands; ++i)
            if (bandHz (i) >= 2800.0f && bandHz (i) <= 5500.0f && dev[(size_t) i] < dip) { dip = dev[(size_t) i]; presHz = bandHz (i); }
    s.presenceHz = presHz;
    s.presenceDb = std::clamp (sr.presence - P, -3.0f, 6.0f) * I;
    if (std::abs (s.presenceDb) < 0.5f) s.presenceDb = 0.0f;
    s.presenceDb = std::clamp (s.presenceDb + dPres * I, -6.0f, 9.0f);
    applyCurve (band (veq::Bell, s.presenceHz, s.presenceDb, 0.9f));

    const float A = bandEnergyDb (spec, 8000.0f, 14000.0f) - bandEnergyDb (spec, 2000.0f, 6000.0f);
    s.airDb = std::clamp (sr.air - A, -2.0f, 6.0f) * I;
    if (std::abs (s.airDb) < 0.5f) s.airDb = 0.0f;
    s.airDb = std::clamp (s.airDb + dAir * I, -6.0f, 9.0f);

    // ---- de-esser ----
    s.dsHz = p.sibHz;
    const float depth = r.dsDepth * I;
    s.dsThrDb = std::clamp (std::max (p.dsRelHigh - depth / 0.8f, p.dsRelBase + 3.0f), -30.0f, 10.0f);
    s.dsRangeDb = std::clamp (depth + 4.0f, 3.0f, 14.0f);

    // ---- compressor + leveler ----
    s.compRatio = r.compRatio; s.compAttMs = r.compAtt; s.compRelMs = r.compRel;
    out.compGrTarget = r.compGr * I;
    s.compThrDb = std::clamp (p.levP90 + trim - out.compGrTarget / (1.0f - 1.0f / r.compRatio), -45.0f, -6.0f);
    s.leveler = std::clamp (r.leveler * I, 0.0f, 1.0f);

    // ---- colour + space ----
    s.satDrive = std::clamp (r.sat * I, 0.0f, 1.0f);
    const float fxI = std::clamp (I, 0.5f, 1.5f);
    s.verbOn = r.verbMix > 0.0f;
    s.verbType = r.verbType; s.verbMix = std::clamp (r.verbMix * fxI, 0.0f, 1.0f);
    s.verbDecay = r.verbDecay; s.verbPreMs = r.verbPre;
    s.dlyOn = r.dlyOn; s.dlyDiv = r.dlyDiv; s.dlyMix = std::clamp (r.dlyMix * fxI, 0.0f, 1.0f); s.dlyFb = r.dlyFb;

    // ---- character (1.4) ----
    auto pickI = [&] (int a, int b) { return a >= 0 ? a : b; };
    auto pickF = [&] (float a, float b) { return a >= 0.0f ? a : b; };
    s.compStyle = pickI (r.compStyle, sr.compStyle);
    s.compMix = std::clamp (pickF (r.compMix, sr.compMix), 0.0f, 1.0f);
    s.satType = pickI (r.satType, sr.satType);
    s.harshDyn = std::clamp (pickF (r.harshDyn, sr.harshDyn), 0.0f, 1.0f);
    if (s.harshDyn > 0.0f)
    {
        // dynamic: the cut only acts on harsh moments, so it may go deeper than a static cut
        s.harshDb = std::clamp (std::min (s.harshDb * 1.5f, -2.5f * std::min (I, 1.0f)), -8.0f, 0.0f);
    }
    const float dblAmt = pickF (r.dbl, sr.dbl);
    s.dblOn = dblAmt > 0.0f;
    s.dblMix = dblAmt > 0.0f ? std::clamp (dblAmt * fxI, 0.0f, 1.0f) : 0.35f;
    s.dblWidth = std::clamp (pickF (r.dblWidth, sr.dblWidth), 0.0f, 1.0f);

    s.outDb = std::clamp (-trim, -24.0f, 12.0f);

    // ---- notes ----
    if (p.learned)
    {
        std::string voice = p.f0Median <= 0.0f ? "Perde net değil" : (p.f0Median < 170.0f ? "Kalın ses" : (p.f0Median < 260.0f ? "Orta ses" : "İnce ses"));
        if (p.f0Median > 0.0f) voice += ", ortalama " + fmt (p.f0Median) + " Hz";
        notes.push_back (voice + " (" + fmt (p.activeSec, 1) + " sn dinlendi)");
        notes.push_back ("Giriş " + fmt (p.levelDb, 0) + " dBFS, gürültü " + fmt (p.noiseDb, 0) + " dB: giriş " + fmtDb (trim) + ", gate " + fmt (s.gateRangeDb) + " dB");
        std::string eq = "Low cut " + fmtHz (s.hpfHz);
        if (s.mudDb < -0.4f)   eq += ", çamur " + fmtHz (s.mudHz) + " " + fmtDb (s.mudDb);
        if (s.nasalDb < -0.4f) eq += ", nazal " + fmtHz (s.nasalHz) + " " + fmtDb (s.nasalDb);
        if (s.harshDb < -0.4f) eq += ", sertlik " + fmtHz (s.harshHz) + " " + fmtDb (s.harshDb);
        notes.push_back (eq);
        notes.push_back ("Sibilans " + fmtHz (s.dsHz) + " civarında, de-esser en fazla " + fmt (s.dsRangeDb) + " dB");
        std::string tone = "Ton: gövde " + fmtDb (s.bodyDb) + ", parlaklık " + fmtDb (s.presenceDb) + " (" + fmtHz (s.presenceHz) + "), hava " + fmtDb (s.airDb);
        notes.push_back (tone);
        static const char* compNames[] = { "temiz (VCA)", "FET (hızlı tepe)", "opto (yumuşak)" };
        static const char* satNames[]  = { "tüp", "bant", "konsol" };
        std::string ch = std::string ("Karakter: kompresör ") + compNames[std::clamp (s.compStyle, 0, 2)];
        if (s.compMix < 0.99f) ch += " %" + fmt (s.compMix * 100.0f) + " paralel";
        ch += std::string (", saturasyon ") + satNames[std::clamp (s.satType, 0, 2)];
        if (s.dblOn) ch += ", doubler %" + fmt (s.dblMix * 100.0f);
        notes.push_back (ch);
    }
    return out;
}

//==============================================================================
// Measures how the chain behaves on the captured clip. Returns false when the clip is unusable.
struct ClipStats { float inDb = -100.0f, outDb = -100.0f, compGr = 0.0f; };

inline ClipStats runClip (const std::vector<float>& clip, double sr, const Settings& s, float activeThrDb)
{
    Chain c;
    const int B = 512;
    c.setSettings (s);
    c.prepare (sr, B);
    std::vector<float> L ((size_t) B), R ((size_t) B);
    double ein = 0.0, eout = 0.0; long cnt = 0;
    std::vector<float> grs;
    for (size_t pos = 0; pos < clip.size(); pos += B)
    {
        const int n = (int) std::min ((size_t) B, clip.size() - pos);
        double e = 0.0;
        for (int i = 0; i < n; ++i) { L[(size_t) i] = R[(size_t) i] = clip[pos + (size_t) i]; e += (double) clip[pos + (size_t) i] * clip[pos + (size_t) i]; }
        c.process (L.data(), R.data(), n, 120.0);
        const bool active = 10.0 * std::log10 (e / n + 1e-12) > activeThrDb;
        if (! active) continue;
        double eo = 0.0;
        for (int i = 0; i < n; ++i) eo += 0.5 * ((double) L[(size_t) i] * L[(size_t) i] + (double) R[(size_t) i] * R[(size_t) i]);
        ein += e; eout += eo; cnt += n;
        grs.push_back (c.uiComp.load());
    }
    ClipStats st;
    if (cnt > 0)
    {
        st.inDb = (float) (10.0 * std::log10 (ein / cnt + 1e-12));
        st.outDb = (float) (10.0 * std::log10 (eout / cnt + 1e-12));
        st.compGr = detail::percentile (grs, 0.5f);
    }
    return st;
}

// Fine-tunes compressor threshold and output level on the real clip (runs off the audio thread).
inline void fitChain (BuildResult& br, const std::vector<float>& clip, double sr, const Profile& p)
{
    if (clip.empty() || ! p.learned) return;
    Settings dry = br.s;
    dry.verbOn = dry.dlyOn = false; dry.limitOn = false;
    if (dry.compOn && br.compGrTarget > 0.5f)
    {
        const float slope = 1.0f - 1.0f / std::max (1.1f, dry.compRatio);
        for (int it = 0; it < 3; ++it)
        {
            const auto st = runClip (clip, sr, dry, p.activeThrDb);
            const float err = st.compGr - br.compGrTarget;
            if (std::abs (err) < 0.4f) break;
            dry.compThrDb = std::clamp (dry.compThrDb + err / slope, -50.0f, -3.0f);
        }
        br.s.compThrDb = dry.compThrDb;
    }
    // loudness match: output level of the whole chain (sends included) = input level
    Settings full = br.s; full.outDb = 0.0f; full.limitOn = false;
    const auto st = runClip (clip, sr, full, p.activeThrDb);
    if (st.outDb > -90.0f) br.s.outDb = std::clamp (st.inDb - st.outDb, -24.0f, 12.0f);
}

} // namespace vox
