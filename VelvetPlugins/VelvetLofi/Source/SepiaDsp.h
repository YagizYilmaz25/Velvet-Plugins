#pragma once

// Velvet Sepia (formerly Velvet Lofi) – DSP engine, version 2
//
// Signal path (per channel):
//   input gain
//   -> CRUSH   sample & hold at RATE (with JITTER), bit depth; five colours:
//              Sampler (filtered both sides, like an old 12-bit sampler), Raw (no filters, all the
//              aliasing), Vintage 12-Bit (no input filter, converter bit errors, soft output filter),
//              Clean (steep anti-alias and image filters), Companded (mu-law, gritty but quiet).
//              The steps of the hold are band-limited (BLEP) in every colour but Raw, so they do not
//              fold back at the host rate: what you hear is the sampler, not a digital side effect.
//   -> TAPE    4x / 2x oversampled: record pre-emphasis -> asymmetric saturation (first-order ADAA)
//              -> de-emphasis; then AGE (high-frequency loss), head bump, low-frequency loss of small
//              heads. Seven tape types change these voices.
//   -> VINYL   tracing distortion of a worn groove (oversampled) and inner-groove HF loss (WEAR)
//   -> TRANSPORT  wow, flutter, scrape flutter, record warp, azimuth: one modulated delay line read
//              with a 24-tap windowed-sinc interpolator; DROPOUTS (level and treble loss)
//   -> SPACE   room, spring or chamber
//   -> NOISE   hiss (voiced by the tape type / 78 rpm), rumble, mains hum, crackle, pops,
//              rotation ticks and fine dust; FOLLOW (gate), DUCK, fades out when the transport stops
//   -> TONE    low cut, high cut (12 or 24 dB/oct), tilt -> WIDTH -> MIX -> OUTPUT
//
// Latency is fixed (kBaseDelayMs) at every setting and sample rate; the dry path is delayed by the
// same amount and the wet path's own delays (oversampling, BLEP) are subtracted from the transport
// delay, so MIX never comb-filters. Every continuous control is smoothed per sample, every switch
// crossfades. No allocation and no locks in process().

#include <juce_dsp/juce_dsp.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

#include "SepiaSpace.h"
#include "SepiaOversampler.h"

namespace vlofi
{

constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 2.0f * kPi;

constexpr float kBaseDelayMs  = 7.0f;   // reported latency (same as version 1)
constexpr float kMaxWowMs     = 5.0f;   // wow depth at 100 % (at the default 0.55 Hz)
constexpr float kMaxFlutterMs = 0.14f;  // flutter depth at 100 % (at the default 7.3 Hz)
constexpr float kDefWowHz     = 0.55f;
constexpr float kDefFlutHz    = 7.3f;

inline float clampf (float x, float lo, float hi) { return std::min (hi, std::max (lo, x)); }
inline float dbToGain (float db) { return std::exp (db * 0.11512925f); }
inline float lerpf (float a, float b, float t) { return a + (b - a) * t; }

// sin (2 pi ph) for ph in [0, 1): parabola with one correction step, max error ~0.001 (for LFOs only)
inline float fastSin2pi (float ph)
{
    const float x = ph < 0.5f ? 2.0f * ph : 2.0f * ph - 2.0f;   // sin (pi x), x in [-1, 1)
    const float y = 4.0f * x * (1.0f - std::abs (x));
    return 0.225f * (y * std::abs (y) - y) + y;
}
inline float wrap01 (float ph) { return ph - std::floor (ph); }

// log2 for envelopes and meters (error < 0.01, i.e. < 0.06 dB)
inline float fastLog2 (float x)
{
    union { float f; uint32_t i; } v { std::max (x, 1.0e-30f) };
    const float e = (float) ((int) ((v.i >> 23) & 255u) - 127);
    v.i = (v.i & 0x007FFFFFu) | 0x3F800000u;   // mantissa in [1, 2)
    const float m = v.f;
    return e - 1.7417939f + (2.8212026f + (-1.4699568f + (0.44717955f - 0.056570851f * m) * m) * m) * m;
}
inline float fastDb (float x) { return 6.0205999f * fastLog2 (x); }

//==============================================================================
struct Rng
{
    uint32_t s = 1;
    explicit Rng (uint32_t seed = 1) : s (seed != 0 ? seed : 1) {}
    inline uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    inline float uni() { return (float) (next() >> 8) * (1.0f / 16777216.0f); }   // [0, 1)
    inline float bip() { return uni() * 2.0f - 1.0f; }                           // [-1, 1)
};

// Simper / Zavalishin TPT state-variable filter
struct Svf
{
    float a1 = 0, a2 = 0, a3 = 0, k = 1.41421356f, ic1 = 0, ic2 = 0;
    float lpOut = 0, bpOut = 0, hpOut = 0;

    void set (float hz, float q, float fs)
    {
        const float fc = clampf (hz, 5.0f, 0.49f * fs);
        const float g = std::tan (kPi * fc / fs);
        k = 1.0f / std::max (0.05f, q);
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
    void reset() { ic1 = ic2 = 0.0f; lpOut = bpOut = hpOut = 0.0f; }

    inline void tick (float v0)
    {
        const float v3 = v0 - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        lpOut = v2; bpOut = v1; hpOut = v0 - k * v1 - v2;
    }
    inline float lp (float x) { tick (x); return lpOut; }
    inline float hp (float x) { tick (x); return hpOut; }
    inline float bp (float x) { tick (x); return bpOut; }
    // peak of +gain at the centre frequency (bell made from the normalised band-pass)
    inline float bell (float x, float gainLin) { tick (x); return x + (gainLin - 1.0f) * k * bpOut; }
};

struct OnePole
{
    float a = 0.0f, z = 0.0f;
    void set (float hz, float fs) { a = std::exp (-kTwoPi * clampf (hz, 0.01f, 0.45f * fs) / fs); }
    inline float lp (float x) { z = x + (z - x) * a; return z; }
    inline float hp (float x) { return x - lp (x); }
    void reset() { z = 0.0f; }
};

// First-order shelf (s + a) / (s + b) * (b / a): DC gain 1, HF gain b / a.
// The inverse filter is the same with a and b swapped, so pre- and de-emphasis cancel exactly.
struct Shelf1
{
    float b0 = 1, b1 = 0, a1 = 0, z = 0;
    void set (float zeroHz, float poleHz, float fs)
    {
        const float K = 2.0f * fs;
        const float a = kTwoPi * zeroHz, b = kTwoPi * poleHz;
        const float n = b / a;
        b0 = (K + a) * n / (K + b);
        b1 = (a - K) * n / (K + b);
        a1 = (b - K) / (K + b);
    }
    // high shelf of `db` dB centred at hz (geometric middle of zero and pole)
    void setHighShelf (float hz, float db, float fs, bool inverse)
    {
        const float r = std::sqrt (dbToGain (db));
        const float zHz = hz / r, pHz = hz * r;
        if (inverse) set (pHz, zHz, fs); else set (zHz, pHz, fs);
    }
    inline float process (float x)
    {
        const float y = b0 * x + z;
        z = b1 * x - a1 * y;
        return y;
    }
    void reset() { z = 0.0f; }
};

// Linear ramp to a target (per-sample smoothing of knob values)
struct Ramp
{
    float cur = 0.0f, target = 0.0f, step = 0.0f;
    int left = 0, len = 1;
    void prepare (float fs, float seconds) { len = std::max (1, (int) (fs * seconds)); }
    void snap (float v) { cur = target = v; left = 0; step = 0.0f; }
    void snap() { snap (target); }
    // value after n more steps (without moving)
    inline float peek (int n) const { return left > n ? cur + step * (float) n : target; }
    void setTarget (float v)
    {
        if (std::abs (v - target) < 1.0e-9f) return;
        target = v;
        left = len;
        step = (target - cur) / (float) len;
    }
    inline float next()
    {
        if (left > 0) { cur += step; if (--left == 0) cur = target; }
        return cur;
    }
};

// Smooth random curve: a new random target every [minSec, maxSec], cosine-interpolated
struct RandomWalk
{
    Rng rng;
    float from = 0.0f, to = 0.0f, phase = 1.0f, inc = 0.01f;
    float minSec = 1.0f, maxSec = 2.0f, fs = 44100.0f;

    void prepare (float sampleRate, float mn, float mx, uint32_t seed)
    {
        fs = sampleRate; minSec = mn; maxSec = mx; rng = Rng (seed);
        from = to = 0.0f; phase = 1.0f;
    }
    inline float next (float timeScale = 1.0f)
    {
        phase += inc;
        if (phase >= 1.0f)
        {
            phase -= 1.0f;
            from = to;
            to = rng.bip();
            inc = 1.0f / (fs * timeScale * (minSec + (maxSec - minSec) * rng.uni()));
        }
        const float w = phase * phase * (3.0f - 2.0f * phase);
        return from + (to - from) * w;
    }
};

//==============================================================================
// 24-tap Kaiser-windowed sinc fractional delay (512 phases, linear between phases)
struct SincTable
{
    static constexpr int kTaps = 24, kHalf = 12, kPhases = 512;
    std::vector<float> w;   // (kPhases + 1) * kTaps

    SincTable()
    {
        w.resize ((size_t) ((kPhases + 1) * kTaps));
        const double beta = 7.0, cutoff = 0.48;   // 0.48 of the sample rate: flat to ~20 kHz at 44.1 kHz
        auto bessel0 = [] (double x)
        {
            double sum = 1.0, term = 1.0;
            for (int k = 1; k < 40; ++k) { term *= (x / (2.0 * k)) * (x / (2.0 * k)); sum += term; }
            return sum;
        };
        const double i0b = bessel0 (beta);
        for (int p = 0; p <= kPhases; ++p)
        {
            const double t = (double) p / kPhases;
            double sum = 0.0;
            for (int j = 0; j < kTaps; ++j)
            {
                // tap j multiplies sample (i - (kHalf - 1) + j); its distance from the read point
                const double x = (double) (j - (kHalf - 1)) - t;
                const double sincv = std::abs (x) < 1.0e-9 ? 2.0 * cutoff
                                                           : std::sin (2.0 * 3.14159265358979 * cutoff * x) / (3.14159265358979 * x);
                const double r = x / (double) kHalf;
                const double win = std::abs (r) >= 1.0 ? 0.0 : bessel0 (beta * std::sqrt (1.0 - r * r)) / i0b;
                w[(size_t) (p * kTaps + j)] = (float) (sincv * win);
                sum += sincv * win;
            }
            for (int j = 0; j < kTaps; ++j) w[(size_t) (p * kTaps + j)] = (float) (w[(size_t) (p * kTaps + j)] / sum);
        }
    }
    static const SincTable& get() { static const SincTable t; return t; }
};

// Band-limited step residual (for the sample & hold steps), +-kHalf samples
struct BlepTable
{
    static constexpr int kHalf = 8, kRes = 64, kLen = 2 * kHalf * kRes + 1;
    std::vector<float> r;   // residual at t = -kHalf .. +kHalf in steps of 1 / kRes

    BlepTable()
    {
        r.resize ((size_t) kLen);
        const double cutoff = 0.45, beta = 7.5;
        auto bessel0 = [] (double x)
        {
            double sum = 1.0, term = 1.0;
            for (int k = 1; k < 40; ++k) { term *= (x / (2.0 * k)) * (x / (2.0 * k)); sum += term; }
            return sum;
        };
        const double i0b = bessel0 (beta);
        // integrate the windowed sinc impulse finely, then sample the running sum
        const int sub = 16;
        const int n = (kLen - 1) * sub;
        std::vector<double> h ((size_t) n + 1);
        double total = 0.0;
        for (int i = 0; i <= n; ++i)
        {
            const double t = -kHalf + (double) i / (kRes * sub);
            const double sincv = std::abs (t) < 1.0e-12 ? 2.0 * cutoff : std::sin (2.0 * 3.14159265358979 * cutoff * t) / (3.14159265358979 * t);
            const double rr = t / kHalf;
            const double win = std::abs (rr) >= 1.0 ? 0.0 : bessel0 (beta * std::sqrt (1.0 - rr * rr)) / i0b;
            h[(size_t) i] = sincv * win;
            total += h[(size_t) i];
        }
        double acc = 0.0;
        for (int i = 0; i <= n; ++i)
        {
            acc += h[(size_t) i];
            if (i % sub == 0)
            {
                const double t = -kHalf + (double) i / (kRes * sub);
                const double step = acc / total;
                r[(size_t) (i / sub)] = (float) (step - (t >= 0.0 ? 1.0 : 0.0));
            }
        }
        r.front() = 0.0f; r.back() = 0.0f;
    }
    inline float at (float t) const   // t in samples, |t| < kHalf
    {
        const float x = (t + (float) kHalf) * (float) kRes;
        const int i = (int) x;
        if (i < 0 || i >= kLen - 1) return 0.0f;
        const float f = x - (float) i;
        return r[(size_t) i] + f * (r[(size_t) i + 1] - r[(size_t) i]);
    }
    static const BlepTable& get() { static const BlepTable t; return t; }
};

//==============================================================================
// Tape types ("voices"). Classic is exactly the version 1 tape.
struct TapeVoice
{
    float bumpHz, bumpQ, bumpScale, bumpBase;   // head bump: gain = 1 + scale * (base + (1 - base) * age)
    float hfBase, hfPow;                        // AGE high-frequency loss: hfBase * hfPow ^ age
    float emphDb, emphHz;                       // record pre-emphasis around the saturator
    float driveDb, biasScale;                   // how early it saturates, how asymmetric
    float hissDb, hissHp, hissLp;               // hiss level offset and colour
    float scrape;                               // scrape flutter (fast, noisy)
    float lowLossHz;                            // low-frequency loss of small heads
    float flutterScale;                         // flutter depth of this transport
    float v1Top;                                // 1 = the gentle top-end roll-off of version 1's tape
};

inline const std::array<TapeVoice, 7>& tapeVoices()
{
    static const std::array<TapeVoice, 7> v { {
        //  bumpHz  Q    scale base   hfBase  pow    emph  emphHz drive bias  hiss  hissHp hissLp scrape lowLoss flut  v1Top
        {   85.0f, 0.9f, 0.5f, 0.0f, 20000.0f, 0.175f, 0.0f, 3000.0f, 0.0f, 1.0f,  0.0f, 1800.0f, 9000.0f, 0.0f,   5.0f, 1.0f , 1.0f },  // Classic
        {   70.0f, 1.0f, 0.6f, 0.25f, 15000.0f, 0.30f, 6.0f, 3200.0f, 2.0f, 1.2f,  4.0f, 2200.0f, 12000.0f, 0.45f, 28.0f, 1.0f , 0.0f }, // Ferric Cassette
        {   65.0f, 1.0f, 0.5f, 0.2f, 17500.0f, 0.32f, 4.0f, 4000.0f, 0.5f, 0.85f, -2.0f, 2600.0f, 14000.0f, 0.3f,  25.0f, 0.9f , 0.0f }, // Chrome Cassette
        {   55.0f, 1.3f, 0.55f, 0.35f, 22000.0f, 0.42f, 2.0f, 6000.0f, -1.0f, 0.6f, -8.0f, 700.0f, 16000.0f, 0.15f,  8.0f, 0.5f , 0.0f }, // Studio Reel 15 ips
        {   38.0f, 1.2f, 0.6f, 0.35f, 18000.0f, 0.32f, 4.0f, 4500.0f, 1.0f, 0.9f,  -4.0f, 1000.0f, 14000.0f, 0.2f,  6.0f, 0.7f , 0.0f }, // Reel 7.5 ips
        {  100.0f, 0.8f, 0.4f, 0.2f, 11000.0f, 0.36f, 5.0f, 2500.0f, 2.0f, 1.4f,   5.0f, 1500.0f, 9000.0f, 0.6f,  40.0f, 1.3f , 0.0f }, // Video Tape
        {  140.0f, 0.7f, 0.3f, 0.3f,  6500.0f, 0.45f, 6.0f, 2000.0f, 4.0f, 1.6f,   8.0f, 900.0f, 6000.0f, 1.0f, 180.0f, 1.6f , 0.0f }, // Pocket Recorder
    } };
    return v;
}

inline TapeVoice lerpVoice (const TapeVoice& a, const TapeVoice& b, float t)
{
    TapeVoice v;
    const float* pa = &a.bumpHz;
    const float* pb = &b.bumpHz;
    float* pv = &v.bumpHz;
    for (int i = 0; i < (int) (sizeof (TapeVoice) / sizeof (float)); ++i)
        pv[i] = pa[i] + (pb[i] - pa[i]) * t;
    return v;
}

//==============================================================================
struct Params
{
    // modules
    bool tapeOn = true, vinylOn = true, crushOn = false, spaceOn = false;
    int  crushMode = 0;      // 0 Sampler, 1 Raw, 2 Vintage 12-Bit, 3 Clean, 4 Companded
    int  tapeType = 0;       // see tapeVoices()
    int  rpm = 0;            // 0 = 33, 1 = 45, 2 = 78
    int  humFreq = 0;        // 0 = 50 Hz, 1 = 60 Hz
    int  spaceType = 0;      // 0 Room, 1 Spring, 2 Chamber
    bool slope24 = false;
    bool stopNoise = true;   // fade the noise out while the host transport is stopped
    bool hostStopped = false;
    // tape (0..1 unless noted)
    float saturation = 0.3f, wow = 0.25f, flutter = 0.2f, age = 0.3f;
    float wowRateHz = kDefWowHz, flutterRateHz = kDefFlutHz, dropouts = 0.0f, azimuth = 0.0f;
    // vinyl / noise
    float crackle = 0.25f, hiss = 0.15f, rumble = 0.1f, follow = 0.0f;
    float crackleSize = 0.5f, wear = 0.0f, warp = 0.0f, hum = 0.0f, duck = 0.0f;
    // crush
    float bits = 12.0f, rateHz = 26000.0f, jitter = 0.0f;
    // space
    float spaceDecay = 1.0f, spaceTone = 0.5f, spaceMix = 0.25f;
    // tone / output
    float lowCutHz = 40.0f, highCutHz = 12000.0f, tilt = 0.0f, width = 1.0f, mix = 1.0f, outputDb = 0.0f;
    float inputDb = 0.0f, magnitude = 1.0f, flux = 0.0f;
};

struct Meters
{
    float inPeak = 0.0f, outPeak = 0.0f, cents = 0.0f;
    int clicks = 0;          // crackle events in this block
};

//==============================================================================
// Asymmetric tape-style saturation with first-order anti-derivative anti-aliasing
struct TapeSaturator
{
    // f(x) = tanh(x + b) - tanh(b), first-order ADAA. With u = x + b the antiderivative is
    // log cosh u - tanh(b) x = |u| + g(|u|) - ln 2 - tanh(b) x, g(a) = log1p (exp (-2a)) in (0, ln 2].
    // The difference quotient is formed from the parts: |u| - |u1| is exact (+-dx when u and u1 have the
    // same sign), so only the small g term is subtracted and the result stays accurate in float.
    float x1 = 0.0f, u1 = 0.0f, g1 = 0.0f, bias1 = 1.0e9f;
    bool primed = false;

    static inline float g (float a)
    {
        const float e = std::exp (-2.0f * a);
        return a > 8.0f ? e : std::log1p (e);
    }
    void reset() { x1 = 0.0f; u1 = 0.0f; g1 = 0.0f; bias1 = 1.0e9f; primed = false; }

    inline float process (float x, float bias, float tb)
    {
        const float u = x + bias;
        if (! primed) { primed = true; x1 = x; u1 = u; bias1 = bias; g1 = g (std::abs (u)); return std::tanh (u) - tb; }
        if (std::abs (bias - bias1) > 0.0f) { u1 = x1 + bias; g1 = g (std::abs (u1)); bias1 = bias; }
        const float dx = x - x1;
        const float gu = g (std::abs (u));
        float y;
        if (std::abs (dx) < 2.0e-3f)
            y = std::tanh (0.5f * (u + u1)) - tb;
        else
        {
            const float dAbs = ((u >= 0.0f) == (u1 >= 0.0f)) ? (u >= 0.0f ? dx : -dx) : std::abs (u) - std::abs (u1);
            y = (dAbs + (gu - g1)) / dx - tb;
        }
        x1 = x; u1 = u; g1 = gu;
        return y;
    }
};

//==============================================================================
// Uneven speed: returns the delay deviation (ms) for both channels
struct Transport
{
    float fs = 44100.0f;
    float wowPh = 0.0f, flutPh = 0.25f, flut2Ph = 0.6f, rotPh = 0.0f;
    float wowPhR = 0.31f, flutPhR = 0.71f, flut2PhR = 0.13f;
    RandomWalk wowDrift, wowRate, flutNoise, wowDriftR, flutNoiseR, azWalk;
    OnePole scrapeLp, scrapeLp2, scrapeLpR;
    Rng scrapeRng { 0x5C2A9Eu };
    float nScale = 1.0f;

    void prepare (float sampleRate)
    {
        fs = sampleRate;
        nScale = std::sqrt (fs / 48000.0f);   // filtered white noise: same level at every sample rate
        wowPh = 0.0f; flutPh = 0.25f; flut2Ph = 0.6f; rotPh = 0.0f;
        wowPhR = 0.31f; flutPhR = 0.71f; flut2PhR = 0.13f;
        wowDrift.prepare (fs, 0.9f, 2.4f, 0x1234567u);
        wowRate.prepare  (fs, 2.0f, 5.0f, 0x2345671u);
        flutNoise.prepare (fs, 0.035f, 0.09f, 0x3456712u);
        wowDriftR.prepare (fs, 0.8f, 2.6f, 0x7654321u);
        flutNoiseR.prepare (fs, 0.03f, 0.1f, 0x6543217u);
        azWalk.prepare (fs, 1.5f, 4.0f, 0x0A21A7u);
        scrapeLp.set (120.0f, fs); scrapeLp2.set (120.0f, fs); scrapeLpR.set (140.0f, fs);
        scrapeLp.reset(); scrapeLp2.reset(); scrapeLpR.reset();
        scrapeRng = Rng (0x5C2A9Eu);
    }

    struct In
    {
        float wow, wowHz, flutter, flutHz, scrape, warp, rotHz, azimuth, wowFlux;
    };

    inline void next (const In& p, float& devL, float& devR)
    {
        // wow: slow sine (its speed wanders) + slower random drift
        const float wr = p.wowHz * (1.0f + 0.25f * wowRate.next());
        wowPh  += wr / fs;            if (wowPh  >= 1.0f) wowPh  -= 1.0f;
        wowPhR += wr * 1.07f / fs;    if (wowPhR >= 1.0f) wowPhR -= 1.0f;
        const float driftScale = kDefWowHz / std::max (0.05f, p.wowHz);   // drift speed follows the wow rate
        const float w  = clampf (0.65f * fastSin2pi (wowPh)  + 0.45f * wowDrift.next (driftScale), -1.0f, 1.0f);
        const float depthW = p.wow * kMaxWowMs * std::min (1.0f, kDefWowHz / std::max (0.05f, p.wowHz)) * p.wowFlux;

        // flutter: capstan + a faster component + noise; depth keeps the same pitch deviation at any rate
        const float fr = p.flutHz;
        const float ts = kDefFlutHz / std::max (0.5f, fr);
        flutPh   += fr / fs;                       if (flutPh   >= 1.0f) flutPh   -= 1.0f;
        flut2Ph  += fr * (13.1f / kDefFlutHz) / fs; if (flut2Ph  >= 1.0f) flut2Ph  -= 1.0f;
        const float f = 0.55f * fastSin2pi (flutPh) + 0.2f * fastSin2pi (flut2Ph) + 0.25f * flutNoise.next (ts);
        const float depthF = p.flutter * kMaxFlutterMs * ts;

        // scrape flutter: band-limited noise around 100 Hz (tape rubbing on the heads)
        const float sn = scrapeLp2.lp (scrapeLp.lp (scrapeRng.bip()));
        const float scrapeMs = p.scrape * p.flutter * 0.05f * sn * nScale;

        // record warp: once per revolution, not a pure sine
        rotPh += p.rotHz / fs; if (rotPh >= 1.0f) rotPh -= 1.0f;
        const float warpShape = fastSin2pi (rotPh) + 0.22f * fastSin2pi (wrap01 (2.0f * rotPh + 0.1114f));
        const float warpMs = p.warp * 1000.0f * 0.0085f / (kTwoPi * std::max (0.3f, p.rotHz)) * warpShape / 1.1f;

        devL = depthW * w + depthF * f + scrapeMs + warpMs;
        devR = devL;

        if (p.azimuth > 0.0f)
        {
            // the right channel's tape path wobbles on its own; azimuth error offsets the timing
            const float wR = clampf (0.65f * fastSin2pi (wowPhR) + 0.45f * wowDriftR.next (driftScale), -1.0f, 1.0f);
            flutPhR  += fr * 1.03f / fs;                       if (flutPhR  >= 1.0f) flutPhR  -= 1.0f;
            flut2PhR += fr * 1.03f * (13.1f / kDefFlutHz) / fs; if (flut2PhR >= 1.0f) flut2PhR -= 1.0f;
            const float fR = 0.55f * fastSin2pi (flutPhR) + 0.2f * fastSin2pi (flut2PhR) + 0.25f * flutNoiseR.next (ts);
            const float snR = scrapeLpR.lp (scrapeRng.bip());
            const float indep = depthW * wR + depthF * fR + p.scrape * p.flutter * 0.05f * snR * nScale + warpMs;
            const float k = 0.7f * p.azimuth;
            devR = devL + k * (indep - devL);
            const float off = p.azimuth * (0.07f + 0.05f * azWalk.next());
            devL += 0.5f * off;
            devR -= 0.5f * off;
        }
        else
        {
            // keep the right-channel generators running so switching azimuth on is smooth
            wowDriftR.next (driftScale); flutNoiseR.next (ts); azWalk.next();
            flutPhR  += fr * 1.03f / fs;                       if (flutPhR  >= 1.0f) flutPhR  -= 1.0f;
            flut2PhR += fr * 1.03f * (13.1f / kDefFlutHz) / fs; if (flut2PhR >= 1.0f) flut2PhR -= 1.0f;
            scrapeLpR.lp (scrapeRng.bip());
        }
    }
};

//==============================================================================
// Tape dropouts: random short level dips with treble loss (tape lifting off the head)
struct Dropouts
{
    float fs = 48000.0f, env = 0.0f, target = 0.0f, attack = 0.0f, release = 0.0f;
    float envR = 0.0f, targetR = 0.0f;
    int holdLeft = 0, holdLeftR = 0;
    Rng rng { 0xD209u };

    void prepare (float sampleRate)
    {
        fs = sampleRate;
        attack = std::exp (-1.0f / (0.004f * fs));
        release = std::exp (-1.0f / (0.025f * fs));
        reset();
    }
    void reset() { env = target = envR = targetR = 0.0f; holdLeft = holdLeftR = 0; rng = Rng (0xD209u); }

    // amount 0..1, stereo 0..1 (how independent the right channel is); returns depth 0..1 per side
    inline void next (float amount, float stereo, float& dL, float& dR)
    {
        if (amount > 0.0f)
        {
            const float ratePerSec = 0.12f + 2.6f * amount * amount;
            if (holdLeft <= 0 && rng.uni() < ratePerSec / fs)
            {
                const float u = rng.uni();
                target = clampf ((0.25f + 0.75f * u * u) * (0.35f + 0.65f * amount), 0.0f, 1.0f);
                holdLeft = (int) ((0.012f + 0.16f * rng.uni() * rng.uni()) * fs);
                if (rng.uni() > stereo) { targetR = target; holdLeftR = holdLeft; }
            }
            if (holdLeftR <= 0 && stereo > 0.0f && rng.uni() < stereo * ratePerSec / fs)
            {
                const float u = rng.uni();
                targetR = clampf ((0.25f + 0.75f * u * u) * (0.35f + 0.65f * amount), 0.0f, 1.0f);
                holdLeftR = (int) ((0.012f + 0.16f * rng.uni() * rng.uni()) * fs);
            }
        }
        if (holdLeft > 0) { if (--holdLeft == 0) target = 0.0f; }
        if (holdLeftR > 0) { if (--holdLeftR == 0) targetR = 0.0f; }

        env  = target  + (env  - target)  * (target  > env  ? attack : release);
        envR = targetR + (envR - targetR) * (targetR > envR ? attack : release);
        dL = env; dR = envR;
    }
};

//==============================================================================
class Engine
{
public:
    static constexpr int kMaxCh = 2;
    static constexpr int kChunk = 16;
    static constexpr int kModes = 5;

    Engine() { (void) SincTable::get(); (void) BlepTable::get(); (void) humTable(); }

    void prepare (double sampleRate, int maxBlock)
    {
        (void) maxBlock;
        fs = (float) sampleRate;

        // oversampling for the saturation: 4x up to 50 kHz, 2x above
        osFactorLog2 = osLog2Override > 0 ? osLog2Override : (fs <= 50000.0f ? 2 : 1);
        oversampler.prepare (osFactorLog2);
        osFactor = oversampler.factor();
        fsOs = fs * (float) osFactor;
        osLatency = oversampler.latencySamples();

        baseDelay = std::round (kBaseDelayMs * 0.001f * fs);
        const int need = (int) std::ceil ((kBaseDelayMs * 2.0f + 2.0f) * 0.001f * fs) + 64;
        int size = 1; while (size < need) size <<= 1;
        mask = size - 1;
        for (auto& b : wetBuf) b.assign ((size_t) size, 0.0f);
        for (auto& b : dryBuf) b.assign ((size_t) size, 0.0f);

        // how far the transport may move: what is left of the latency after the fixed wet delays
        const float fixedWet = osLatency + (float) BlepTable::kHalf + 2.0f + 0.5f + (float) SincTable::kHalf + 3.0f;
        const float azMaxMs = 0.07f;
        maxDevMs = std::min (5.4f, (baseDelay - fixedWet) * 1000.0f / fs - azMaxMs);
        kneeMs = maxDevMs - 0.7f;

        transport.prepare (fs);
        dropouts.prepare (fs);
        space.prepare (fs);

        const float smooth = 0.03f;
        for (auto* r : allRamps())
            r->prepare (fs, smooth);
        for (auto* r : { &eTape, &eVinyl, &eCrush, &eSpace, &eSlope, &eHum60, &e78, &eVoice })
            r->prepare (fs, 0.02f);
        eVoice.prepare (fs, 0.06f);
        eStop.prepare (fs, 0.35f);
        rRotHz.prepare (fs, 0.6f);   // a turntable takes a moment to change speed
        for (auto& r : eMode) r.prepare (fs, 0.02f);

        // fixed filters / time constants
        attackCoef  = std::exp (-1.0f / (0.005f * fs));
        releaseCoef = std::exp (-1.0f / (0.35f * fs));
        duckAtt = std::exp (-1.0f / (0.008f * fs));
        duckRel = std::exp (-1.0f / (0.28f * fs));
        for (int c = 0; c < kMaxCh; ++c)
        {
            clickHp[(size_t) c].set (900.0f, 0.7071f, fs);
            dustHp[(size_t) c].set (3000.0f, 0.7071f, fs);
            dropLp[(size_t) c].set (1600.0f, fs);
            tiltLp[(size_t) c].set (900.0f, fs);
            dcBlock[(size_t) c].set (5.0f, fs);
            traceLp[(size_t) c].set (2500.0f, fsOs);
        }
        rumbleLp.set (60.0f, 0.7071f, fs);
        rumbleLp2.set (80.0f, 0.7071f, fs);
        rumbleHp.set (22.0f, 0.7071f, fs);
        thumpLp.set (180.0f, 0.7071f, fs);
        thumpDecay = std::exp (-1.0f / (0.06f * fs));
        humLp.set (std::min (1800.0f, 0.45f * fs), 0.7071f, fs);
        for (int i = 0; i < 5; ++i)
            fluxWalk[(size_t) i].prepare (fs, 0.25f + 0.1f * (float) i, 0.9f + 0.15f * (float) i, 0xF1F0u + (uint32_t) i * 977u);

        // white noise has a fixed power per sample: scale it so band-limited noise has the same level at
        // every sample rate (version 1 was about 3 dB quieter at 96 kHz than at 48 kHz)
        noiseScale = std::sqrt (fs / 48000.0f);
        scopeEvery = std::max (1, (int) std::round (fs / 11025.0f));
        resetState();
        firstBlock = true;
    }

    // clears all audio state (buffers, filters, envelopes) but keeps the parameter targets
    void resetState()
    {
        for (auto& b : wetBuf) std::fill (b.begin(), b.end(), 0.0f);
        for (auto& b : dryBuf) std::fill (b.begin(), b.end(), 0.0f);
        writePos = 0;
        oversampler.reset();
        transport.prepare (fs);
        dropouts.reset();
        space.clear();
        for (int c = 0; c < kMaxCh; ++c)
        {
            const size_t ci = (size_t) c;
            sat[ci].reset(); preEmph[ci].reset(); deEmph[ci].reset(); traceLp[ci].reset();
            ageLp[ci].reset(); ageLp2[ci].reset(); bump[ci].reset(); lowLoss[ci].reset();
            azLp[ci].reset(); wearLp[ci].reset(); wearLp2[ci].reset(); dropLp[ci].reset();
            lowCut[ci].reset(); highCut[ci].reset(); lowCut2[ci].reset(); highCut2[ci].reset();
            lowCut3[ci].reset(); highCut3[ci].reset(); tiltLp[ci].reset(); dcBlock[ci].reset();
            hissHp[ci].reset(); hissLp[ci].reset(); clickHp[ci].reset(); dustHp[ci].reset();
            clickEnv[ci] = 0.0f; clickDecay[ci] = 0.99f; clickRinging[ci] = 0;
            for (int m = 0; m < kModes; ++m) resetMode (m, c);
            inDelay[ci].fill (0.0f);
            topHist[ci].fill (0.0f);
        }
        rumbleLp.reset(); rumbleLp2.reset(); rumbleHp.reset(); thumpLp.reset(); humLp.reset();
        thumpEnv = 0.0f; thumpPh = 0.0f; thumpHz = 60.0f;
        turnPh = 0.0f; humPh = 0.0f; rotTickPh = 0.0f; lastTickPh = 0.0f;
        holdPhase = 1.0f; holdInc = 1.0f; jitterMul = 1.0f;
        followEnv = 0.0f; duckEnv = 0.0f;
        prevDevMs = 0.0f;
        sampleCount = 0;
        noiseRng = Rng (0xC0FFEEu);
        clickRng = Rng (0xBADC0DEu);
        dustRng  = Rng (0xD057u);
        crushRng = Rng (0x7177E2u);
        scopeCount = 0;
    }

    int latencySamples() const { return (int) baseDelay; }
    int osLog2Override = 0;   // tests only: force 2x (1) or 4x (2) oversampling
    float maxTransportMs() const { return maxDevMs; }

    void setParams (const Params& p)
    {
        params = p;
        auto c01 = [] (float v) { return clampf (v, 0.0f, 1.0f); };

        rSat.setTarget (c01 (p.saturation));
        rWow.setTarget (c01 (p.wow));
        rFlut.setTarget (c01 (p.flutter));
        rAge.setTarget (c01 (p.age));
        rCrackle.setTarget (c01 (p.crackle));
        rHiss.setTarget (c01 (p.hiss));
        rRumble.setTarget (c01 (p.rumble));
        rFollow.setTarget (c01 (p.follow));
        rBits.setTarget (clampf (p.bits, 2.0f, 16.0f));
        rRate.setTarget (clampf (p.rateHz, 1000.0f, 48000.0f));
        rLowCut.setTarget (clampf (p.lowCutHz, 20.0f, 2000.0f));
        rHighCut.setTarget (clampf (p.highCutHz, 500.0f, 20000.0f));
        rWidth.setTarget (clampf (p.width, 0.0f, 1.5f));
        rMix.setTarget (c01 (p.mix));
        rOut.setTarget (dbToGain (clampf (p.outputDb, -36.0f, 18.0f)));
        rWowHz.setTarget (clampf (p.wowRateHz, 0.1f, 4.0f));
        rFlutHz.setTarget (clampf (p.flutterRateHz, 2.0f, 20.0f));
        rDrop.setTarget (c01 (p.dropouts));
        rAz.setTarget (c01 (p.azimuth));
        rSize.setTarget (c01 (p.crackleSize));
        rWear.setTarget (c01 (p.wear));
        rWarp.setTarget (c01 (p.warp));
        rHum.setTarget (c01 (p.hum));
        rDuck.setTarget (c01 (p.duck));
        rJitter.setTarget (c01 (p.jitter));
        rSpDecay.setTarget (clampf (p.spaceDecay, 0.1f, 8.0f));
        rSpTone.setTarget (c01 (p.spaceTone));
        rSpMix.setTarget (c01 (p.spaceMix));
        rMag.setTarget (c01 (p.magnitude));
        rIn.setTarget (dbToGain (clampf (p.inputDb, -36.0f, 36.0f)));
        rTilt.setTarget (clampf (p.tilt, -1.0f, 1.0f));
        rFlux.setTarget (c01 (p.flux));

        eTape.setTarget (p.tapeOn ? 1.0f : 0.0f);
        eVinyl.setTarget (p.vinylOn ? 1.0f : 0.0f);
        eCrush.setTarget (p.crushOn ? 1.0f : 0.0f);
        eSpace.setTarget (p.spaceOn ? 1.0f : 0.0f);
        eSlope.setTarget (p.slope24 ? 1.0f : 0.0f);
        eHum60.setTarget (p.humFreq == 1 ? 1.0f : 0.0f);
        e78.setTarget (p.rpm == 2 ? 1.0f : 0.0f);
        eStop.setTarget ((p.stopNoise && p.hostStopped) ? 0.0f : 1.0f);
        const float rot[3] = { 100.0f / 180.0f, 0.75f, 78.0f / 60.0f };
        rRotHz.setTarget (rot[std::clamp (p.rpm, 0, 2)]);
        const int mode = std::clamp (p.crushMode, 0, kModes - 1);
        for (int m = 0; m < kModes; ++m) eMode[(size_t) m].setTarget (m == mode ? 1.0f : 0.0f);
        space.setType (p.spaceType);

        const int type = std::clamp (p.tapeType, 0, (int) tapeVoices().size() - 1);
        if (firstBlock)
        {
            voiceFrom = voiceTo = tapeVoices()[(size_t) type];
            voiceType = type;
            eVoice.snap (1.0f);
            for (auto* r : allRamps()) r->snap();
            for (auto* r : { &eTape, &eVinyl, &eCrush, &eSpace, &eSlope, &eHum60, &e78, &eStop, &rRotHz }) r->snap();
            for (auto& r : eMode) r.snap();
            firstBlock = false;
        }
        else if (type != voiceType)
        {
            voiceFrom = lerpVoice (voiceFrom, voiceTo, eVoice.cur);
            voiceTo = tapeVoices()[(size_t) type];
            voiceType = type;
            eVoice.snap (0.0f);
            eVoice.setTarget (1.0f);
        }
    }

    void process (float* L, float* R, int numCh, int n, Meters& m)
    {
        const bool stereo = numCh > 1 && R != nullptr;
        m = Meters();
        int done = 0;
        while (done < n)
        {
            const int len = std::min (kChunk, n - done);
            processChunk (L + done, stereo ? R + done : nullptr, len, m);
            done += len;
        }
    }

    // Optional scope for the UI (written on the audio thread, read by the UI; lock-free ring)
    struct Scope
    {
        static constexpr int kSize = 2048;
        std::array<std::atomic<float>, kSize> data {};
        std::atomic<int> write { 0 };
    };
    void setScope (Scope* s) { scopeTarget = s; }

private:
    std::array<Ramp*, 32> allRamps()
    {
        return { &rSat, &rWow, &rFlut, &rAge, &rCrackle, &rHiss, &rRumble, &rFollow, &rBits, &rRate,
                 &rLowCut, &rHighCut, &rWidth, &rMix, &rOut, &rWowHz, &rFlutHz, &rDrop, &rAz, &rSize, &rWear,
                 &rWarp, &rHum, &rDuck, &rJitter, &rSpDecay, &rSpTone, &rSpMix, &rMag, &rIn, &rTilt, &rFlux };
    }

    //--------------------------------------------------------------------------
    void resetMode (int m, int c)
    {
        auto& s = modeState[(size_t) m][(size_t) c];
        for (auto& f : s.pre) f.reset();
        for (auto& f : s.post) f.reset();
        s.held = 0.0f; s.prevPre = 0.0f;
        s.naive.fill (0.0f); s.blep.fill (0.0f);
    }

    struct ModeState
    {
        std::array<Svf, 4> pre, post;
        float held = 0.0f, prevPre = 0.0f;
        std::array<float, 32> naive {}, blep {};
    };

    // quantisers of the five colours
    inline float quantise (int mode, float x, float levels, bool active) const
    {
        if (! active) return x;
        switch (mode)
        {
            case 2:   // Vintage 12-Bit: offset-binary converter with bit-weight errors, clips at full scale
            {
                const float xc = clampf (x, -1.0f, 1.0f - 1.0f / levels);
                const float code = std::floor (xc * levels + 0.5f);
                const int ob = (int) (code + levels);
                const int nb = std::max (1, (int) std::ceil (std::log2 (2.0f * levels - 0.5f)));
                static constexpr float errTop[8] = { 0.75f, -0.55f, 0.4f, -0.3f, 0.2f, -0.14f, 0.09f, -0.05f };
                float err = 0.0f;
                for (int k = 0; k < 8 && k < nb; ++k)
                    if ((ob >> (nb - 1 - k)) & 1) err += errTop[k];
                return (code + err) / levels;
            }
            case 3:   // Clean: plain rounding, clips at full scale
            {
                const float xc = clampf (x, -1.0f, 1.0f);
                return std::floor (xc * levels + 0.5f) / levels;
            }
            case 4:   // Companded (mu-law 255): fine steps for quiet signals, coarse for loud ones
            {
                const float xc = clampf (x, -1.0f, 1.0f);
                const float a = std::abs (xc);
                const float y = std::log1p (255.0f * a) * 0.18033688f;   // / ln (256)
                const float q = std::floor (y * levels + 0.5f) / levels;
                const float back = (std::exp (q * 5.5451774f) - 1.0f) / 255.0f;
                return xc < 0.0f ? -back : back;
            }
            default:  // Sampler / Raw: version 1 quantiser
                return std::floor (x * levels + 0.5f) / levels;
        }
    }

    //--------------------------------------------------------------------------
    void updateFilters (const TapeVoice& v, float age, float rate, float lowCutHz, float highCutHz,
                        float wear, float azimuth, float hissPresence, float flux0)
    {
        const float ageHz = v.hfBase * std::pow (v.hfPow, age) * flux0;
        const float nyq = std::min (rate, fs);
        const float wearHz = 20000.0f * std::pow (0.3f, wear);
        const float azHz = 20000.0f * std::pow (0.45f, azimuth);
        for (int c = 0; c < kMaxCh; ++c)
        {
            const size_t ci = (size_t) c;
            ageLp[ci].set (ageHz, 0.5412f, fs);  ageLp2[ci].set (ageHz, 1.3066f, fs);
            bump[ci].set (v.bumpHz, v.bumpQ, fs);
            lowLoss[ci].set (v.lowLossHz, 0.7071f, fs);
            azLp[ci].set (azHz, 0.7071f, fs);
            wearLp[ci].set (wearHz, 0.5412f, fs); wearLp2[ci].set (wearHz, 1.3066f, fs);
            lowCut[ci].set (lowCutHz, 0.7071f, fs);
            highCut[ci].set (highCutHz, 0.7071f, fs);
            lowCut2[ci].set (lowCutHz, 0.5412f, fs);  lowCut3[ci].set (lowCutHz, 1.3066f, fs);
            highCut2[ci].set (highCutHz, 0.5412f, fs); highCut3[ci].set (highCutHz, 1.3066f, fs);

            // crusher colours: pre and post filters follow the target rate
            auto& sm = modeState[0][ci];   // Sampler: 4th order at 0.45 x rate
            sm.pre[0].set (0.45f * nyq, 0.5412f, fs); sm.pre[1].set (0.45f * nyq, 1.3066f, fs);
            sm.post[0].set (0.45f * nyq, 0.5412f, fs); sm.post[1].set (0.45f * nyq, 1.3066f, fs);
            auto& vm = modeState[2][ci];   // Vintage: no input filter, gentle output filter
            vm.post[0].set (0.42f * nyq, 0.62f, fs);
            auto& cm = modeState[3][ci];   // Clean: 8th order Butterworth at 0.43 x rate, both sides
            static constexpr float q8[4] = { 0.5098f, 0.6013f, 0.9000f, 2.5629f };
            for (int k = 0; k < 4; ++k) { cm.pre[(size_t) k].set (0.43f * nyq, q8[k], fs); cm.post[(size_t) k].set (0.43f * nyq, q8[k], fs); }
            auto& mm = modeState[4][ci];   // Companded: 4th order at 0.45 x rate
            mm.pre[0].set (0.45f * nyq, 0.5412f, fs); mm.pre[1].set (0.45f * nyq, 1.3066f, fs);
            mm.post[0].set (0.45f * nyq, 0.5412f, fs); mm.post[1].set (0.45f * nyq, 1.3066f, fs);
        }
        // hiss colour: tape type when the tape runs, shellac when 78 rpm is on
        const float hp = lerpf (lerpf (1800.0f, v.hissHp, hissPresence), 450.0f, curE78);
        const float lp = lerpf (lerpf (9000.0f, v.hissLp, hissPresence), 4800.0f, curE78);
        for (int c = 0; c < kMaxCh; ++c)
        {
            hissHp[(size_t) c].set (hp, 0.7071f, fs);
            hissLp[(size_t) c].set (std::min (lp, 0.45f * fs), 0.7071f, fs);
        }
        // tape pre-/de-emphasis at the oversampled rate
        for (int c = 0; c < kMaxCh; ++c)
        {
            preEmph[(size_t) c].setHighShelf (v.emphHz, v.emphDb, fsOs, false);
            deEmph[(size_t) c].setHighShelf (v.emphHz, v.emphDb, fsOs, true);
        }
    }

    inline float softLimitMs (float d) const
    {
        const float a = std::abs (d);
        if (a <= kneeMs) return d;
        const float room = maxDevMs - kneeMs;
        const float lim = kneeMs + room * std::tanh ((a - kneeMs) / room);
        return d < 0.0f ? -lim : lim;
    }

    // weights for reading at `delay` (24 taps), shared by both channels when they read at the same delay
    inline int sincWeights (float delay, float* wts) const
    {
        const auto& tab = SincTable::get();
        const float pos = (float) writePos - delay;
        const float fl = std::floor (pos);
        const float t = pos - fl;
        const float ph = t * (float) SincTable::kPhases;
        const int p = std::min ((int) ph, SincTable::kPhases - 1);
        const float pf = ph - (float) p;
        const float* w0 = &tab.w[(size_t) (p * SincTable::kTaps)];
        const float* w1 = w0 + SincTable::kTaps;
        for (int j = 0; j < SincTable::kTaps; ++j) wts[j] = w0[j] + pf * (w1[j] - w0[j]);
        return (int) fl - (SincTable::kHalf - 1);
    }
    inline float readWith (const std::vector<float>& buf, int i0, const float* wts) const
    {
        float a0 = 0.0f, a1 = 0.0f, a2 = 0.0f, a3 = 0.0f;
        const float* d = buf.data();
        if (i0 >= 0 && i0 + SincTable::kTaps <= mask + 1)
        {
            const float* x = d + i0;
            for (int j = 0; j < SincTable::kTaps; j += 4)
            {
                a0 += wts[j] * x[j]; a1 += wts[j + 1] * x[j + 1]; a2 += wts[j + 2] * x[j + 2]; a3 += wts[j + 3] * x[j + 3];
            }
        }
        else
            for (int j = 0; j < SincTable::kTaps; ++j) a0 += wts[j] * d[(size_t) ((i0 + j) & mask)];
        return (a0 + a1) + (a2 + a3);
    }

    //--------------------------------------------------------------------------
    void processChunk (float* L, float* R, int n, Meters& m)
    {
        const bool stereo = R != nullptr;

        // per-sample values handed from stage A to the oversampled stage and stage C
        float aDrive[kChunk], aBias[kChunk], aTb[kChunk], aComp[kChunk], aET[kChunk], aTrace[kChunk];
        float aEV[kChunk], aMag[kChunk], aWear[kChunk], aFollow[kChunk], aDuckDb[kChunk], aFluxN[kChunk];

        // ---- control-rate update (once per chunk = 16 samples)
        {
            const float tv = eVoice.cur;
            curVoice = lerpVoice (voiceFrom, voiceTo, tv);
            curE78 = e78.cur;
            const float mag = rMag.cur;
            const float rateEff = std::exp (lerpf (std::log (48000.0f), std::log (rRate.cur), mag)) * fluxRate;
            updateFilters (curVoice, rAge.cur * mag, rateEff, rLowCut.cur, rHighCut.cur,
                           rWear.cur * mag * eVinyl.cur, rAz.cur * mag * eTape.cur, eTape.cur, fluxAge);
        }

        // ================= Stage A: input, dry line, envelopes, CRUSH =================
        float* osIn[kMaxCh] = { osScratch[0].data(), osScratch[1].data() };
        const auto& blepTab = BlepTable::get();
        constexpr int K = BlepTable::kHalf;

        // ---- control-rate values at the start and at the end of this chunk; linear in between.
        // (keeps every transcendental out of the per-sample loop; the knobs are already smoothed)
        for (int k = 0; k < n - 1; ++k) for (int w = 0; w < 4; ++w) fluxWalk[(size_t) w].next();
        const float fluxNow = rFlux.cur, fluxEnd = rFlux.peek (n);
        const float fl0 = fluxWalk[0].next (1.0f), fl1 = fluxWalk[1].next (1.0f), fl2 = fluxWalk[2].next (1.0f), fl3 = fluxWalk[3].next (1.0f);
        fluxAge  = std::exp2 (0.4f * fluxNow * fl1);
        const float fluxRate0 = std::exp2 (0.12f * fluxNow * fl3), fluxRate1 = std::exp2 (0.12f * fluxEnd * fl3);
        fluxRate = fluxRate0;
        const float noiseFlux0 = dbToGain (3.5f * fluxNow * fl2), noiseFlux1 = dbToGain (3.5f * fluxEnd * fl2);
        struct SatCtl { float drive, bias, tb, comp; };
        auto satCtl = [this] (float satEff, float fluxDb)
        {
            const auto& v = curVoice;
            SatCtl c;
            c.drive = dbToGain (22.0f * satEff + v.driveDb * std::min (1.0f, satEff * 4.0f) + fluxDb * satEff) * 0.6f;
            c.bias = 0.22f * satEff * v.biasScale;
            c.tb = std::tanh (c.bias);
            const float sech2 = 1.0f - c.tb * c.tb;
            c.comp = 1.0f / (c.drive * sech2 * (1.0f - 0.38f * satEff));
            return c;
        };
        const SatCtl sat0 = satCtl (rSat.cur * rMag.cur, 3.0f * fluxNow * fl0);
        const SatCtl sat1 = satCtl (rSat.peek (n) * rMag.peek (n), 3.0f * fluxEnd * fl0);
        auto rateOf = [] (float rate, float mag, float fr) { return std::exp (lerpf (10.7789563f, std::log (rate), mag)) * fr; };   // ln 48000
        const float rate0 = rateOf (rRate.cur, rMag.cur, fluxRate0), rate1 = rateOf (rRate.peek (n), rMag.peek (n), fluxRate1);
        const float lev0 = std::exp2 (lerpf (16.0f, rBits.cur, rMag.cur) - 1.0f), lev1 = std::exp2 (lerpf (16.0f, rBits.peek (n), rMag.peek (n)) - 1.0f);
        const float invN = 1.0f / (float) n;

        for (int i = 0; i < n; ++i)
        {
            const float ti = (float) (i + 1) * invN;
            const float inGain = rIn.next();
            rSat.next();
            const float bits = rBits.next(), jitter = rJitter.next();
            rRate.next();
            const float eT = eTape.next(), eV = eVinyl.next(), eC = eCrush.next();
            const float mag = rMag.next(), wear = rWear.next();
            rFlux.next();
            float wMode[kModes];
            for (int mm = 0; mm < kModes; ++mm) wMode[mm] = eMode[(size_t) mm].next();
            aFluxN[i] = lerpf (noiseFlux0, noiseFlux1, ti);

            float x[kMaxCh] = { L[i] * inGain, (stereo ? R[i] : L[i]) * inGain };
            m.inPeak = std::max (m.inPeak, std::max (std::abs (L[i]), stereo ? std::abs (R[i]) : 0.0f));

            for (int c = 0; c < kMaxCh; ++c)
                dryBuf[(size_t) c][(size_t) ((writePos + i) & mask)] = (stereo && c == 1) ? R[i] : L[i];

            // envelopes for FOLLOW (gate) and DUCK, from the input
            {
                const float a = std::max (std::abs (x[0]), std::abs (x[1]));
                followEnv = a + (followEnv - a) * (a > followEnv ? attackCoef : releaseCoef);
                duckEnv   = a + (duckEnv - a) * (a > duckEnv ? duckAtt : duckRel);
                aFollow[i] = fastDb (followEnv + 1.0e-9f);
                aDuckDb[i] = fastDb (duckEnv + 1.0e-9f);
            }

            // ---- CRUSH
            const float rateEff = lerpf (rate0, rate1, ti);
            const float bitsEff = lerpf (16.0f, bits, mag);
            const float crushMix = eC * std::min (1.0f, 4.0f * mag);
            const bool crushActive = crushMix > 0.0005f;
            const bool perSample = rateEff >= 0.999f * fs;
            bool take = false;
            float frac = 0.0f;   // how far back (in samples) the hold tick lies
            if (crushActive)
            {
                holdInc = rateEff / fs;
                if (perSample) take = true;
                else
                {
                    holdPhase += holdInc * jitterMul;
                    if (holdPhase >= 1.0f)
                    {
                        holdPhase -= std::floor (holdPhase);
                        take = true;
                        frac = clampf (holdPhase / std::max (1.0e-6f, holdInc * jitterMul), 0.0f, 0.999f);
                        jitterMul = 1.0f + 0.45f * jitter * crushRng.bip();
                    }
                }
            }
            const float levels = lerpf (lev0, lev1, ti);
            const bool quant = bitsEff < 15.95f;
            const int slotNow = (int) (sampleCount & 31u), slotOut = (int) ((sampleCount - (uint32_t) K) & 31u);

            for (int c = 0; c < kMaxCh; ++c)
            {
                const size_t ci = (size_t) c;
                // the uncrushed signal is delayed by the BLEP look-ahead too, so on/off never moves in time
                auto& dl = inDelay[ci];
                dl[(size_t) slotNow] = x[c];
                const float xDelayed = dl[(size_t) slotOut];
                float s = xDelayed;

                if (crushActive)
                {
                    float crushed = 0.0f;
                    for (int mm = 0; mm < kModes; ++mm)
                    {
                        auto& st = modeState[(size_t) mm][ci];
                        if (wMode[mm] <= 0.0f)
                        {
                            if (modeActive[(size_t) mm][ci]) { resetMode (mm, c); modeActive[(size_t) mm][ci] = false; }
                            continue;
                        }
                        if (! modeActive[(size_t) mm][ci]) { modeActive[(size_t) mm][ci] = true; st.held = x[c]; st.prevPre = x[c]; }

                        float pre = x[c];
                        if (mm == 0 || mm == 4) pre = st.pre[1].lp (st.pre[0].lp (pre));
                        else if (mm == 3) { for (auto& f : st.pre) pre = f.lp (pre); }

                        if (take)
                        {
                            const bool bl = mm != 1 && ! perSample;
                            // band-limited colours sample the input at the exact tick time
                            const float sampled = bl ? pre + (st.prevPre - pre) * frac : pre;
                            const float q = quantise (mm, sampled, levels, quant);
                            const float delta = q - st.held;
                            st.held = q;
                            if (bl && std::abs (delta) > 0.0f)
                            {
                                // the step happened `frac` samples ago: spread it over +-K samples
                                for (int j = -K; j < K; ++j)
                                {
                                    const float t = (float) j + frac;   // time of this output sample after the step
                                    if (t <= -(float) K || t >= (float) K) continue;
                                    st.blep[(size_t) ((sampleCount + (uint32_t) j) & 31u)] += delta * blepTab.at (t);
                                }
                            }
                        }
                        st.prevPre = pre;
                        st.naive[(size_t) slotNow] = st.held;

                        float y = st.naive[(size_t) slotOut] + st.blep[(size_t) slotOut];
                        st.blep[(size_t) slotOut] = 0.0f;

                        if (mm == 0 || mm == 4) y = st.post[1].lp (st.post[0].lp (y));
                        else if (mm == 2) y = st.post[0].lp (y);
                        else if (mm == 3) { for (auto& f : st.post) y = f.lp (y); }

                        crushed += wMode[mm] * y;
                    }
                    s = xDelayed + crushMix * (crushed - xDelayed);
                }
                osIn[c][i] = s;
            }
            ++sampleCount;

            // ---- tape saturation settings for this sample
            aDrive[i] = lerpf (sat0.drive, sat1.drive, ti);
            aBias[i]  = lerpf (sat0.bias,  sat1.bias,  ti);
            aTb[i]    = lerpf (sat0.tb,    sat1.tb,    ti);
            aComp[i]  = lerpf (sat0.comp,  sat1.comp,  ti);
            aET[i] = eT;
            aEV[i] = eV;
            aMag[i] = mag;
            aTrace[i] = eV * wear * mag;
            aWear[i] = wear * mag;
        }
        for (int c = 0; c < kMaxCh; ++c)
            for (int i = n; i < kChunk; ++i) osIn[c][i] = 0.0f;

        // ================= Oversampled stage: emphasis, saturation, tracing distortion =================
        {
            const int nUp = n * osFactor;
            for (int c = 0; c < kMaxCh; ++c)
            {
                const size_t ci = (size_t) c;
                oversampler.up (c, osIn[c], n);
                float* d = oversampler.data (c);
                for (int j = 0; j < nUp; ++j)
                {
                    const int i = j >> osFactorLog2;
                    const float u = d[j];
                    float z = u;
                    if (aET[i] > 0.0005f)
                    {
                        const float e = preEmph[ci].process (u);
                        float y = sat[ci].process (e * aDrive[i], aBias[i], aTb[i]) * aComp[i];
                        y = deEmph[ci].process (y);
                        z = u + aET[i] * (y - u);
                    }
                    else
                    {
                        sat[ci].reset();
                        deEmph[ci].process (preEmph[ci].process (u));   // keep the shelves warm
                    }
                    // tracing distortion of a worn groove: the highs distort first
                    const float hfPart = z - traceLp[ci].lp (z);
                    if (aTrace[i] > 0.0005f)
                    {
                        const float k = aTrace[i];
                        const float e = std::tanh (1.5f * hfPart);   // bounded even-order part (no blow-up on hot input)
                        z += k * (std::tanh (3.0f * hfPart) * 0.3333f - hfPart) * 0.9f + k * 0.45f * e * e;
                    }
                    d[j] = z;
                }
                oversampler.down (c, osIn[c], n);
            }
        }

        // ================= Stage C: tape filters, transport, space, noise, tone, output =================
        const float compBase = osLatency + (float) K + 2.0f;   // + the centre of the classic top-end FIR
        {
            // noise and tilt gains: dB -> gain once per chunk, first-order in between
            const float mag0 = aMag[0];
            hissDb0 = -66.0f + 36.0f * rHiss.cur * mag0 + curVoice.hissDb * aET[0]; hissG0 = dbToGain (hissDb0);
            rumDb0  = -58.0f + 30.0f * rRumble.cur * mag0;                          rumG0  = dbToGain (rumDb0);
            humDb0  = -78.0f + 48.0f * rHum.cur * mag0;                             humG0  = dbToGain (humDb0);
            sizeMulC = std::exp2 ((rSize.cur - 0.5f) * 1.6f);
            tilt0 = rTilt.cur; tiltG0 = dbToGain (6.0f * tilt0);
        }
        for (int i = 0; i < n; ++i)
        {
            const float wow = rWow.next(), flut = rFlut.next(), age = rAge.next();
            const float wowHz = rWowHz.next(), flutHz = rFlutHz.next(), drop = rDrop.next(), az = rAz.next();
            const float crackle = rCrackle.next(), size = rSize.next(), hiss = rHiss.next(), rumble = rRumble.next();
            const float hum = rHum.next(), follow = rFollow.next(), duck = rDuck.next(), warp = rWarp.next();
            const float spDecay = rSpDecay.next(), spTone = rSpTone.next(), spMix = rSpMix.next();
            const float lowCutHz = rLowCut.next(), highCutHz = rHighCut.next(), tilt = rTilt.next(), width = rWidth.next();
            const float mix = rMix.next(), outGain = rOut.next();
            const float eS = eSpace.next(), slope = eSlope.next(), hum60 = eHum60.next(), is78 = e78.next();
            const float stopG = eStop.next(), rotHz = rRotHz.next();
            eVoice.next();
            const float eT = aET[i], eV = aEV[i], mag = aMag[i];
            const auto& v = curVoice;

            float wet[kMaxCh];
            wearWarm = aTrace[i] > 0.0f || rWear.target > 0.0f;
            const bool tapeTarget = eTape.target > 0.0f;
            const bool tapeFiltersActive = tapeFiltersWereActive;
            tapeFiltersWereActive = eT > 0.0f || tapeTarget;
            for (int c = 0; c < kMaxCh; ++c)
            {
                const size_t ci = (size_t) c;
                float s = dcBlock[ci].hp (osIn[c][i]);
                // TAPE filters (base rate, as in version 1): age, head bump, small-head low loss
                // (skipped while the tape is fully off; they settle in well under a millisecond when it
                // comes back, inside the 20 ms switch fade)
                if (eT > 0.0f || tapeTarget)
                {
                    float t = ageLp2[ci].lp (ageLp[ci].lp (s));
                    const float bumpGain = 1.0f + v.bumpScale * (v.bumpBase + (1.0f - v.bumpBase) * age * mag);
                    t = bump[ci].bell (t, bumpGain);
                    t = lowLoss[ci].hp (t);
                    s += eT * (t - s);
                }
                else if (tapeFiltersActive) { ageLp[ci].reset(); ageLp2[ci].reset(); bump[ci].reset(); lowLoss[ci].reset(); }
                // version 1's tape had a gentle top-end roll-off from its 1x ADAA and Hermite read;
                // the Classic voice keeps it (linear-phase 5-tap FIR, centre 2 samples, always in the path)
                {
                    auto& h = topHist[ci];
                    h[4] = h[3]; h[3] = h[2]; h[2] = h[1]; h[1] = h[0]; h[0] = s;
                    const float fir = (-h[0] + 8.0f * h[1] + 18.0f * h[2] + 8.0f * h[3] - h[4]) * (1.0f / 32.0f);
                    s = h[2] + eT * v.v1Top * (fir - h[2]);
                }
                // VINYL: inner-groove treble loss
                const float wk = aTrace[i];
                if (wk > 0.0f || wearWarm)
                {
                    const float wl = wearLp2[ci].lp (wearLp[ci].lp (s));
                    s += std::min (1.0f, wk * 1.5f) * (wl - s);
                }
                wetBuf[ci][(size_t) writePos] = s;
            }

            // ---- TRANSPORT
            Transport::In tin;
            tin.wow = wow * mag * eT;
            tin.wowHz = wowHz;
            tin.flutter = flut * mag * eT * v.flutterScale;
            tin.flutHz = flutHz;
            tin.scrape = v.scrape * eT;
            tin.warp = warp * mag * eV;
            tin.rotHz = rotHz;
            tin.azimuth = az * mag * eT;
            tin.wowFlux = 1.0f + 0.35f * rFlux.cur * fluxWalk[4].next();
            float devL, devR;
            transport.next (tin, devL, devR);
            devL = softLimitMs (devL);
            devR = softLimitMs (devR);
            if (i == n - 1)
            {
                const float dd = (devL - prevDevMs) * 0.001f * fs;
                m.cents = 1200.0f * std::log2 (std::max (0.5f, 1.0f - dd));
            }
            prevDevMs = devL;

            const float comp = compBase + 0.5f * eT / (float) osFactor;
            const float dL = clampf (baseDelay - comp + devL * 0.001f * fs, (float) SincTable::kHalf + 1.0f, (float) mask - 16.0f);
            const float dR = clampf (baseDelay - comp + devR * 0.001f * fs, (float) SincTable::kHalf + 1.0f, (float) mask - 16.0f);
            {
                float wts[SincTable::kTaps];
                const int i0 = sincWeights (dL, wts);
                wet[0] = readWith (wetBuf[0], i0, wts);
                if (std::abs (dR - dL) > 0.0f)
                {
                    const int i1 = sincWeights (dR, wts);
                    wet[1] = readWith (wetBuf[1], i1, wts);
                }
                else
                    wet[1] = readWith (wetBuf[1], i0, wts);
            }
            float dry[kMaxCh];
            for (int c = 0; c < kMaxCh; ++c)
                dry[c] = dryBuf[(size_t) c][(size_t) ((writePos - (int) baseDelay) & mask)];
            writePos = (writePos + 1) & mask;

            // azimuth error: a little treble loss on both sides
            {
                const float azW = std::min (1.0f, az * mag * eT * 4.0f);
                for (int c = 0; c < kMaxCh; ++c)
                {
                    const float lp = azLp[(size_t) c].lp (wet[c]);
                    wet[c] += azW * (lp - wet[c]);
                }
            }

            // ---- DROPOUTS
            {
                float d0, d1;
                dropouts.next (drop * mag * eT, az, d0, d1);
                const float dd[2] = { d0, d1 };
                for (int c = 0; c < kMaxCh; ++c)
                {
                    const float dk = dd[c];
                    if (dk > 1.0e-5f)
                    {
                        const float lp = dropLp[(size_t) c].lp (wet[c]);
                        float y = wet[c] + 0.85f * dk * (lp - wet[c]);   // the highs go first
                        y *= 1.0f - 0.93f * dk;                         // up to about -23 dB
                        wet[c] = y;
                    }
                    else
                        dropLp[(size_t) c].z = wet[c];   // track the signal so a dropout starts without a step
                }
            }

            // ---- SPACE
            if (eS > 0.0005f || spaceRunning)
            {
                if (--spaceCountdown <= 0) { spaceCountdown = 32; space.setDecay (spDecay, spTone); }
                float sl, sr;
                space.process (wet[0], wet[1], sl, sr);
                const float sm = spMix * mag * eS;
                wet[0] = wet[0] * (1.0f - 0.35f * sm) + sm * sl;
                wet[1] = wet[1] * (1.0f - 0.35f * sm) + sm * sr;
                spaceRunning = eS > 0.0005f;
                if (! spaceRunning) space.clear();
            }

            // ---- NOISE
            if (eV > 0.0005f)
            {
                const float gate = clampf ((aFollow[i] + 54.0f) / 30.0f, 0.0f, 1.0f);   // -54 dB .. -24 dB -> 0..1
                const float duckG = duck > 0.0f ? dbToGain (-18.0f * duck * clampf ((aDuckDb[i] + 42.0f) / 30.0f, 0.0f, 1.0f)) : 1.0f;
                const float nGain = eV * ((1.0f - follow) + follow * gate) * duckG * stopG * aFluxN[i];

                // hiss: band-limited white noise, -66 .. -30 dBFS RMS, level from the tape type
                const float hissM = hiss * mag;
                // dB -> gain once per chunk, linear in between (the knobs are smoothed already)
                const float hissAmp = hissM > 0.0f ? hissG0 * std::max (0.0f, 1.0f + 0.11512925f * ((-66.0f + 36.0f * hissM + v.hissDb * eT) - hissDb0)) * 1.73f * noiseScale : 0.0f;
                // rumble: very low noise, mostly mono, swells with the turntable rotation
                const float rumM = rumble * mag;
                const float rumbleAmp = rumM > 0.0f ? rumG0 * std::max (0.0f, 1.0f + 0.11512925f * ((-58.0f + 30.0f * rumM) - rumDb0)) * 50.0f * noiseScale : 0.0f;
                turnPh += rotHz / fs;
                if (turnPh >= 1.0f) turnPh -= 1.0f;
                const float turn = 0.75f + 0.25f * fastSin2pi (turnPh);
                const float rmb = rumM > 0.0f ? rumbleHp.hp (rumbleLp2.lp (rumbleLp.lp (noiseRng.bip()))) * rumbleAmp * turn : 0.0f;

                // mains hum with its buzzy harmonics
                float hm = 0.0f;
                const float humM = hum * mag;
                if (humM > 0.0f)
                {
                    const float hz = lerpf (50.0f, 60.0f, hum60);
                    humPh += hz / fs; if (humPh >= 1.0f) humPh -= 1.0f;
                    const auto& ht = humTable();
                    const float hp = humPh * (float) kHumTable;
                    const int hi = (int) hp;
                    const float raw = ht[(size_t) hi] + (hp - (float) hi) * (ht[(size_t) hi + 1] - ht[(size_t) hi]);
                    hm = humLp.lp (raw) * humG0 * std::max (0.0f, 1.0f + 0.11512925f * ((-78.0f + 48.0f * humM) - humDb0));
                }

                // crackle: random clicks, many small and a few big pops; SIZE scales them
                const float crk = crackle * mag;
                const float sizeMul = sizeMulC;
                const float rateHz = 70.0f * crk * crk;
                const float roll = clickRng.uni();
                if (rateHz > 0.0f && roll < rateHz / fs)
                {
                    const float u = clickRng.uni();
                    const float amp = (0.03f + 0.32f * u * u * u) * std::sqrt (crk) * sizeMul;
                    const bool pop = clickRng.uni() < 0.06f * std::exp2 ((size - 0.5f) * 2.0f);
                    const float pan = lerpf (clickRng.uni(), 0.5f, is78);   // 78s are mono
                    const float dur = (pop ? 0.0018f : 0.00025f + 0.0004f * clickRng.uni()) * std::exp2 ((size - 0.5f) * 1.2f);
                    const float decay = std::exp (-1.0f / (dur * fs));
                    const float a0 = amp * (pop ? 1.6f : 1.0f) * std::sqrt (1.0f - pan) * 1.41f;
                    const float a1 = amp * (pop ? 1.6f : 1.0f) * std::sqrt (pan) * 1.41f;
                    if (a0 > clickEnv[0]) { clickEnv[0] = a0; clickDecay[0] = decay; }
                    if (a1 > clickEnv[1]) { clickEnv[1] = a1; clickDecay[1] = decay; }
                    if (pop && size > 0.5f)
                    {
                        // a big pop thumps: decaying low tone that falls in pitch
                        thumpEnv = std::max (thumpEnv, amp * (size - 0.5f) * 2.0f);
                        thumpHz = 70.0f + 40.0f * clickRng.uni();
                    }
                    ++m.clicks;
                }

                // a worn record: ticks that repeat every revolution + fine dust
                const float wr = aWear[i];
                rotTickPh += rotHz / fs;
                if (rotTickPh >= 1.0f) rotTickPh -= 1.0f;
                if (wr > 0.0f)
                {
                    static constexpr float tickPos[3] = { 0.13f, 0.47f, 0.81f };
                    for (int k = 0; k < 3; ++k)
                        if (lastTickPh < tickPos[k] && rotTickPh >= tickPos[k] && wr > 0.15f * (float) k)
                        {
                            const float a = 0.12f * wr * (1.0f - 0.25f * (float) k) * sizeMul;
                            clickEnv[0] = std::max (clickEnv[0], a); clickDecay[0] = std::exp (-1.0f / (0.0004f * fs));
                            clickEnv[1] = std::max (clickEnv[1], a * 0.9f); clickDecay[1] = clickDecay[0];
                            ++m.clicks;
                        }
                }
                lastTickPh = rotTickPh;

                float thump = 0.0f;
                if (thumpEnv > 1.0e-5f)
                {
                    thumpPh += thumpHz / fs; if (thumpPh >= 1.0f) thumpPh -= 1.0f;
                    thumpHz = std::max (25.0f, thumpHz * (1.0f - 2.0f / fs));
                    thump = thumpLp.lp (fastSin2pi (thumpPh) * thumpEnv);
                    thumpEnv *= thumpDecay;
                }
                else thumpLp.lp (0.0f);

                for (int c = 0; c < kMaxCh; ++c)
                {
                    const size_t ci = (size_t) c;
                    const float shellac = is78 > 0.0f ? 1.0f + is78 * 0.35f * fastSin2pi (wrap01 (turnPh + 0.2069f)) : 1.0f;
                    const float h = hissAmp > 0.0f ? hissLp[ci].lp (hissHp[ci].hp (noiseRng.bip())) * hissAmp * shellac : 0.0f;
                    float clk = 0.0f;
                    if (clickEnv[ci] > 1.0e-5f)
                    {
                        clk = clickHp[ci].hp (clickEnv[ci] * noiseRng.bip()) * noiseScale;
                        clickEnv[ci] *= clickDecay[ci];
                        clickRinging[ci] = 64;
                    }
                    else if (clickRinging[ci] > 0)
                    {
                        // let the click filter ring out, then rest
                        clk = clickHp[ci].hp (0.0f) * noiseScale;
                        if (--clickRinging[ci] == 0) clickHp[ci].reset();
                    }
                    float dust = 0.0f;
                    if (wr > 0.0f)
                    {
                        if (dustRng.uni() < (300.0f + 1500.0f * wr) * wr / fs)
                            dust = dustRng.bip() * 0.03f * wr * sizeMul;
                        dust = dustHp[ci].hp (dust);
                    }
                    wet[c] += nGain * (h + clk + dust + thump + hm + rmb * (c == 0 ? 1.0f : 0.92f));
                }
            }

            // ---- TONE: low cut / high cut (12 or 24 dB/oct), tilt
            const float wLow  = clampf ((lowCutHz - 20.0f) / 10.0f, 0.0f, 1.0f);
            const float wHigh = clampf ((20000.0f - highCutHz) / 2000.0f, 0.0f, 1.0f);
            const float gHi = tiltG0 * std::max (0.05f, 1.0f + 0.6907755f * (tilt - tilt0));
            const float gLo = 1.0f / gHi;
            const bool slopeTarget = eSlope.target > 0.0f;
            if (slope <= 0.0f && ! slopeTarget && slopeActive)
                for (int c = 0; c < kMaxCh; ++c) { lowCut2[(size_t) c].reset(); lowCut3[(size_t) c].reset(); highCut2[(size_t) c].reset(); highCut3[(size_t) c].reset(); }
            slopeActive = slope > 0.0f || slopeTarget;
            const bool lowActive = lowWasActive, highActive = highWasActive;
            lowWasActive = wLow > 0.0f; highWasActive = wHigh > 0.0f;
            for (int c = 0; c < kMaxCh; ++c)
            {
                const size_t ci = (size_t) c;
                const float x0 = wet[c];
                // filters that are fully out of the path rest (their state is cleared, so they start clean)
                float a = x0;
                if (wLow > 0.0f)
                {
                    const float hp12 = lowCut[ci].hp (x0);
                    float hp = hp12;
                    if (slope > 0.0f || slopeTarget) hp = hp12 + slope * (lowCut3[ci].hp (lowCut2[ci].hp (x0)) - hp12);
                    a = x0 + wLow * (hp - x0);
                }
                else if (lowActive) { lowCut[ci].reset(); lowCut2[ci].reset(); lowCut3[ci].reset(); }
                float y = a;
                if (wHigh > 0.0f)
                {
                    const float lp12 = highCut[ci].lp (a);
                    float lp = lp12;
                    if (slope > 0.0f || slopeTarget) lp = lp12 + slope * (highCut3[ci].lp (highCut2[ci].lp (a)) - lp12);
                    y = a + wHigh * (lp - a);
                }
                else if (highActive) { highCut[ci].reset(); highCut2[ci].reset(); highCut3[ci].reset(); }
                const float lo = tiltLp[ci].lp (y);
                y = lo * gLo + (y - lo) * gHi;
                wet[c] = y;
            }

            // ---- WIDTH
            if (stereo)
            {
                const float mid = 0.5f * (wet[0] + wet[1]);
                const float side = 0.5f * (wet[0] - wet[1]) * width;
                wet[0] = mid + side;
                wet[1] = mid - side;
            }

            // ---- MIX + OUTPUT
            const float o0 = (dry[0] + mix * (wet[0] - dry[0])) * outGain;
            const float o1 = (dry[1] + mix * (wet[1] - dry[1])) * outGain;

            if (stereo) { L[i] = o0; R[i] = o1; }
            else        { L[i] = 0.5f * (o0 + o1); }

            m.outPeak = std::max (m.outPeak, std::max (std::abs (o0), std::abs (o1)));
            if (scopeTarget != nullptr)
                pushScope (0.5f * (o0 + o1));
        }
    }

    void pushScope (float v)
    {
        // decimate to roughly 11 kHz so the display shows ~0.19 s
        if (++scopeCount < scopeEvery) return;
        scopeCount = 0;
        const int w = scopeTarget->write.load (std::memory_order_relaxed);
        scopeTarget->data[(size_t) w].store (v, std::memory_order_relaxed);
        scopeTarget->write.store ((w + 1) & (Scope::kSize - 1), std::memory_order_release);
    }

    //--------------------------------------------------------------------------
    float fs = 44100.0f, fsOs = 176400.0f, baseDelay = 300.0f, osLatency = 0.0f, maxDevMs = 5.0f, kneeMs = 4.3f;
    int osFactor = 4, osFactorLog2 = 2;
    Oversampler oversampler;
    std::array<std::array<float, kChunk>, kMaxCh> osScratch {};

    int mask = 1023, writePos = 0;
    uint32_t sampleCount = 0;
    std::array<std::vector<float>, kMaxCh> wetBuf, dryBuf;
    std::array<std::array<float, 32>, kMaxCh> inDelay {};

    Transport transport;
    Dropouts dropouts;
    SpaceModule space;
    bool spaceRunning = false;
    int spaceCountdown = 0;

    std::array<TapeSaturator, kMaxCh> sat;
    std::array<Shelf1, kMaxCh> preEmph, deEmph;
    std::array<Svf, kMaxCh> ageLp, ageLp2, bump, lowLoss, azLp, wearLp, wearLp2, lowCut, highCut, lowCut2, lowCut3,
                            highCut2, highCut3, hissHp, hissLp, clickHp, dustHp;
    std::array<OnePole, kMaxCh> dropLp, tiltLp, dcBlock, traceLp;
    std::array<std::array<float, 5>, kMaxCh> topHist {};
    bool wearWarm = false, tapeFiltersWereActive = true, slopeActive = false, lowWasActive = true, highWasActive = true;
    std::array<int, kMaxCh> clickRinging {};
    Svf rumbleLp, rumbleLp2, rumbleHp, thumpLp, humLp;

    std::array<std::array<ModeState, kMaxCh>, kModes> modeState;
    std::array<std::array<bool, kMaxCh>, kModes> modeActive {};

    std::array<float, kMaxCh> clickEnv {}, clickDecay {};
    float holdPhase = 1.0f, holdInc = 1.0f, jitterMul = 1.0f;
    float followEnv = 0.0f, attackCoef = 0.0f, releaseCoef = 0.0f, duckEnv = 0.0f, duckAtt = 0.0f, duckRel = 0.0f;
    float prevDevMs = 0.0f, turnPh = 0.0f, humPh = 0.0f, rotTickPh = 0.0f, lastTickPh = 0.0f;
    float thumpEnv = 0.0f, thumpPh = 0.0f, thumpHz = 60.0f, thumpDecay = 0.99f;
    float hissDb0 = 0.0f, hissG0 = 0.0f, rumDb0 = 0.0f, rumG0 = 0.0f, humDb0 = 0.0f, humG0 = 0.0f, sizeMulC = 1.0f, tiltG0 = 1.0f, tilt0 = 0.0f;
    static constexpr int kHumTable = 2048;
    static const std::array<float, kHumTable + 1>& humTable()
    {
        // one period of mains hum with its buzzy harmonics
        static const auto t = []
        {
            std::array<float, kHumTable + 1> a {};
            for (int i = 0; i <= kHumTable; ++i)
            {
                const double p = 6.283185307179586 * (double) i / kHumTable;
                a[(size_t) i] = (float) (std::sin (p) + 0.55 * std::sin (2.0 * p + 0.3) + 0.38 * std::sin (3.0 * p + 1.1)
                                       + 0.2 * std::sin (4.0 * p + 0.4) + 0.16 * std::sin (5.0 * p + 2.0) + 0.09 * std::sin (7.0 * p + 0.9));
            }
            return a;
        }();
        return t;
    }
    float fluxAge = 1.0f, fluxRate = 1.0f, curE78 = 0.0f, noiseScale = 1.0f;
    std::array<RandomWalk, 5> fluxWalk;
    Rng noiseRng { 0xC0FFEEu }, clickRng { 0xBADC0DEu }, dustRng { 0xD057u }, crushRng { 0x7177E2u };

    Ramp rSat, rWow, rFlut, rAge, rCrackle, rHiss, rRumble, rFollow, rBits, rRate, rLowCut, rHighCut, rWidth, rMix, rOut;
    Ramp rWowHz, rFlutHz, rDrop, rAz, rSize, rWear, rWarp, rHum, rDuck, rJitter, rSpDecay, rSpTone, rSpMix, rMag, rIn, rTilt, rFlux;
    Ramp eTape, eVinyl, eCrush, eSpace, eSlope, eHum60, e78, eStop, rRotHz, eVoice;
    std::array<Ramp, kModes> eMode;

    TapeVoice voiceFrom = tapeVoices()[0], voiceTo = tapeVoices()[0], curVoice = tapeVoices()[0];
    int voiceType = 0;

    Params params;
    Scope* scopeTarget = nullptr;
    int scopeCount = 0, scopeEvery = 4;
    bool firstBlock = true;
};

} // namespace vlofi
