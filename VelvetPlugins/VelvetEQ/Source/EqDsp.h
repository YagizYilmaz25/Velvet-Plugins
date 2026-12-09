#pragma once

// Velvet EQ DSP engine.
// Plain C++17 (no JUCE), so it can be tested offline.
//
// Each band is a cascade of 1..4 state-variable filters (Andrew Simper's
// trapezoidal SVF). The SVF stays clean when its frequency, gain and Q are
// changed every few samples, so the EQ can be automated without zipper noise.
// Turning a band on or off, or changing its type, slope or stereo placement,
// is crossfaded so it never clicks.

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>

namespace veq
{

constexpr int    kNumBands = 8;
constexpr double kPi = 3.14159265358979323846;

enum Type      { Bell = 0, LowShelf, HighShelf, LowCut, HighCut, Notch, BandPass, NumTypes };
enum Placement { Stereo = 0, Mid, Side };

struct BandParams
{
    bool  on        = false;
    int   type      = Bell;
    float freq      = 1000.0f;
    float gain      = 0.0f;    // dB
    float q         = 0.707f;
    int   slope     = 1;       // 0..3 -> 12, 24, 36, 48 dB/oct (cuts only)
    int   placement = Stereo;
};

inline bool isCut   (int t) { return t == LowCut || t == HighCut; }
inline bool hasGain (int t) { return t == Bell || t == LowShelf || t == HighShelf; }

inline int numStages (int type, int slope) { return isCut (type) ? std::clamp (slope, 0, 3) + 1 : 1; }

// Butterworth stage Qs; the user's Q scales the resonance of the last stage.
inline double stageQ (int type, int slope, double q, int stage)
{
    if (! isCut (type))
        return q;

    static constexpr double qs[4][4] = {
        { 0.70710678, 0, 0, 0 },
        { 0.54119610, 1.30656296, 0, 0 },
        { 0.51763809, 0.70710678, 1.93185165, 0 },
        { 0.50979558, 0.60134489, 0.89997622, 2.56291545 },
    };

    const int n = numStages (type, slope);
    double bq = qs[n - 1][stage];
    if (stage == n - 1)
        bq *= q / 0.70710678;
    return bq;
}

//==============================================================================
// Analog prototype of one stage at normalised frequency omega (= f / f0 after
// bilinear pre-warping). Matches the digital SVF response exactly.
inline std::complex<double> analogStage (int type, double omega, double gainDb, double q)
{
    using C = std::complex<double>;
    const C s (0.0, omega);
    const C s2 = s * s;
    const double A = std::pow (10.0, gainDb / 40.0);

    switch (type)
    {
        case Bell:      return (s2 + s * (A / q) + 1.0) / (s2 + s / (A * q) + 1.0);
        case LowShelf:  { const double sa = std::sqrt (A); return A * (s2 + s * (sa / q) + A) / (A * s2 + s * (sa / q) + 1.0); }
        case HighShelf: { const double sa = std::sqrt (A); return A * (A * s2 + s * (sa / q) + 1.0) / (s2 + s * (sa / q) + A); }
        case LowCut:    return s2 / (s2 + s / q + 1.0);
        case HighCut:   return 1.0 / (s2 + s / q + 1.0);
        case Notch:     return (s2 + 1.0) / (s2 + s / q + 1.0);
        case BandPass:  return (s / q) / (s2 + s / q + 1.0);
        default:        return 1.0;
    }
}

inline double clampFreq (double f, double sr) { return std::clamp (f, 10.0, 0.49 * sr); }

// Magnitude (linear) of a whole band at frequency f. Ignores 'on'.
inline double bandMagnitude (const BandParams& b, double f, double sr)
{
    const double w0 = std::tan (kPi * clampFreq (b.freq, sr) / sr);
    const double w  = std::tan (kPi * std::min (f, 0.4999 * sr) / sr);
    const double omega = w / w0;

    std::complex<double> h = 1.0;
    const int n = numStages (b.type, b.slope);
    for (int i = 0; i < n; ++i)
        h *= analogStage (b.type, omega, b.gain, stageQ (b.type, b.slope, b.q, i));
    return std::abs (h);
}

//==============================================================================
struct Svf
{
    float a1 = 0, a2 = 0, a3 = 0, m0 = 1, m1 = 0, m2 = 0;
};

struct SvfState
{
    float ic1 = 0, ic2 = 0;
};

inline Svf designSvf (int type, double f0, double gainDb, double q, double sr)
{
    f0 = clampFreq (f0, sr);
    q  = std::clamp (q, 0.025, 40.0);

    double g = std::tan (kPi * f0 / sr);
    double k = 1.0 / q;
    const double A = std::pow (10.0, gainDb / 40.0);
    double m0 = 1, m1 = 0, m2 = 0;

    switch (type)
    {
        case Bell:      k = 1.0 / (q * A); m0 = 1; m1 = k * (A * A - 1.0); m2 = 0; break;
        case LowShelf:  g /= std::sqrt (A); m0 = 1; m1 = k * (A - 1.0); m2 = A * A - 1.0; break;
        case HighShelf: g *= std::sqrt (A); m0 = A * A; m1 = k * (1.0 - A) * A; m2 = 1.0 - A * A; break;
        case LowCut:    m0 = 1; m1 = -k; m2 = -1; break;
        case HighCut:   m0 = 0; m1 = 0;  m2 = 1;  break;
        case Notch:     m0 = 1; m1 = -k; m2 = 0;  break;
        case BandPass:  m0 = 0; m1 = k;  m2 = 0;  break;
        default: break;
    }

    Svf c;
    c.a1 = (float) (1.0 / (1.0 + g * (g + k)));
    c.a2 = (float) (g * c.a1);
    c.a3 = (float) (g * c.a2);
    c.m0 = (float) m0; c.m1 = (float) m1; c.m2 = (float) m2;
    return c;
}

inline float tick (const Svf& c, SvfState& s, float v0)
{
    const float v3 = v0 - s.ic2;
    const float v1 = c.a1 * s.ic1 + c.a2 * v3;
    const float v2 = s.ic2 + c.a2 * s.ic1 + c.a3 * v3;
    s.ic1 = 2.0f * v1 - s.ic1;
    s.ic2 = 2.0f * v2 - s.ic2;
    return c.m0 * v0 + c.m1 * v1 + c.m2 * v2;
}

//==============================================================================
class BandProcessor
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        first = true;
        reset();
    }

    void reset()
    {
        for (auto& ch : state)
            for (auto& s : ch)
                s = {};
    }

    void setTarget (const BandParams& p, float gainScale)
    {
        target = p;
        target.gain = std::clamp (p.gain * gainScale, -30.0f, 30.0f);

        if (first)
        {
            active = target;
            curFreq = target.freq; curGain = target.gain; curQ = target.q;
            mix = target.on ? 1.0f : 0.0f;
            first = false;
        }
    }

    // In-place processing of one short sub-block. R may be null (mono).
    void process (float* L, float* R, int n, float smoothK)
    {
        const bool structural = target.type != active.type || target.slope != active.slope
                                || target.placement != active.placement;

        if (structural && mix <= 0.0f)
        {
            active.type = target.type;
            active.slope = target.slope;
            active.placement = target.placement;
            curFreq = target.freq; curGain = target.gain; curQ = target.q;
            reset();
        }

        const bool structuralPending = target.type != active.type || target.slope != active.slope
                                       || target.placement != active.placement;
        const float mixTarget = (target.on && ! structuralPending) ? 1.0f : 0.0f;

        if (mix <= 0.0f && mixTarget <= 0.0f)
            return;

        // Smooth frequency (in log domain), gain and Q
        curFreq = std::exp (std::log (curFreq) + smoothK * (std::log (std::max (target.freq, 1.0f)) - std::log (curFreq)));
        curGain += smoothK * (target.gain - curGain);
        curQ = std::exp (std::log (curQ) + smoothK * (std::log (std::max (target.q, 0.01f)) - std::log (curQ)));

        const int stages = numStages (active.type, active.slope);
        for (int i = 0; i < stages; ++i)
            coeffs[(size_t) i] = designSvf (active.type, curFreq, curGain, stageQ (active.type, active.slope, curQ, i), sr);

        // Click-free on/off: 8 ms linear crossfade
        const float maxStep = (float) n / (float) (0.008 * sr);
        const float mixEnd = mix + std::clamp (mixTarget - mix, -maxStep, maxStep);
        const float dMix = (mixEnd - mix) / (float) n;
        float m = mix;

        for (int i = 0; i < n; ++i)
        {
            m += dMix;
            float l = L[i];
            float r = R != nullptr ? R[i] : l;
            float lOut = l, rOut = r;

            if (R == nullptr)
            {
                if (active.placement != Side)
                    lOut = run (0, l, stages);
            }
            else if (active.placement == Stereo)
            {
                lOut = run (0, l, stages);
                rOut = run (1, r, stages);
            }
            else
            {
                float mid  = 0.5f * (l + r);
                float side = 0.5f * (l - r);
                if (active.placement == Mid) mid  = run (0, mid, stages);
                else                         side = run (1, side, stages);
                lOut = mid + side;
                rOut = mid - side;
            }

            L[i] = l + m * (lOut - l);
            if (R != nullptr)
                R[i] = r + m * (rOut - r);
        }

        mix = mixEnd;
        if (mix <= 0.0f)
        {
            mix = 0.0f;
            reset();
        }
    }

private:
    float run (int ch, float x, int stages)
    {
        for (int s = 0; s < stages; ++s)
            x = tick (coeffs[(size_t) s], state[(size_t) ch][(size_t) s], x);
        return x;
    }

    double sr = 44100.0;
    bool first = true;
    BandParams target, active;
    float curFreq = 1000.0f, curGain = 0.0f, curQ = 0.707f;
    float mix = 0.0f;
    std::array<Svf, 4> coeffs {};
    std::array<std::array<SvfState, 4>, 2> state {};
};

//==============================================================================
class EqEngine
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        smoothK = 1.0f - (float) std::exp (-16.0 / (0.025 * sampleRate));   // ~25 ms
        outStep = 1.0f / (float) (0.03 * sampleRate);
        for (auto& b : bands) b.prepare (sampleRate);
        firstOut = true;
    }

    void setParams (const std::array<BandParams, kNumBands>& p, float gainScale, float outputDb)
    {
        for (int i = 0; i < kNumBands; ++i)
            bands[(size_t) i].setTarget (p[(size_t) i], gainScale);

        outTarget = std::pow (10.0f, outputDb / 20.0f);
        if (firstOut) { outGain = outTarget; firstOut = false; }
    }

    void process (float* L, float* R, int numSamples)
    {
        for (int start = 0; start < numSamples; start += 16)
        {
            const int len = std::min (16, numSamples - start);
            for (auto& b : bands)
                b.process (L + start, R != nullptr ? R + start : nullptr, len, smoothK);
        }

        for (int i = 0; i < numSamples; ++i)
        {
            outGain += std::clamp (outTarget - outGain, -outStep * outGain, outStep * outGain);
            L[i] *= outGain;
            if (R != nullptr) R[i] *= outGain;
        }
    }

private:
    double sr = 44100.0;
    float smoothK = 0.1f, outStep = 0.001f;
    float outGain = 1.0f, outTarget = 1.0f;
    bool firstOut = true;
    std::array<BandProcessor, kNumBands> bands;
};

} // namespace veq
