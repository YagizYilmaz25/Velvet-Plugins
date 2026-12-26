#pragma once

// Velvet Zenith (formerly Velvet Limit) DSP (plain C++17, no JUCE dependency).
//
//   input gain -> [optional soft clipper, 4x oversampled] -> true-peak look-ahead limiter -> output
//
// Limiter: the required gain per sample comes from a 4x oversampled true-peak detector. It runs
// through a release follower (optionally program dependent), a sliding minimum over the look-ahead
// window and a moving average of the same length. Because every value inside that average is no
// larger than the gain the peak needs, the averaged gain is never above it when the audio is delayed
// to match: peaks cannot pass the ceiling, and the gain still moves smoothly (no clicks).
//
// Loudness: ITU-R BS.1770-4 / EBU R128 (K-weighting, 400 ms momentary, 3 s short-term, gated
// integrated loudness, loudness range per EBU Tech 3342) and 4x oversampled true peak.

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

#ifndef VLIM_DET_TAPS
 #define VLIM_DET_TAPS 64
#endif
#ifndef VLIM_LONG_BETA
 #define VLIM_LONG_BETA 9.0
#endif

namespace vlim
{
constexpr double kPi = 3.14159265358979323846;

inline float dbToGain (float db) { return std::pow (10.0f, db / 20.0f); }
inline float gainToDb (float g, float floorDb = -120.0f) { return g > 0.0f ? std::max (floorDb, 20.0f * std::log10 (g)) : floorDb; }
inline double lufsOf (double meanSquare) { return -0.691 + 10.0 * std::log10 (std::max (meanSquare, 1e-20)); }
inline double energyOf (double lufs) { return std::pow (10.0, (lufs + 0.691) / 10.0); }

//==============================================================================
// Interpolation filter for F-times oversampling: Kaiser windowed sinc, P taps per phase, cut-off at
// CutPermille/1000 of the original sample rate. With the cut-off at Nyquist (500) the centre tap sits
// on a sinc zero grid, so phase 0 gives back the input sample exactly (delayed by P/2 samples).
template <int F, int P = 24, int CutPermille = 500>
struct FirOver
{
    static constexpr int kTaps = F * P + 1, kCentre = F * P / 2, kDelay = P / 2, kHist = P + 8;

    float phase[F][kHist] {};   // phase p, tap j  ->  h[p + F j]
    int   phaseLen[F] {};
    float dec[kTaps] {};        // decimation filter (unity DC gain)

    FirOver()
    {
        const double beta = CutPermille != 500 ? 6.0 : (P >= 64 ? VLIM_LONG_BETA : 8.0);
        const double cut = (double) CutPermille / 500.0;   // relative to Nyquist
        auto bessel0 = [] (double x)
        {
            double sum = 1.0, term = 1.0;
            for (int k = 1; k < 40; ++k) { term *= (x / (2.0 * k)) * (x / (2.0 * k)); sum += term; }
            return sum;
        };
        const double i0b = bessel0 (beta);
        double h[kTaps];
        for (int k = 0; k < kTaps; ++k)
        {
            const double t = (double) (k - kCentre) / (double) F;     // in input samples
            const double sinc = std::abs (t) < 1e-12 ? 1.0 : std::sin (kPi * cut * t) / (kPi * cut * t);
            const double r = (double) (k - kCentre) / (double) kCentre;
            h[k] = sinc * bessel0 (beta * std::sqrt (std::max (0.0, 1.0 - r * r))) / i0b;
        }
        for (int p = 0; p < F; ++p)
        {
            phaseLen[p] = 0;
            double sum = 0.0;
            for (int k = p; k < kTaps; k += F) sum += h[k];
            for (int k = p; k < kTaps; k += F) phase[p][phaseLen[p]++] = (float) (h[k] / sum);   // each phase: unity DC gain
        }
        double total = 0.0;
        for (int k = 0; k < kTaps; ++k) total += h[k];
        for (int k = 0; k < kTaps; ++k) dec[k] = (float) (h[k] / total);
    }

    static const FirOver& get() { static const FirOver f; return f; }
};

using Fir4x = FirOver<4>;

// Stores the newest input samples of one channel and produces the F interpolated points
// of the interval [x(n-D), x(n-D+1)), D = Fir::kDelay.
template <int F, int P = 24, int CutPermille = 500>
struct Upsampler
{
    using Fir = FirOver<F, P, CutPermille>;
    float buf[2 * Fir::kHist] {};
    int pos = 0;

    void reset() { std::fill (std::begin (buf), std::end (buf), 0.0f); pos = 0; }

    // out[p] = signal at time (n - 12 + p/F)
    inline void push (float x, float* out)
    {
        pos = (pos == 0 ? Fir::kHist : pos) - 1;
        buf[pos] = x;
        buf[pos + Fir::kHist] = x;
        const float* hist = buf + pos;               // hist[j] = x(n - j)
        const auto& f = Fir::get();
        out[0] = CutPermille == 500 ? hist[Fir::kDelay] : dot (f.phase[0], f.phaseLen[0], hist);
        for (int p = 1; p < F; ++p)
        {
            float s = 0.0f;
            const float* c = f.phase[p];
            for (int j = 0; j < f.phaseLen[p]; ++j) s += c[j] * hist[j];
            out[p] = s;
        }
    }

    static inline float dot (const float* c, int n, const float* x)
    {
        float s = 0.0f;
        for (int j = 0; j < n; ++j) s += c[j] * x[j];
        return s;
    }

    // max |signal| over the interval [x(n-D), x(n-D+1))
    inline float pushPeak (float x)
    {
        float o[F];
        push (x, o);
        float m = 0.0f;
        for (int p = 0; p < F; ++p) m = std::max (m, std::abs (o[p]));
        return m;
    }

    // the plain sample x(n-D), keeping the same alignment
    inline float pushSample (float x)
    {
        pos = (pos == 0 ? Fir::kHist : pos) - 1;
        buf[pos] = x;
        buf[pos + Fir::kHist] = x;
        return std::abs (buf[pos + Fir::kDelay]);
    }
};

using Upsampler4x = Upsampler<4>;
// True peak, limiter and meter: long interpolators (64 taps per phase, Kaiser) that stay flat to about
// 0.45 fs (20 kHz at 44.1 kHz). Short BS.1770-style filters roll off the top octave and can read a
// few tenths of a dB low on hi-hats and bright synths; these read like long reference filters.
// The limiter looks at 8 points per sample, the meter at 4 (the BS.1770 rate).
using TruePeakDetector = Upsampler<8, VLIM_DET_TAPS>;
using MeterTruePeak = Upsampler<4, VLIM_DET_TAPS>;

// Short 4x true-peak estimate (12 taps per phase, Hann window), like many quick meters, Velvet Lens
// among them. Such short filters let a little of the images through and can read a few tenths of a
// dB higher than the long filters on bright material. The limiter takes the larger of both readings,
// so the ceiling holds on those meters too. Point p of the interval after x(n-6) is x(n-6+p/4).
struct ShortTruePeak
{
    static constexpr int kDelay = 6, kTaps = 12;
    float coef[4][kTaps] {};
    float buf[2 * 16] {};
    int pos = 0;

    ShortTruePeak()
    {
        for (int p = 0; p < 4; ++p)
            for (int j = 0; j < kTaps; ++j)
            {
                const double m = 6.0 - j;                 // sample x(n-j) sits at offset m from x(n-6)
                const double t = m - p / 4.0;
                const double sinc = std::abs (t) < 1e-9 ? 1.0 : std::sin (kPi * t) / (kPi * t);
                const double w = 0.5 + 0.5 * std::cos (kPi * t / 6.5);
                coef[p][j] = (float) (sinc * w);
            }
    }
    void reset() { std::fill (std::begin (buf), std::end (buf), 0.0f); pos = 0; }

    inline float pushPeak (float x)
    {
        pos = (pos == 0 ? 16 : pos) - 1;
        buf[pos] = x; buf[pos + 16] = x;
        const float* h = buf + pos;
        float m = std::abs (h[kDelay]);
        for (int p = 1; p < 4; ++p)
        {
            float s = 0.0f;
            for (int j = 0; j < kTaps; ++j) s += coef[p][j] * h[j];
            m = std::max (m, std::abs (s));
        }
        return m;
    }
};

// Takes F samples at the high rate, returns one at the base rate (delay Fir::kDelay base samples).
template <int F, int P, int CutPermille>
struct Downsampler
{
    using Fir = FirOver<F, P, CutPermille>;
    static constexpr int kBuf = 512;
    static_assert (Fir::kTaps <= kBuf, "buffer too small");
    float buf[2 * kBuf] {};
    int pos = 0;

    void reset() { std::fill (std::begin (buf), std::end (buf), 0.0f); pos = 0; }

    inline float push (const float* in)
    {
        for (int k = 0; k < F; ++k)
        {
            pos = (pos == 0 ? kBuf : pos) - 1;
            buf[pos] = in[k];
            buf[pos + kBuf] = in[k];
        }
        const float* hist = buf + pos;   // hist[0] = newest
        const auto& f = Fir::get();
        float s = 0.0f;
        for (int k = 0; k < Fir::kTaps; ++k) s += f.dec[k] * hist[k];
        return s;
    }
};

//==============================================================================
struct DelayLine
{
    std::vector<float> buf;
    int pos = 0, delay = 0;

    void prepare (int maxDelay) { buf.assign ((size_t) std::max (1, maxDelay + 1), 0.0f); pos = 0; delay = std::min (delay, maxDelay); }
    void reset() { std::fill (buf.begin(), buf.end(), 0.0f); pos = 0; }
    void setDelay (int d) { delay = std::max (0, std::min (d, (int) buf.size() - 1)); }

    inline float process (float x)
    {
        buf[(size_t) pos] = x;
        int r = pos - delay;
        if (r < 0) r += (int) buf.size();
        const float y = buf[(size_t) r];
        if (++pos >= (int) buf.size()) pos = 0;
        return y;
    }
};

//==============================================================================
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    inline double process (double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    void reset() { z1 = z2 = 0; }
};

// BS.1770 K-weighting for any sample rate (stage 1 shelf, stage 2 high-pass)
inline void kWeighting (double fs, Biquad& shelf, Biquad& hp)
{
    {
        const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
        const double K = std::tan (kPi * f0 / fs), Vh = std::pow (10.0, G / 20.0), Vb = std::pow (Vh, 0.4996667741545416);
        const double a0 = 1.0 + K / Q + K * K;
        shelf.b0 = (Vh + Vb * K / Q + K * K) / a0; shelf.b1 = 2.0 * (K * K - Vh) / a0; shelf.b2 = (Vh - Vb * K / Q + K * K) / a0;
        shelf.a1 = 2.0 * (K * K - 1.0) / a0; shelf.a2 = (1.0 - K / Q + K * K) / a0;
    }
    {
        const double f0 = 38.13547087602444, Q = 0.5003270373238773;
        const double K = std::tan (kPi * f0 / fs), a0 = 1.0 + K / Q + K * K;
        hp.b0 = 1.0; hp.b1 = -2.0; hp.b2 = 1.0;
        hp.a1 = 2.0 * (K * K - 1.0) / a0; hp.a2 = (1.0 - K / Q + K * K) / a0;
    }
}

//==============================================================================
// Loudness histogram: 0.02 LU bins from -70 to +10 LUFS, keeping the exact energy sum of each bin,
// so gating needs no list of blocks (fixed memory, any song length).
struct LoudnessHistogram
{
    static constexpr double kLow = -70.0, kStep = 0.02;
    static constexpr int kBins = 4000;
    std::array<double, kBins> energy {};
    std::array<uint32_t, kBins> count {};
    uint64_t total = 0;

    void reset() { energy.fill (0.0); count.fill (0); total = 0; }

    static int binOf (double lufs) { return std::clamp ((int) std::floor ((lufs - kLow) / kStep), 0, kBins - 1); }
    static double centreOf (int b) { return kLow + ((double) b + 0.5) * kStep; }

    void add (double meanSquare)
    {
        const double l = lufsOf (meanSquare);
        if (l <= kLow) return;                 // absolute gate (-70 LUFS)
        const int b = binOf (l);
        energy[(size_t) b] += meanSquare;
        ++count[(size_t) b];
        ++total;
    }

    // gated mean loudness (relative gate in LU below the ungated mean); -inf if nothing yet
    double gatedLoudness (double relGate) const
    {
        if (total == 0) return -100.0;
        double e = 0.0; uint64_t n = 0;
        for (int b = 0; b < kBins; ++b) { e += energy[(size_t) b]; n += count[(size_t) b]; }
        const double thr = lufsOf (e / (double) n) - relGate;
        const int first = std::clamp ((int) std::ceil ((thr - kLow) / kStep), 0, kBins);
        double e2 = 0.0; uint64_t n2 = 0;
        for (int b = first; b < kBins; ++b) { e2 += energy[(size_t) b]; n2 += count[(size_t) b]; }
        return n2 ? lufsOf (e2 / (double) n2) : -100.0;
    }

    // EBU Tech 3342 loudness range: 10th to 95th percentile of short-term values above the relative gate
    double range() const
    {
        if (total == 0) return 0.0;
        double e = 0.0; uint64_t n = 0;
        for (int b = 0; b < kBins; ++b) { e += energy[(size_t) b]; n += count[(size_t) b]; }
        const double thr = lufsOf (e / (double) n) - 20.0;
        const int first = std::clamp ((int) std::ceil ((thr - kLow) / kStep), 0, kBins);
        uint64_t n2 = 0;
        for (int b = first; b < kBins; ++b) n2 += count[(size_t) b];
        if (n2 < 2) return 0.0;
        const uint64_t lowIdx = (uint64_t) std::floor (0.10 * (double) (n2 - 1));
        const uint64_t highIdx = (uint64_t) std::floor (0.95 * (double) (n2 - 1));
        double lo = 0.0, hi = 0.0; uint64_t c = 0; bool gotLo = false;
        for (int b = first; b < kBins; ++b)
        {
            c += count[(size_t) b];
            if (! gotLo && c > lowIdx) { lo = centreOf (b); gotLo = true; }
            if (c > highIdx) { hi = centreOf (b); break; }
        }
        return std::max (0.0, hi - lo);
    }
};

struct LoudnessReadings
{
    float momentary = -100.0f, shortTerm = -100.0f, integrated = -100.0f, range = 0.0f;
    float truePeakDb = -120.0f, samplePeakDb = -120.0f, maxMomentary = -100.0f, maxShortTerm = -100.0f;
    float shortTruePeakDb = -120.0f;    // true peak of the last 3 s (for PSR)
    float maxPsr = 0.0f, minPsr = 99.0f;  // peak-to-short-term ratio over the song (PSR at the loudest moments)
    double seconds = 0.0;
};

class LoudnessMeter
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        kWeighting (sr, shelf[0], hp[0]);
        kWeighting (sr, shelf[1], hp[1]);
        subLen = std::max (1, (int) std::lround (sr * 0.1));
        reset();
    }

    void reset()
    {
        for (int c = 0; c < 2; ++c) { shelf[c].reset(); hp[c].reset(); tp[c].reset(); }
        sub.fill (0.0);
        subTpHist.fill (0.0f);
        subTp = 0.0f;
        subCount = 0; subPos = 0; nSub = 0; acc = 0.0;
        integratedHist.reset(); rangeHist.reset();
        r = LoudnessReadings();
        tpMax = 0.0f; spMax = 0.0f;
        samples = 0;
    }

    // L/R may be the same pointer for mono
    void process (const float* L, const float* R, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            const double l = hp[0].process (shelf[0].process (L[i]));
            const double rr = hp[1].process (shelf[1].process (R[i]));
            acc += l * l + rr * rr;
            spMax = std::max (spMax, std::max (std::abs (L[i]), std::abs (R[i])));
            const float tpNow = std::max (tp[0].pushPeak (L[i]), tp[1].pushPeak (R[i]));
            tpMax = std::max (tpMax, tpNow);
            subTp = std::max (subTp, std::max (tpNow, std::max (std::abs (L[i]), std::abs (R[i]))));

            if (++subCount >= subLen)
                finishSubBlock();
        }
        samples += (uint64_t) n;
        r.truePeakDb   = gainToDb (std::max (tpMax, spMax));
        r.samplePeakDb = gainToDb (spMax);
        r.seconds      = (double) samples / sr;
    }

    const LoudnessReadings& readings() const { return r; }

private:
    void finishSubBlock()
    {
        sub[(size_t) subPos] = acc / (double) subCount;
        subTpHist[(size_t) subPos] = subTp;
        subTp = 0.0f;
        subPos = (subPos + 1) % (int) sub.size();
        acc = 0.0; subCount = 0;
        ++nSub;

        auto meanOfLast = [this] (int k)
        {
            double s = 0.0;
            for (int j = 1; j <= k; ++j) s += sub[(size_t) ((subPos - j + (int) sub.size()) % (int) sub.size())];
            return s / (double) k;
        };

        if (nSub >= 4)
        {
            const double m = meanOfLast (4);
            r.momentary = (float) std::max (-100.0, lufsOf (m));
            r.maxMomentary = std::max (r.maxMomentary, r.momentary);
            integratedHist.add (m);
            r.integrated = (float) integratedHist.gatedLoudness (10.0);
        }
        if (nSub >= 30)
        {
            const double s = meanOfLast (30);
            r.shortTerm = (float) std::max (-100.0, lufsOf (s));
            r.maxShortTerm = std::max (r.maxShortTerm, r.shortTerm);
            float stp = 0.0f;
            for (float v : subTpHist) stp = std::max (stp, v);
            r.shortTruePeakDb = gainToDb (stp);
            if (r.shortTerm > -40.0f)
            {
                const float psr = r.shortTruePeakDb - r.shortTerm;
                // PSR at the loudest moments: taken while the short-term level is within 3 LU of its maximum
                if (r.shortTerm >= r.maxShortTerm - 3.0f) r.minPsr = std::min (r.minPsr, psr);
                r.maxPsr = std::max (r.maxPsr, psr);
            }
            rangeHist.add (s);
            r.range = (float) rangeHist.range();
        }
    }

    double sr = 44100.0;
    Biquad shelf[2], hp[2];
    MeterTruePeak tp[2];
    std::array<double, 30> sub {};
    std::array<float, 30> subTpHist {};
    float subTp = 0.0f;
    int subLen = 4410, subCount = 0, subPos = 0;
    uint64_t nSub = 0, samples = 0;
    double acc = 0.0;
    float tpMax = 0.0f, spMax = 0.0f;
    LoudnessHistogram integratedHist, rangeHist;
    LoudnessReadings r;
};

//==============================================================================
// Platform loudness targets (integrated LUFS) and the true-peak ceiling each suggests.
struct Target { const char* name; float lufs; float ceilingDb; };

inline const std::vector<Target>& targets()
{
    // Spotify: -14 LUFS normal (-11 loud), true peak at or below -1 dBTP, below -2 dBTP when the
    // master is louder than -14 LUFS (Spotify for Artists). Apple Music -16, YouTube / Amazon / Tidal -14,
    // Deezer -15 (iZotope's platform table). Club / loud masters have no platform target.
    static const std::vector<Target> t = {
        { "Off",           0.0f,   -1.0f },
        { "Spotify",      -14.0f,  -1.0f },
        { "Spotify Loud", -11.0f,  -2.0f },
        { "Apple Music",  -16.0f,  -1.0f },
        { "YouTube",      -14.0f,  -1.0f },
        { "Amazon Music", -14.0f,  -1.0f },
        { "Tidal",        -14.0f,  -1.0f },
        { "Deezer",       -15.0f,  -1.0f },
        { "Club / Loud",   -9.0f,  -1.0f },
        { "Podcast",      -16.0f,  -1.0f },
    };
    return t;
}

//==============================================================================
struct Settings
{
    float gainDb      = 0.0f;
    float ceilingDb   = -1.0f;
    float releaseMs   = 120.0f;
    bool  autoRelease = true;
    int   style       = 1;      // 0 Transparent (5 ms), 1 Balanced (3 ms), 2 Punchy (1.5 ms), 3 Aggressive (0.7 ms)
    float link        = 1.0f;   // 0..1 stereo link
    float clip        = 0.0f;   // 0..1 soft clipper amount
    bool  truePeak    = true;
    bool  levelMatch  = false;
    bool  delta       = false;

    // 2.0
    float releaseLink = 1.0f;   // 0..1: link of the slow (release) stage; 'link' above is the transient link
    bool  dcFilter    = false;  // 5 Hz high-pass before everything
    int   ditherBits  = 0;      // 0 off, 24, 20, 18 or 16
    int   noiseShape  = 0;      // 0 none, 1 basic (1st order), 2 optimized (3rd order, ear weighted)
};

// 0 Transparent, 1 Balanced, 2 Punchy, 3 Aggressive (1.x), 4 Modern, 5 Safe (2.0)
constexpr int kNumStyles = 6;
inline float lookaheadMsFor (int style)
{
    static const float ms[kNumStyles] = { 5.0f, 3.0f, 1.5f, 0.7f, 2.5f, 5.0f };
    return ms[std::clamp (style, 0, kNumStyles - 1)];
}

// Modern: always two release stages, quick on transients and slow on dense passages (loud without pumping).
// Safe: long look-ahead, slower release, both stages: the least distortion, for acoustic and classical music.
inline bool styleForcesDualRelease (int style) { return style >= 4; }
inline float styleFastScale (int style) { return style == 4 ? 0.25f : (style == 5 ? 0.6f : 0.4f); }
inline float styleSlowScale (int style) { return style == 4 ? 3.0f : (style == 5 ? 6.0f : 4.0f); }

//==============================================================================
class Limiter
{
public:
    static constexpr float kMaxLookaheadMs = 5.0f;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        nMax = std::max (2, (int) std::ceil (kMaxLookaheadMs * 0.001 * sr));
        for (int c = 0; c < 2; ++c)
        {
            audioDelay[c].prepare (nMax + kDetDelay + 2);
            audioDelay[c].setDelay (nMax + kDetDelay - 1);
            gainDelay[c].prepare (nMax + 2);
            shortAlign[c].prepare (kDetDelay);
            shortAlign[c].setDelay (kDetDelay - ShortTruePeak::kDelay);
            ch[c].rHist.assign ((size_t) nMax, 1.0f);
            ch[c].box1.prepare (nMax);
            ch[c].box2.prepare (nMax);
            ch[c].dqIdx.assign ((size_t) nMax + 2, 0);
            ch[c].dqVal.assign ((size_t) nMax + 2, 1.0f);
        }
        n = -1;
        reset();
    }

    static constexpr int kDetDelay = TruePeakDetector::Fir::kDelay;
    int latency() const { return nMax + kDetDelay - 1; }

    void reset()
    {
        for (int c = 0; c < 2; ++c)
        {
            audioDelay[c].reset();
            gainDelay[c].reset();
            std::fill (gainDelay[c].buf.begin(), gainDelay[c].buf.end(), 1.0f);
            tp[c].reset();
            shortTp[c].reset();
            shortAlign[c].reset();
            auto& s = ch[c];
            std::fill (s.rHist.begin(), s.rHist.end(), 1.0f);
            s.box1.fill (1.0f);
            s.box2.fill (1.0f);
            s.fast = s.slow = 1.0f;
            s.prevPeak = 0.0f;
            s.dqHead = s.dqTail = 0;
            s.histPos = 0;
        }
        t = 0;
        grMin = 1.0f;
    }

    void setParams (float ceilingDb, float releaseMs, bool autoRel, int style, float linkAmount, bool tpOn, float releaseLink = -1.0f)
    {
        relLink = releaseLink < 0.0f ? std::clamp (linkAmount, 0.0f, 1.0f) : std::clamp (releaseLink, 0.0f, 1.0f);
        autoRel = autoRel || styleForcesDualRelease (style);
        ceiling = dbToGain (ceilingDb) * (tpOn ? dbToGain (-0.05f) : 1.0f);
        // A lower ceiling applies to peaks detected from now on; the audio already on its way was
        // limited to the old one, so the safety clamp follows only once that audio is out
        // (clamping it would cut the waveform and create new inter-sample peaks).
        const float newHard = dbToGain (ceilingDb);
        if (n >= 0 && newHard < hardCeiling * 0.99999f) { pendingHard = newHard; hardDropIn = latency() + nMax + 1; }
        else { hardCeiling = newHard; pendingHard = newHard; hardDropIn = 0; }
        truePeak = tpOn;
        link = std::clamp (linkAmount, 0.0f, 1.0f);
        autoRelease = autoRel;
        const float rel = std::max (1.0f, releaseMs) * 0.001f;
        auto coef = [this] (float sec) { return 1.0f - (float) std::exp (-1.0 / (std::max (1e-4f, sec) * sr)); };
        if (autoRel)
        {
            cFastRel = coef (rel * styleFastScale (style));
            cSlowAtt = coef (rel * 1.2f);
            cSlowRel = coef (rel * styleSlowScale (style));
        }
        else
        {
            cFastRel = coef (rel);
            cSlowAtt = cSlowRel = 1.0f;
        }

        const int newN = std::clamp ((int) std::lround (lookaheadMsFor (style) * 0.001 * sr), 1, nMax);
        if (newN != N || n < 0)
        {
            const bool first = n < 0;
            N = newN;
            n = 0;
            for (int c = 0; c < 2; ++c)
            {
                gainDelay[c].setDelay (nMax - N);
                // two cascaded averages spanning N samples in total (a triangle-like ramp)
                ch[c].box1.setLength ((N + 1) / 2);
                ch[c].box2.setLength (N - (N + 1) / 2 + 1);
                if (! first) conservativeRestart (c);
            }
        }
    }

    // In-place stereo processing. Returns nothing; grMin holds the lowest gain of the block.
    void process (float* L, float* R, int numSamples)
    {
        grMin = 1.0f;
        for (int i = 0; i < numSamples; ++i)
        {
            float x[2] = { L[i], R[i] };
            float need[2];
            for (int c = 0; c < 2; ++c)
            {
                float pk;
                pk = truePeak ? tp[c].pushPeak (x[c]) : tp[c].pushSample (x[c]);
                if (truePeak)   // the short estimate, delayed to the same point in time
                    pk = std::max (pk, shortTp[c].pushPeak (shortAlign[c].process (x[c])));
                // cover both intervals next to sample n-D
                const float det = std::max (pk, ch[c].prevPeak);
                ch[c].prevPeak = pk;
                need[c] = det > ceiling ? ceiling / det : 1.0f;
            }

            const float linked = std::min (need[0], need[1]);
            float g[2];
            for (int c = 0; c < 2; ++c)
            {
                // transient stage linked by 'link', slow (release) stage by 'relLink'
                const float target = link * linked + (1.0f - link) * need[c];
                const float targetSlow = relLink * linked + (1.0f - relLink) * need[c];
                auto& s = ch[c];
                // release followers (never above the target)
                s.fast = target < s.fast ? target : s.fast + (target - s.fast) * cFastRel;
                float r = s.fast;
                if (autoRelease)
                {
                    s.slow += (targetSlow - s.slow) * (targetSlow < s.slow ? cSlowAtt : cSlowRel);
                    r = std::min (r, s.slow);
                }
                g[c] = slidingMinAverage (s, r);
                g[c] = gainDelay[c].process (g[c]);
            }
            ++t;

            const float yL = audioDelay[0].process (x[0]) * g[0];
            const float yR = audioDelay[1].process (x[1]) * g[1];
            if (hardDropIn > 0 && --hardDropIn == 0) hardCeiling = pendingHard;
            // safety (sample peaks): never expected to act with the true-peak detector on
            L[i] = std::clamp (yL, -hardCeiling, hardCeiling);
            R[i] = std::clamp (yR, -hardCeiling, hardCeiling);
            grMin = std::min (grMin, std::min (g[0], g[1]));
        }
    }

    float blockMinGain() const { return grMin; }

private:
    // Moving average with a fixed-capacity history (length can change; the sum is then rebuilt).
    struct BoxAverage
    {
        std::vector<float> hist;
        int pos = 0, len = 1;
        double sum = 1.0;
        int sinceRebuild = 0;

        void prepare (int capacity) { hist.assign ((size_t) std::max (1, capacity), 1.0f); pos = 0; rebuild(); }
        void fill (float v) { std::fill (hist.begin(), hist.end(), v); rebuild(); }
        void setLength (int l) { len = std::clamp (l, 1, (int) hist.size()); rebuild(); }
        void rebuild()
        {
            const int cap = (int) hist.size();
            sum = 0.0;
            for (int j = 1; j <= len; ++j) sum += hist[(size_t) ((pos - j + cap) % cap)];
            sinceRebuild = 0;
        }
        inline float push (float v)
        {
            const int cap = (int) hist.size();
            sum += (double) v - (double) hist[(size_t) ((pos - len + cap) % cap)];
            hist[(size_t) pos] = v;
            pos = (pos + 1) % cap;
            if (++sinceRebuild >= 8192) rebuild();     // drift guard
            return (float) (sum / (double) len);
        }
    };

    struct Chan
    {
        std::vector<float> rHist;             // last nMax release-follower values
        std::vector<int64_t> dqIdx;           // monotonic deque for the sliding minimum
        std::vector<float> dqVal;
        int dqHead = 0, dqTail = 0;
        BoxAverage box1, box2;
        int histPos = 0;
        float fast = 1.0f, slow = 1.0f, prevPeak = 0.0f;
    };

    // sliding minimum over N, then two averages spanning N: every value that enters the final
    // average is a minimum over a window holding sample t = now - N + 1, so the result never
    // exceeds the gain that sample needs.
    inline float slidingMinAverage (Chan& s, float r)
    {
        const int cap = (int) s.dqIdx.size();
        while (s.dqTail != s.dqHead)
        {
            const int last = (s.dqTail - 1 + cap) % cap;
            if (s.dqVal[(size_t) last] >= r) s.dqTail = last; else break;
        }
        s.dqIdx[(size_t) s.dqTail] = t;
        s.dqVal[(size_t) s.dqTail] = r;
        s.dqTail = (s.dqTail + 1) % cap;
        while (s.dqIdx[(size_t) s.dqHead] <= t - N) s.dqHead = (s.dqHead + 1) % cap;
        const float m = s.dqVal[(size_t) s.dqHead];

        s.rHist[(size_t) s.histPos] = r;
        s.histPos = (s.histPos + 1) % nMax;
        return std::min (1.0f, s.box2.push (s.box1.push (m)));
    }

    // When the look-ahead length changes, restart the gain pipeline from the lowest gain seen in the
    // last nMax samples: every peak still on its way is then covered (a brief extra dip, never an overshoot).
    void conservativeRestart (int c)
    {
        auto& s = ch[c];
        float lowest = 1.0f;
        for (float v : s.rHist) lowest = std::min (lowest, v);
        for (float v : gainDelay[c].buf) lowest = std::min (lowest, v);
        std::fill (s.rHist.begin(), s.rHist.end(), lowest);
        s.box1.fill (lowest);
        s.box2.fill (lowest);
        std::fill (gainDelay[c].buf.begin(), gainDelay[c].buf.end(), lowest);
        s.dqHead = s.dqTail = 0;
        // seed the deque so the minimum stays at "lowest" for the next N samples
        s.dqIdx[0] = t; s.dqVal[0] = lowest; s.dqTail = 1;
        s.fast = std::min (s.fast, lowest);
        s.slow = std::min (s.slow, lowest);
    }

    double sr = 44100.0;
    int nMax = 220, N = 132, n = -1;
    int64_t t = 0;
    float ceiling = 0.89f, hardCeiling = 0.89f, pendingHard = 0.89f, link = 1.0f, relLink = 1.0f;
    int hardDropIn = 0;
    bool truePeak = true, autoRelease = true;
    float cFastRel = 0.001f, cSlowAtt = 0.001f, cSlowRel = 0.001f;
    float grMin = 1.0f;
    DelayLine audioDelay[2], gainDelay[2], shortAlign[2];
    TruePeakDetector tp[2];
    ShortTruePeak shortTp[2];
    Chan ch[2];
};

//==============================================================================
// Soft clipper, 4x oversampled, before the limiter. Shaves the sharpest peaks so the limiter
// has less to do (a louder, denser master). Crossfades to an exactly delayed dry path when off.
class ClipStage
{
public:
    // Down filter: cut-off at 0.47 fs, so the clipper's new harmonics stay below ~0.44 fs, where the
    // limiter's true-peak detector reads exactly (nothing is left near Nyquist to slip between samples).
    using Down = Downsampler<4, 64, 470>;
    static constexpr int kLatency = Fir4x::kDelay + Down::Fir::kDelay;   // up + down

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        for (int c = 0; c < 2; ++c) { dry[c].prepare (kLatency + 1); dry[c].setDelay (kLatency); }
        reset();
    }

    void reset()
    {
        for (int c = 0; c < 2; ++c) { up[c].reset(); down[c].reset(); dry[c].reset(); }
        mix = targetMix;
        thr = targetThr;
    }

    // amount 0..1; ceilingDb = limiter ceiling. At 100 % the clipper sits on the ceiling.
    void setParams (float amount, float ceilingDb)
    {
        targetMix = amount > 0.0005f ? 1.0f : 0.0f;
        targetThr = dbToGain (ceilingDb + 6.0f * (1.0f - std::clamp (amount, 0.0f, 1.0f)));
        smooth = 1.0f - (float) std::exp (-1.0 / (0.02 * sr));
        if (first) { mix = targetMix; thr = targetThr; first = false; }
    }

    static inline float softClip (float x, float T)
    {
        const float knee = 0.7f * T, a = std::abs (x);
        if (a <= knee) return x;
        const float y = knee + (T - knee) * std::tanh ((a - knee) / (T - knee));
        return x < 0.0f ? -y : y;
    }

    void process (float* L, float* R, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            mix += (targetMix - mix) * smooth;
            thr += (targetThr - thr) * smooth;
            float* io[2] = { L + i, R + i };
            for (int c = 0; c < 2; ++c)
            {
                const float x = *io[c];
                const float d = dry[c].process (x);
                if (mix < 1e-5f && targetMix == 0.0f)
                {
                    // keep the oversampling filters running so switching on is seamless
                    float o[4]; up[c].push (x, o); down[c].push (o);
                    *io[c] = d;
                    continue;
                }
                float o[4];
                up[c].push (x, o);
                for (float& v : o) v = softClip (v, thr);
                const float w = down[c].push (o);
                *io[c] = d + (w - d) * mix;
            }
        }
    }

private:
    double sr = 44100.0;
    Upsampler4x up[2];
    Down down[2];
    DelayLine dry[2];
    float mix = 0.0f, targetMix = 0.0f, thr = 1.0f, targetThr = 1.0f, smooth = 0.001f;
    bool first = true;
};

//==============================================================================
// Word-length reduction for the final export: TPDF dither (+-1 LSB) with optional noise shaping by error
// feedback. Basic = 1st order (noise rises 6 dB/oct). Optimized = 3rd-order ear-weighted curve (Wannamaker),
// designed for 44.1 / 48 kHz; at higher rates the basic curve is used.
struct Dither
{
    void prepare (double sampleRate) { sr = sampleRate; reset(); }
    void reset() { for (auto& c : e) c = { 0.0f, 0.0f, 0.0f }; }

    void process (float* L, float* R, int n, int bits, int shape)
    {
        if (bits <= 0) return;
        const float q = std::ldexp (1.0f, -(bits - 1));    // one LSB at full scale 1.0
        const bool opt = shape == 2 && sr < 50000.0;
        const int sh = opt ? 2 : std::min (shape, 1);
        float* ch[2] = { L, R };
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i)
            {
                auto& h = e[(size_t) c];
                float x = ch[c][i];
                if (sh == 1)      x -= h[0];
                else if (sh == 2) x -= 1.623f * h[0] - 0.982f * h[1] + 0.109f * h[2];
                const float d = (rand01() - rand01()) * q;              // triangular, +-1 LSB
                float y = std::round ((x + d) / q) * q;
                y = std::clamp (y, -1.0f, 1.0f - q);
                h[2] = h[1]; h[1] = h[0];
                h[0] = std::clamp (y - x, -4.0f * q, 4.0f * q);        // total error (shaped next time)
                ch[c][i] = y;
            }
    }

private:
    inline float rand01()
    {
        state ^= state << 13; state ^= state >> 17; state ^= state << 5;
        return (float) (state >> 8) * (1.0f / 16777216.0f);
    }
    double sr = 44100.0;
    uint32_t state = 0x9e3779b9u;
    std::array<std::array<float, 3>, 2> e {};
};

//==============================================================================
// The whole chain. Not thread safe: call from one thread.
class Engine
{
public:
    void prepare (double sampleRate, int maxBlock)
    {
        sr = sampleRate;
        clip.prepare (sr);
        limiter.prepare (sr);
        for (int c = 0; c < 2; ++c)
        {
            deltaDelay[c].prepare (latency() + 2);
            deltaDelay[c].setDelay (latency());
        }
        pre.assign ((size_t) std::max (1, maxBlock) * 2, 0.0f);
        inMeter.prepare (sr);
        outMeter.prepare (sr);
        gainSmooth = 1.0f - (float) std::exp (-1.0 / (0.02 * sr));
        matchSmooth = 1.0f - (float) std::exp (-1.0 / (0.4 * sr));
        firstParams = true;
        dither.prepare (sr);
        dcR = (float) std::exp (-2.0 * kPi * 5.0 / sr);
        setSettings (settings);
        reset();
    }

    void reset()
    {
        clip.reset();
        limiter.reset();
        for (auto& d : deltaDelay) d.reset();
        gain = targetGain;
        matchGain = targetMatch;
        dither.reset();
        for (auto& d : dc) d = { 0.0f, 0.0f };
    }

    int latency() const { return ClipStage::kLatency + limiter.latency(); }

    void setSettings (const Settings& s)
    {
        settings = s;
        targetGain = dbToGain (std::clamp (s.gainDb, -24.0f, 36.0f));
        updateMatchTarget();
        clip.setParams (s.clip, s.ceilingDb);
        limiter.setParams (s.ceilingDb, s.releaseMs, s.autoRelease, s.style, s.link, s.truePeak, s.releaseLink);
        if (firstParams) { gain = targetGain; matchGain = targetMatch; firstParams = false; }
    }

    // In-place stereo. Meters: input before the gain, output after the limiter (before level match).
    void process (float* L, float* R, int n, bool meterInput = true)
    {
        if (settings.dcFilter)
            for (int i = 0; i < n; ++i)
            {
                // one-pole DC blocker per channel
                float* ch[2] = { L, R };
                for (int c = 0; c < 2; ++c)
                {
                    auto& d = dc[(size_t) c];
                    const float x = ch[c][i];
                    const float y = x - d[0] + dcR * d[1];
                    d[0] = x; d[1] = y;
                    ch[c][i] = y;
                }
            }

        if (meterInput) inMeter.process (L, R, n);

        const bool wantDelta = settings.delta;
        for (int i = 0; i < n; ++i)
        {
            gain += (targetGain - gain) * gainSmooth;
            L[i] *= gain;
            R[i] *= gain;
            if (wantDelta && i < (int) pre.size() / 2)
            {
                pre[(size_t) (2 * i)]     = deltaDelay[0].process (L[i]);
                pre[(size_t) (2 * i + 1)] = deltaDelay[1].process (R[i]);
            }
            else if (! wantDelta)
            {
                deltaDelay[0].process (L[i]);
                deltaDelay[1].process (R[i]);
            }
        }

        clip.process (L, R, n);
        limiter.process (L, R, n);
        outMeter.process (L, R, n);
        lastMinGain = limiter.blockMinGain();
        updateMatchTarget();

        // DELTA plays what the clipper and limiter take away, at the song's own level (gain undone)
        const float deltaGain = 1.0f / targetGain;
        for (int i = 0; i < n; ++i)
        {
            matchGain += (targetMatch - matchGain) * matchSmooth;
            if (wantDelta && i < (int) pre.size() / 2)
            {
                L[i] = std::clamp ((pre[(size_t) (2 * i)] - L[i]) * deltaGain, -1.0f, 1.0f);
                R[i] = std::clamp ((pre[(size_t) (2 * i + 1)] - R[i]) * deltaGain, -1.0f, 1.0f);
            }
            else
            {
                L[i] *= matchGain;
                R[i] *= matchGain;
            }
        }

        // dither last (not while listening to DELTA or LEVEL MATCH: those are for judging, not exporting)
        if (settings.ditherBits > 0 && ! wantDelta && ! settings.levelMatch)
            dither.process (L, R, n, settings.ditherBits, settings.noiseShape);
    }

    // LEVEL MATCH: plays the result at the loudness of the input (short-term LUFS of both),
    // so you judge the sound, not the extra loudness. Until 3 s of audio are measured it undoes the gain.
    void updateMatchTarget()
    {
        if (! settings.levelMatch) { targetMatch = 1.0f; return; }
        const auto& ri = inMeter.readings();
        const auto& ro = outMeter.readings();
        float db = -std::clamp (settings.gainDb, -24.0f, 36.0f);
        if (ri.shortTerm > -60.0f && ro.shortTerm > -60.0f)
            db = ri.shortTerm - ro.shortTerm;
        targetMatch = dbToGain (std::clamp (db, -36.0f, 24.0f));
    }

    LoudnessMeter inMeter, outMeter;
    float lastMinGain = 1.0f;

private:
    double sr = 44100.0;
    Settings settings;
    ClipStage clip;
    Limiter limiter;
    DelayLine deltaDelay[2];
    std::vector<float> pre;
    Dither dither;
    std::array<std::array<float, 2>, 2> dc {};
    float dcR = 0.9993f;
    float gain = 1.0f, targetGain = 1.0f, matchGain = 1.0f, targetMatch = 1.0f, gainSmooth = 0.001f, matchSmooth = 0.0001f;
    bool firstParams = true;
};

//==============================================================================
// AUTO: runs the chain offline over a captured stretch of the song and finds the input gain that
// lands the output's integrated loudness on the target (secant search, a few passes).
struct AutoGainResult
{
    bool  ok = false, reached = false;
    float gainDb = 0.0f, achievedLufs = -100.0f, inputLufs = -100.0f, truePeakDb = -120.0f, maxReductionDb = 0.0f;
    int   passes = 0;
};

inline float simulateLufs (const float* L, const float* R, size_t n, double sr, Settings s, float gainDb,
                           float* tpOut = nullptr, float* maxGrDb = nullptr, const std::atomic<bool>* cancel = nullptr)
{
    s.gainDb = gainDb; s.levelMatch = false; s.delta = false;
    constexpr int block = 1024;
    Engine e;
    e.prepare (sr, block);
    e.setSettings (s);
    std::vector<float> l (block), r (block);
    float minGain = 1.0f;
    for (size_t pos = 0; pos < n; pos += block)
    {
        if (cancel != nullptr && cancel->load()) return -100.0f;
        const int m = (int) std::min<size_t> (block, n - pos);
        std::memcpy (l.data(), L + pos, sizeof (float) * (size_t) m);
        std::memcpy (r.data(), R + pos, sizeof (float) * (size_t) m);
        e.process (l.data(), r.data(), m, false);
        minGain = std::min (minGain, e.lastMinGain);
    }
    // flush the latency so the end of the capture is measured too
    std::fill (l.begin(), l.end(), 0.0f); std::fill (r.begin(), r.end(), 0.0f);
    for (int left = e.latency(); left > 0; left -= block)
        e.process (l.data(), r.data(), std::min (block, left), false);
    if (tpOut != nullptr) *tpOut = e.outMeter.readings().truePeakDb;
    if (maxGrDb != nullptr) *maxGrDb = -gainToDb (minGain);
    return e.outMeter.readings().integrated;
}

inline AutoGainResult findGainForTarget (const float* L, const float* R, size_t n, double sr, const Settings& s,
                                         float targetLufs, float minGainDb, float maxGainDb,
                                         const std::atomic<bool>* cancel = nullptr)
{
    AutoGainResult res;
    LoudnessMeter m;
    m.prepare (sr);
    for (size_t pos = 0; pos < n; pos += 4096)
        m.process (L + pos, R + pos, (int) std::min<size_t> (4096, n - pos));
    res.inputLufs = m.readings().integrated;
    if (res.inputLufs < -69.0f) return res;          // silence: nothing to measure

    auto clampG = [&] (float g) { return std::clamp (g, minGainDb, maxGainDb); };
    float g0 = clampG (targetLufs - res.inputLufs);
    float l0 = simulateLufs (L, R, n, sr, s, g0, nullptr, nullptr, cancel); ++res.passes;
    float bestG = g0, bestL = l0;

    if (std::abs (targetLufs - l0) > 0.05f)
    {
        float g1 = clampG (g0 + (targetLufs - l0));
        if (g1 == g0) g1 = clampG (g0 + (targetLufs > l0 ? 1.0f : -1.0f));
        float l1 = simulateLufs (L, R, n, sr, s, g1, nullptr, nullptr, cancel); ++res.passes;
        if (std::abs (targetLufs - l1) < std::abs (targetLufs - bestL)) { bestG = g1; bestL = l1; }

        for (int it = 0; it < 8 && std::abs (targetLufs - bestL) > 0.05f; ++it)
        {
            if (cancel != nullptr && cancel->load()) return res;
            float slope = (g1 != g0) ? (l1 - l0) / (g1 - g0) : 1.0f;
            slope = std::clamp (slope, 0.05f, 1.2f);
            const float g2 = clampG (g1 + (targetLufs - l1) / slope);
            if (std::abs (g2 - g1) < 0.005f) break;     // pinned at a limit
            const float l2 = simulateLufs (L, R, n, sr, s, g2, nullptr, nullptr, cancel); ++res.passes;
            g0 = g1; l0 = l1; g1 = g2; l1 = l2;
            if (std::abs (targetLufs - l2) < std::abs (targetLufs - bestL)) { bestG = g2; bestL = l2; }
        }
    }

    res.gainDb = std::round (bestG * 10.0f) / 10.0f;   // the GAIN knob moves in 0.1 dB steps
    res.achievedLufs = simulateLufs (L, R, n, sr, s, res.gainDb, &res.truePeakDb, &res.maxReductionDb, cancel); ++res.passes;
    res.reached = std::abs (targetLufs - res.achievedLufs) <= 0.3f;
    res.ok = true;
    return res;
}

} // namespace vlim
