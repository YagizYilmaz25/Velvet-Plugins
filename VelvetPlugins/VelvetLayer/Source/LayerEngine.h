#pragma once

// Velvet Hale (formerly Velvet Layer) v3 - DSP engine
//
// Builds musical layers that stay locked to what you play:
//   HARMONY : one shared STFT (Hann, 4x overlap; 1024 / 2048 / 4096 points at 44.1-48 kHz, scaled with the
//             sample rate so time and frequency resolution stay the same) feeds a phase-locked phase vocoder
//             that moves every spectral peak region to its new frequency (identity phase locking: a peak is
//             larger than its 4 neighbours and its whole region of influence is rotated with it; fractional
//             shifts are split between two bins in the zero-phase frame convention):
//               SUB (-12), OCTAVE (+12), AIR (+24), INTERVAL (+7 / +5 / -5 / +19).
//             Onsets reset the phases (crisp attacks), silent passages restart the phase tracks, and a
//             true-envelope (iterative cepstrum) estimate keeps the formants in place on shifted layers.
//             ATTACK KEEP uses the plugin's own look-ahead to duck the layers over the vocoder's pre-echo and
//             let the clean dry attack through instead.
//   DOUBLE  : "Natural" = two delay-based micro-shifters (+cents left, -cents right, 10-30 ms), or the v2
//             "Spectral" double (vocoder copies at +-cents).
//   BLOOM   : spectral pad that swells from the layered sound and sustains it (FREEZE holds it).
//   TEXTURE : tape wow + flutter (modulated delay, pitch depth kept when the rates change), lo-fi,
//             low/high cut.     SPACE : FDN reverb (Hall/Plate/Room/Shimmer: pitch shift inside the loop).
//   MOTION  : tempo-synced auto-pan and width; MONO BASS keeps the layers below 120 Hz centred.
// The dry signal is delayed by the STFT length so the layers line up exactly, and a 1.5 ms look-ahead
// safety limiter keeps the output below -0.3 dBFS. Both are reported to the host as latency.
//
// Real-time rules: everything is allocated in prepare(); process() never allocates or locks.

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <cmath>
#include <complex>
#include <memory>
#include <vector>

namespace ly
{

constexpr int kUiBands = 72;
constexpr int kNumQualities = 3;

struct Params
{
    bool  harmOn = true;  float sub = 0.0f, up = 0.6f, air = 0.0f, inter = 0.0f; int interval = 0; float dbl = 0.35f, detuneCents = 9.0f;
    bool  bloomOn = true; float bloom = 0.45f, bloomSec = 3.0f, follow = 0.6f; bool freeze = false;
    bool  spaceOn = true;  int spaceMode = 0; float decay = 5.0f, spaceAmt = 0.4f;
    bool  textureOn = true; float wobble = 0.1f, lofi = 0.0f, lowCutHz = 120, highCutHz = 12000;
    bool  motionOn = true; int panRate = 3; float panDepth = 0.15f, width = 1.15f;
    float layerDb = 0.0f, dry = 1.0f, outDb = 0.0f;
    // v3
    int   quality = 1;          // 0 low latency, 1 normal, 2 pad
    int   formantMode = 1;      // 0 off, 1 up layers (OCT, AIR, INTERVAL up), 2 all shifted layers
    float formantSt = 0.0f;     // formant shift of the corrected layers, semitones
    float attackKeep = 0.35f;   // 0..1
    int   subTone = 0;          // 0 soft 1.4 kHz (v2), 1 steep 2 kHz, 2 steep 3.5 kHz, 3 steep 5 kHz, 4 open
    bool  monoBass = true;      // layers below 120 Hz in mono
    int   doubleMode = 1;       // 0 spectral (v2), 1 natural (delay micro-shifters)
    float doubleMs = 18.0f;     // natural double delay (right; left = 0.75x)
    float octDelayMs = 0.0f;    // pre-delay of the OCT layer
    float wowHz = 0.6f, flutterHz = 5.82f;
};

inline float intervalSemis (int i) { static const float s[4] = { 7.0f, 5.0f, -5.0f, 19.0f }; return s[juce::jlimit (0, 3, i)]; }

struct BlockInfo { double bpm = 120.0; double ppq = 0.0; bool playing = false; };

inline const std::array<double, 6>& panRateBeats() { static const std::array<double, 6> r { 0.25, 0.5, 1.0, 2.0, 4.0, 8.0 }; return r; }

// STFT size: 1024 / 2048 / 4096 at 44.1-48 kHz, doubled at 88.2-96 kHz, x4 at 176.4-192 kHz.
inline int rateMultiplier (double sr) { return sr < 64000.0 ? 1 : (sr < 128000.0 ? 2 : 4); }
inline int fftSizeFor (int quality, double sr) { return (1024 << juce::jlimit (0, kNumQualities - 1, quality)) * rateMultiplier (sr); }
inline int lookaheadFor (double sr) { return juce::jmax (8, (int) std::lround (0.0015 * sr)); }
inline int latencyFor (int quality, double sr) { return fftSizeFor (quality, sr) + lookaheadFor (sr); }

// sin (2 pi x) for x in turns (any value): 9th-order odd polynomial after folding to a quarter turn, error < 4e-6
inline float sinTurns (float x)
{
    x -= std::floor (x + 0.5f);                       // [-0.5, 0.5)
    if (x > 0.25f) x = 0.5f - x; else if (x < -0.25f) x = -0.5f - x;
    const float t = x * juce::MathConstants<float>::twoPi, t2 = t * t;
    return t * (1.0f + t2 * (-1.0f / 6.0f + t2 * (1.0f / 120.0f + t2 * (-1.0f / 5040.0f + t2 * (1.0f / 362880.0f)))));
}

// atan2 with a minimax polynomial, max error about 1e-5 rad (far below what the vocoder's phase maths can hear)
inline float fastAtan2 (float y, float x)
{
    const float ax = std::abs (x), ay = std::abs (y);
    const float mx = juce::jmax (ax, ay), mn = juce::jmin (ax, ay);
    if (mx < 1.0e-30f) return 0.0f;
    const float a = mn / mx, z = a * a;
    float r = (((((-0.01172120f * z + 0.05265332f) * z - 0.11643287f) * z + 0.19354346f) * z - 0.33262347f) * z + 0.99997726f) * a;
    if (ay > ax) r = juce::MathConstants<float>::halfPi - r;
    if (x < 0.0f) r = juce::MathConstants<float>::pi - r;
    return y < 0.0f ? -r : r;
}

// Real FFT of size n through a complex FFT of size n/2 (the JUCE fallback engine used on Windows and Linux runs
// real transforms as full-size complex ones). forward(): n reals in, bins 0..n/2 out (not scaled).
class RealFFT
{
public:
    void init (int order)
    {
        n = 1 << order; h = n / 2;
        half = std::make_unique<juce::dsp::FFT> (order - 1);
        buf.assign ((size_t) h, {}); out.assign ((size_t) h, {});
        tw.resize ((size_t) h + 1);
        for (int k = 0; k <= h; ++k) tw[(size_t) k] = std::polar (1.0f, -juce::MathConstants<float>::twoPi * (float) k / (float) n);
    }
    int size() const { return n; }
    void forward (const float* in, std::complex<float>* bins)
    {
        using JC = juce::dsp::Complex<float>;
        auto* b = reinterpret_cast<JC*> (buf.data());
        for (int i = 0; i < h; ++i) b[i] = JC (in[2 * i], in[2 * i + 1]);
        half->perform (b, reinterpret_cast<JC*> (out.data()), false);
        for (int k = 0; k <= h; ++k)
        {
            const auto zk = out[(size_t) (k % h)], zc = std::conj (out[(size_t) ((h - k) % h)]);
            const auto e = 0.5f * (zk + zc);
            const auto d = zk - zc;
            const std::complex<float> o (0.5f * d.imag(), -0.5f * d.real());   // (zk - zc) / 2j
            bins[k] = e + tw[(size_t) k] * o;
        }
    }
private:
    int n = 2, h = 1;
    std::unique_ptr<juce::dsp::FFT> half;
    std::vector<std::complex<float>> buf, out, tw;
};

//==============================================================================
struct SVF2
{
    float g = 0, k = 1.414f, a1 = 0, a2 = 0, a3 = 0, ic1[2] {}, ic2[2] {};
    void set (float hz, float sr) { g = std::tan (juce::MathConstants<float>::pi * juce::jlimit (10.0f, sr * 0.45f, hz) / sr); a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2; }
    void reset() { for (int c = 0; c < 2; ++c) ic1[c] = ic2[c] = 0.0f; }
    inline void tick (float x, int c, float& lp, float& hp)
    {
        const float v3 = x - ic2[c], v1 = a1 * ic1[c] + a2 * v3, v2 = ic2[c] + a2 * ic1[c] + a3 * v3;
        ic1[c] = 2.0f * v1 - ic1[c]; ic2[c] = 2.0f * v2 - ic2[c];
        lp = v2; hp = x - k * v1 - v2;
    }
};

struct OnePole
{
    float a = 0.0f, z = 0.0f;
    void setLowpass (float hz, float sr) { a = std::exp (-juce::MathConstants<float>::twoPi * hz / sr); }
    inline float lp (float x) { z = x + (z - x) * a; return z; }
    inline float hp (float x) { return x - lp (x); }
};

// Per-sample exponential smoother (block-size independent).
struct Smooth
{
    float v = 0.0f, a = 0.0f;
    void setTime (float seconds, float sr) { a = 1.0f - std::exp (-1.0f / (juce::jmax (1.0e-4f, seconds) * sr)); }
    inline float next (float target) { v += (target - v) * a; return v; }
};

//==============================================================================
// Granular delay-line pitch shifter: overlapping taps whose delay ramps at (1 - ratio) per sample, sin² windows,
// and each new tap phase-aligned (cross-correlation search) to the outgoing one so the overlap never cancels.
// Used for the shimmer (inside the reverb loop) and for the natural DOUBLE (micro-shifts with a base delay).
struct PitchShifter
{
    std::vector<float> buf, scratchA, scratchB, window; int len = 1, wpos = 0;
    struct Tap { bool on = false; float d = 0.0f; int age = 0; } taps[2];
    int W = 2400, countdown = 0, searchMax = 480, corrLen = 256;
    float dmin = 4.0f;

    void prepare (int maxLen, float sr, float grainSec = 0.05f, float searchSec = 0.012f, float corrSec = 0.005f)
    {
        len = maxLen; buf.assign ((size_t) len, 0.0f);
        W = juce::jmax (64, (int) (grainSec * sr)); searchMax = juce::jmax (8, (int) (searchSec * sr)); corrLen = juce::jmax (8, (int) (corrSec * sr));
        scratchA.assign ((size_t) corrLen + 4, 0.0f);
        scratchB.assign ((size_t) (searchMax + corrLen) + 4, 0.0f);
        window.resize ((size_t) W);
        for (int i = 0; i < W; ++i) { const float g = std::sin (juce::MathConstants<float>::pi * (float) i / (float) W); window[(size_t) i] = g * g; }
        reset();
    }
    void reset() { std::fill (buf.begin(), buf.end(), 0.0f); wpos = 0; countdown = 0; taps[0].on = taps[1].on = false; }
    // write only (the shifter is idle): keeps the delay line filled so it starts click-free later
    inline void push (float x)
    {
        buf[(size_t) wpos] = x;
        if (++wpos >= len) wpos = 0;
        taps[0].on = taps[1].on = false; countdown = 0;
    }
    void setBaseDelay (float samples) { dmin = juce::jlimit (2.0f, (float) juce::jmax (4, len - searchMax - W - 16), samples); }

    inline float process (float x, float ratio)
    {
        buf[(size_t) wpos] = x;
        if (--countdown <= 0) { startTap (ratio); countdown = W / 2; }
        float out = 0.0f;
        const float slope = 1.0f - ratio;
        for (auto& t : taps)
        {
            if (! t.on) continue;
            out += read (t.d) * window[(size_t) t.age];
            t.d = juce::jmax (dmin, t.d + slope);
            if (++t.age >= W) t.on = false;
        }
        if (++wpos >= len) wpos = 0;
        return out;
    }

    inline float read (float d) const
    {
        float rp = (float) wpos - d; while (rp < 0.0f) rp += (float) len;
        int i = (int) rp; if (i >= len) i -= len;
        const float f = rp - (float) i;
        const int i1 = i + 1 >= len ? 0 : i + 1;
        return buf[(size_t) i] + (buf[(size_t) i1] - buf[(size_t) i]) * f;
    }

private:
    void startTap (float ratio)
    {
        Tap* slot = ! taps[0].on ? &taps[0] : (! taps[1].on ? &taps[1] : (taps[0].age > taps[1].age ? &taps[0] : &taps[1]));
        const Tap* other = slot == &taps[0] ? &taps[1] : &taps[0];
        float base = dmin + (ratio > 1.0f ? (ratio - 1.0f) * (float) W : 0.0f);
        if (other->on)
        {
            // align: pick the extra delay (0..searchMax) whose recent past best matches the outgoing tap.
            // Both signals are read once into contiguous scratch arrays (the same values a direct search reads).
            for (int j = 0; j < corrLen; j += 2) scratchA[(size_t) j] = read (other->d + (float) j);
            for (int i = 0; i < searchMax + corrLen; ++i) scratchB[(size_t) i] = read (base + (float) i);
            float best = -1.0e30f; int bestK = 0;
            for (int k = 0; k < searchMax; k += 2)
            {
                float c = 0.0f, e = 1.0e-9f;
                const float* b = scratchB.data() + k;
                for (int j = 0; j < corrLen; j += 2) { c += scratchA[(size_t) j] * b[j]; e += b[j] * b[j]; }
                const float score = c / std::sqrt (e);
                if (score > best) { best = score; bestK = k; }
            }
            base += (float) bestK;
        }
        slot->on = true; slot->age = 0; slot->d = juce::jmin (base, (float) (len - 8));
    }
};

//==============================================================================
class Reverb
{
public:
    void prepare (float sampleRate)
    {
        sr = sampleRate;
        for (int i = 0; i < 8; ++i) lines[i].assign ((size_t) (0.25f * sr) + 8, 0.0f);
        shifter.prepare ((int) (0.25f * sr), sr);
        shimLp.setLowpass (6500.0f, sr); shimHp.setLowpass (140.0f, sr);
        reset();
    }
    void reset()
    {
        for (auto& l : lines) std::fill (l.begin(), l.end(), 0.0f);
        for (auto& p : pos) p = 0;
        for (auto& z : damp) z = 0.0f;
        shifter.reset(); modPh = 0.0f; shimLp.z = shimHp.z = 0.0f;
    }

    void setMode (int m, float decaySec)
    {
        static const float base[4][8] = {
            { 0.0297f, 0.0371f, 0.0411f, 0.0437f, 0.0503f, 0.0571f, 0.0631f, 0.0691f },   // hall
            { 0.0107f, 0.0131f, 0.0157f, 0.0173f, 0.0197f, 0.0223f, 0.0251f, 0.0277f },   // plate (dense)
            { 0.0071f, 0.0089f, 0.0109f, 0.0127f, 0.0149f, 0.0163f, 0.0181f, 0.0199f },   // room
            { 0.0337f, 0.0413f, 0.0467f, 0.0521f, 0.0587f, 0.0643f, 0.0719f, 0.0797f } }; // shimmer (hall-ish)
        mode = juce::jlimit (0, 3, m);
        for (int i = 0; i < 8; ++i)
        {
            lens[i] = juce::jlimit (16, (int) lines[i].size() - 4, (int) (base[mode][i] * sr));
            g[i] = std::pow (10.0f, -3.0f * (float) lens[i] / (sr * juce::jmax (0.1f, decaySec)));   // per-line RT60 gain
        }
        dampA = std::exp (-juce::MathConstants<float>::twoPi * (mode == 1 ? 9000.0f : (mode == 2 ? 5000.0f : 6500.0f)) / sr);
    }

    inline void process (float inL, float inR, float& outL, float& outR)
    {
        float x[8];
        modPh += 0.37f / sr; if (modPh >= 1.0f) modPh -= 1.0f;
        // sin (a + i * pi/4) = sin a cos (i pi/4) + cos a sin (i pi/4): one sin/cos pair per sample
        const float sa = std::sin (juce::MathConstants<float>::twoPi * modPh), ca = std::cos (juce::MathConstants<float>::twoPi * modPh);
        static const float cq[8] = { 1.0f, 0.70710678f, 0.0f, -0.70710678f, -1.0f, -0.70710678f, 0.0f, 0.70710678f };
        static const float sq[8] = { 0.0f, 0.70710678f, 1.0f, 0.70710678f, 0.0f, -0.70710678f, -1.0f, -0.70710678f };
        const float depth = 0.0009f * sr;
        for (int i = 0; i < 8; ++i)
        {
            const float mod = (i % 2 == 0 ? 1.0f : -1.0f) * (sa * cq[i] + ca * sq[i]) * depth;
            x[i] = readLine (i, (float) lens[i] + mod);
        }
        // Hadamard 8
        float h[8];
        for (int i = 0; i < 8; ++i) h[i] = x[i];
        for (int s = 1; s < 8; s <<= 1)
            for (int i = 0; i < 8; i += 2 * s)
                for (int j = i; j < i + s; ++j) { const float a = h[j], b = h[j + s]; h[j] = a + b; h[j + s] = a - b; }
        const float norm = 0.35355339f;
        float shim = 0.0f;
        if (mode == 3)
        {
            // shimmer: +1 octave inside the feedback loop, damped so no fizz or mud builds up in the loop
            shim = shifter.process (0.5f * (x[0] + x[1]) * g[0], 2.0f) * 0.3f;
            shim = shimHp.hp (shimLp.lp (shim));
        }
        for (int i = 0; i < 8; ++i)
        {
            float v = h[i] * norm * g[i] * (mode == 3 && i < 2 ? 0.7f : 1.0f);   // shimmer: keep loop gain < 1
            damp[i] = v + (damp[i] - v) * dampA;
            v = damp[i];
            const float in = (i % 2 == 0 ? inL : inR) * 0.5f + (i < 2 ? shim : 0.0f);
            float w = v + in;
            if (std::abs (w) > 1.5f) w = (w > 0.0f ? 1.0f : -1.0f) * (1.5f + std::tanh (std::abs (w) - 1.5f));   // safety
            lines[i][(size_t) pos[i]] = w;
            if (++pos[i] >= (int) lines[i].size()) pos[i] = 0;
        }
        outL = (x[0] + x[2] + x[4] + x[6]) * 0.5f;
        outR = (x[1] + x[3] + x[5] + x[7]) * 0.5f;
    }

private:
    inline float readLine (int i, float d) const
    {
        const auto& l = lines[i]; const int n = (int) l.size();
        float rp = (float) pos[i] - d; while (rp < 0.0f) rp += (float) n;
        int a = (int) rp; if (a >= n) a -= n;
        const float f = rp - (float) a;
        const int a1 = a + 1 >= n ? 0 : a + 1;
        return l[(size_t) a] + (l[(size_t) a1] - l[(size_t) a]) * f;
    }
    float sr = 48000.0f;
    std::vector<float> lines[8];
    int pos[8] {}, lens[8] { 100, 100, 100, 100, 100, 100, 100, 100 }, mode = 0;
    float g[8] {}, damp[8] {}, dampA = 0.5f, modPh = 0.0f;
    PitchShifter shifter;
    OnePole shimLp, shimHp;
};

//==============================================================================
// Look-ahead peak limiter (safety ceiling -0.3 dBFS). Delay = lookahead samples.
class SafetyLimiter
{
public:
    void prepare (float sampleRate)
    {
        sr = sampleRate;
        la = lookaheadFor (sr);
        for (auto& d : delay) d.assign ((size_t) la, 0.0f);
        dq.assign ((size_t) la + 4, {});
        attack = 1.0f - std::exp (-4.0f / (float) la);
        release = 1.0f - std::exp (-1.0f / (0.08f * sr));
        reset();
    }
    void reset()
    {
        for (auto& d : delay) std::fill (d.begin(), d.end(), 0.0f);
        pos = 0; gain = 1.0f; head = tail = 0; count = 0; t = 0;
    }
    int getLookahead() const { return la; }
    float getGain() const { return gain; }

    inline void process (float& l, float& r)
    {
        const float pk = juce::jmax (std::abs (l), std::abs (r));
        const float want = pk > ceiling ? ceiling / pk : 1.0f;
        // sliding minimum of the wanted gain over the look-ahead window (monotonic deque)
        const int n = (int) dq.size();
        while (count > 0 && dq[(size_t) ((tail - 1 + n) % n)].g >= want) { tail = (tail - 1 + n) % n; --count; }
        dq[(size_t) tail] = { want, t }; tail = (tail + 1) % n; ++count;
        while (count > 0 && dq[(size_t) head].t < t - (int64_t) la) { head = (head + 1) % n; --count; }
        const float target = dq[(size_t) head].g;
        gain += (target - gain) * (target < gain ? attack : release);
        ++t;

        const float dl = delay[0][(size_t) pos], dr = delay[1][(size_t) pos];
        delay[0][(size_t) pos] = l; delay[1][(size_t) pos] = r;
        if (++pos >= la) pos = 0;
        l = juce::jlimit (-ceiling, ceiling, dl * gain);
        r = juce::jlimit (-ceiling, ceiling, dr * gain);
    }

    // pure delay (bypass): keeps the same latency
    inline void delayOnly (float& l, float& r)
    {
        const float dl = delay[0][(size_t) pos], dr = delay[1][(size_t) pos];
        delay[0][(size_t) pos] = l; delay[1][(size_t) pos] = r;
        if (++pos >= la) pos = 0;
        l = dl; r = dr;
    }

private:
    struct Entry { float g = 1.0f; int64_t t = 0; };
    static constexpr float ceiling = 0.966051f;   // -0.3 dBFS
    float sr = 48000.0f, attack = 0.1f, release = 0.001f, gain = 1.0f;
    int la = 72, pos = 0, head = 0, tail = 0, count = 0;
    int64_t t = 0;
    std::vector<float> delay[2];
    std::vector<Entry> dq;
};

//==============================================================================
// Shared STFT analysis + peak-locked pitch-shifted resynthesis + formant envelope + bloom pad.
class SpectralLayers
{
public:
    static constexpr int kMaxPeaks = 4096;
    using C = std::complex<float>;

    struct Gains
    {
        float sub = 0, up = 0, air = 0, inter = 0, dbl = 0, bloom = 0; float interRatio = 1.5f, detRatio = 1.005f;
        float bloomSec = 3.0f, follow = 0.6f; bool freeze = false;
        int formantMode = 0; float formantRatio = 1.0f; bool octSeparate = false;
    };

    // UI (normalised 0..1 per log band)
    std::array<std::atomic<float>, kUiBands> uiIn {}, uiLayer {}, uiBloom {};

    void prepare (float sampleRate)
    {
        sr = sampleRate;
        maxN = fftSizeFor (kNumQualities - 1, sr);
        const int maxB = maxN / 2 + 1;
        for (auto& f : ffts) f.reset();
        for (int q = 0; q < kNumQualities; ++q)
        {
            const int n = fftSizeFor (q, sr);
            const int ord = juce::roundToInt (std::log2 ((double) n));
            ffts[(size_t) ord] = std::make_unique<juce::dsp::FFT> (ord);     // complex inverse (two real spectra at once)
            rffts[(size_t) ord].init (ord);                                    // real forward analysis
            rffts[(size_t) ord - 2].init (ord - 2);                            // envelope (cepstrum) size N / 4
        }
        spec.assign ((size_t) maxB, {});
        win.assign ((size_t) maxN, 0.0f);
        inRing.assign ((size_t) maxN, 0.0f); outL.assign ((size_t) maxN, 0.0f); outR.assign ((size_t) maxN, 0.0f); outO.assign ((size_t) maxN, 0.0f);
        fbuf.assign ((size_t) (2 * maxN), 0.0f);
        zin.assign ((size_t) maxN, {}); zout.assign ((size_t) maxN, {});
        X.assign ((size_t) maxB, {}); YL.assign ((size_t) maxB, {}); YR.assign ((size_t) maxB, {}); YO.assign ((size_t) maxB, {});
        for (auto* v : { &mag, &phi, &prevPhi, &omega, &prevMag, &bm, &bOm, &bPhL, &bPhR, &bOffL, &bOffR, &omAcc, &wAcc, &gSub, &gAir, &gUp })
            v->assign ((size_t) maxB, 0.0f);
        envA.assign ((size_t) maxN, 0.0f); envA0.assign ((size_t) maxN, 0.0f); envV.assign ((size_t) maxN, 0.0f); envBuf.assign ((size_t) maxN, 0.0f);
        lifter.assign ((size_t) maxN, 0.0f);
        for (auto* l : { &layers[0], &layers[1], &layers[2], &layers[3], &layers[4], &layers[5], &nextLayer })
        { l->bin.assign (kMaxPeaks, 0); l->psi.assign (kMaxPeaks, 0.0f); l->om.assign (kMaxPeaks, 0.0f); l->n = 0; }
        for (int b = 0; b < kUiBands; ++b)
            bandHz[(size_t) b] = 40.0f * std::pow (16000.0f / 40.0f, (float) b / (float) (kUiBands - 1));
        N = 0; subTone = -1;
        configure (2048 * rateMultiplier (sr), 0);
    }

    // Switch the STFT size (no allocation: everything is sized for the largest size in prepare()).
    void configure (int newN, int newSubTone)
    {
        newN = juce::jlimit (256, maxN, newN);
        if (newN != N)
        {
            N = newN; H = N / 4; B = N / 2 + 1;
            order = juce::roundToInt (std::log2 ((double) N));
            for (int i = 0; i < N; ++i) win[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) N);
            for (int k = 0; k < B; ++k)
            {
                const float f = juce::jmax (1.0f, (float) k * sr / (float) N);
                gAir[(size_t) k] = 1.0f / std::sqrt (1.0f + std::pow (2200.0f / f, 4.0f));               // air: shimmer only
                gUp[(size_t) k]  = 1.0f / std::sqrt (1.0f + std::pow (f / 14000.0f, 4.0f));              // octave: tame the top
            }
            subTone = -1;
            reset();
        }
        if (newSubTone != subTone)
        {
            subTone = newSubTone;
            for (int k = 0; k < B; ++k)
            {
                const float f = juce::jmax (1.0f, (float) k * sr / (float) N);
                float gg = 1.0f;
                switch (subTone)
                {
                    case 0:  gg = 1.0f / std::sqrt (1.0f + std::pow (f / 1400.0f, 4.0f)); break;   // v2: warm, no fizz
                    case 1:  gg = 1.0f / std::sqrt (1.0f + std::pow (f / 2000.0f, 12.0f)); break;  // 36 dB/oct
                    case 2:  gg = 1.0f / std::sqrt (1.0f + std::pow (f / 3500.0f, 12.0f)); break;
                    case 3:  gg = 1.0f / std::sqrt (1.0f + std::pow (f / 5000.0f, 12.0f)); break;
                    default: gg = 1.0f / std::sqrt (1.0f + std::pow (f / 16000.0f, 4.0f)); break;  // open
                }
                gSub[(size_t) k] = gg;
            }
        }
    }

    int getSize() const { return N; }
    int getOnsetCount() const { return onsetCount; }

    void reset()
    {
        std::fill (inRing.begin(), inRing.end(), 0.0f);
        std::fill (outL.begin(), outL.end(), 0.0f); std::fill (outR.begin(), outR.end(), 0.0f); std::fill (outO.begin(), outO.end(), 0.0f);
        std::fill (prevPhi.begin(), prevPhi.end(), 0.0f); std::fill (prevMag.begin(), prevMag.end(), 0.0f);
        std::fill (bm.begin(), bm.end(), 0.0f); std::fill (bOm.begin(), bOm.end(), 0.0f);
        std::fill (bPhL.begin(), bPhL.end(), 0.0f); std::fill (bPhR.begin(), bPhR.end(), 0.0f);
        std::fill (bOffL.begin(), bOffL.end(), 0.0f); std::fill (bOffR.begin(), bOffR.end(), 0.0f);
        for (auto& l : layers) l.n = 0;
        ringPos = 0; hopCount = 0; outPos = 0; onsetEnv = 0.0f; fluxAvg = 0.0f; sinceSignal = 1 << 30;
        bloomIdle = true; idle = true; rng.setSeed (7); onsetCount = 0; bloomPeak = 0.0f;
    }

    // one sample in (mono analysis signal); the stereo layers and the separate OCT layer out (N samples later)
    inline void process (float x, float& yl, float& yr, float& yo, const Gains& g)
    {
        inRing[(size_t) ringPos] = x;
        if (++ringPos >= N) ringPos = 0;
        sinceSignal = std::abs (x) > 1.0e-7f ? 0 : juce::jmin (sinceSignal + 1, 1 << 30);
        yl = outL[(size_t) outPos]; yr = outR[(size_t) outPos]; yo = outO[(size_t) outPos];
        outL[(size_t) outPos] = 0.0f; outR[(size_t) outPos] = 0.0f; outO[(size_t) outPos] = 0.0f;
        if (++outPos >= N) outPos = 0;
        if (++hopCount >= H) { hopCount = 0; frame (g); }
    }

private:
    struct LayerState { int n = 0; std::vector<int> bin; std::vector<float> psi, om; };

    void frame (const Gains& g)
    {
        const bool anyLayer = g.sub > 1.0e-4f || g.up > 1.0e-4f || g.air > 1.0e-4f || g.inter > 1.0e-4f || g.dbl > 1.0e-4f || g.bloom > 1.0e-4f;
        const bool silent = sinceSignal >= N;   // the whole analysis window is silent
        const bool bloomQuiet = bloomIdle || g.bloom <= 1.0e-4f || bloomPeak * g.bloom < 1.0e-6f * (float) N;
        if (! anyLayer || (silent && bloomQuiet && ! g.freeze))
        {
            // nothing to synthesise: restart the phase tracks (a silent passage) and skip the FFTs
            if (! idle)
            {
                for (auto& l : layers) l.n = 0;
                std::fill (bm.begin(), bm.begin() + B, 0.0f);
                std::fill (prevMag.begin(), prevMag.begin() + B, 0.0f);
                for (int b = 0; b < kUiBands; ++b) { uiIn[(size_t) b].store (0.0f); uiLayer[(size_t) b].store (0.0f); uiBloom[(size_t) b].store (0.0f); }
                idle = true; bloomIdle = true; bloomPeak = 0.0f;
            }
            return;
        }
        const bool wasIdle = idle;
        idle = false;
        const float twoPi = juce::MathConstants<float>::twoPi;
        // ---- analysis (zero-phase convention: odd bins negated = frame centred on the window peak) ----
        for (int i = 0; i < N; ++i) { int r = ringPos + i; if (r >= N) r -= N; fbuf[(size_t) i] = inRing[(size_t) r] * win[(size_t) i]; }
        rffts[(size_t) order].forward (fbuf.data(), spec.data());
        const float hopPhase = twoPi * (float) H / (float) N;
        float maxMag = 0.0f, flux = 0.0f, total = 0.0f;
        for (int k = 0; k < B; ++k)
        {
            const float sgn = (k & 1) ? -1.0f : 1.0f;
            const C z = spec[(size_t) k] * sgn;
            X[(size_t) k] = z;
            const float m = std::sqrt (z.real() * z.real() + z.imag() * z.imag());
            mag[(size_t) k] = m;
            phi[(size_t) k] = fastAtan2 (z.imag(), z.real());
            float d = phi[(size_t) k] - prevPhi[(size_t) k] - hopPhase * (float) k;
            d -= twoPi * std::round (d / twoPi);
            omega[(size_t) k] = (float) k + d / hopPhase;
            prevPhi[(size_t) k] = phi[(size_t) k];
            maxMag = juce::jmax (maxMag, m);
            flux += juce::jmax (0.0f, m - prevMag[(size_t) k] * 1.15f);
            total += m;
            prevMag[(size_t) k] = m;
        }
        // onset detection (relative spectral flux against its own running average); after silence: always
        const float fr = total > 1.0e-6f ? flux / total : 0.0f;
        const bool onset = wasIdle || (fr > 0.12f && fr > fluxAvg * 2.2f && total > 1.0e-3f);
        fluxAvg = fluxAvg * 0.9f + fr * 0.1f;
        if (onset) { onsetEnv = 1.0f; ++onsetCount; }
        onsetEnv *= std::exp (-(float) H / (0.35f * sr));

        // ---- peaks + regions of influence ----
        // A peak is larger than its 4 nearest neighbours; strong partials (within 40 dB of the loudest) only need to
        // beat their 2 direct neighbours, so the closely spaced harmonics of low notes (2-4 bins apart) are all
        // found instead of being merged into the region of a louder neighbour (shifted by the wrong amount).
        npk = 0;
        const float thr = juce::jmax (maxMag * 1.0e-4f, 1.0e-6f), strong = maxMag * 0.01f;
        for (int k = 2; k < B - 2 && npk < kMaxPeaks; ++k)
        {
            const float m = mag[(size_t) k];
            if (m > thr && m > mag[(size_t) k - 1] && m >= mag[(size_t) k + 1] && (m > strong || (m > mag[(size_t) k - 2] && m >= mag[(size_t) k + 2])))
                pk[(size_t) npk++] = k;
        }
        for (int i = 0; i < npk; ++i)
        {
            int lo = i == 0 ? 1 : rEnd[(size_t) i - 1] + 1;
            int hi = B - 2;
            if (i + 1 < npk)
            {
                hi = pk[(size_t) i];
                for (int k = pk[(size_t) i]; k < pk[(size_t) i + 1]; ++k) if (mag[(size_t) k] < mag[(size_t) hi]) hi = k;
                if (hi == pk[(size_t) i]) hi = (pk[(size_t) i] + pk[(size_t) i + 1]) / 2;
            }
            rStart[(size_t) i] = lo; rEnd[(size_t) i] = hi;
        }

        // ---- spectral envelope for formant preservation ----
        const bool upFmt  = g.formantMode >= 1;
        const bool allFmt = g.formantMode >= 2;
        const bool needEnv = (upFmt && (g.up > 1.0e-4f || g.air > 1.0e-4f || (g.inter > 1.0e-4f && g.interRatio > 1.0f)))
                          || (allFmt && (g.sub > 1.0e-4f || g.inter > 1.0e-4f));
        if (needEnv) computeEnvelope (maxMag);
        const float fmtR = g.formantRatio;

        // ---- layers ----
        std::fill (YL.begin(), YL.begin() + B, C());
        std::fill (YR.begin(), YR.begin() + B, C());
        if (g.octSeparate) std::fill (YO.begin(), YO.begin() + B, C());
        std::fill (omAcc.begin(), omAcc.begin() + B, 0.0f);
        std::fill (wAcc.begin(), wAcc.begin() + B, 0.0f);
        const bool reset = onset;
        if (g.sub > 1.0e-4f) shift (layers[0], 0.5f, reset, gSub.data(), g.sub * 1.15f, g.sub * 1.15f, YL.data(), YR.data(), allFmt ? fmtR : 0.0f);
        else layers[0].n = 0;
        if (g.up > 1.0e-4f)
        {
            if (g.octSeparate) shift (layers[1], 2.0f, reset, gUp.data(), g.up * 0.95f, 0.0f, YO.data(), nullptr, upFmt ? fmtR : 0.0f);
            else               shift (layers[1], 2.0f, reset, gUp.data(), g.up * 0.95f, g.up * 0.95f, YL.data(), YR.data(), upFmt ? fmtR : 0.0f);
        }
        else layers[1].n = 0;
        if (g.air > 1.0e-4f) shift (layers[2], 4.0f, reset, gAir.data(), g.air * 0.9f, g.air * 0.9f, YL.data(), YR.data(), upFmt ? fmtR : 0.0f);
        else layers[2].n = 0;
        if (g.inter > 1.0e-4f) shift (layers[3], g.interRatio, reset, gUp.data(), g.inter * 0.9f, g.inter * 0.9f, YL.data(), YR.data(),
                                      (g.interRatio > 1.0f ? upFmt : allFmt) ? fmtR : 0.0f);
        else layers[3].n = 0;
        if (g.dbl > 1.0e-4f)
        {
            shift (layers[4], g.detRatio, reset, nullptr, g.dbl * 1.1f, 0.0f, YL.data(), YR.data(), 0.0f);
            shift (layers[5], 1.0f / g.detRatio, reset, nullptr, 0.0f, g.dbl * 1.1f, YL.data(), YR.data(), 0.0f);
        }
        else layers[4].n = layers[5].n = 0;

        // ---- bloom ----
        if (g.bloom > 1.0e-4f || ! bloomIdle)
        {
            bloomIdle = g.bloom <= 1.0e-4f;
            const float atk = 1.0f - std::exp (-(float) H / (0.22f * sr));
            const float rel = 1.0f - std::exp (-(float) H / (juce::jmax (0.2f, g.bloomSec) * sr));
            const float clear = g.follow * onsetEnv * 0.22f;
            // the per-bin drift is defined per hop of 512 samples at 48 kHz: scale it to the hop length in time
            const float hopScale = (float) H / (512.0f * sr / 48000.0f);
            const float driftKeep = std::pow (0.97f, hopScale), driftAmt = 0.05f * std::sqrt (hopScale);
            float peakB = 0.0f;
            const float aMin = juce::jmax (1.0e-9f, bloomPeak * g.bloom * 1.0e-5f);   // bins 100 dB below the pad's peak are not synthesised
            for (int k = 1; k < B - 1; ++k)
            {
                // source: the dry spectrum plus the harmony layers
                const float lm = 0.5f * (mag2 (YL[(size_t) k]) + mag2 (YR[(size_t) k])) + (g.octSeparate ? mag2 (YO[(size_t) k]) : 0.0f);
                const float src = mag[(size_t) k] * 0.75f + lm * 0.6f;
                // frequency of what sits in this bin (input partial or shifted layer partial)
                const float wIn = mag[(size_t) k] * 0.75f;
                const float w = wIn + wAcc[(size_t) k];
                if (! g.freeze)
                {
                    float& b = bm[(size_t) k];
                    b += (src - b) * (src > b ? atk : rel);
                    if (clear > 0.0f && src < 0.3f * b) b *= 1.0f - clear;   // follow: drop notes that stopped
                    if (w > 1.0e-7f && src > 0.25f * b)
                    {
                        const float f = (omega[(size_t) k] * wIn + omAcc[(size_t) k]) / w;
                        bOm[(size_t) k] += (juce::jlimit ((float) k - 1.5f, (float) k + 1.5f, f) - bOm[(size_t) k]) * 0.5f;
                    }
                    else if (bOm[(size_t) k] <= 0.0f) bOm[(size_t) k] = (float) k;
                }
                peakB = juce::jmax (peakB, bm[(size_t) k]);
                // slow, independent drift per side: a living, wide pad without detuned beating
                bOffL[(size_t) k] = bOffL[(size_t) k] * driftKeep + (rng.nextFloat() - 0.5f) * driftAmt;
                bOffR[(size_t) k] = bOffR[(size_t) k] * driftKeep + (rng.nextFloat() - 0.5f) * driftAmt;
                bPhL[(size_t) k] = wrap (bPhL[(size_t) k] + hopPhase * bOm[(size_t) k] + bOffL[(size_t) k]);
                bPhR[(size_t) k] = wrap (bPhR[(size_t) k] + hopPhase * bOm[(size_t) k] + bOffR[(size_t) k]);
                const float a = bm[(size_t) k] * g.bloom;
                if (a > aMin)
                {
                    const float tl = bPhL[(size_t) k] * (1.0f / twoPi), tr = bPhR[(size_t) k] * (1.0f / twoPi);
                    YL[(size_t) k] += C (a * sinTurns (tl + 0.25f), a * sinTurns (tl));
                    YR[(size_t) k] += C (a * sinTurns (tr + 0.25f), a * sinTurns (tr));
                }
            }
            bloomPeak = peakB;
        }

        // ---- resynthesis: L and R share one complex inverse FFT (L in the real part, R in the imaginary) ----
        synth (YL.data(), YR.data(), outL.data(), outR.data());
        if (g.octSeparate) synth (YO.data(), nullptr, outO.data(), nullptr);
        publishUi (g);
    }

    // True envelope (iterative cepstral smoothing) on a 4x max-pooled log spectrum: envV[j] = ln |envelope| at bin 4j.
    void computeEnvelope (float maxMag)
    {
        const int M = N / 4, half = M / 2;
        auto& efft = rffts[(size_t) order - 2];
        const float invM = 1.0f / (float) M;
        const float floorAmp = maxMag * 1.0e-5f + 1.0e-9f;
        for (int j = 0; j <= half; ++j)
        {
            const int k0 = juce::jmax (0, 4 * j - 2), k1 = juce::jmin (B - 1, 4 * j + 1);
            float m = 0.0f;
            for (int k = k0; k <= k1; ++k) m = juce::jmax (m, mag[(size_t) k]);
            envA0[(size_t) j] = envA[(size_t) j] = std::log (m + floorAmp);
        }
        // lifter order from a rough f0 (lowest strong peak): order ≈ fs / (2 f0), kept between ~2.4 kHz and
        // 4 pooled bins of resolution
        float f0 = 300.0f;
        for (int i = 0; i < npk; ++i)
            if (mag[(size_t) pk[(size_t) i]] > 0.1f * maxMag)
            {
                const float hz = omega[(size_t) pk[(size_t) i]] * sr / (float) N;
                if (hz > 50.0f) { f0 = hz; break; }
            }
        const int qLo = juce::jmax (4, (int) (sr / 2400.0f)), qHi = juce::jmax (qLo, N / 32);
        const int Q = juce::jlimit (qLo, qHi, (int) (sr / (2.0f * f0)));
        for (int q = 0; q <= Q; ++q) lifter[(size_t) q] = 0.54f + 0.46f * std::cos (juce::MathConstants<float>::pi * (float) q / (float) (Q + 1));
        for (int it = 0; it < 4; ++it)
        {
            // cepstrum of the even log spectrum (real), lifter (Hamming taper), back to a smooth log spectrum
            for (int j = 0; j <= half; ++j) envBuf[(size_t) j] = envA[(size_t) j];
            for (int j = 1; j < half; ++j) envBuf[(size_t) (M - j)] = envA[(size_t) j];
            efft.forward (envBuf.data(), spec.data());                       // cepstrum * M (real, even)
            for (int q = 0; q < M; ++q)
            {
                const int qq = q <= half ? q : M - q;
                envBuf[(size_t) q] = qq <= Q ? spec[(size_t) qq].real() * invM * lifter[(size_t) qq] : 0.0f;
            }
            efft.forward (envBuf.data(), spec.data());                       // back to the smooth log spectrum
            for (int j = 0; j <= half; ++j)
            {
                const float v = spec[(size_t) j].real();
                envV[(size_t) j] = v;
                envA[(size_t) j] = juce::jmax (envA0[(size_t) j], v);   // true envelope: lift to the peaks
            }
        }
    }

    inline float envAt (float bin) const
    {
        const int half = N / 8;
        const float j = juce::jlimit (0.0f, (float) half, bin * 0.25f);
        const int j0 = juce::jmin ((int) j, half - 1);
        const float f = j - (float) j0;
        return envV[(size_t) j0] + (envV[(size_t) j0 + 1] - envV[(size_t) j0]) * f;
    }

    // Moves every peak region by ratio r with identity phase locking. fmtR > 0: formant-corrected
    // (the destination gets the input envelope at dest / fmtR instead of the envelope moved with the pitch).
    void shift (LayerState& st, float r, bool resetPhase, const float* gain, float gl, float gr, C* outA, C* outB, float fmtR)
    {
        const float hopPhase = juce::MathConstants<float>::twoPi * (float) H / (float) N;
        LayerState& next = nextLayer; next.n = 0;
        int j = 0;   // walking index into the previous peaks (both lists sorted by bin)
        for (int i = 0; i < npk; ++i)
        {
            const int p = pk[(size_t) i];
            const float om = juce::jlimit ((float) p - 1.0f, (float) p + 1.0f, omega[(size_t) p]);
            const float omOut = r * om;
            const float sf = omOut - om;                  // exact shift in bins
            const int s = (int) std::floor (sf);
            const float frac = sf - (float) s;            // split between destination bins s and s+1
            float psi = phi[(size_t) p];
            if (! resetPhase && st.n > 0)
            {
                while (j + 1 < st.n && std::abs (st.bin[(size_t) j + 1] - p) <= std::abs (st.bin[(size_t) j] - p)) ++j;
                const int tol = juce::jmax (2, p / 40);
                if (std::abs (st.bin[(size_t) j] - p) <= tol)
                    psi = st.psi[(size_t) j] + hopPhase * 0.5f * (omOut + st.om[(size_t) j]);
            }
            psi = wrap (psi);
            float fg = 1.0f;
            if (fmtR > 0.0f)
                fg = juce::jlimit (0.01f, 4.0f, std::exp (envAt (omOut / fmtR) - envAt (om)));
            const C rot = std::polar (fg, psi - phi[(size_t) p]);
            const float w0 = 1.0f - frac, w1 = frac;
            for (int k = rStart[(size_t) i]; k <= rEnd[(size_t) i]; ++k)
            {
                const int d = k + s;
                if (d >= B - 1) break;
                if (d + 1 < 1) continue;
                const C z = X[(size_t) k] * rot;
                const float a = mag[(size_t) k] * fg * (gl + gr) * 0.5f;
                if (d >= 1)
                {
                    const float gg = (gain != nullptr ? gain[d] : 1.0f) * w0;
                    if (gl > 0.0f) outA[d] += z * (gl * gg);
                    if (outB != nullptr && gr > 0.0f) outB[d] += z * (gr * gg);
                    omAcc[(size_t) d] += omOut * a * w0; wAcc[(size_t) d] += a * w0;
                }
                if (w1 > 0.0f && d + 1 < B - 1)
                {
                    const float gg = (gain != nullptr ? gain[d + 1] : 1.0f) * w1;
                    if (gl > 0.0f) outA[d + 1] += z * (gl * gg);
                    if (outB != nullptr && gr > 0.0f) outB[d + 1] += z * (gr * gg);
                    omAcc[(size_t) d + 1] += omOut * a * w1; wAcc[(size_t) d + 1] += a * w1;
                }
            }
            if (next.n < kMaxPeaks) { next.bin[(size_t) next.n] = p; next.psi[(size_t) next.n] = psi; next.om[(size_t) next.n] = omOut; ++next.n; }
        }
        std::swap (st.bin, next.bin); std::swap (st.psi, next.psi); std::swap (st.om, next.om); st.n = next.n;
    }

    // One complex inverse FFT for two real spectra (a in the real part, b in the imaginary part), overlap-added.
    void synth (const C* a, const C* b, float* dstA, float* dstB)
    {
        using JC = juce::dsp::Complex<float>;
        const C I (0.0f, 1.0f);
        for (int k = 0; k < B; ++k)
        {
            const float sgn = (k & 1) ? -1.0f : 1.0f;   // back from the zero-phase convention
            C l = a[k] * sgn, r = b != nullptr ? b[k] * sgn : C();
            if (k == 0 || k == B - 1) { l = C (l.real(), 0.0f); r = C (r.real(), 0.0f); }
            const C z = l + I * r;
            zin[(size_t) k] = JC (z.real(), z.imag());
            if (k > 0 && k < B - 1)
            {
                const C zc = std::conj (l) + I * std::conj (r);
                zin[(size_t) (N - k)] = JC (zc.real(), zc.imag());
            }
        }
        ffts[(size_t) order]->perform (zin.data(), zout.data(), true);
        const float norm = 1.0f / 1.5f;   // Hann analysis x Hann synthesis at 4x overlap
        for (int i = 0; i < N; ++i)
        {
            const float w = win[(size_t) i] * norm;
            int o = outPos + i; if (o >= N) o -= N;
            dstA[o] += zout[(size_t) i].real() * w;
            if (dstB != nullptr) dstB[o] += zout[(size_t) i].imag() * w;
        }
    }

    void publishUi (const Gains& g)
    {
        if (++uiTick % 2) return;
        auto toUi = [this] (float m) { const float db = juce::Decibels::gainToDecibels (m / (float) N * 4.0f, -90.0f); return juce::jlimit (0.0f, 1.0f, (db + 78.0f) / 72.0f); };
        for (int b = 0; b < kUiBands; ++b)
        {
            const int k0 = juce::jlimit (1, B - 2, (int) (bandHz[(size_t) b] * 0.94f * (float) N / sr));
            const int k1 = juce::jlimit (k0, B - 2, (int) (bandHz[(size_t) b] * 1.06f * (float) N / sr));
            float mi = 0, ml = 0, mb = 0;
            for (int k = k0; k <= k1; ++k)
            {
                mi = juce::jmax (mi, mag[(size_t) k]);
                ml = juce::jmax (ml, wAcc[(size_t) k]);
                mb = juce::jmax (mb, bm[(size_t) k] * g.bloom);
            }
            uiIn[(size_t) b].store (toUi (mi));
            uiLayer[(size_t) b].store (toUi (ml));
            uiBloom[(size_t) b].store (toUi (mb));
        }
    }

    static inline float mag2 (C z) { return std::sqrt (z.real() * z.real() + z.imag() * z.imag()); }
    static inline float wrap (float a) { return a - juce::MathConstants<float>::twoPi * std::floor ((a + juce::MathConstants<float>::pi) / juce::MathConstants<float>::twoPi); }

    float sr = 48000.0f;
    int maxN = 4096, N = 2048, H = 512, B = 1025, order = 11, subTone = 0;
    std::array<std::unique_ptr<juce::dsp::FFT>, 16> ffts;
    std::array<RealFFT, 16> rffts;
    std::vector<float> win, inRing, outL, outR, outO, fbuf, envA, envA0, envV, envBuf, lifter;
    std::vector<C> X, YL, YR, YO, spec;
    std::vector<juce::dsp::Complex<float>> zin, zout;
    std::vector<float> mag, phi, prevPhi, omega, prevMag, bm, bOm, bPhL, bPhR, bOffL, bOffR, omAcc, wAcc, gSub, gAir, gUp;
    std::array<int, kMaxPeaks> pk {}, rStart {}, rEnd {};
    int npk = 0;
    std::array<LayerState, 6> layers;   // sub, oct, air, interval, spectral double L / R
    LayerState nextLayer;
    std::array<float, kUiBands> bandHz {};
    int ringPos = 0, hopCount = 0, outPos = 0, uiTick = 0, sinceSignal = 0, onsetCount = 0;
    float onsetEnv = 0.0f, fluxAvg = 0.0f, bloomPeak = 0.0f;
    bool bloomIdle = true, idle = false;
    juce::Random rng { 7 };
};

//==============================================================================
class Engine
{
public:
    static constexpr double kCaptureSeconds = 34.0;

    // ---- UI feedback ----
    std::atomic<float> uiInLevel { 0 }, uiOutLevel { 0 }, uiBrightness { 0.5f }, uiPanPos { 0 }, uiDuck { 0 };
    SpectralLayers& spectral() { return spec; }

    // ---- capture rings (read by the message thread) ----
    std::vector<float> capWet[2], capFull[2];
    std::atomic<int64_t> capWritten { 0 };
    int capLen = 1;

    void prepare (double sampleRate, int quality)
    {
        sr = (float) sampleRate;
        spec.prepare (sr);
        limiter.prepare (sr);
        maxDry = fftSizeFor (kNumQualities - 1, sr) + 4;
        for (auto& d : dryDelay) d.assign ((size_t) maxDry, 0.0f);
        wobLen = (int) (0.03 * sampleRate);
        for (auto& w : wob) w.assign ((size_t) wobLen, 0.0f);
        octLen = (int) (0.032 * sampleRate) + 4;
        octBuf.assign ((size_t) octLen, 0.0f);
        reverb.prepare (sr);
        for (auto& d : dblShift) d.prepare ((int) (0.09 * sampleRate), sr, 0.05f, 0.005f, 0.003f);
        capLen = (int) (kCaptureSeconds * sampleRate);
        for (int c = 0; c < 2; ++c) { capWet[c].assign ((size_t) capLen, 0.0f); capFull[c].assign ((size_t) capLen, 0.0f); }
        capWritten.store (0);
        onsetQ.assign (64, 0);
        // smoothing times
        for (auto& s : sm) s.setTime (0.03f, sr);
        for (auto* s : { &smLayer, &smDry, &smOut, &smSpace, &smPan, &smWidth, &smTex, &smSpaceOn, &smMotion, &smLofi, &smDblN, &smMono, &smFmt })
            s->setTime (0.02f, sr);
        smOctDelay.setTime (0.08f, sr);
        brightA = std::exp (-juce::MathConstants<float>::twoPi * 2500.0f / sr);
        detHp.setLowpass (150.0f, sr);
        detFastA = 1.0f - std::exp (-1.0f / (0.0005f * sr)); detFastR = 1.0f - std::exp (-1.0f / (0.015f * sr));
        detSlowA = 1.0f - std::exp (-1.0f / (0.030f * sr)); detSlowR = 1.0f - std::exp (-1.0f / (0.200f * sr));
        {
            // 8th-order Butterworth (Q 0.51 / 0.60 / 0.90 / 2.56): side below 120 Hz -26 dB at 82 Hz, -48 dB at 60 Hz
            static const float ks[4] = { 1.9616f, 1.6629f, 1.1111f, 0.3902f };
            for (int i = 0; i < 4; ++i) { monoHp[i].k = ks[i]; monoHp[i].set (120.0f, sr); }
        }
        revSleep = (int) (0.5f * sr);
        rampStep = 1.0f / (0.02f * sr);
        curQuality = juce::jlimit (0, kNumQualities - 1, quality);
        pendingQuality = -1;
        applyQuality (curQuality);
        latencyChanged = false;
        reset();
    }

    int getLatency() const { return N + limiter.getLookahead(); }
    int getQuality() const { return curQuality; }

    void reset()
    {
        spec.reset();
        for (auto& d : dryDelay) std::fill (d.begin(), d.end(), 0.0f);
        for (auto& w : wob) std::fill (w.begin(), w.end(), 0.0f);
        std::fill (octBuf.begin(), octBuf.end(), 0.0f);
        reverb.reset(); hp.reset(); lp.reset(); for (auto& f : monoHp) f.reset(); limiter.reset(); revIn = 0.0f; specIn = 0.0f;
        for (auto& d : dblShift) d.reset();
        dryPos = 0; wobPos = 0; wobPh = 0; wob2Ph = 0; holdCount = 0; octPos = 0;
        hold[0] = hold[1] = 0.0f; brightLp = 0.0f; brightE = brightT = 1.0e-6f;
        lastMode = -1; lastDecay = -1.0f; spaceFade = 1.0f; pendingMode = -1; spaceActive = false;
        detHp.z = 0.0f; detFast = detSlow = 0.0f; refractory = 0; qHead = qTail = 0; counter = 0; duck = 0.0f; duckGate = 0; postOnset = 0;
        qFade = 1.0f; freePpq = 0.0;
        snapNext = true; sanitizeTrips = 0; bypassed = false; revQuiet = 0;
    }

    void setParams (const Params& p)
    {
        params = p;
        if (lastMode < 0) { reverb.setMode (p.spaceMode, p.decay); lastMode = p.spaceMode; lastDecay = p.decay; }
        else if (p.spaceMode != lastMode) pendingMode = p.spaceMode;          // crossfaded in process()
        else
        {
            pendingMode = -1;
            if (std::abs (p.decay - lastDecay) > 1.0e-3f) { reverb.setMode (p.spaceMode, p.decay); lastDecay = p.decay; }
        }
        hp.set (p.lowCutHz, sr); lp.set (p.highCutHz, sr);
        const int q = juce::jlimit (0, kNumQualities - 1, p.quality);
        pendingQuality = q != curQuality ? q : -1;
        spec.configure (N, juce::jlimit (0, 4, p.subTone));
    }

    // true once after the STFT size (and so the latency) changed
    bool takeLatencyChange() { const bool c = latencyChanged; latencyChanged = false; return c; }

    void processBypassed (float* L, float* R, int n)
    {
        // pure delay by the reported latency (host bypass): dry delay + limiter look-ahead delay
        for (int i = 0; i < n; ++i)
        {
            float l = L[i], r = R != nullptr ? R[i] : L[i];
            readWriteDry (l, r);
            dblShift[0].push (0.5f * (l + r)); dblShift[1].push (0.5f * (l + r));
            limiter.delayOnly (l, r);
            L[i] = l; if (R != nullptr) R[i] = r;
        }
        bypassed = true;
    }

    void process (float* L, float* R, int n, const BlockInfo& info)
    {
        if (bypassed)
        {
            // back from bypass: restart the layers and fade them in
            bypassed = false;
            spec.reset(); reverb.reset(); specIn = revIn = 0.0f;
            for (auto& s : sm) s.v = 0.0f;
            smDblN.v = 0.0f; smSpaceOn.v = 0.0f;
        }
        const auto& p = params;
        const bool stereo = R != nullptr;
        // targets
        const float tgt[6] = { p.harmOn ? p.sub : 0.0f, p.harmOn ? p.up : 0.0f, p.harmOn ? p.air : 0.0f,
                               p.harmOn ? p.inter : 0.0f, p.harmOn && p.doubleMode == 0 ? p.dbl : 0.0f, p.bloomOn ? p.bloom : 0.0f };
        const float dblNTarget = p.harmOn && p.doubleMode == 1 ? p.dbl : 0.0f;
        const float layerGainT = juce::Decibels::decibelsToGain (p.layerDb);
        const float outGainT = juce::Decibels::decibelsToGain (p.outDb);
        const float texT = p.textureOn ? 1.0f : 0.0f, spaceT = p.spaceOn ? 1.0f : 0.0f, motionT = p.motionOn ? 1.0f : 0.0f;
        const float monoT = p.monoBass ? 1.0f : 0.0f;
        if (snapNext)
        {
            for (int i = 0; i < 6; ++i) sm[i].v = tgt[i];
            smDblN.v = dblNTarget; smLayer.v = layerGainT; smDry.v = p.dry; smOut.v = outGainT; smSpace.v = p.spaceAmt;
            smPan.v = p.panDepth; smWidth.v = p.width; smTex.v = texT; smSpaceOn.v = spaceT; smMotion.v = motionT; smLofi.v = p.lofi;
            smMono.v = monoT; smOctDelay.v = p.octDelayMs; smFmt.v = p.formantSt;
            snapNext = false;
        }

        SpectralLayers::Gains g;
        g.interRatio = std::exp2 (intervalSemis (p.interval) / 12.0f);
        g.detRatio = std::exp2 (p.detuneCents / 1200.0f);
        g.bloomSec = p.bloomSec; g.follow = p.follow; g.freeze = p.freeze;
        g.formantMode = juce::jlimit (0, 2, p.formantMode);

        // texture: wow and flutter as a modulated delay; the delay depth scales with 1/rate so the pitch
        // deviation stays the same when the rates move (the v2 rates 0.6 / 5.82 Hz give the v2 depths)
        const float wobBase = p.wobble * 0.004f * sr;
        const float wowAmp = wobBase * 0.4f * (0.6f / juce::jlimit (0.3f, 3.0f, p.wowHz));
        const float flutAmp = wobBase * 0.1f * (5.82f / juce::jlimit (5.0f, 15.0f, p.flutterHz));
        const bool wobOn = wobBase > 0.5f;
        const int holdN = 1 + (int) (p.lofi * p.lofi * 7.0f);
        const float bits = 16.0f - 10.0f * p.lofi;
        const float qStep = std::pow (2.0f, 1.0f - bits);
        const float drive = 1.0f + p.lofi * 3.0f;
        const float tanhDrive = std::tanh (drive);
        const double panBeats = panRateBeats()[(size_t) juce::jlimit (0, 5, p.panRate)];
        const double bps = juce::jlimit (20.0, 999.0, info.bpm) / (60.0 * sr);
        const double ppq = info.playing ? info.ppq : freePpq;
        const float dblBaseR = juce::jlimit (10.0f, 30.0f, p.doubleMs) * 0.001f * sr;
        dblShift[0].setBaseDelay (dblBaseR * 0.75f); dblShift[1].setBaseDelay (dblBaseR);
        const float detUp = std::exp2 (p.detuneCents / 1200.0f);
        const float attackAmt = juce::jlimit (0.0f, 1.0f, p.attackKeep);
        float pkIn = 0, pkOut = 0, maxDuck = 0.0f;

        for (int i = 0; i < n; ++i)
        {
            // ---- quality switch: fade out, switch the STFT size, fade in (the processor reports the latency) ----
            if (pendingQuality >= 0 || qFade < 1.0f)
            {
                const float stepF = 1.0f / (0.02f * sr);
                if (pendingQuality >= 0)
                {
                    qFade -= stepF;
                    if (qFade <= 0.0f) { qFade = 0.0f; applyQuality (pendingQuality); pendingQuality = -1; }
                }
                else qFade = juce::jmin (1.0f, qFade + stepF);
            }

            float inL = L[i], inR = stereo ? R[i] : L[i];
            if (! std::isfinite (inL)) inL = 0.0f;
            if (! std::isfinite (inR)) inR = 0.0f;
            pkIn = juce::jmax (pkIn, std::abs (inL), std::abs (inR));
            const float mono = 0.5f * (inL + inR);
            brightLp = mono + (brightLp - mono) * brightA;
            const float hiE = mono - brightLp;
            brightE = brightE * 0.99995f + hiE * hiE;
            brightT = brightT * 0.99995f + mono * mono;

            // ---- onset detector on the (undelayed) input: schedules the ATTACK KEEP duck N samples ahead ----
            {
                const float e = std::abs (detHp.hp (mono));
                detFast += (e - detFast) * (e > detFast ? detFastA : detFastR);
                detSlow += (e - detSlow) * (e > detSlow ? detSlowA : detSlowR);
                if (refractory > 0) --refractory;
                else if (detFast > 2.0f * detSlow + 1.0e-4f)
                {
                    pushOnset (counter + (int64_t) N);   // output time of this onset
                    refractory = (int) (0.05f * sr);
                }
            }

            // dry, delayed to line up with the layers
            float dL = inL, dR = inR;
            readWriteDry (dL, dR);

            // ---- smoothed gains ----
            g.sub = sm[0].next (tgt[0]); g.up = sm[1].next (tgt[1]); g.air = sm[2].next (tgt[2]);
            g.inter = sm[3].next (tgt[3]); g.dbl = sm[4].next (tgt[4]); g.bloom = sm[5].next (tgt[5]);
            g.formantRatio = std::exp2 (smFmt.next (p.formantSt) / 12.0f);
            const float octD = smOctDelay.next (p.octDelayMs);
            g.octSeparate = p.octDelayMs > 0.01f || octD > 0.01f;

            // ---- harmony + bloom ----
            float x[2], xo;
            specIn = juce::jmin (1.0f, specIn + rampStep);
            spec.process (mono * specIn, x[0], x[1], xo, g);

            // OCT layer with its own pre-delay (always read so overlapping frames finish cleanly)
            {
                octBuf[(size_t) octPos] = xo;
                const float d = juce::jlimit (0.0f, (float) (octLen - 3), octD * 0.001f * sr);
                float rp = (float) octPos - d; if (rp < 0.0f) rp += (float) octLen;
                int a = (int) rp; if (a >= octLen) a -= octLen;
                const float f = rp - (float) a;
                const int a1 = a + 1 >= octLen ? 0 : a + 1;
                const float o = octBuf[(size_t) a] + (octBuf[(size_t) a1] - octBuf[(size_t) a]) * f;
                if (++octPos >= octLen) octPos = 0;
                x[0] += o; x[1] += o;
            }

            // ---- ATTACK KEEP: duck the vocoder layers over the pre-echo, let the clean dry attack through ----
            {
                while (qHead != qTail && onsetQ[(size_t) qHead] - preDuck <= counter)
                {
                    duckGate = preDuck + holdDuck;           // gate open from (onset - pre) to (onset + hold)
                    postOnset = preDuck + holdDuck + relDuck; // transient pass from the onset on
                    qHead = (qHead + 1) % (int) onsetQ.size();
                }
                if (duckGate > 0) { duck += (1.0f - duck) * duckAtk; --duckGate; }
                else duck += (0.0f - duck) * duckRel;
                float pass = 0.0f;
                if (postOnset > 0) { if (postOnset <= relDuck + holdDuck) pass = duck; --postOnset; }
                const float amt = attackAmt * duck;
                maxDuck = juce::jmax (maxDuck, amt);
                if (amt > 1.0e-5f)
                {
                    const float lw = juce::jmin (1.0f, g.sub + g.up + g.air + g.inter + g.dbl);
                    const float dm = 0.5f * (dL + dR) * attackAmt * pass * lw;
                    x[0] = x[0] * (1.0f - amt) + dm;
                    x[1] = x[1] * (1.0f - amt) + dm;
                }
            }

            // ---- natural double: delay-based micro-shifters on the aligned dry ----
            {
                const float dg = smDblN.next (dblNTarget);
                dblIn = juce::jmin (1.0f, dblIn + rampStep);
                const float dm = 0.5f * (dL + dR) * dblIn;
                if (dg > 1.0e-5f)
                {
                    const float a = dblShift[0].process (dm, detUp), b = dblShift[1].process (dm, 1.0f / detUp);
                    x[0] += a * dg * 1.05f; x[1] += b * dg * 1.05f;
                }
                else { dblShift[0].push (dm); dblShift[1].push (dm); }
            }

            // ---- texture (crossfaded on/off) ----
            {
                const float tm = smTex.next (texT);
                const float lofiMix = juce::jmin (1.0f, smLofi.next (p.lofi) * 1.5f);
                for (int c = 0; c < 2; ++c) wob[c][(size_t) wobPos] = x[c];
                if (tm > 1.0e-5f)
                {
                    float y[2] = { x[0], x[1] };
                    wobPh += p.wowHz / sr; if (wobPh >= 1.0f) wobPh -= 1.0f;
                    wob2Ph += p.flutterHz / sr; if (wob2Ph >= 1.0f) wob2Ph -= 1.0f;
                    if (wobOn)
                    {
                        const float dly = 2.0f + wowAmp * (1.0f + sinTurns (wobPh)) + flutAmp * (1.0f + sinTurns (wob2Ph));
                        for (int c = 0; c < 2; ++c) y[c] = readWob (c, dly);
                    }
                    if (lofiMix > 1.0e-4f)
                    {
                        if (++holdCount >= holdN) { holdCount = 0; hold[0] = y[0]; hold[1] = y[1]; }
                        for (int c = 0; c < 2; ++c)
                        {
                            float qv = std::round (hold[c] / qStep) * qStep;
                            qv = std::tanh (qv * drive) / tanhDrive;
                            y[c] = y[c] + (qv - y[c]) * lofiMix;
                        }
                    }
                    for (int c = 0; c < 2; ++c)
                    {
                        float l1, h1, l2, h2;
                        if (p.lowCutHz > 20.5f) { hp.tick (y[c], c, l1, h1); y[c] = h1; }
                        if (p.highCutHz < 19900.0f) { lp.tick (y[c], c, l2, h2); y[c] = l2; }
                        x[c] = x[c] + (y[c] - x[c]) * tm;
                    }
                }
                if (++wobPos >= wobLen) wobPos = 0;
            }

            // ---- space (crossfaded on/off and between modes) ----
            {
                const float so = smSpaceOn.next (spaceT);
                if (pendingMode >= 0)
                {
                    spaceFade -= 1.0f / (0.015f * sr);
                    if (spaceFade <= 0.0f) { spaceFade = 0.0f; reverb.reset(); revIn = 0.0f; reverb.setMode (pendingMode, p.decay); lastMode = pendingMode; lastDecay = p.decay; pendingMode = -1; }
                }
                else if (spaceFade < 1.0f) spaceFade = juce::jmin (1.0f, spaceFade + 1.0f / (0.015f * sr));
                const float amt = smSpace.next (p.spaceAmt) * so;
                if (so > 1.0e-5f)
                {
                    // after 0.5 s of silence in and (nearly) out, the reverb sleeps until signal comes back
                    const bool quietIn = std::abs (x[0]) < 1.0e-9f && std::abs (x[1]) < 1.0e-9f;
                    if (! quietIn) revQuiet = 0;
                    float rl = 0.0f, rr = 0.0f;
                    if (revQuiet < revSleep)
                    {
                        revIn = juce::jmin (1.0f, revIn + rampStep);
                        reverb.process (x[0] * revIn, x[1] * revIn, rl, rr);
                        if (quietIn && std::abs (rl) < 1.0e-7f && std::abs (rr) < 1.0e-7f) { if (++revQuiet >= revSleep) { reverb.reset(); revIn = 0.0f; } }
                        else revQuiet = 0;
                    }
                    const float sf = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * spaceFade);
                    x[0] = x[0] * (1.0f - 0.5f * amt) + rl * amt * 0.9f * sf;
                    x[1] = x[1] * (1.0f - 0.5f * amt) + rr * amt * 0.9f * sf;
                    spaceActive = true;
                }
                else if (spaceActive) { reverb.reset(); revIn = 0.0f; spaceActive = false; }   // fully off: no stale tail on the next switch-on
            }

            // ---- motion ----
            float panPos = 0.0f;
            {
                const float mo = smMotion.next (motionT);
                const float depth = smPan.next (p.panDepth) * mo;
                const float wdt = 1.0f + (smWidth.next (p.width) - 1.0f) * mo;
                if (mo > 1.0e-5f)
                {
                    const double ph = (ppq + i * bps) / panBeats;
                    panPos = sinTurns ((float) (ph - std::floor (ph))) * depth;
                    const float angT = (panPos + 1.0f) * 0.125f;   // quarter turn = 90 degrees
                    x[0] *= sinTurns (angT + 0.25f) * 1.41421356f; x[1] *= sinTurns (angT) * 1.41421356f;
                    const float mid = 0.5f * (x[0] + x[1]), side = 0.5f * (x[0] - x[1]) * wdt;
                    x[0] = mid + side; x[1] = mid - side;
                }
            }

            // ---- mono bass: the side of the layers is high-passed at 120 Hz (24 dB/oct) ----
            {
                const float mb = smMono.next (monoT);
                if (mb > 1.0e-5f)
                {
                    const float mid = 0.5f * (x[0] + x[1]), side = 0.5f * (x[0] - x[1]);
                    float h = side;
                    for (auto& f : monoHp) { float l1, h1; f.tick (h, 0, l1, h1); h = h1; }
                    const float s2 = side + (h - side) * mb;
                    x[0] = mid + s2; x[1] = mid - s2;
                }
            }

            const float layerGain = smLayer.next (layerGainT), outGain = smOut.next (outGainT), dryG = smDry.next (p.dry);
            const float wl = x[0] * layerGain, wr = x[1] * layerGain;
            const float qf = qFade >= 1.0f ? 1.0f : 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * qFade);
            float oL = (dL * dryG + wl) * outGain * qf, oR = (dR * dryG + wr) * outGain * qf;
            if (! (std::abs (oL) < 1.0e4f) || ! (std::abs (oR) < 1.0e4f))   // NaN / runaway guard
            {
                oL = oR = 0.0f; ++sanitizeTrips;
                spec.reset(); reverb.reset(); hp.reset(); lp.reset(); for (auto& f : monoHp) f.reset(); revIn = specIn = 0.0f;
            }
            if (! stereo) { oL = 0.5f * (oL + oR); oR = oL; }
            const float cL = oL, cR = oR;
            limiter.process (oL, oR);
            pkOut = juce::jmax (pkOut, std::abs (oL), std::abs (oR));
            L[i] = oL; if (stereo) R[i] = oR;

            const int64_t cw = capWritten.load (std::memory_order_relaxed);
            const int ci = (int) (cw % capLen);
            capWet[0][(size_t) ci] = wl * outGain; capWet[1][(size_t) ci] = wr * outGain;
            capFull[0][(size_t) ci] = juce::jlimit (-1.0f, 1.0f, cL); capFull[1][(size_t) ci] = juce::jlimit (-1.0f, 1.0f, cR);
            capWritten.store (cw + 1, std::memory_order_release);
            uiPanLocal = panPos;
            ++counter;
        }
        if (! info.playing) freePpq += n * bps;

        uiInLevel.store (pkIn); uiOutLevel.store (pkOut); uiDuck.store (maxDuck);
        uiBrightness.store (juce::jlimit (0.0f, 1.0f, std::sqrt (brightE / (brightT + 1.0e-9f)) * 2.2f));
        uiPanPos.store (uiPanLocal);
    }

    int getSanitizeTrips() const { return sanitizeTrips; }

private:
    void applyQuality (int q)
    {
        curQuality = q;
        const int newN = fftSizeFor (q, sr);
        spec.configure (newN, juce::jlimit (0, 4, params.subTone));
        if (newN != N)
        {
            N = newN; specIn = 0.0f;
            // the dry path jumped in time: restart the natural double from its (faded-in) input
            dblShift[0].reset(); dblShift[1].reset(); dblIn = 0.0f;
            latencyChanged = true;
            qHead = qTail = 0; duckGate = postOnset = 0;
        }
        // ATTACK KEEP timing follows the window: duck from N/2 before the onset, hold 6 ms, release over N/4 + 25 ms
        preDuck = N / 2;
        holdDuck = (int) (0.006f * sr);
        relDuck = N / 4 + (int) (0.025f * sr);
        duckAtk = 1.0f - std::exp (-4.0f / (float) preDuck);
        duckRel = 1.0f - std::exp (-3.0f / (float) relDuck);
    }

    inline void readWriteDry (float& l, float& r)
    {
        // ring sized for the largest STFT, read N samples behind the write position (a size switch keeps it continuous)
        dryDelay[0][(size_t) dryPos] = l; dryDelay[1][(size_t) dryPos] = r;
        int rp = dryPos - N; if (rp < 0) rp += maxDry;
        l = dryDelay[0][(size_t) rp]; r = dryDelay[1][(size_t) rp];
        if (++dryPos >= maxDry) dryPos = 0;
    }

    void pushOnset (int64_t t)
    {
        const int nq = (int) onsetQ.size();
        const int nt = (qTail + 1) % nq;
        if (nt == qHead) return;   // full (cannot happen with the 50 ms refractory time)
        onsetQ[(size_t) qTail] = t; qTail = nt;
    }

    inline float readWob (int c, float d) const
    {
        float rp = (float) wobPos - d; while (rp < 0.0f) rp += (float) wobLen;
        int i = (int) rp; if (i >= wobLen) i -= wobLen;
        const float f = rp - (float) i;
        const int i1 = i + 1 >= wobLen ? 0 : i + 1;
        return wob[c][(size_t) i] + (wob[c][(size_t) i1] - wob[c][(size_t) i]) * f;
    }

    float sr = 48000.0f;
    Params params;
    SpectralLayers spec;
    SafetyLimiter limiter;
    std::vector<float> dryDelay[2];
    int dryPos = 0, maxDry = 1, N = 2048, curQuality = 1, pendingQuality = -1;
    float qFade = 1.0f;
    bool latencyChanged = false, bypassed = false, snapNext = true, spaceActive = false;
    double freePpq = 0.0;
    std::vector<float> wob[2];
    int wobLen = 1, wobPos = 0, holdCount = 0;
    float wobPh = 0.0f, wob2Ph = 0.0f, hold[2] {};
    std::vector<float> octBuf; int octLen = 1, octPos = 0;
    Smooth sm[6], smLayer, smDry, smOut, smSpace, smPan, smWidth, smTex, smSpaceOn, smMotion, smLofi, smDblN, smMono, smOctDelay, smFmt;
    SVF2 hp, lp, monoHp[4];
    float revIn = 1.0f, specIn = 1.0f, dblIn = 1.0f, rampStep = 0.001f;   // input fade-ins after a reset of the reverb / the vocoder
    Reverb reverb;
    PitchShifter dblShift[2];
    int lastMode = -1, pendingMode = -1, revQuiet = 0, revSleep = 24000; float lastDecay = -1.0f, spaceFade = 1.0f;
    float brightLp = 0.0f, brightE = 1.0e-6f, brightT = 1.0e-6f, brightA = 0.7f, uiPanLocal = 0.0f;
    // attack keep
    OnePole detHp;
    float detFast = 0, detSlow = 0, detFastA = 0, detFastR = 0, detSlowA = 0, detSlowR = 0;
    int refractory = 0;
    std::vector<int64_t> onsetQ; int qHead = 0, qTail = 0;
    int64_t counter = 0;
    int preDuck = 1024, holdDuck = 288, relDuck = 1700, duckGate = 0, postOnset = 0;
    float duck = 0.0f, duckAtk = 0.01f, duckRel = 0.001f;
    int sanitizeTrips = 0;
};

} // namespace ly
