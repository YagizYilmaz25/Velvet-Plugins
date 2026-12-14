#pragma once
// Velvet Drummer – song analysis: onset envelope, tempo, beat grid, meter, downbeats, sections.
// Plain C++17, no JUCE, so it can be tested on its own.

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <functional>
#include <numeric>
#include <string>
#include <vector>

namespace vdr
{
//==============================================================================
// Time signature: numerator / denominator plus how the bar is grouped (accent groups, in units of 1/den).
//   4/4 = 2+2 (beats 1-2 | 3-4), 5/4 = 3+2, 6/8 = 3+3, 7/8 = 2+2+3, 9/8 aksak = 2+2+2+3, 10/8 aksak semai = 3+2+2+3 ...
// Everything inside the program counts in 16th-note steps, so x/2, x/4, x/8 and x/16 all work.
struct Meter
{
    int num = 4, den = 4;
    std::vector<int> groups;            // empty = usual grouping for this meter

    static bool validDen (int d) { return d == 2 || d == 4 || d == 8 || d == 16; }
    bool valid() const { return validDen (den) && num >= 1 && num <= 32 && steps() >= 2 && steps() <= 64; }
    int unitSteps() const { return 16 / std::max (1, den); }   // 16th steps in one 1/den note
    int steps() const { return num * unitSteps(); }            // 16th steps in a bar
    double eighths() const { return steps() * 0.5; }

    std::vector<int> groupsOrDefault() const
    {
        int sum = 0; bool ok = ! groups.empty();
        for (int g : groups) { sum += g; ok = ok && g >= 1; }
        if (ok && sum == num) return groups;
        std::vector<int> g;
        int n = num;
        if (den <= 4)
        {
            if (n == 5) return { 3, 2 };
            while (n > 3 || n == 2) { g.push_back (2); n -= 2; }
            if (n > 0) g.push_back (n);
            return g;
        }
        if (n == 8) return { 3, 3, 2 };
        if (n >= 6 && n % 3 == 0) return std::vector<int> ((size_t) (n / 3), 3);
        while (n > 3 || n == 2) { g.push_back (2); n -= 2; }
        if (n > 0) g.push_back (n);
        return g;
    }
    // 6/8, 9/8 (3+3+3), 12/8 ...: the felt beat is a dotted note
    bool compound() const
    {
        if (den < 8 || num < 6 || num % 3 != 0) return false;
        for (int g : groupsOrDefault()) if (g != 3) return false;
        return true;
    }
    bool isPlain44() const { return num == 4 && den == 4; }
    bool operator== (const Meter& o) const { return num == o.num && den == o.den && groupsOrDefault() == o.groupsOrDefault(); }
    bool operator!= (const Meter& o) const { return ! (*this == o); }

    std::string groupText() const
    {
        std::string t;
        for (int g : groupsOrDefault()) t += (t.empty() ? "" : "+") + std::to_string (g);
        return t;
    }
    // shows the grouping only where it says something (5/4, 7/8 ... not 4/4 or 6/8)
    std::string text (bool withGroups = true) const
    {
        std::string t = std::to_string (num) + "/" + std::to_string (den);
        const auto g = groupsOrDefault();
        bool uneven = false;
        for (int x : g) uneven = uneven || x != g[0];
        if (withGroups && uneven) t += " (" + groupText() + ")";
        return t;
    }
    // "7/8", "7/8 2+2+3", "7/8 (3+2+2)", "10/16 3+2+2+3"
    static bool parse (const std::string& str, Meter& out)
    {
        Meter m; m.num = 0; m.den = 0;
        std::vector<int> nums; int cur = -1; bool slash = false;
        for (char c : str)
        {
            if (c >= '0' && c <= '9') { cur = (cur < 0 ? 0 : cur * 10) + (c - '0'); if (cur > 999) return false; continue; }
            if (cur >= 0) { nums.push_back (cur); cur = -1; }
            if (c == '/' && nums.size() == 1) slash = true;
        }
        if (cur >= 0) nums.push_back (cur);
        if (nums.size() < 2 || ! slash) return false;
        m.num = nums[0]; m.den = nums[1];
        m.groups.assign (nums.begin() + 2, nums.end());
        int sum = 0; for (int g : m.groups) { if (g < 1) return false; sum += g; }
        if (! m.groups.empty() && sum != m.num) return false;
        if (! m.valid()) return false;
        out = m;
        return true;
    }
};

struct Section
{
    int startBar = 0, numBars = 0;     // bars on the grid below
    int group = 0;                      // sections with the same group sound alike
    std::string label;                  // Intro, Verse, PreChorus, Chorus, Bridge, Outro
    int intensity = 2;                  // 0 = tacet / very light ... 3 = full
    float energy = 0.0f;                // mean loudness, dB
};

struct Analysis
{
    double bpm = 120.0;
    double firstDownbeat = 0.0;         // seconds, may be negative before the music if the grid is extended backwards
    double beatPeriod = 0.5;            // seconds per quarter note (bpm is always quarter notes, as in FL Studio and MIDI)
    Meter meter;                        // the time signature the part is written in
    bool meterGuessed = false;          // true when the meter was detected from the song ("Oto")
    int pulseEighths = 2;               // the pulse the beat tracker followed: 2 = quarter, 3 = dotted quarter (6/8, 12/8)
    double musicStart = 0.0, musicEnd = 0.0;
    int numBars = 0;
    std::vector<Section> sections;
    std::vector<double> beatTimes;      // tracked beats (seconds), before the constant-tempo fit
    bool constantTempo = true;
    double gridError = 0.0;             // mean |tracked beat - fitted grid| in ms
    // per-16th-step low-frequency accent strength (0..1) for "follow the song", indexed [bar * stepsPerBar + step]
    std::vector<float> lowAccent, fullAccent;
    int stepsPerBar = 16;               // 16th steps per bar (= meter.steps())
    std::vector<float> barEnergy;       // dB per bar

    // beat grid used for everything: evenly spaced when the song has a steady tempo, otherwise the tracked beats
    std::vector<double> grid;
    double downbeatEighth = 0;          // position of bar 0 on the grid, in eighth notes (grid beat i = eighth 2i)

    double beatTime (double beatPos) const
    {
        if (grid.size() < 2) return firstDownbeat + beatPos * beatPeriod;
        const double n = (double) grid.size() - 1;
        if (beatPos <= 0) return grid[0] + beatPos * (grid[1] - grid[0]);
        if (beatPos >= n) return grid.back() + (beatPos - n) * (grid.back() - grid[grid.size() - 2]);
        const size_t i = (size_t) beatPos; const double f = beatPos - (double) i;
        return grid[i] + f * (grid[i + 1] - grid[i]);
    }
    double eighthTime (double e) const { return beatTime (e * 0.5); }
    double barEighths() const { return stepsPerBar * 0.5; }
    double barStart (int bar) const { return eighthTime (downbeatEighth + (double) bar * barEighths()); }
    double barLength() const { return barEighths() * 0.5 * beatPeriod; }
    double stepTime (int bar, double step) const { return eighthTime (downbeatEighth + (double) bar * barEighths() + step * 0.5); }
};

//==============================================================================
namespace detail
{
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
        const float ang = -2.0f * 3.14159265358979f / (float) len;
        const std::complex<float> wl (std::cos (ang), std::sin (ang));
        for (size_t i = 0; i < n; i += len)
        {
            std::complex<float> w (1.0f, 0.0f);
            for (size_t k = 0; k < len / 2; ++k)
            {
                auto u = a[i + k], v = a[i + k + len / 2] * w;
                a[i + k] = u + v; a[i + k + len / 2] = u - v;
                w *= wl;
            }
        }
    }
}

inline float cosineSim (const float* a, const float* b, int n)
{
    double ab = 0, aa = 0, bb = 0;
    for (int i = 0; i < n; ++i) { ab += a[i] * b[i]; aa += a[i] * a[i]; bb += b[i] * b[i]; }
    return (float) (ab / (std::sqrt (aa * bb) + 1e-12));
}

inline std::vector<float> movingAverage (const std::vector<float>& x, int half)
{
    std::vector<double> c (x.size() + 1, 0.0);
    for (size_t i = 0; i < x.size(); ++i) c[i + 1] = c[i] + x[i];
    std::vector<float> y (x.size());
    for (size_t i = 0; i < x.size(); ++i)
    {
        const size_t a = i >= (size_t) half ? i - (size_t) half : 0, b = std::min (x.size(), i + (size_t) half + 1);
        y[i] = (float) ((c[b] - c[a]) / (double) (b - a));
    }
    return y;
}
} // namespace detail

//==============================================================================
struct AnalysisOptions
{
    double bpmHint = 0.0;       // 0 = automatic; otherwise the tempo the user typed (quarter notes per minute)
    Meter meter;                // the meter to use ...
    bool autoMeter = false;     // ... or guess it from the song (4/4, 3/4 or 6/8; 4/4 unless the song clearly says otherwise)
    std::function<void (float)> progress;
};

class Analyzer
{
public:
    // mono samples at any rate
    Analysis analyse (const std::vector<float>& mono, double sampleRate, const AnalysisOptions& opt)
    {
        Analysis A;
        A.meter = opt.meter.valid() ? opt.meter : Meter();
        if (opt.autoMeter) A.meter = Meter();
        A.pulseEighths = A.meter.compound() ? 3 : 2;
        report (opt, 0.02f);
        downsample (mono, sampleRate);
        report (opt, 0.08f);
        computeFeatures (opt);
        report (opt, 0.55f);
        findMusicSpan (A);
        // the beat tracker follows the felt pulse: a quarter, or a dotted quarter in 6/8, 12/8 ...
        estimateTempo (A, opt.bpmHint > 0 ? opt.bpmHint * 2.0 / A.pulseEighths : 0.0);
        trackBeats (A);
        fitGrid (A);
        if (opt.autoMeter && guessMeter (A))
        {
            // the beat splits in three: follow the dotted-quarter pulse instead and look again (6/8, or shuffle 4/4)
            Analysis T = A;
            T.pulseEighths = 3;
            estimateTempo (T, 0.0);
            trackBeats (T);
            fitGrid (T);
            const auto first = lastGuess;
            guessMeter (T);
            lastGuess.retracked = true;
            if (T.meter.compound()) A = T;
            else { lastGuess.c2 = first.c2; lastGuess.c4 = first.c4; }
        }
        pulseGridToQuarters (A);
        A.stepsPerBar = A.meter.steps();
        report (opt, 0.7f);
        findDownbeat (A);
        report (opt, 0.8f);
        computeBarFeatures (A);
        findSections (A);
        computeAccents (A);
        report (opt, 1.0f);
        return A;
    }

    // frame rate of the onset envelope (for tests)
    double frameRate() const { return fr; }
    const std::vector<float>& onsetEnvelope() const { return onset; }

private:
    static void report (const AnalysisOptions& o, float p) { if (o.progress) o.progress (p); }

    //--------------------------------------------------------------------------
    void downsample (const std::vector<float>& x, double sr)
    {
        // to ~22 kHz with a windowed-sinc low-pass
        int factor = std::max (1, (int) std::round (sr / 22050.0));
        fs = sr / factor;
        if (factor == 1) { y = x; return; }
        const int taps = 31;
        std::vector<float> h (taps);
        const double fc = 0.45 / factor;
        for (int i = 0; i < taps; ++i)
        {
            const double m = i - (taps - 1) / 2.0;
            const double s = m == 0 ? 2 * fc : std::sin (2 * M_PI * fc * m) / (M_PI * m);
            h[(size_t) i] = (float) (s * (0.54 - 0.46 * std::cos (2 * M_PI * i / (taps - 1))));
        }
        y.assign (x.size() / (size_t) factor, 0.0f);
        for (size_t o = 0; o < y.size(); ++o)
        {
            const long c = (long) o * factor;
            double acc = 0;
            for (int k = 0; k < taps; ++k)
            {
                const long idx = c + k - (taps - 1) / 2;
                if (idx >= 0 && idx < (long) x.size()) acc += h[(size_t) k] * x[(size_t) idx];
            }
            y[o] = (float) acc;
        }
    }

    //--------------------------------------------------------------------------
    static constexpr int kN = 2048, kBands = 48;
    void computeFeatures (const AnalysisOptions&)
    {
        hop = std::max (64, (int) std::round (fs * 0.0116));   // ~11.6 ms
        fr = fs / hop;
        tOff = kOnsetLatencyFrac * kN / fs;   // a frame's features describe the middle part of its window
        const int nFrames = y.size() > (size_t) kN ? (int) ((y.size() - kN) / (size_t) hop) + 1 : 0;
        std::vector<float> win (kN);
        for (int i = 0; i < kN; ++i) win[(size_t) i] = 0.5f - 0.5f * std::cos (2.0f * 3.14159265f * i / kN);
        // log-spaced band edges 30 Hz .. 9 kHz
        std::vector<int> edge (kBands + 1);
        for (int b = 0; b <= kBands; ++b)
        {
            const double hz = 30.0 * std::pow (9000.0 / 30.0, (double) b / kBands);
            edge[(size_t) b] = std::max (1, (int) std::round (hz * kN / fs));
        }
        for (int b = 1; b <= kBands; ++b) edge[(size_t) b] = std::max (edge[(size_t) b], edge[(size_t) b - 1] + 1);
        lowBandCount = 0;
        for (int b = 0; b < kBands; ++b) if (30.0 * std::pow (300.0, (double) (b + 1) / kBands) <= 160.0) lowBandCount = b + 1;

        bands.assign ((size_t) nFrames * kBands, 0.0f);
        chroma.assign ((size_t) nFrames * 12, 0.0f);
        rms.assign ((size_t) nFrames, 0.0f);
        // chroma bin map
        std::vector<int> binPc (kN / 2, -1);
        std::vector<float> binW (kN / 2, 0.0f);
        for (int k = 1; k < kN / 2; ++k)
        {
            const double hz = k * fs / kN;
            if (hz < 55 || hz > 2000) continue;
            const double midi = 69 + 12 * std::log2 (hz / 440.0);
            binPc[(size_t) k] = ((int) std::lround (midi) % 12 + 12) % 12;
            binW[(size_t) k] = (float) std::exp (-0.5 * std::pow ((midi - std::round (midi)) / 0.35, 2.0));
        }
        std::vector<std::complex<float>> a (kN);
        for (int f = 0; f < nFrames; ++f)
        {
            const size_t off = (size_t) f * (size_t) hop;
            double e = 0;
            for (int i = 0; i < kN; ++i) { const float v = y[off + (size_t) i]; a[(size_t) i] = { v * win[(size_t) i], 0.0f }; e += v * v; }
            rms[(size_t) f] = (float) std::sqrt (e / kN);
            detail::fft (a);
            float* B = &bands[(size_t) f * kBands];
            for (int b = 0; b < kBands; ++b)
            {
                double s = 0;
                for (int k = edge[(size_t) b]; k < edge[(size_t) b + 1] && k < kN / 2; ++k) s += std::norm (a[(size_t) k]);
                B[b] = (float) std::log1p (1000.0 * s / (edge[(size_t) b + 1] - edge[(size_t) b]));
            }
            float* C = &chroma[(size_t) f * 12];
            for (int k = 1; k < kN / 2; ++k) if (binPc[(size_t) k] >= 0) C[binPc[(size_t) k]] += binW[(size_t) k] * std::abs (a[(size_t) k]);
        }
        // onset envelopes: positive spectral flux, all bands and low bands
        onset.assign ((size_t) nFrames, 0.0f);
        lowOnset.assign ((size_t) nFrames, 0.0f);
        for (int f = 1; f < nFrames; ++f)
        {
            double s = 0, sl = 0;
            for (int b = 0; b < kBands; ++b)
            {
                const float d = bands[(size_t) f * kBands + b] - bands[(size_t) (f - 1) * kBands + b];
                if (d > 0) { s += d; if (b < lowBandCount) sl += d; }
            }
            onset[(size_t) f] = (float) s; lowOnset[(size_t) f] = (float) sl;
        }
        for (auto* env : { &onset, &lowOnset })
        {
            auto avg = detail::movingAverage (*env, (int) (0.25 * fr));
            float mx = 1e-9f;
            for (size_t i = 0; i < env->size(); ++i) { (*env)[i] = std::max (0.0f, (*env)[i] - avg[i]); mx = std::max (mx, (*env)[i]); }
            // robust normalisation (99th percentile)
            std::vector<float> tmp (*env);
            if (! tmp.empty())
            {
                std::nth_element (tmp.begin(), tmp.begin() + (long) (tmp.size() * 99 / 100), tmp.end());
                mx = std::max (1e-9f, tmp[tmp.size() * 99 / 100]);
            }
            for (auto& v : *env) v = std::min (1.5f, v / mx);
        }
    }

    //--------------------------------------------------------------------------
    void findMusicSpan (Analysis& A)
    {
        float peak = 1e-9f;
        for (auto v : rms) peak = std::max (peak, v);
        const float thr = peak * 0.03f;   // -30 dB
        size_t a = 0, b = rms.size();
        while (a < rms.size() && rms[a] < thr) ++a;
        while (b > a && rms[b - 1] < thr) --b;
        A.musicStart = std::max (0.0, (double) a / fr + tOff - 0.02);
        A.musicEnd = (double) b / fr + tOff;
    }

    //--------------------------------------------------------------------------
    // Tempo from the autocorrelation of the onset envelope, with harmonic support and a broad prior.
    void estimateTempo (Analysis& A, double hint)
    {
        const size_t n = onset.size();
        const int minLag = (int) std::floor (fr * 60.0 / 220.0), maxLag = (int) std::ceil (fr * 60.0 / 45.0);
        std::vector<double> ac ((size_t) maxLag * 4 + 2, 0.0);
        for (int L = 1; L < (int) ac.size(); ++L)
        {
            double s = 0;
            for (size_t i = (size_t) L; i < n; ++i) s += onset[i] * onset[i - (size_t) L];
            ac[(size_t) L] = s / (double) (n - (size_t) L + 1);
        }
        auto acAt = [&] (double L) {   // interpolated
            const int i = (int) L; const double f = L - i;
            if (i + 1 >= (int) ac.size() || i < 1) return 0.0;
            return ac[(size_t) i] * (1 - f) + ac[(size_t) i + 1] * f;
        };
        double bestScore = -1, bestLag = fr * 0.5;
        for (double L = minLag; L <= maxLag; L += 0.25)
        {
            const double bpm = 60.0 * fr / L;
            // a beat period is supported by its multiples (bars) and by its half (subdivisions)
            const bool tern = A.pulseEighths == 3;
            double s = acAt (L) + 0.5 * acAt (2 * L) + 0.25 * acAt (4 * L) + (tern ? 0.4 * acAt (L / 3) + 0.2 * acAt (2 * L / 3) : 0.4 * acAt (L / 2));
            double prior;
            if (hint > 0) prior = std::exp (-0.5 * std::pow (std::log2 (bpm / hint) / 0.03, 2.0));
            else prior = std::exp (-0.5 * std::pow (std::log2 (bpm / (tern ? 70.0 : 105.0)) / 0.9, 2.0));
            s *= prior;
            if (s > bestScore) { bestScore = s; bestLag = L; }
        }
        A.beatPeriod = bestLag / fr;
        A.bpm = 60.0 / A.beatPeriod;
        if (hint > 0) { A.bpm = hint; A.beatPeriod = 60.0 / hint; }
    }

    //--------------------------------------------------------------------------
    // Dynamic-programming beat tracker (Ellis 2007).
    void trackBeats (Analysis& A)
    {
        const size_t n = onset.size();
        if (n < 10) return;
        const double P = A.beatPeriod * fr;
        const double alpha = 120.0;
        std::vector<double> score (n), localScore (n);
        std::vector<int> back (n, -1);
        // smooth onset with a Gaussian of width P/32
        const int g = std::max (1, (int) (P / 16));
        for (size_t i = 0; i < n; ++i)
        {
            double s = 0, w = 0;
            for (int k = -g; k <= g; ++k)
            {
                const long j = (long) i + k;
                if (j < 0 || j >= (long) n) continue;
                const double ww = std::exp (-0.5 * std::pow (k / (g * 0.5), 2.0));
                s += ww * onset[(size_t) j]; w += ww;
            }
            localScore[i] = s / w;
        }
        for (size_t t = 0; t < n; ++t)
        {
            double best = 0; int arg = -1;
            const long lo = (long) t - (long) std::round (2 * P), hi = (long) t - (long) std::round (P / 2);
            for (long p = std::max (0L, lo); p <= hi; ++p)
            {
                const double v = score[(size_t) p] - alpha * std::pow (std::log ((t - p) / P), 2.0);
                if (arg < 0 || v > best) { best = v; arg = (int) p; }
            }
            score[t] = localScore[t] + (arg >= 0 ? std::max (0.0, best) : 0.0);
            back[t] = (arg >= 0 && best > 0) ? arg : -1;
        }
        // best end point in the last beat period
        size_t endT = n - 1; double bestEnd = -1;
        for (size_t t = n > (size_t) P ? n - (size_t) P : 0; t < n; ++t) if (score[t] > bestEnd) { bestEnd = score[t]; endT = t; }
        std::vector<double> beats;
        for (long t = (long) endT; t >= 0; t = back[(size_t) t]) { beats.push_back (t / fr + tOff); if (back[(size_t) t] < 0) break; }
        std::reverse (beats.begin(), beats.end());
        // keep beats inside the music
        A.beatTimes.clear();
        for (auto b : beats) if (b >= A.musicStart - 0.1 && b <= A.musicEnd) A.beatTimes.push_back (b);
    }

    //--------------------------------------------------------------------------
    // Fit a constant-tempo grid t = t0 + k * T through the tracked beats (robust, iterative).
    void fitGrid (Analysis& A)
    {
        auto& b = A.beatTimes;
        if (b.size() < 8) { A.constantTempo = true; return; }
        double T = A.beatPeriod, t0 = b[0];
        std::vector<char> inl (b.size(), 1);
        for (int iter = 0; iter < 6; ++iter)
        {
            // assign integer indices relative to the current grid, then least squares
            double sx = 0, sy = 0, sxx = 0, sxy = 0, cnt = 0;
            for (size_t i = 0; i < b.size(); ++i)
            {
                if (! inl[i]) continue;
                const double k = std::round ((b[i] - t0) / T);
                sx += k; sy += b[i]; sxx += k * k; sxy += k * b[i]; cnt += 1;
            }
            const double den = cnt * sxx - sx * sx;
            if (den <= 0) break;
            T = (cnt * sxy - sx * sy) / den;
            t0 = (sy - T * sx) / cnt;
            // reject outliers (> 1/8 beat)
            for (size_t i = 0; i < b.size(); ++i)
            {
                const double k = std::round ((b[i] - t0) / T);
                inl[i] = std::abs (b[i] - (t0 + k * T)) < T * 0.125;
            }
        }
        double err = 0; int cnt = 0, outl = 0;
        for (size_t i = 0; i < b.size(); ++i)
        {
            const double k = std::round ((b[i] - t0) / T);
            const double e = std::abs (b[i] - (t0 + k * T));
            err += e; ++cnt; if (e > T * 0.125) ++outl;
        }
        A.gridError = cnt ? err / cnt * 1000.0 : 0.0;
        A.constantTempo = outl < (int) b.size() / 6;
        if (A.constantTempo) { A.beatPeriod = T; A.bpm = 60.0 / T; }
        gridT0 = t0;
        // snap the tempo to a round value when that keeps the grid within 5 ms over the song (DAW-made songs)
        const double dur = std::max (1.0, A.musicEnd - A.musicStart);
        const double toQ = A.pulseEighths / 2.0;   // pulse bpm -> quarter bpm
        for (double q : { 1.0, 0.5, 0.1 })
        {
            const double r = std::round (A.bpm * toQ / q) * q / toQ;
            const double drift = std::abs (60.0 / r - A.beatPeriod) * dur / A.beatPeriod;
            if (drift < 0.012) { A.bpm = r; A.beatPeriod = 60.0 / r; break; }
        }
        // re-fit the phase for the snapped period
        double ph = 0; int pc = 0;
        for (size_t i = 0; i < b.size(); ++i) if (inl[i]) { const double k = std::round ((b[i] - t0) / A.beatPeriod); ph += b[i] - k * A.beatPeriod; ++pc; }
        if (pc) gridT0 = ph / pc;
        buildGrid (A);
    }

    void buildGrid (Analysis& A)
    {
        A.grid.clear();
        const double T = A.beatPeriod;
        const double start = A.musicStart - 4.5 * T * 2, end = A.musicEnd + 4.5 * T * 2;
        if (A.constantTempo || A.beatTimes.size() < 8)
        {
            double t = gridT0 - std::ceil ((gridT0 - start) / T) * T;
            for (; t < end; t += T) A.grid.push_back (t);
            return;
        }
        // variable tempo: tracked beats, intervals cleaned with a running median, extended at both ends
        auto b = A.beatTimes;
        std::vector<double> iv;
        for (size_t i = 1; i < b.size(); ++i) iv.push_back (b[i] - b[i - 1]);
        std::vector<double> med (iv.size());
        for (size_t i = 0; i < iv.size(); ++i)
        {
            std::vector<double> w;
            for (long k = (long) i - 3; k <= (long) i + 3; ++k) if (k >= 0 && k < (long) iv.size()) w.push_back (iv[(size_t) k]);
            std::nth_element (w.begin(), w.begin() + (long) w.size() / 2, w.end());
            med[i] = w[w.size() / 2];
        }
        // a beat whose interval is far from the local median is re-placed halfway; then lightly smooth positions
        std::vector<double> g { b[0] };
        for (size_t i = 0; i < iv.size(); ++i)
        {
            double d = iv[i];
            if (std::abs (d - med[i]) > 0.15 * med[i]) d = med[i];
            g.push_back (g.back() + 0.5 * d + 0.5 * (b[i + 1] - g.back()));
        }
        double T0 = g.size() > 2 ? g[1] - g[0] : T, T1 = g.size() > 2 ? g.back() - g[g.size() - 2] : T;
        std::vector<double> pre;
        for (double t = g.front() - T0; t > start; t -= T0) pre.push_back (t);
        std::reverse (pre.begin(), pre.end());
        A.grid = pre; A.grid.insert (A.grid.end(), g.begin(), g.end());
        for (double t = g.back() + T1; t < end; t += T1) A.grid.push_back (t);
        A.bpm = 60.0 * (double) (g.size() - 1) / (g.back() - g.front());
    }

    //--------------------------------------------------------------------------
    // The tracker followed dotted quarters (6/8, 12/8): turn its grid into a quarter-note grid, so that
    // everything else (eighthTime, stepTime, bpm) keeps counting in quarters.
    void pulseGridToQuarters (Analysis& A)
    {
        if (A.pulseEighths == 2) return;
        const double ratio = 2.0 / A.pulseEighths;   // one quarter = 2/3 of a dotted quarter
        if (A.grid.size() >= 2)
        {
            Analysis P; P.grid = A.grid; P.beatPeriod = A.beatPeriod; P.firstDownbeat = A.firstDownbeat;
            std::vector<double> q;
            const double n = (double) A.grid.size() - 1;
            for (int j = 0; j * ratio <= n + 1e-9; ++j) q.push_back (P.beatTime (j * ratio));
            A.grid = q;
        }
        A.beatPeriod *= ratio;
        A.bpm /= ratio;
        gridT0 = A.grid.empty() ? gridT0 : A.grid[0];
    }

    // onset strength right at time t (narrow window, for subdivision tests)
    float valueNear (const std::vector<float>& env, double t) const
    {
        const long i = (long) std::lround ((t - tOff) * fr);
        float m = 0;
        for (long k = i - 1; k <= i + 1; ++k) if (k >= 0 && k < (long) env.size()) m = std::max (m, env[(size_t) k]);
        return m;
    }

    // how strongly bar lines every n beats stand out (best phase): chord changes + low end + loudness
    double barContrast (const std::vector<double>& acc, int n) const
    {
        if ((int) acc.size() < n * 4) return 0.0;
        double best = -1e9;
        for (int p = 0; p < n; ++p)
        {
            double on = 0, off = 0; int con = 0, coff = 0;
            for (size_t i = 0; i < acc.size(); ++i)
                if ((int) (i % (size_t) n) == p) { on += acc[i]; ++con; } else { off += acc[i]; ++coff; }
            best = std::max (best, on / std::max (1, con) - off / std::max (1, coff));
        }
        return best;
    }

    // "Oto": 4/4 unless the song clearly says 3/4 or 6/8. Swing / shuffle in 4 stays 4/4.
    // Returns true when the tracked beat sounds split in three but was followed as a quarter (worth a second look).
    bool guessMeter (Analysis& A)
    {
        A.meterGuessed = true;
        lastGuess = GuessInfo();
        const auto& g = A.grid;
        if (g.size() < 16) return false;
        std::vector<double> acc;
        double mb = 0, m2 = 0, m3 = 0; int cnt = 0;
        for (size_t i = 0; i + 1 < g.size(); ++i)
        {
            const double t = g[i], d = g[i + 1] - g[i];
            if (t < A.musicStart - 0.05 || t > A.musicEnd - d) continue;
            acc.push_back (chordChange (t, d) * 1.0 + valueAt (lowOnset, t) * 0.5 + valueAt (onset, t) * 0.25);
            mb += valueNear (onset, t);
            m2 += valueNear (onset, t + d * 0.5);
            m3 += 0.5 * (valueNear (onset, t + d / 3.0) + valueNear (onset, t + d * 2.0 / 3.0));
            ++cnt;
        }
        if (cnt < 16) return false;
        mb /= cnt; m2 /= cnt; m3 /= cnt;
        lastGuess.ok = true; lastGuess.mb = mb; lastGuess.m2 = m2; lastGuess.m3 = m3;
        lastGuess.ternary = m3 / std::max (1e-6, m2);
        const double c2 = barContrast (acc, 2), c3 = barContrast (acc, 3), c4 = barContrast (acc, 4);
        lastGuess.c2 = c2; lastGuess.c3 = c3; lastGuess.c4 = c4;
        const bool ternary = m3 > 1.5 * m2 && m3 > 0.015 * mb;
        if (ternary)
        {
            if (A.pulseEighths != 3) return true;
            // the tracked beat is a dotted quarter: 6/8 when bars are two beats long; four beats = shuffle 4/4
            if (c2 > 1.2 * c4 && c2 > 0.02)
            {
                A.meter = Meter(); A.meter.num = 6; A.meter.den = 8;
            }
            else A.pulseEighths = 2;
            return false;
        }
        if (A.pulseEighths == 3) { A.pulseEighths = 2; return false; }
        if (c3 > 1.3 * c4 && c3 > 0.03)
        {
            A.meter = Meter(); A.meter.num = 3; A.meter.den = 4;
        }
        return false;
    }

    //--------------------------------------------------------------------------
    // Choose the bar phase: chord changes, low-end hits and loudness tend to land on the downbeat.
    void findDownbeat (Analysis& A)
    {
        const double barEighths = A.barEighths();
        const double T = A.beatPeriod;
        // where a bar may start: on a beat (x/4, x/2), on a dotted beat (6/8, 12/8), on any 8th (aksak) or 16th (x/16)
        const double candStep = A.meter.den <= 4 ? 2.0 : A.meter.compound() ? 3.0 : A.meter.den == 16 ? 0.5 : 1.0;
        double best = -1e9, bestP = 0;
        for (double p = 0; p < barEighths - 1e-9; p += candStep)
        {
            double s = 0; int cnt = 0;
            for (double e = p; ; e += barEighths)
            {
                const double t = A.eighthTime (e);
                if (t > A.musicEnd - 0.5 * A.barLength()) break;
                if (t < A.musicStart - 0.05) continue;
                s += chordChange (t, T) * 1.0 + valueAt (lowOnset, t) * 0.5 + valueAt (onset, t) * 0.25;
                ++cnt;
            }
            if (cnt) s /= cnt;
            if (s > best) { best = s; bestP = p; }
        }
        // bar 0 = the last bar line at or before the start of the music (a pickup bar if it starts mid-bar)
        double e0 = bestP;
        while (A.eighthTime (e0) > A.musicStart + 0.05) e0 -= barEighths;
        while (A.eighthTime (e0 + barEighths) <= A.musicStart + 0.05) e0 += barEighths;
        A.downbeatEighth = e0;
        A.firstDownbeat = A.eighthTime (e0);
        int nb = 0;
        while (A.barStart (nb) < A.musicEnd - 0.25 * A.barLength()) ++nb;
        A.numBars = std::max (1, nb);
    }

    float valueAt (const std::vector<float>& env, double t) const
    {
        const long i = (long) std::lround ((t - tOff) * fr);
        float m = 0;
        for (long k = i - 2; k <= i + 2; ++k) if (k >= 0 && k < (long) env.size()) m = std::max (m, env[(size_t) k]);
        return m;
    }

    std::vector<float> meanChroma (double t0, double t1) const
    {
        std::vector<float> c (12, 0.0f);
        const long a = std::max (0L, (long) ((t0 - tOff) * fr)), b = std::min ((long) rms.size(), (long) ((t1 - tOff) * fr));
        for (long f = a; f < b; ++f) for (int k = 0; k < 12; ++k) c[(size_t) k] += chroma[(size_t) f * 12 + (size_t) k];
        float s = 1e-9f; for (auto v : c) s += v * v;
        s = std::sqrt (s); for (auto& v : c) v /= s;
        return c;
    }

    float chordChange (double t, double T) const
    {
        auto a = meanChroma (t - T, t), b = meanChroma (t + 0.05 * T, t + T);
        return 1.0f - detail::cosineSim (a.data(), b.data(), 12);
    }

    //--------------------------------------------------------------------------
    static constexpr int kTimbre = 8;
    void computeBarFeatures (Analysis& A)
    {
        const int nb = A.numBars;
        barFeat.assign ((size_t) nb * (12 + kTimbre), 0.0f);
        A.barEnergy.assign ((size_t) nb, -90.0f);
        barDensity.assign ((size_t) nb, 0.0f);
        for (int b = 0; b < nb; ++b)
        {
            const double t0 = A.barStart (b), t1 = A.barStart (b + 1);
            auto c = meanChroma (t0, t1);
            float* F = &barFeat[(size_t) b * (12 + kTimbre)];
            for (int k = 0; k < 12; ++k) F[k] = c[(size_t) k];
            const long a = std::max (0L, (long) ((t0 - tOff) * fr)), e = std::min ((long) rms.size(), (long) ((t1 - tOff) * fr));
            double tim[kTimbre] = {}, en = 0, dens = 0; int cnt = 0;
            for (long f = a; f < e; ++f)
            {
                for (int k = 0; k < kBands; ++k) tim[k * kTimbre / kBands] += bands[(size_t) f * kBands + (size_t) k];
                en += (double) rms[(size_t) f] * rms[(size_t) f]; dens += onset[(size_t) f]; ++cnt;
            }
            if (cnt)
            {
                double norm = 0;
                for (auto& v : tim) { v /= cnt; norm += v * v; }
                norm = std::sqrt (norm) + 1e-9;
                for (int k = 0; k < kTimbre; ++k) F[12 + k] = (float) (tim[k] / norm);
                A.barEnergy[(size_t) b] = (float) (10.0 * std::log10 (en / cnt + 1e-12));
                barDensity[(size_t) b] = (float) (dens / cnt);
            }
        }
    }

    float barSim (int i, int j) const
    {
        const float* a = &barFeat[(size_t) i * (12 + kTimbre)];
        const float* b = &barFeat[(size_t) j * (12 + kTimbre)];
        return 0.65f * detail::cosineSim (a, b, 12) + 0.35f * detail::cosineSim (a + 12, b + 12, kTimbre);
    }

    //--------------------------------------------------------------------------
    void findSections (Analysis& A)
    {
        const int nb = A.numBars;
        A.sections.clear();
        if (nb <= 0) return;
        // which bars actually contain music (a pickup bar before the music is not a section)
        // --- novelty: chord-progression-aware. Compare 4-bar windows before/after each bar line.
        std::vector<float> nov ((size_t) nb + 1, 0.0f);
        const int W = 4;
        for (int b = 1; b < nb; ++b)
        {
            double cross = 0, cnt = 0;
            for (int i = std::max (0, b - W); i < b; ++i)
                for (int j = b; j < std::min (nb, b + W); ++j) { cross += barSim (i, j); cnt += 1; }
            const double within = 0.5 * (avgWithin (std::max (0, b - W), b) + avgWithin (b, std::min (nb, b + W)));
            double n = cnt > 0 ? within - cross / cnt : 0;
            // loudness jumps
            double e0 = 0, e1 = 0; int c0 = 0, c1 = 0;
            for (int i = std::max (0, b - 2); i < b; ++i) { e0 += A.barEnergy[(size_t) i]; ++c0; }
            for (int j = b; j < std::min (nb, b + 2); ++j) { e1 += A.barEnergy[(size_t) j]; ++c1; }
            const double de = std::abs (e1 / std::max (1, c1) - e0 / std::max (1, c0));
            nov[(size_t) b] = (float) (std::max (0.0, n) + 0.035 * std::min (12.0, de));
        }
        // --- dynamic programming segmentation: maximise novelty at cuts, prefer 4/8-bar phrases
        std::vector<double> best ((size_t) nb + 1, -1e18);
        std::vector<int> prev ((size_t) nb + 1, -1);
        best[0] = 0;
        float novMax = 1e-6f; for (auto v : nov) novMax = std::max (novMax, v);
        for (int e = 1; e <= nb; ++e)
            for (int s = std::max (0, e - 24); s <= e - 2; ++s)
            {
                if (best[(size_t) s] <= -1e17) continue;
                const int len = e - s;
                double sc = best[(size_t) s];
                sc += (e < nb ? nov[(size_t) e] / novMax : 0.0) * 1.0;
                sc -= 0.32;                                         // cost per section
                if (len % 8 == 0 || len % 4 == 0) sc += 0.12;       // phrase lengths
                else if (len % 2 == 0) sc += 0.03;
                if (len < 4 && s != 0 && e != nb) sc -= 0.25;       // very short sections only at the edges
                sc += 0.15 * avgWithin (s, e);                      // homogeneous inside
                if (sc > best[(size_t) e]) { best[(size_t) e] = sc; prev[(size_t) e] = s; }
            }
        std::vector<std::pair<int, int>> segs;
        for (int e = nb; e > 0; e = prev[(size_t) e]) { if (prev[(size_t) e] < 0) break; segs.push_back ({ prev[(size_t) e], e }); }
        std::reverse (segs.begin(), segs.end());
        if (segs.empty()) segs.push_back ({ 0, nb });

        // --- group similar sections (same chords + sound)
        std::vector<int> group (segs.size(), -1);
        int ng = 0;
        for (size_t i = 0; i < segs.size(); ++i)
        {
            if (group[i] >= 0) continue;
            group[i] = ng;
            for (size_t j = i + 1; j < segs.size(); ++j)
                if (group[j] < 0 && segSim (segs[i], segs[j]) > 0.86 && std::abs (segEnergy (A, segs[i]) - segEnergy (A, segs[j])) < 4.5)
                    group[j] = ng;
            ++ng;
        }
        // --- labels
        std::vector<float> en (segs.size());
        float eMax = -1e9f, eMin = 1e9f;
        for (size_t i = 0; i < segs.size(); ++i) { en[i] = segEnergy (A, segs[i]); eMax = std::max (eMax, en[i]); eMin = std::min (eMin, en[i]); }
        std::vector<int> gCount ((size_t) ng, 0);
        std::vector<double> gEnergy ((size_t) ng, 0.0);
        for (size_t i = 0; i < segs.size(); ++i) { gCount[(size_t) group[i]]++; gEnergy[(size_t) group[i]] += en[i]; }
        for (int g = 0; g < ng; ++g) gEnergy[(size_t) g] /= std::max (1, gCount[(size_t) g]);
        // chorus: the loudest group, preferring repeated groups
        int chorusG = -1; double bestC = -1e9;
        for (int g = 0; g < ng; ++g)
        {
            const double s = gEnergy[(size_t) g] + (gCount[(size_t) g] > 1 ? 3.0 : 0.0);
            if (s > bestC) { bestC = s; chorusG = g; }
        }
        // verse: the most repeated remaining group (ties: earlier)
        int verseG = -1; int bestV = 0;
        for (int g = 0; g < ng; ++g) if (g != chorusG && gCount[(size_t) g] > bestV) { bestV = gCount[(size_t) g]; verseG = g; }
        for (size_t i = 0; i < segs.size(); ++i)
        {
            Section S;
            S.startBar = segs[i].first; S.numBars = segs[i].second - segs[i].first; S.group = group[i]; S.energy = en[i];
            const bool first = i == 0, last = i + 1 == segs.size();
            const bool quiet = en[i] < (eMax - 6.0f);
            if (group[i] == chorusG) S.label = "Chorus";
            else if (group[i] == verseG && bestV > 1) S.label = "Verse";
            else if (first && (quiet || S.numBars <= 8)) S.label = "Intro";
            else if (last && (quiet || gCount[(size_t) group[i]] == 1)) S.label = "Outro";
            else if (i + 1 < segs.size() && group[i + 1] == chorusG && S.numBars <= 4) S.label = "PreChorus";
            else if (verseG < 0 && ! quiet && gCount[(size_t) group[i]] == 1 && i + 1 < segs.size() && group[i + 1] != chorusG) S.label = "Verse";
            else S.label = "Bridge";
            A.sections.push_back (S);
        }
        // intensity from loudness rank within the song
        for (auto& S : A.sections)
        {
            const float r = (eMax - eMin) > 1.0f ? (S.energy - eMin) / (eMax - eMin) : 0.6f;
            int lvl = r > 0.75f ? 3 : r > 0.4f ? 2 : 1;
            if (S.label == "Chorus") lvl = std::max (lvl, 3);
            if (S.label == "Intro" || S.label == "Outro") lvl = std::min (lvl, 1);
            if (S.label == "Verse") lvl = std::min (std::max (lvl, 1), 2);
            S.intensity = lvl;
        }
    }

    double avgWithin (int a, int b) const
    {
        double s = 0; int c = 0;
        for (int i = a; i < b; ++i) for (int j = i + 1; j < b; ++j) { s += barSim (i, j); ++c; }
        return c ? s / c : 1.0;
    }
    float segEnergy (const Analysis& A, std::pair<int, int> s) const
    {
        double e = 0; int c = 0;
        for (int b = s.first; b < s.second; ++b) { e += std::pow (10.0, A.barEnergy[(size_t) b] / 10.0); ++c; }
        return (float) (10.0 * std::log10 (e / std::max (1, c) + 1e-12));
    }
    // similarity of two sections: align bar by bar (chord progressions), take the best of a few offsets
    float segSim (std::pair<int, int> a, std::pair<int, int> b) const
    {
        const int la = a.second - a.first, lb = b.second - b.first;
        const int n = std::min (la, lb);
        if (n <= 0) return 0.0f;
        double best = 0;
        for (int off = 0; off <= std::max (0, std::min (4, std::abs (la - lb))); ++off)
        {
            double s = 0;
            for (int k = 0; k < n; ++k)
            {
                const int i = a.first + (la > lb ? k + off : k), j = b.first + (lb > la ? k + off : k);
                if (i < a.second && j < b.second) s += barSim (i, j);
            }
            best = std::max (best, s / n);
        }
        return (float) best;
    }

    //--------------------------------------------------------------------------
    void computeAccents (Analysis& A)
    {
        const int spb = A.stepsPerBar;
        A.lowAccent.assign ((size_t) A.numBars * (size_t) spb, 0.0f);
        A.fullAccent.assign ((size_t) A.numBars * (size_t) spb, 0.0f);
        for (int b = 0; b < A.numBars; ++b)
            for (int s = 0; s < spb; ++s)
            {
                const double t = A.stepTime (b, s);
                A.lowAccent[(size_t) b * (size_t) spb + (size_t) s] = std::min (1.0f, valueAt (lowOnset, t));
                A.fullAccent[(size_t) b * (size_t) spb + (size_t) s] = std::min (1.0f, valueAt (onset, t));
            }
    }

    // data
    std::vector<float> y;
    double fs = 22050, fr = 86;
    int hop = 256, lowBandCount = 8;
    std::vector<float> bands, chroma, rms, onset, lowOnset, barFeat, barDensity;
    double gridT0 = 0, tOff = 0;
    static constexpr double kOnsetLatencyFrac = 0.7;
public:
    struct GuessInfo { double ternary = 0, c2 = 0, c3 = 0, c4 = 0, mb = 0, m2 = 0, m3 = 0; bool ok = false, retracked = false; } lastGuess;   // for tests
};
} // namespace vdr
