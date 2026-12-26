#pragma once

// Velvet Syrup – DSP building blocks (plain C++17, no JUCE):
// filters, a stereo+mono history ring with band-limited (windowed-sinc) reads,
// a radix-2 FFT, a transient (onset) detector and its onset list.

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <vector>

namespace syrup
{

constexpr double kPi = 3.14159265358979323846;

inline double princarg (double p) { return p - 2.0 * kPi * std::floor ((p + kPi) / (2.0 * kPi)); }

// Small deterministic PRNG (renders are reproducible)
struct Rng
{
    uint32_t s = 0x9e3779b9u;
    void seed (uint32_t v) { s = v ? v : 0x9e3779b9u; }
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float uni() { return (float) (next() >> 8) * (1.0f / 16777216.0f); }   // 0..1
};

//==============================================================================
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

    void design (double sr, double f, bool lowPass, double q = 0.70710678)
    {
        f = std::clamp (f, 5.0, 0.45 * sr);
        const double w = 2.0 * kPi * f / sr, cs = std::cos (w), alpha = std::sin (w) / (2.0 * q), a0 = 1.0 + alpha;
        if (lowPass) { b0 = (1 - cs) * 0.5; b1 = 1 - cs;    b2 = b0; }
        else         { b0 = (1 + cs) * 0.5; b1 = -(1 + cs); b2 = b0; }
        a1 = -2 * cs; a2 = 1 - alpha;
        b0 /= a0; b1 /= a0; b2 /= a0; a1 /= a0; a2 /= a0;
    }
    float process (float x)
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return (float) y;
    }
    void clear() { z1 = z2 = 0; }
};

// 4th-order Linkwitz-Riley band split (two cascaded Butterworth sections)
struct LR4
{
    Biquad lp1, lp2, hp1, hp2;
    void design (double sr, double f)
    {
        lp1.design (sr, f, true); hp1.design (sr, f, false);
        // keep the filter memories, copy only the coefficients (click-free sweeps)
        auto copyCoeffs = [] (Biquad& dst, const Biquad& src) { dst.b0 = src.b0; dst.b1 = src.b1; dst.b2 = src.b2; dst.a1 = src.a1; dst.a2 = src.a2; };
        copyCoeffs (lp2, lp1); copyCoeffs (hp2, hp1);
    }
    void process (float x, float& low, float& high) { low = lp2.process (lp1.process (x)); high = hp2.process (hp1.process (x)); }
    void clear() { lp1.clear(); lp2.clear(); hp1.clear(); hp2.clear(); }
};

// One-pole DC blocker
struct DcBlock
{
    float r = 0.999f, x1 = 0.0f, y1 = 0.0f;
    void prepare (double sr, double hz) { r = (float) std::exp (-2.0 * kPi * hz / sr); }
    float process (float x) { const float y = x - x1 + r * y1; x1 = x; y1 = y; return y; }
    void clear() { x1 = y1 = 0.0f; }
};

//==============================================================================
// Windowed-sinc fractional reader: 64 taps (Kaiser beta 8), 512 phases, linear
// interpolation between phases. Image/alias rejection about -80 dB.
class SincTable
{
public:
    static constexpr int kHalf = 32, kTaps = 2 * kHalf, kPhases = 512;

    void design (double cutoff)   // cutoff as a fraction of the sample rate (0.45 = 0.9 Nyquist)
    {
        table.assign ((size_t) (kPhases + 1) * kTaps, 0.0f);
        const double beta = 8.0, i0b = besselI0 (beta);
        for (int ph = 0; ph <= kPhases; ++ph)
        {
            const double frac = (double) ph / kPhases;
            double sum = 0.0;
            float* row = &table[(size_t) ph * kTaps];
            for (int j = 0; j < kTaps; ++j)
            {
                const double x = (double) (j - kHalf + 1) - frac;     // tap offset k = j - kHalf + 1
                const double t = x / (double) kHalf;
                const double win = std::abs (t) >= 1.0 ? 0.0 : besselI0 (beta * std::sqrt (1.0 - t * t)) / i0b;
                const double a = 2.0 * cutoff * x;
                const double s = std::abs (a) < 1e-9 ? 1.0 : std::sin (kPi * a) / (kPi * a);
                row[j] = (float) (2.0 * cutoff * s * win);
                sum += row[j];
            }
            for (int j = 0; j < kTaps; ++j) row[j] = (float) (row[j] / sum);   // unity DC gain
        }
    }

    // coefficients for a fractional offset 0..1 (into 'out', kTaps floats)
    void coeffs (double frac, float* out) const
    {
        const double ph = frac * kPhases;
        int i = (int) ph;
        if (i >= kPhases) i = kPhases - 1;
        const float f = (float) (ph - i);
        const float* a = &table[(size_t) i * kTaps];
        const float* b = a + kTaps;
        for (int j = 0; j < kTaps; ++j) out[j] = a[j] + f * (b[j] - a[j]);
    }

private:
    static double besselI0 (double x)
    {
        double sum = 1.0, term = 1.0;
        for (int k = 1; k < 40; ++k) { term *= (x / (2.0 * k)) * (x / (2.0 * k)); sum += term; if (term < 1e-12 * sum) break; }
        return sum;
    }
    std::vector<float> table;
};

//==============================================================================
// Stereo history (plus a mono sum used for correlation and onset analysis),
// indexed by an absolute sample counter.
class History
{
public:
    void setSize (int64_t minSamples)
    {
        int64_t n = 1;
        while (n < minSamples) n <<= 1;
        L.assign ((size_t) n, 0.0f);
        R.assign ((size_t) n, 0.0f);
        M.assign ((size_t) n, 0.0f);
        mask = n - 1;
    }
    void clear() { std::fill (L.begin(), L.end(), 0.0f); std::fill (R.begin(), R.end(), 0.0f); std::fill (M.begin(), M.end(), 0.0f); }
    int64_t capacity() const { return mask + 1; }

    void write (int64_t idx, float l, float r) { const size_t k = (size_t) (idx & mask); L[k] = l; R[k] = r; M[k] = l + r; }
    float l (int64_t idx) const { return L[(size_t) (idx & mask)]; }
    float r (int64_t idx) const { return R[(size_t) (idx & mask)]; }
    float m (int64_t idx) const { return M[(size_t) (idx & mask)]; }

    // band-limited fractional read; exact when pos is an integer
    void readSinc (double pos, const SincTable& tab, float& outL, float& outR) const
    {
        const double fl = std::floor (pos);
        const int64_t i0 = (int64_t) fl;
        const double frac = pos - fl;
        if (frac < 1e-9) { outL = l (i0); outR = r (i0); return; }
        float c[SincTable::kTaps];
        tab.coeffs (frac, c);
        const int64_t first = i0 - SincTable::kHalf + 1;
        float al = 0.0f, ar = 0.0f;
        const int64_t k0 = first & mask;
        if (k0 + SincTable::kTaps <= mask + 1)
        {
            const float* pl = &L[(size_t) k0];
            const float* pr = &R[(size_t) k0];
            for (int j = 0; j < SincTable::kTaps; ++j) { al += c[j] * pl[j]; ar += c[j] * pr[j]; }
        }
        else
        {
            for (int j = 0; j < SincTable::kTaps; ++j) { al += c[j] * l (first + j); ar += c[j] * r (first + j); }
        }
        outL = al; outR = ar;
    }

private:
    std::vector<float> L, R, M;
    int64_t mask = 0;
};

//==============================================================================
// In-place iterative radix-2 complex FFT
class FFT
{
public:
    using C = std::complex<float>;
    void prepare (int n)
    {
        N = n;
        log2n = 0; while ((1 << log2n) < n) ++log2n;
        tw.resize ((size_t) n / 2);
        for (int i = 0; i < n / 2; ++i) tw[(size_t) i] = C ((float) std::cos (-2.0 * kPi * i / n), (float) std::sin (-2.0 * kPi * i / n));
        rev.resize ((size_t) n);
        for (int i = 0; i < n; ++i)
        {
            int r = 0;
            for (int b = 0; b < log2n; ++b) if (i & (1 << b)) r |= 1 << (log2n - 1 - b);
            rev[(size_t) i] = r;
        }
    }
    int size() const { return N; }

    void transform (C* a, bool inverse) const
    {
        for (int i = 0; i < N; ++i) { const int r = rev[(size_t) i]; if (r > i) std::swap (a[i], a[r]); }
        for (int len = 2; len <= N; len <<= 1)
        {
            const int half = len >> 1, step = N / len;
            for (int i = 0; i < N; i += len)
                for (int j = 0; j < half; ++j)
                {
                    C w = tw[(size_t) (j * step)];
                    if (inverse) w = std::conj (w);
                    const C u = a[i + j], v = a[i + j + half] * w;
                    a[i + j] = u + v;
                    a[i + j + half] = u - v;
                }
        }
    }

private:
    int N = 0, log2n = 0;
    std::vector<C> tw;
    std::vector<int> rev;
};

//==============================================================================
// Positions of detected onsets (increasing), a ring of the most recent ones
class OnsetList
{
public:
    static constexpr int kSize = 4096;
    void clear() { count = 0; }
    void add (int64_t pos) { ring[(size_t) (count & (kSize - 1))] = pos; ++count; }

    // first onset with position > after, or -1 if none is known yet
    int64_t nextAfter (int64_t after) const
    {
        int64_t lo = std::max<int64_t> (0, count - kSize), hi = count;   // search [lo, hi)
        while (lo < hi)
        {
            const int64_t mid = (lo + hi) / 2;
            if (ring[(size_t) (mid & (kSize - 1))] > after) hi = mid; else lo = mid + 1;
        }
        return lo < count ? ring[(size_t) (lo & (kSize - 1))] : -1;
    }

private:
    std::array<int64_t, kSize> ring {};
    int64_t count = 0;
};

// Transient detector on the high-passed mono signal: fast vs slow energy
// envelope ratio with hysteresis, a level gate and a minimum gap.
class OnsetDetector
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        aFast = (float) (1.0 - std::exp (-1.0 / (0.0010 * sr)));
        aSlow = (float) (1.0 - std::exp (-1.0 / (0.0500 * sr)));
        aPeak = (float) std::exp (-1.0 / (1.0 * sr));
        minGap = (int64_t) (0.035 * sr);
        backoff = 0;   // the splice pre-roll already plays the few ms before the detected onset
        reset();
    }
    void reset() { xPrev = fast = slow = peak = 0.0f; armed = true; lastOnset = INT64_MIN / 2; }
    void setSensitivity (float sens01)   // 0..1
    {
        const float thrDb = 30.0f - 24.0f * std::clamp (sens01, 0.0f, 1.0f);
        thr = std::pow (10.0f, thrDb / 10.0f);
        rearm = std::pow (10.0f, (thrDb - 6.0f) / 10.0f);
    }

    // returns the onset position or -1
    int64_t process (int64_t idx, float mono)
    {
        const float d = mono - xPrev;
        xPrev = mono;
        const float e = d * d;
        const float slowRef = slow;   // compare against the slow envelope before this sample
        fast += aFast * (e - fast);
        slow += aSlow * (e - slow);
        peak = std::max (fast, peak * aPeak);
        const float ratio = fast / (slowRef + 1e-9f);
        int64_t out = -1;
        if (armed && ratio > thr && fast > 1e-7f && fast > 0.003f * peak && idx - lastOnset >= minGap)
        {
            out = idx - backoff;
            lastOnset = idx;
            armed = false;
        }
        else if (! armed && ratio < rearm)
            armed = true;
        return out;
    }

private:
    double sr = 44100.0;
    float aFast = 0.02f, aSlow = 0.001f, aPeak = 0.9999f, thr = 30.0f, rearm = 10.0f;
    float xPrev = 0, fast = 0, slow = 0, peak = 0;
    bool armed = true;
    int64_t lastOnset = 0, minGap = 1500, backoff = 44;
};

} // namespace syrup
