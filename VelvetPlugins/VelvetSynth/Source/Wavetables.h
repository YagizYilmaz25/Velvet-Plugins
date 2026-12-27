#pragma once

// Velvet Yakamoz – built-in wavetables (2.1). Generated in code at first use: no sample files.
//
// Every table is a set of single-cycle frames (the "wavetable position" moves through them, with a linear
// crossfade between neighbouring frames). Every frame is stored as 10 band-limited mip levels: level L holds
// the harmonics 1 .. 512 >> L. The oscillator picks the level whose highest harmonic stays below 0.12 of the
// internal rate (about 21-23 kHz at the normal 176-192 kHz rate) and crossfades with the next richer level as
// the pitch moves, so the brightness changes smoothly and nothing folds back into the audible band.
// No JUCE dependency (unit tested in Tests/EngineTests.cpp).

#include <algorithm>
#include <cmath>
#include <complex>
#include <vector>

namespace vsynth
{

class WavetableBank
{
public:
    // table ids (the order of the wavetable waves in the oscillator wave list, starting at Wave::Sine)
    enum Table { Sine, Analog, Vocal, Digital, Organ, Glass, Pwm, Reed, Chip, kNumTables };

    static constexpr int kSize = 2048;          // samples per cycle (each table row has one guard sample more)
    static constexpr int kRow = kSize + 1;
    static constexpr int kLevels = 10;          // harmonics 512, 256, ..., 1
    static constexpr int kMaxHarmonics = 512;
    static constexpr float kTopNorm = 0.12f;    // highest harmonic of the chosen level, cycles per sample

    int numFrames (int table) const { return frames[(size_t) clampTable (table)]; }

    const float* row (int table, int frame, int level) const
    {
        table = clampTable (table);
        const int f = std::max (0, std::min (frames[(size_t) table] - 1, frame));
        const int l = std::max (0, std::min (levels[(size_t) table] - 1, level));
        return data.data() + offsets[(size_t) table] + (size_t) ((f * levels[(size_t) table] + l) * kRow);
    }

    // reads frame / level by phase 0..1 with linear interpolation (used by the editor's drawing and the tests)
    float read (int table, float framePos, int level, float phase) const
    {
        const int nf = numFrames (table);
        const float fp = std::max (0.0f, std::min (1.0f, framePos)) * (float) (nf - 1);
        const int f0 = (int) fp;
        const float wf = fp - (float) f0;
        auto at = [&] (const float* r)
        {
            float idx = (phase - std::floor (phase)) * (float) kSize;
            int i = (int) idx;
            if (i >= kSize) i = kSize - 1;
            const float fr = idx - (float) i;
            return r[i] + fr * (r[i + 1] - r[i]);
        };
        const float a = at (row (table, f0, level));
        if (wf <= 0.0f || f0 + 1 >= nf) return a;
        return a + wf * (at (row (table, f0 + 1, level)) - a);
    }

    static const WavetableBank& get() { static const WavetableBank b; return b; }

    static const char* tableName (int table)
    {
        static const char* names[kNumTables] = { "Sine", "Analog", "Vocal", "Digital", "Organ", "Glass", "PWM", "Reed", "8-Bit" };
        return names[clampTable (table)];
    }

private:
    using cd = std::complex<double>;
    static constexpr double kPiD = 3.14159265358979323846;

    static int clampTable (int t) { return std::max (0, std::min ((int) kNumTables - 1, t)); }

    std::vector<float> data;
    int frames[kNumTables] {}, levels[kNumTables] {};
    size_t offsets[kNumTables] {};

    // in-place radix-2 FFT (sign -1 forward, +1 inverse, no scaling)
    static void fft (std::vector<cd>& a, int sign)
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
            const double ang = 2.0 * kPiD / (double) len * (double) sign;
            const cd wl (std::cos (ang), std::sin (ang));
            for (size_t i = 0; i < n; i += len)
            {
                cd w (1.0, 0.0);
                for (size_t k = 0; k < len / 2; ++k)
                {
                    const cd u = a[i + k], v = a[i + k + len / 2] * w;
                    a[i + k] = u + v;
                    a[i + k + len / 2] = u - v;
                    w *= wl;
                }
            }
        }
    }

    // harmonic coefficients c[h] (h = 1..512) such that x(theta) = sum 2 Re (c[h] e^{i h theta})
    using Spectrum = std::vector<cd>;

    static Spectrum sineSeries (const std::vector<double>& amp, const std::vector<double>* phase = nullptr)
    {
        // x = sum amp[h] sin (h theta + phase[h])  ->  c = amp / (2i) e^{i phase}
        Spectrum s ((size_t) kMaxHarmonics + 1, cd (0.0, 0.0));
        for (size_t h = 1; h < amp.size() && h <= (size_t) kMaxHarmonics; ++h)
        {
            const double ph = phase != nullptr && h < phase->size() ? (*phase)[h] : 0.0;
            s[h] = amp[h] / cd (0.0, 2.0) * std::polar (1.0, ph);
        }
        return s;
    }

    // one period of a time-domain shape (4096 points) -> its harmonics
    template <typename F>
    static Spectrum fromShape (F&& shape)
    {
        constexpr int n = 4096;
        std::vector<cd> a ((size_t) n);
        for (int i = 0; i < n; ++i) a[(size_t) i] = cd (shape ((double) i / n), 0.0);
        fft (a, -1);
        Spectrum s ((size_t) kMaxHarmonics + 1, cd (0.0, 0.0));
        for (int h = 1; h <= kMaxHarmonics; ++h) s[(size_t) h] = a[(size_t) h] / (double) n;
        return s;
    }

    static Spectrum mix (const Spectrum& a, const Spectrum& b, double t)
    {
        Spectrum r (a.size());
        for (size_t i = 0; i < a.size(); ++i) r[i] = a[i] * (1.0 - t) + b[i] * t;
        return r;
    }

    // frame i of n between key spectra placed evenly over the table
    static Spectrum keyed (const std::vector<Spectrum>& keys, int i, int n)
    {
        if (keys.size() == 1 || n <= 1) return keys[0];
        const double pos = (double) i / (double) (n - 1) * (double) (keys.size() - 1);
        const size_t k = std::min (keys.size() - 2, (size_t) pos);
        return mix (keys[k], keys[k + 1], pos - (double) k);
    }

    // deterministic "random" phases (organ tonewheels, reeds): avoids the needle-like peaks of all-zero phases
    static double hashPhase (int h, int salt)
    {
        unsigned x = ((unsigned) h * 2654435761u) ^ ((unsigned) salt * 40503u + 977u);
        x ^= x >> 13; x *= 0x5bd1e995u; x ^= x >> 15;
        return (double) (x & 0xffffu) / 65536.0 * 2.0 * kPiD;
    }

    void addTable (Table t, const std::vector<Spectrum>& frameSpectra, int numLevels)
    {
        frames[t] = (int) frameSpectra.size();
        levels[t] = numLevels;
        offsets[t] = data.size();
        data.resize (data.size() + (size_t) (frames[t] * numLevels * kRow), 0.0f);

        std::vector<cd> buf ((size_t) kSize);
        for (int f = 0; f < frames[t]; ++f)
        {
            const auto& sp = frameSpectra[(size_t) f];
            double scale = 1.0;
            for (int l = 0; l < numLevels; ++l)
            {
                const int top = kMaxHarmonics >> l;
                std::fill (buf.begin(), buf.end(), cd (0.0, 0.0));
                for (int h = 1; h <= top && h < kSize / 2; ++h)
                {
                    buf[(size_t) h] = sp[(size_t) h] * (double) kSize;
                    buf[(size_t) (kSize - h)] = std::conj (sp[(size_t) h]) * (double) kSize;
                }
                fft (buf, +1);
                if (l == 0)
                {
                    // normalise every frame to a peak of 1 at full bandwidth (the same peak as the saw)
                    double pk = 1.0e-9;
                    for (int i = 0; i < kSize; ++i) pk = std::max (pk, std::abs (buf[(size_t) i].real() / kSize));
                    scale = 1.0 / pk;
                }
                float* r = data.data() + offsets[t] + (size_t) ((f * numLevels + l) * kRow);
                for (int i = 0; i < kSize; ++i) r[i] = (float) (buf[(size_t) i].real() / kSize * scale);
                r[kSize] = r[0];
            }
        }
    }

    WavetableBank()
    {
        data.reserve ((size_t) 1200 * kRow);

        // ---- Sine (one frame, one level)
        {
            std::vector<double> a ((size_t) kMaxHarmonics + 1, 0.0); a[1] = 1.0;
            addTable (Sine, { sineSeries (a) }, 1);
        }

        // ---- Analog: a sine opening up to a saw like a low-pass sweep, then saw -> square -> narrow pulse
        {
            auto saw = [] (double bright)
            {
                std::vector<double> a ((size_t) kMaxHarmonics + 1, 0.0);
                for (int h = 1; h <= kMaxHarmonics; ++h)
                {
                    const double roll = bright >= 1.0 ? 1.0 : std::exp (-(double) (h - 1) / (0.25 + 40.0 * bright * bright * bright));
                    a[(size_t) h] = 0.6366 / h * roll * (h % 2 == 0 ? -1.0 : 1.0);
                }
                return sineSeries (a);
            };
            auto pulse = [] (double d)
            {
                return fromShape ([d] (double ph) { return ph < d ? 1.0 : -1.0; });
            };
            std::vector<Spectrum> fr;
            const int n = 16;
            for (int i = 0; i < n; ++i)
            {
                const double x = (double) i / (n - 1);
                if (x <= 0.5) fr.push_back (saw (x / 0.5 >= 0.999 ? 1.0 : x / 0.5));
                else if (x <= 0.75) fr.push_back (mix (saw (1.0), pulse (0.5), (x - 0.5) / 0.25));
                else fr.push_back (pulse (0.5 - 0.4 * (x - 0.75) / 0.25));
            }
            addTable (Analog, fr, kLevels);
        }

        // ---- Vocal: a buzzing source through vowel formants (a -> e -> i -> o -> u), formant frequencies
        //      interpolated (a real vowel morph rather than a crossfade). Formants are placed for a 130 Hz voice.
        {
            struct Vowel { double f[4]; double g[4]; double bw[4]; };
            const Vowel vowels[5] = {
                { { 730, 1090, 2440, 3400 }, { 1.0, 0.55, 0.28, 0.12 }, { 90, 110, 160, 220 } },   // a
                { { 530, 1840, 2480, 3500 }, { 1.0, 0.45, 0.30, 0.12 }, { 80, 120, 160, 220 } },   // e
                { { 300, 2290, 3010, 3700 }, { 1.0, 0.30, 0.25, 0.12 }, { 70, 120, 170, 220 } },   // i
                { { 570,  840, 2410, 3400 }, { 1.0, 0.60, 0.18, 0.08 }, { 90, 100, 160, 220 } },   // o
                { { 320,  870, 2240, 3300 }, { 1.0, 0.40, 0.12, 0.06 }, { 70, 100, 150, 220 } } }; // u
            std::vector<Spectrum> fr;
            const int n = 16;
            for (int i = 0; i < n; ++i)
            {
                const double pos = (double) i / (n - 1) * 4.0;
                const int k = std::min (3, (int) pos);
                const double t = pos - k;
                std::vector<double> a ((size_t) kMaxHarmonics + 1, 0.0), ph ((size_t) kMaxHarmonics + 1, 0.0);
                for (int h = 1; h <= kMaxHarmonics; ++h)
                {
                    const double f = 130.0 * h;
                    double env = 0.012;
                    for (int q = 0; q < 4; ++q)
                    {
                        const double F = vowels[k].f[q] * (1 - t) + vowels[k + 1].f[q] * t;
                        const double G = vowels[k].g[q] * (1 - t) + vowels[k + 1].g[q] * t;
                        const double B = vowels[k].bw[q] * (1 - t) + vowels[k + 1].bw[q] * t;
                        const double d = (f - F) / B;
                        env += G / std::sqrt (1.0 + d * d * d * d);
                    }
                    const double air = f > 5000.0 ? std::exp (-(f - 5000.0) / 2500.0) : 1.0;
                    a[(size_t) h] = env * air / std::pow ((double) h, 0.35);
                    ph[(size_t) h] = 0.5 * kPiD * (double) (h % 2);
                }
                fr.push_back (sineSeries (a, &ph));
            }
            addTable (Vocal, fr, kLevels);
        }

        // ---- Digital: phase-modulated sines with integer ratios 1, 2, 3, 5 and growing index (metallic, hard)
        {
            std::vector<Spectrum> fr;
            const double ratio[4] = { 1.0, 2.0, 3.0, 5.0 };
            const double index[4] = { 0.8, 2.0, 3.6, 5.5 };
            for (int i = 0; i < 16; ++i)
            {
                const double r = ratio[i / 4], I = index[i % 4];
                fr.push_back (fromShape ([r, I] (double p)
                {
                    const double th = 2.0 * kPiD * p;
                    return std::sin (th + I * std::sin (r * th + 0.3 * std::sin (th)));
                }));
            }
            addTable (Digital, fr, kLevels);
        }

        // ---- Organ: drawbar registrations (8', 4', 2 2/3', 2', 1 3/5', 1 1/3', 1'), soft to full
        {
            static const int reg[16][7] = {
                { 8, 0, 0, 0, 0, 0, 0 }, { 8, 3, 0, 0, 0, 0, 0 }, { 8, 6, 3, 0, 0, 0, 0 }, { 8, 8, 4, 0, 0, 0, 0 },
                { 8, 8, 8, 0, 0, 0, 0 }, { 8, 8, 8, 4, 0, 0, 0 }, { 8, 6, 8, 6, 0, 0, 3 }, { 8, 8, 8, 8, 0, 0, 0 },
                { 8, 8, 8, 8, 4, 0, 4 }, { 8, 8, 8, 8, 6, 4, 6 }, { 8, 8, 6, 8, 6, 6, 8 }, { 8, 8, 8, 8, 8, 6, 8 },
                { 6, 8, 8, 8, 8, 8, 8 }, { 8, 8, 8, 8, 8, 8, 8 }, { 5, 6, 8, 8, 8, 8, 8 }, { 3, 5, 6, 8, 8, 8, 8 } };
            static const int harm[7] = { 1, 2, 3, 4, 5, 6, 8 };
            std::vector<Spectrum> fr;
            for (int i = 0; i < 16; ++i)
            {
                std::vector<double> a ((size_t) kMaxHarmonics + 1, 0.0), ph ((size_t) kMaxHarmonics + 1, 0.0);
                for (int b = 0; b < 7; ++b)
                {
                    const int lv = reg[i][b];
                    a[(size_t) harm[b]] = lv > 0 ? std::pow (10.0, (lv - 8) * 3.0 / 20.0) : 0.0;
                    ph[(size_t) harm[b]] = hashPhase (harm[b], 11);
                }
                // a whisper of tonewheel leakage on the neighbouring wheels
                for (int h : { 7, 10, 12, 16 }) { a[(size_t) h] = 0.004; ph[(size_t) h] = hashPhase (h, 12); }
                fr.push_back (sineSeries (a, &ph));
            }
            addTable (Organ, fr, kLevels);
        }

        // ---- Glass: sparse partials, soft glass -> bell -> bright crystal
        {
            auto sparse = [] (std::initializer_list<std::pair<int, double>> partials, int salt)
            {
                std::vector<double> a ((size_t) kMaxHarmonics + 1, 0.0), ph ((size_t) kMaxHarmonics + 1, 0.0);
                for (const auto& p : partials) { a[(size_t) p.first] = p.second; ph[(size_t) p.first] = hashPhase (p.first, salt); }
                return sineSeries (a, &ph);
            };
            const std::vector<Spectrum> keys = {
                sparse ({ { 1, 1.0 }, { 2, 0.10 }, { 4, 0.28 }, { 7, 0.12 } }, 21),
                sparse ({ { 1, 1.0 }, { 2, 0.45 }, { 3, 0.20 }, { 5, 0.55 }, { 8, 0.35 }, { 12, 0.25 }, { 17, 0.18 } }, 22),
                sparse ({ { 1, 1.0 }, { 3, 0.30 }, { 6, 0.40 }, { 9, 0.55 }, { 10, 0.30 }, { 15, 0.30 }, { 19, 0.22 }, { 23, 0.15 } }, 23),
                sparse ({ { 1, 0.8 }, { 4, 0.30 }, { 9, 0.45 }, { 13, 0.50 }, { 17, 0.45 }, { 22, 0.35 }, { 27, 0.30 }, { 31, 0.26 }, { 38, 0.18 } }, 24) };
            std::vector<Spectrum> fr;
            for (int i = 0; i < 16; ++i) fr.push_back (keyed (keys, i, 16));
            addTable (Glass, fr, kLevels);
        }

        // ---- PWM: a pulse narrowing from square (50 %) to a thin 4 % needle
        {
            std::vector<Spectrum> fr;
            for (int i = 0; i < 16; ++i)
            {
                const double d = 0.5 - 0.46 * std::pow ((double) i / 15.0, 0.8);
                // exact pulse spectrum: c_h = (1 - e^{-i 2 pi h d}) / (i pi h)
                Spectrum s ((size_t) kMaxHarmonics + 1, cd (0.0, 0.0));
                for (int h = 1; h <= kMaxHarmonics; ++h)
                    s[(size_t) h] = (1.0 - std::polar (1.0, -2.0 * kPiD * h * d)) / cd (0.0, kPiD * h);
                fr.push_back (s);
            }
            addTable (Pwm, fr, kLevels);
        }

        // ---- Reed: breathy flute -> clarinet (odd harmonics) -> double reed (nasal formant) -> bright buzz
        {
            auto shaped = [] (auto&& fn, int salt)
            {
                std::vector<double> a ((size_t) kMaxHarmonics + 1, 0.0), ph ((size_t) kMaxHarmonics + 1, 0.0);
                for (int h = 1; h <= kMaxHarmonics; ++h) { a[(size_t) h] = fn (h); ph[(size_t) h] = hashPhase (h, salt) * 0.25; }
                return sineSeries (a, &ph);
            };
            const std::vector<Spectrum> keys = {
                shaped ([] (int h) { return h == 1 ? 1.0 : (h == 2 ? 0.22 : (h == 3 ? 0.08 : 0.02 / h)); }, 31),
                shaped ([] (int h) { return (h % 2 == 1 ? 1.0 : 0.06) / std::pow ((double) h, 1.1) * (h > 14 ? std::exp (-(h - 14) / 6.0) : 1.0); }, 32),
                shaped ([] (int h) { const double b = (h - 6.0) / 3.0; return (0.35 + 1.4 * std::exp (-b * b)) / std::pow ((double) h, 0.55) * (h > 24 ? std::exp (-(h - 24) / 10.0) : 1.0); }, 33),
                shaped ([] (int h) { const double b = (h - 10.0) / 4.0; return (0.5 + 0.9 * std::exp (-b * b)) / std::pow ((double) h, 0.45) * (h > 40 ? std::exp (-(h - 40) / 14.0) : 1.0); }, 34) };
            std::vector<Spectrum> fr;
            for (int i = 0; i < 16; ++i) fr.push_back (keyed (keys, i, 16));
            addTable (Reed, fr, kLevels);
        }

        // ---- 8-Bit: game-console style stepped waves: 4-bit triangle, 4-bit saw, 12.5 %, 25 % and 50 % pulses
        {
            std::vector<Spectrum> fr;
            fr.push_back (fromShape ([] (double p)
            {
                const int step = (int) (p * 32.0) & 31;              // 32 steps per cycle, 16 levels
                const int lv = step < 16 ? step : 31 - step;
                return (lv - 7.5) / 7.5;
            }));
            fr.push_back (fromShape ([] (double p) { const int lv = (int) (p * 16.0) & 15; return (lv - 7.5) / 7.5; }));
            fr.push_back (fromShape ([] (double p) { return p < 0.125 ? 1.0 : -1.0; }));
            fr.push_back (fromShape ([] (double p) { return p < 0.25 ? 1.0 : -1.0; }));
            fr.push_back (fromShape ([] (double p) { return p < 0.5 ? 1.0 : -1.0; }));
            addTable (Chip, fr, kLevels);
        }
    }
};

} // namespace vsynth
