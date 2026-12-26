#pragma once

// Velvet Contour (formerly Velvet EQ) DSP engine.
// Plain C++17 (no JUCE), so it can be tested offline.
//
// Each band is a cascade of 1..8 state-variable filters (Andrew Simper's trapezoidal SVF). The SVF
// stays clean when its coefficients change every few samples, so the EQ can be automated (and the
// dynamic bands can move) without zipper noise. Turning a band on or off, or changing its type,
// slope, placement or design, is crossfaded so it never clicks.
//
// Two ways to design each stage:
//   * Classic : bilinear transform (the 1.x sound). Bells and shelves near Nyquist "cramp"
//               (a 15 kHz bell at 44.1 kHz comes out narrower, the response is forced to 0 dB at Nyquist).
//   * Natural : matched design (M. Vicanek, "Matched Second Order Digital Filters", 2016): poles by
//               impulse invariance, zeros chosen so the magnitude equals the analog prototype at DC,
//               at the band frequency and at Nyquist. The result is realised exactly as an SVF
//               (any stable biquad maps to SVF g, k, m0, m1, m2), so modulation stays smooth.
//
// Dynamic bands (bell, shelves, tilt): a detector filtered like the band follows the band's own input;
// above the threshold the band's gain moves towards gain + range (negative range = compress that
// region, positive = expand it).
//
// Velvet Vox includes this header and uses BandProcessor / bandMagnitude with the default fields, which
// keep the 1.x behaviour exactly (classic design, no dynamics).

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>

namespace veq
{

constexpr int    kNumBands = 8;
constexpr int    kMaxStages = 8;
constexpr double kPi = 3.14159265358979323846;

// New types are appended (saved projects store the index).
enum Type      { Bell = 0, LowShelf, HighShelf, LowCut, HighCut, Notch, BandPass, TiltShelf, NumTypes };
enum Placement { Stereo = 0, Mid, Side };

// Slope index (appended order): 0..3 = 12/24/36/48 dB/oct, 4 = 72, 5 = 96, 6 = 6 dB/oct
constexpr int kNumSlopes = 7;
inline int slopeDbPerOct (int slope)
{
    static constexpr int s[kNumSlopes] = { 12, 24, 36, 48, 72, 96, 6 };
    return s[std::clamp (slope, 0, kNumSlopes - 1)];
}

struct BandParams
{
    bool  on        = false;
    int   type      = Bell;
    float freq      = 1000.0f;
    float gain      = 0.0f;    // dB
    float q         = 0.707f;
    int   slope     = 1;       // see slopeDbPerOct
    int   placement = Stereo;

    // 2.0 additions (defaults = 1.x behaviour)
    bool  matched    = false;  // Natural (matched) design instead of bilinear
    bool  dynOn      = false;
    float dynThresh  = -24.0f; // dB (detector level)
    float dynRange   = 0.0f;   // dB, -24..+24: where the gain goes when the region is loud
    float dynAttack  = 5.0f;   // ms
    float dynRelease = 120.0f; // ms
};

inline bool isCut   (int t) { return t == LowCut || t == HighCut; }
inline bool hasGain (int t) { return t == Bell || t == LowShelf || t == HighShelf || t == TiltShelf; }
inline bool canBeDynamic (int t) { return hasGain (t); }

inline int numStages (int type, int slope)
{
    if (type == TiltShelf) return 2;
    if (! isCut (type)) return 1;
    switch (std::clamp (slope, 0, kNumSlopes - 1))
    {
        case 4: return 6;
        case 5: return 8;
        case 6: return 1;
        default: return std::clamp (slope, 0, 3) + 1;
    }
}

inline bool isFirstOrder (int type, int slope) { return isCut (type) && slope == 6; }

// Butterworth stage Qs for a cut of order 2n (ascending, so the most resonant stage is last);
// the user's Q scales the resonance of the last stage.
inline double stageQ (int type, int slope, double q, int stage)
{
    if (! isCut (type)) return q;
    if (isFirstOrder (type, slope)) return 0.5;

    const int n = numStages (type, slope);
    const double theta = (2.0 * stage + 1.0) * kPi / (4.0 * n);
    double bq = 1.0 / (2.0 * std::cos (theta));
    if (stage == n - 1)
        bq *= q / 0.70710678;
    return bq;
}

// The filter type a stage actually runs (tilt = low shelf down + high shelf up)
inline int stageType (int type, int stage) { return type == TiltShelf ? (stage == 0 ? LowShelf : HighShelf) : type; }
inline double stageGainFor (int type, int stage, double gainDb)
{
    return type == TiltShelf ? (stage == 0 ? -0.5 * gainDb : 0.5 * gainDb) : gainDb;
}

//==============================================================================
// Analog prototype of one stage at normalised frequency omega (= f / f0).
inline std::complex<double> analogStage (int type, double omega, double gainDb, double q, bool firstOrder = false)
{
    using C = std::complex<double>;
    const C s (0.0, omega);
    const C s2 = s * s;
    const double A = std::pow (10.0, gainDb / 40.0);

    if (firstOrder)
    {
        if (type == LowCut)  return s / (s + 1.0);
        if (type == HighCut) return 1.0 / (s + 1.0);
    }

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

//==============================================================================
// Normalised digital biquad (a0 = 1)
struct Biquad2 { double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; };

inline double biquadMag (const Biquad2& c, double w)
{
    using C = std::complex<double>;
    const C z1 = std::polar (1.0, -w), z2 = z1 * z1;
    return std::abs ((c.b0 + c.b1 * z1 + c.b2 * z2) / (1.0 + c.a1 * z1 + c.a2 * z2));
}

// Matched ("Natural") design of one stage (core).
inline Biquad2 designMatchedCore (int type, double f0, double gainDb, double q, double sr, bool firstOrder = false)
{
    f0 = clampFreq (f0, sr);
    q  = std::clamp (q, 0.025, 40.0);
    const double w0 = 2.0 * kPi * f0 / sr;
    const double A = std::pow (10.0, gainDb / 40.0);

    Biquad2 c;

    // ---- poles: impulse invariance of the analog prototype's denominator
    if (firstOrder)
    {
        c.a1 = -std::exp (-w0);
        c.a2 = 0.0;
    }
    else
    {
        double wn = w0, qp = q;
        switch (type)
        {
            case Bell:      qp = A * q; break;
            case LowShelf:  wn = w0 / std::sqrt (A); break;
            case HighShelf: wn = w0 * std::sqrt (A); break;
            default: break;
        }
        const double zeta = 1.0 / (2.0 * qp);
        if (wn < 0.9 * kPi)
        {
            if (zeta <= 1.0)
                c.a1 = -2.0 * std::exp (-zeta * wn) * std::cos (std::sqrt (1.0 - zeta * zeta) * wn);
            else
                c.a1 = -2.0 * std::exp (-zeta * wn) * std::cosh (std::sqrt (zeta * zeta - 1.0) * wn);
            c.a2 = std::exp (-2.0 * zeta * wn);
        }
        else
        {
            // a pole pair near or above Nyquist would alias under impulse invariance: take the
            // bilinear (pre-warped) poles instead; the zeros below still match DC, f0 and Nyquist
            const double cc = 1.0 / std::tan (0.5 * std::min (wn, 0.9999 * kPi)), kk = 2.0 * zeta;
            const double nn = cc * cc + kk * cc + 1.0;
            c.a1 = (2.0 - 2.0 * cc * cc) / nn;
            c.a2 = (cc * cc - kk * cc + 1.0) / nn;
        }
    }

    // ---- zeros: match |H|^2 at DC, Nyquist and a mid point
    auto target2 = [&] (double w)
    {
        const double h = std::abs (analogStage (type, w / w0, gainDb, q, firstOrder));
        return h * h;
    };
    const double A0 = (1.0 + c.a1 + c.a2) * (1.0 + c.a1 + c.a2);
    const double A1 = (1.0 - c.a1 + c.a2) * (1.0 - c.a1 + c.a2);
    const double A2 = -4.0 * c.a2;

    const double B0 = target2 (0.0) * A0;
    const double B1 = target2 (kPi) * A1;
    const double sB0 = std::sqrt (std::max (0.0, B0)), sB1 = std::sqrt (std::max (0.0, B1));

    if (firstOrder)
    {
        // no z^-2 terms: b0 + b1 = sqrt(B0), b0 - b1 = sqrt(B1)
        c.b0 = 0.5 * (sB0 + sB1);
        c.b1 = 0.5 * (sB0 - sB1);
        c.b2 = 0.0;
        return c;
    }

    const double wm = std::min (w0, 0.8 * kPi);
    const double p1 = std::sin (0.5 * wm) * std::sin (0.5 * wm);
    const double p0 = 1.0 - p1, p2 = 4.0 * p0 * p1;
    const double D2 = A0 * p0 + A1 * p1 + A2 * p2;
    const double B2 = (target2 (wm) * D2 - B0 * p0 - B1 * p1) / std::max (p2, 1.0e-12);

    const double W = 0.5 * (sB0 + sB1);
    c.b1 = 0.5 * (sB0 - sB1);
    const double disc = std::max (0.0, W * W + B2);
    c.b0 = 0.5 * (W + std::sqrt (disc));
    c.b2 = std::abs (c.b0) > 1.0e-30 ? -B2 / (4.0 * c.b0) : 0.0;
    return c;
}

// Bilinear (pre-warped) biquad of a stage: the classic 1.x response, used below as a candidate
inline Biquad2 designBilinearBiquad (int type, double f0, double gainDb, double q, double sr)
{
    f0 = clampFreq (f0, sr);
    q  = std::clamp (q, 0.025, 40.0);
    const double A = std::pow (10.0, gainDb / 40.0);
    double g = std::tan (kPi * f0 / sr), k = 1.0 / q;
    if (type == LowShelf)  g /= std::sqrt (A);
    if (type == HighShelf) g *= std::sqrt (A);
    // analog prototype in the SVF's own frequency variable (s' = s * wn): denominator s'^2 + k s' + 1
    const double c = 1.0 / g, nn = c * c + k * c + 1.0;
    Biquad2 b;
    b.a1 = (2.0 - 2.0 * c * c) / nn;
    b.a2 = (c * c - k * c + 1.0) / nn;
    // numerator from the analog prototype evaluated at s' (shelf corners moved by sqrt(A))
    double n2 = 1, n1 = 0, n0 = 1;
    if (type == LowShelf)       { n2 = 1; n1 = k * A; n0 = A * A; }      // (s'^2 + k A s' + A^2)
    else if (type == HighShelf) { n2 = A * A; n1 = k * A; n0 = 1; }      // (A^2 s'^2 + k A s' + 1)
    b.b0 = (n2 * c * c + n1 * c + n0) / nn;
    b.b1 = (2.0 * n0 - 2.0 * n2 * c * c) / nn;
    b.b2 = (n2 * c * c - n1 * c + n0) / nn;
    return b;
}

// Matched design. Shelves near Nyquist (pole pair close to it) can fit worse than the bilinear shelf;
// there the closer of the two (checked against the analog curve) is used.
inline Biquad2 designMatchedBiquad (int type, double f0, double gainDb, double q, double sr, bool firstOrder = false)
{
    const Biquad2 m = designMatchedCore (type, f0, gainDb, q, sr, firstOrder);
    if (! (type == LowShelf || type == HighShelf) || std::abs (gainDb) < 0.01)
        return m;
    const double fc = clampFreq (f0, sr);
    const double A = std::pow (10.0, gainDb / 40.0);
    const double wn = 2.0 * kPi * fc / sr * (type == HighShelf ? std::sqrt (A) : 1.0 / std::sqrt (A));
    if (wn < 0.5 * kPi)
        return m;

    const Biquad2 c = designBilinearBiquad (type, fc, gainDb, q, sr);
    double em = 0.0, ec = 0.0;
    for (int i = 0; i < 9; ++i)
    {
        const double f = std::min (0.495 * sr, fc * std::pow (2.0, (i - 6) * 0.5));
        const double w = 2.0 * kPi * f / sr;
        const double ta = 20.0 * std::log10 (std::abs (analogStage (type, f / fc, gainDb, q)));
        em = std::max (em, std::abs (20.0 * std::log10 (biquadMag (m, w)) - ta));
        ec = std::max (ec, std::abs (20.0 * std::log10 (biquadMag (c, w)) - ta));
    }
    return em <= ec ? m : c;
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

inline Svf svfFromGk (double g, double k, double m0, double m1, double m2)
{
    Svf c;
    c.a1 = (float) (1.0 / (1.0 + g * (g + k)));
    c.a2 = (float) (g * c.a1);
    c.a3 = (float) (g * c.a2);
    c.m0 = (float) m0; c.m1 = (float) m1; c.m2 = (float) m2;
    return c;
}

// Exact SVF realisation of a stable biquad (inverse bilinear map of the poles, numerator via m0..m2).
inline Svf svfFromBiquad (const Biquad2& b)
{
    const double den0 = std::max (1.0e-18, 1.0 + b.a1 + b.a2);
    const double c2 = std::max (1.0e-18, (1.0 - b.a1 + b.a2) / den0);
    const double c = std::sqrt (c2);
    const double kc = 2.0 * (1.0 - b.a2) / den0;
    const double k = kc / c, g = 1.0 / c;
    const double N = 4.0 / den0;                          // = c^2 + k c + 1

    const double n0 = N * (b.b0 + b.b1 + b.b2) / 4.0;
    const double n2 = N * (b.b0 - b.b1 + b.b2) / (4.0 * c2);
    const double n1 = N * (b.b0 - b.b2) / (2.0 * c);
    return svfFromGk (g, k, n2, n1 - k * n2, n0 - n2);
}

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
    return svfFromGk (g, k, m0, m1, m2);
}

// First-order cut realised as an SVF with a cancelled pole/zero pair:
// s/(s+1) = (s^2+s)/(s+1)^2 and 1/(s+1) = (s+1)/(s+1)^2
inline Svf designFirstOrderSvf (int type, double f0, double sr)
{
    const double g = std::tan (kPi * clampFreq (f0, sr) / sr);
    if (type == LowCut) return svfFromGk (g, 2.0, 1.0, -1.0, -1.0);
    return svfFromGk (g, 2.0, 0.0, 1.0, 1.0);
}

// One stage of a band, either design
inline Svf designStage (const BandParams& b, double freq, double gainDb, double q, int stage, double sr)
{
    const int t = stageType (b.type, stage);
    const double gs = stageGainFor (b.type, stage, gainDb);
    const double sq = stageQ (b.type, b.slope, q, stage);
    const bool fo = isFirstOrder (b.type, b.slope);

    if (b.matched)
        return svfFromBiquad (designMatchedBiquad (t, freq, gs, sq, sr, fo));
    if (fo)
        return designFirstOrderSvf (t, freq, sr);
    return designSvf (t, freq, gs, sq, sr);
}

// Magnitude (linear) of a whole band at frequency f, as the engine renders it. Ignores 'on' and dynamics.
inline double bandMagnitude (const BandParams& b, double f, double sr)
{
    const int n = numStages (b.type, b.slope);
    const bool fo = isFirstOrder (b.type, b.slope);

    if (b.matched)
    {
        const double w = 2.0 * kPi * std::min (f, 0.5 * sr) / sr;
        double m = 1.0;
        for (int i = 0; i < n; ++i)
            m *= biquadMag (designMatchedBiquad (stageType (b.type, i), b.freq, stageGainFor (b.type, i, b.gain),
                                                 stageQ (b.type, b.slope, b.q, i), sr, fo), w);
        return m;
    }

    // Classic: the bilinear SVF equals the analog prototype at the pre-warped frequency
    const double w0 = std::tan (kPi * clampFreq (b.freq, sr) / sr);
    const double w  = std::tan (kPi * std::min (f, 0.4999 * sr) / sr);
    const double omega = w / w0;

    std::complex<double> h = 1.0;
    for (int i = 0; i < n; ++i)
        h *= analogStage (stageType (b.type, i), omega, stageGainFor (b.type, i, b.gain), stageQ (b.type, b.slope, b.q, i), fo);
    return std::abs (h);
}

// Many points at once (the display and auto gain): designs each stage once.
inline void bandMagnitudes (const BandParams& b, const float* freqs, int count, double sr, double* out)
{
    if (! b.matched)
    {
        for (int i = 0; i < count; ++i) out[i] = bandMagnitude (b, freqs[i], sr);
        return;
    }
    const int n = numStages (b.type, b.slope);
    const bool fo = isFirstOrder (b.type, b.slope);
    std::array<Biquad2, kMaxStages> st;
    for (int s = 0; s < n; ++s)
        st[(size_t) s] = designMatchedBiquad (stageType (b.type, s), b.freq, stageGainFor (b.type, s, b.gain),
                                              stageQ (b.type, b.slope, b.q, s), sr, fo);
    for (int i = 0; i < count; ++i)
    {
        const double w = 2.0 * kPi * std::min ((double) freqs[i], 0.5 * sr) / sr;
        double m = 1.0;
        for (int s = 0; s < n; ++s) m *= biquadMag (st[(size_t) s], w);
        out[i] = m;
    }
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

// Detector filter for a dynamic band: band-pass for bells and tilt, low-pass / high-pass for shelves
inline Svf detectorSvf (int type, double f0, double q, double sr)
{
    if (type == LowShelf)  return designSvf (HighCut, f0, 0.0, 0.707, sr);
    if (type == HighShelf) return designSvf (LowCut,  f0, 0.0, 0.707, sr);
    return designSvf (BandPass, f0, 0.0, std::clamp (q, 0.3, 12.0), sr);
}

// Gain change of a dynamic band for a detector level 'envDb': soft knee (6 dB), a 2.5:1-like slope,
// never past 'range'.
inline float dynamicGainDb (float envDb, float threshDb, float rangeDb)
{
    if (std::abs (rangeDb) < 0.01f) return 0.0f;
    const float over = envDb - threshDb;
    float o;
    if (over <= -3.0f)     o = 0.0f;
    else if (over < 3.0f)  o = (over + 3.0f) * (over + 3.0f) / 12.0f;
    else                   o = over;
    const float amount = 0.6f * o;
    return rangeDb < 0.0f ? std::max (rangeDb, -amount) : std::min (rangeDb, amount);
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
        dynDb = 0.0f;
        env = 0.0f;
    }

    void reset()
    {
        for (auto& ch : state)
            for (auto& s : ch)
                s = {};
        for (auto& d : detState) d = {};
        lastDesignFreq = -1.0f;
    }

    void setTarget (const BandParams& p, float gainScale)
    {
        target = p;
        target.gain = std::clamp (p.gain * gainScale, -30.0f, 30.0f);
        target.dynRange = p.dynRange * gainScale;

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
        auto sameStructure = [this] { return target.type == active.type && target.slope == active.slope
                                             && target.placement == active.placement && target.matched == active.matched; };

        if (! sameStructure() && mix <= 0.0f)
        {
            active.type = target.type;
            active.slope = target.slope;
            active.placement = target.placement;
            active.matched = target.matched;
            curFreq = target.freq; curGain = target.gain; curQ = target.q;
            reset();
        }

        const float mixTarget = (target.on && sameStructure()) ? 1.0f : 0.0f;

        if (mix <= 0.0f && mixTarget <= 0.0f)
        {
            dynDb = 0.0f;
            env = 0.0f;
            return;
        }

        // Smooth frequency (in log domain), gain and Q
        curFreq = std::exp (std::log (curFreq) + smoothK * (std::log (std::max (target.freq, 1.0f)) - std::log (curFreq)));
        curGain += smoothK * (target.gain - curGain);
        curQ = std::exp (std::log (curQ) + smoothK * (std::log (std::max (target.q, 0.01f)) - std::log (curQ)));

        const bool dyn = target.dynOn && canBeDynamic (active.type) && std::abs (target.dynRange) > 0.01f;
        const float effGain = std::clamp (curGain + dynDb, -36.0f, 36.0f);

        const int stages = numStages (active.type, active.slope);
        if (std::abs (curFreq - lastDesignFreq) > 1.0e-4f * curFreq || std::abs (effGain - lastDesignGain) > 1.0e-4f
            || std::abs (curQ - lastDesignQ) > 1.0e-5f * curQ)
        {
            for (int i = 0; i < stages; ++i)
                coeffs[(size_t) i] = designStage (active, curFreq, effGain, curQ, i, sr);
            lastDesignFreq = curFreq; lastDesignGain = effGain; lastDesignQ = curQ;
        }

        if (dyn)
        {
            if (std::abs (curFreq - detFreq) > 1.0e-3f * curFreq || std::abs (curQ - detQ) > 1.0e-3f * curQ || detType != active.type)
            {
                detCoef = detectorSvf (active.type, curFreq, curQ, sr);
                detFreq = curFreq; detQ = curQ; detType = active.type;
            }
            if (target.dynAttack != lastAtk || target.dynRelease != lastRel)
            {
                lastAtk = target.dynAttack; lastRel = target.dynRelease;
                atkC = (float) std::exp (-1.0 / (std::max (0.05, (double) target.dynAttack) * 0.001 * sr));
                relC = (float) std::exp (-1.0 / (std::max (1.0, (double) target.dynRelease) * 0.001 * sr));
            }
        }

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
                {
                    if (dyn) follow (std::abs (detect (0, l)));
                    lOut = run (0, l, stages);
                }
            }
            else if (active.placement == Stereo)
            {
                if (dyn)
                {
                    const float dl = std::abs (detect (0, l));
                    const float dr = std::abs (detect (1, r));
                    follow (std::max (dl, dr));
                }
                lOut = run (0, l, stages);
                rOut = run (1, r, stages);
            }
            else
            {
                float mid  = 0.5f * (l + r);
                float side = 0.5f * (l - r);
                if (active.placement == Mid)
                {
                    if (dyn) follow (std::abs (detect (0, mid)));
                    mid = run (0, mid, stages);
                }
                else
                {
                    if (dyn) follow (std::abs (detect (1, side)));
                    side = run (1, side, stages);
                }
                lOut = mid + side;
                rOut = mid - side;
            }

            L[i] = l + m * (lOut - l);
            if (R != nullptr)
                R[i] = r + m * (rOut - r);
        }

        // dynamic gain for the next sub-block; the envelope carries attack / release,
        // a 2 ms glide keeps the coefficient moves smooth
        const float want = dyn ? dynamicGainDb (20.0f * std::log10 (env + 1.0e-9f), target.dynThresh, target.dynRange) : 0.0f;
        const float glide = 1.0f - (float) std::exp (-(double) n / ((dyn ? 0.002 : 0.02) * sr));
        dynDb += glide * (want - dynDb);
        if (std::abs (dynDb) < 1.0e-5f) dynDb = 0.0f;
        if (env < 1.0e-12f) env = 0.0f;
        if (! dyn) env = 0.0f;

        mix = mixEnd;
        if (mix <= 0.0f)
        {
            mix = 0.0f;
            reset();
        }
    }

    // Current gain change of the dynamic part (dB), for the display
    float dynamicDb() const { return dynDb; }

private:
    float run (int ch, float x, int stages)
    {
        for (int s = 0; s < stages; ++s)
            x = tick (coeffs[(size_t) s], state[(size_t) ch][(size_t) s], x);
        return x;
    }

    // two cascaded detector filters: the trigger hears the band's region, not loud notes an octave or more away
    inline float detect (int ch, float x)
    {
        return tick (detCoef, detState[(size_t) ch][1], tick (detCoef, detState[(size_t) ch][0], x));
    }

    inline void follow (float level)
    {
        env = level > env ? atkC * env + (1.0f - atkC) * level
                          : relC * env + (1.0f - relC) * level;
    }

    double sr = 44100.0;
    bool first = true;
    BandParams target, active;
    float curFreq = 1000.0f, curGain = 0.0f, curQ = 0.707f;
    float lastDesignFreq = -1.0f, lastDesignGain = 0.0f, lastDesignQ = 0.0f;
    float mix = 0.0f;
    std::array<Svf, kMaxStages> coeffs {};
    std::array<std::array<SvfState, kMaxStages>, 2> state {};

    // dynamics
    Svf detCoef;
    std::array<std::array<SvfState, 2>, 2> detState {};
    float detFreq = -1.0f, detQ = -1.0f; int detType = -1;
    float lastAtk = -1.0f, lastRel = -1.0f;
    float atkC = 0.0f, relC = 0.0f, env = 0.0f, dynDb = 0.0f;
};

//==============================================================================
// Static loudness estimate of an EQ curve: mean dB over 40 Hz..12 kHz on a log scale (equal weight per
// octave, like pink noise). Cuts are left out (removing rumble should not make the rest louder).
inline float autoGainDb (const std::array<BandParams, kNumBands>& bands, float gainScale, double sr)
{
    constexpr int kPoints = 48;
    float fs[kPoints];
    double mag[kPoints];
    for (int i = 0; i < kPoints; ++i)
        fs[i] = (float) (40.0 * std::pow (12000.0 / 40.0, (i + 0.5) / kPoints));
    double sum = 0.0;
    for (const auto& b0 : bands)
    {
        if (! b0.on || ! hasGain (b0.type)) continue;
        BandParams b = b0;
        b.gain = std::clamp (b0.gain * gainScale, -30.0f, 30.0f);
        bandMagnitudes (b, fs, kPoints, sr, mag);
        for (int i = 0; i < kPoints; ++i) sum += 20.0 * std::log10 (std::max (1.0e-6, mag[i]));
    }
    return (float) std::clamp (-sum / kPoints, -24.0, 24.0);
}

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
        for (auto& s : soloState) s = {};
        soloMix = 0.0f;
    }

    void setParams (const std::array<BandParams, kNumBands>& p, float gainScale, float outputDb)
    {
        for (int i = 0; i < kNumBands; ++i)
            bands[(size_t) i].setTarget (p[(size_t) i], gainScale);

        outTarget = std::pow (10.0f, outputDb / 20.0f);
        if (firstOut) { outGain = outTarget; firstOut = false; }
    }

    // Solo ("listen to") a band's region: -1 = off. Bells, notches and band-pass: band-pass at the band;
    // low shelf / low cut: what lies below the frequency; high shelf / high cut: what lies above.
    void setSolo (int band, const BandParams& b)
    {
        soloBand = band;
        if (band >= 0)
        {
            int t = BandPass;
            if (b.type == LowShelf || b.type == LowCut) t = HighCut;
            else if (b.type == HighShelf || b.type == HighCut) t = LowCut;
            const double q = t == BandPass ? std::clamp ((double) b.q, 0.5, 12.0) : 0.707;
            soloCoef = designSvf (t, b.freq, 0.0, q, sr);
        }
    }

    void process (float* L, float* R, int numSamples)
    {
        for (int start = 0; start < numSamples; start += 16)
        {
            const int len = std::min (16, numSamples - start);
            for (auto& b : bands)
                b.process (L + start, R != nullptr ? R + start : nullptr, len, smoothK);
        }

        const float soloTarget = soloBand >= 0 ? 1.0f : 0.0f;
        const float soloStep = 1.0f / (float) (0.01 * sr);

        for (int i = 0; i < numSamples; ++i)
        {
            outGain += std::clamp (outTarget - outGain, -outStep * outGain, outStep * outGain);
            float l = L[i] * outGain;
            float r = R != nullptr ? R[i] * outGain : 0.0f;

            if (soloMix > 0.0f || soloTarget > 0.0f)
            {
                soloMix += std::clamp (soloTarget - soloMix, -soloStep, soloStep);
                const float sl = tick (soloCoef, soloState[0], l);
                const float sR = R != nullptr ? tick (soloCoef, soloState[1], r) : 0.0f;
                l += soloMix * (sl - l);
                r += soloMix * (sR - r);
                if (soloMix <= 0.0f) { soloState[0] = {}; soloState[1] = {}; }
            }

            L[i] = l;
            if (R != nullptr) R[i] = r;
        }
    }

    const BandProcessor& band (int i) const { return bands[(size_t) i]; }

private:
    double sr = 44100.0;
    float smoothK = 0.1f, outStep = 0.001f;
    float outGain = 1.0f, outTarget = 1.0f;
    bool firstOut = true;
    std::array<BandProcessor, kNumBands> bands;

    int soloBand = -1;
    Svf soloCoef;
    float soloMix = 0.0f;
    std::array<SvfState, 2> soloState {};
};

} // namespace veq
