#pragma once

// Velvet Lagoon – DSP building blocks
//
//  * SincTable / DelayLine : 16-tap Kaiser-windowed sinc fractional delay (512 phases, coefficients
//    interpolated). Flat to within ~0.03 dB up to 20 kHz at 44.1/48 kHz for every fraction, so a
//    modulated tap keeps its top end (cubic/Hermite taps lose 2-4 dB at 20 kHz and the loss itself
//    wobbles with the LFO). The buffer is mirrored so a read never wraps inside the 16 taps.
//  * Smooth            : one-pole parameter smoother (per sample)
//  * SVF               : TPT state-variable filter (Simper), safe under per-sample modulation
//  * OnePoleAP         : first-order TPT all-pass (phaser stage)
//  * AdaaTanh          : first-order antiderivative anti-aliased soft clipper (BBD/OTA saturation)
//  * Compander         : 2:1 compressor / 1:2 expander pair around the BBD (NE570 style)

#include <array>
#include <cmath>
#include <cstdint>
#include <vector>
#include <algorithm>

namespace lg
{

constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;

inline float clampf (float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }
inline float flushDenorm (float x) { return std::abs (x) < 1.0e-20f ? 0.0f : x; }

//==============================================================================
struct SincTable
{
    static constexpr int kTaps = 16;          // taps -7 .. +8 around the integer read position
    static constexpr int kPhases = 512;
    // coef[p][k], plus delta to phase p+1 for linear coefficient interpolation
    alignas (16) float coef[kPhases + 1][kTaps];
    alignas (16) float delta[kPhases][kTaps];

    SincTable()
    {
        const double beta = 4.0;
        auto i0 = [] (double x)
        {
            double sum = 1.0, term = 1.0;
            for (int k = 1; k < 40; ++k) { term *= (x / (2.0 * k)) * (x / (2.0 * k)); sum += term; }
            return sum;
        };
        const double i0b = i0 (beta);
        for (int p = 0; p <= kPhases; ++p)
        {
            const double f = (double) p / (double) kPhases;   // fractional delay 0..1
            double sum = 0.0;
            double h[kTaps];
            for (int k = 0; k < kTaps; ++k)
            {
                const double x = (double) (k - (kTaps / 2 - 1)) - f;   // tap position relative to the read point
                const double s = std::abs (x) < 1.0e-12 ? 1.0 : std::sin (3.14159265358979323846 * x) / (3.14159265358979323846 * x);
                const double r = x / (kTaps * 0.5);
                const double w = std::abs (r) >= 1.0 ? 0.0 : i0 (beta * std::sqrt (1.0 - r * r)) / i0b;
                h[k] = s * w;
                sum += h[k];
            }
            for (int k = 0; k < kTaps; ++k) coef[p][k] = (float) (h[k] / sum);   // exact unity gain at DC
        }
        for (int p = 0; p < kPhases; ++p)
            for (int k = 0; k < kTaps; ++k) delta[p][k] = coef[p + 1][k] - coef[p][k];
    }

    static const SincTable& get() { static const SincTable t; return t; }
};

//==============================================================================
// Mirrored circular buffer: sample n is written at w and w + len so 16 contiguous taps are always valid.
class DelayLine
{
public:
    static constexpr int kMinDelay = SincTable::kTaps / 2 + 1;   // samples; newest tap must already be written

    void prepare (int maxDelaySamples)
    {
        len = std::max (64, maxDelaySamples + SincTable::kTaps + 4);
        buf.assign ((size_t) (2 * len), 0.0f);
        w = 0;
    }
    void reset() { std::fill (buf.begin(), buf.end(), 0.0f); w = 0; }
    int maxDelay() const { return len - SincTable::kTaps - 2; }

    inline void push (float x)
    {
        w = (w + 1 == len) ? 0 : w + 1;
        buf[(size_t) w] = x;
        buf[(size_t) (w + len)] = x;
    }

    // delay in samples (fractional), measured from the most recent pushed sample (d = 0 -> newest)
    inline float read (float d) const
    {
        d = clampf (d, (float) kMinDelay, (float) maxDelay());
        const float pos = (float) (w + len) - d;           // continuous index, >= 18
        const int i = (int) pos;
        const float frac = pos - (float) i;                 // evaluate the signal at i + frac
        int b = i - (SincTable::kTaps / 2 - 1);             // taps i-7 .. i+8
        if (b >= len) b -= len;
        const auto& T = SincTable::get();
        const float fp = frac * (float) SincTable::kPhases;
        int p = (int) fp;
        if (p >= SincTable::kPhases) p = SincTable::kPhases - 1;
        const float pf = fp - (float) p;
        const float* c = T.coef[p];
        const float* dc = T.delta[p];
        const float* s = buf.data() + b;
        float acc = 0.0f;
        for (int k = 0; k < SincTable::kTaps; ++k)
            acc += s[k] * (c[k] + pf * dc[k]);
        return acc;
    }

    // integer delay, no interpolation (used for latency-aligned dry signals)
    inline float readInt (int d) const
    {
        d = std::clamp (d, 0, len - 1);
        int i = w - d;
        if (i < 0) i += len;
        return buf[(size_t) i];
    }

private:
    std::vector<float> buf;
    int len = 64, w = 0;
};

//==============================================================================
struct Smooth
{
    float v = 0.0f, a = 0.0f;
    void setTime (float seconds, float sr) { a = 1.0f - std::exp (-1.0f / std::max (1.0e-4f, seconds * sr)); }
    void snap (float x) { v = x; }
    inline float next (float target) { v += (target - v) * a; return v; }
};

//==============================================================================
// Simper TPT SVF, coefficients settable per sample.
struct SVF
{
    float g = 0.1f, k = 1.41421356f, a1 = 0, a2 = 0, a3 = 0;
    float ic1 = 0, ic2 = 0;
    void set (float hz, float sr, float q = 0.70710678f)
    {
        hz = clampf (hz, 5.0f, sr * 0.49f);
        g = std::tan (kPi * hz / sr);
        k = 1.0f / q;
        a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    void reset() { ic1 = ic2 = 0.0f; }
    inline void tick (float x, float& lp, float& bp, float& hp)
    {
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1; ic2 = 2.0f * v2 - ic2;   // denormals: FTZ/DAZ set by the processor
        lp = v2; bp = v1; hp = x - k * v1 - v2;
    }
    inline float lp (float x) { float l, b, h; tick (x, l, b, h); return l; }
    inline float hp (float x) { float l, b, h; tick (x, l, b, h); return h; }
};

//==============================================================================
struct OnePoleAP
{
    float s = 0.0f;
    inline float process (float x, float G)   // G = g / (1 + g)
    {
        const float v = (x - s) * G;
        const float lp = v + s;
        s = lp + v;
        return 2.0f * lp - x;
    }
};

// One-pole low-pass with direct coefficient
struct OnePole
{
    float z = 0.0f;
    inline float lp (float x, float a) { z = x + (z - x) * a; return z; }
};

//==============================================================================
// f(x) = tanh(s (x + b)) / s - tanh(s b) / s        (unity small-signal gain at x=0, slight asymmetry)
// First-order ADAA: y = (F(x) - F(x1)) / (x - x1)
struct AdaaTanh
{
    float x1 = 0.0f;
    static inline double logcosh (double u)
    {
        const double a = std::abs (u);
        return a > 15.0 ? a - 0.69314718055994531 : std::log (std::cosh (u));
    }
    inline float process (float x, float s, float b)
    {
        const double sd = (double) s, bd = (double) b;
        const double off = std::tanh (sd * bd) / sd;
        const double dx = (double) x - (double) x1;
        double y;
        if (std::abs (dx) < 1.0e-5)
        {
            const double xm = 0.5 * ((double) x + (double) x1);
            y = std::tanh (sd * (xm + bd)) / sd - off;
        }
        else
        {
            auto F = [&] (double u) { return logcosh (sd * (u + bd)) / (sd * sd) - off * u; };
            y = (F ((double) x) - F ((double) x1)) / dx;
        }
        x1 = x;
        return (float) y;
    }
    void reset() { x1 = 0.0f; }
};

//==============================================================================
// 2x polyphase IIR half-band (8 coefficients, transition 0.05: flat to 21.6 kHz at 48 kHz, >100 dB image
// rejection). Coefficients from the elliptic half-band design of L. de Soras (HIIR), computed offline.
struct HalfBand2x
{
    static constexpr int kC = 8;
    static constexpr float c[kC] { 0.035832788431062107f, 0.1340901419430669f, 0.2720401433964576f, 0.42432487127186852f,
                                   0.57205719723570025f, 0.70629214213863944f, 0.82712476199732399f, 0.94150309417375511f };
    struct Chain
    {
        float x1[kC / 2] {}, y1[kC / 2] {};
        inline float run (float x, int first)
        {
            for (int k = 0; k < kC / 2; ++k)
            {
                const float y = c[first + 2 * k] * (x - y1[k]) + x1[k];
                x1[k] = x; y1[k] = y;
                x = y;
            }
            return x;
        }
        void reset() { for (int k = 0; k < kC / 2; ++k) x1[k] = y1[k] = 0.0f; }
    };
    Chain upA, upB, dnA, dnB;
    float prevOdd = 0.0f;
    void reset() { upA.reset(); upB.reset(); dnA.reset(); dnB.reset(); prevOdd = 0.0f; }
    inline void up (float x, float& even, float& odd) { even = upA.run (x, 0); odd = upB.run (x, 1); }
    inline float down (float even, float odd)
    {
        const float y = 0.5f * (dnA.run (even, 0) + dnB.run (prevOdd, 1));
        prevOdd = odd;
        return y;
    }
};

//==============================================================================
// 2x oversampled ADAA soft clipper. The half-band filters always run (constant phase), the clipper only
// when drive > 0, so turning VINTAGE up from 0 never jumps.
struct SatOS
{
    HalfBand2x hb;
    float x1 = 0.0f, F1 = 0.0f;
    float s1 = -1.0f, b1 = 0.0f, off1 = 0.0f;
    void reset() { hb.reset(); x1 = 0.0f; F1 = 0.0f; s1 = -1.0f; }
    static inline float logcosh (float u)
    {
        const float a = std::abs (u);
        return a + std::log1p (std::exp (-2.0f * a)) - 0.693147180559945f;
    }
    inline float F (float u, float s, float b, float off) const { return logcosh (s * (u + b)) / (s * s) - off * u; }
    inline float clip (float x, float s, float b)
    {
        if (s > s1 || s < s1 || b > b1 || b < b1) { off1 = std::tanh (s * b) / s; F1 = F (x1, s, b, off1); s1 = s; b1 = b; }
        const float dx = x - x1;
        const float Fx = F (x, s, b, off1);
        float y;
        if (std::abs (dx) < 2.0e-4f) y = std::tanh (s * (0.5f * (x + x1) + b)) / s - off1;
        else y = (Fx - F1) / dx;
        x1 = x; F1 = Fx;
        return y;
    }
    inline float process (float x, float s, float b, bool active)
    {
        float e, o;
        hb.up (x, e, o);
        if (active) { e = clip (e, s, b); o = clip (o, s, b); }
        else { x1 = o; s1 = -1.0f; }
        return hb.down (e, o);
    }
};

//==============================================================================
// 2:1 compressor before the delay line, 1:2 expander after it (around the "BBD"). Both share the same
// reference so the pair is transparent for steady signals; noise injected in between is pushed down
// when the signal is quiet and rises with it ("breathing"), which is how companded analog choruses
// behave.
struct Compander
{
    float envC = 0.0f, envE = 0.0f, atk = 0.0f, rel = 0.0f;
    static constexpr float ref = 0.25f;           // -12 dBFS
    static constexpr float floorLevel = 0.004f;   // max ~ 18 dB compressor gain
    void prepare (float sr)
    {
        atk = 1.0f - std::exp (-1.0f / (0.004f * sr));
        rel = 1.0f - std::exp (-1.0f / (0.040f * sr));
    }
    void reset() { envC = envE = 0.0f; }
    inline float compress (float x)
    {
        // feedback-type 2:1 (NE570): gain from the output envelope
        const float g = std::sqrt (ref / std::max (envC, floorLevel)) ;
        const float gl = std::min (g, std::sqrt (ref / floorLevel));
        const float y = x * std::min (gl, 8.0f);
        const float a = std::abs (y);
        envC += (a - envC) * (a > envC ? atk : rel);
        envC = flushDenorm (envC);
        return y;
    }
    inline float expand (float x)
    {
        const float a = std::abs (x);
        envE += (a - envE) * (a > envE ? atk : rel);
        envE = flushDenorm (envE);
        return x * std::min (4.0f, envE / ref);
    }
};

//==============================================================================
// Fast tiny PRNG (xorshift32) with an approximately gaussian output (sum of 4 uniforms).
struct Noise
{
    uint32_t s = 0x9e3779b9u;
    inline float uni()
    {
        s ^= s << 13; s ^= s >> 17; s ^= s << 5;
        return (float) (s >> 8) * (1.0f / 8388608.0f) - 1.0f;   // -1..1
    }
    inline float gauss() { return 0.70711f * (uni() + uni()); }   // triangular pdf, rms 0.577 (same as one uniform)
};

//==============================================================================
// LFO shapes on phase 0..1 (output -1..1)
inline float lfoTri (float ph) { return 4.0f * std::abs (ph - 0.5f) - 1.0f; }     // +1 at ph 0, -1 at 0.5
// fast sin(2 pi x) for LFOs (max error ~0.001, smooth derivative)
inline float fastSin2Pi (float x)           // x >= -0.5
{
    x -= (float) (int) (x + 0.5f);              // -0.5 .. 0.5
    float y = 8.0f * x - 16.0f * x * std::abs (x);
    return 0.225f * (y * std::abs (y) - y) + y;
}
inline float lfoSin (float ph) { return fastSin2Pi (ph + 0.25f); }               // cos: same phase reference as tri
inline float lfoRound (float ph)
{
    // soft-clipped sine (tanh(2 sin)/tanh(2)): flatter tops, like the slow LFO of some rack choruses
    static const float n = 1.0f / std::tanh (1.8f);
    return std::tanh (1.8f * std::cos (kTwoPi * ph)) * n;
}

} // namespace lg
