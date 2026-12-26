#pragma once

// Velvet Canyon - delay engine (v2)
//
// Grew out of DelayEngine.h (which stays untouched because Velvet Yakamoz uses it). Everything here is new.
//
// Signal flow per echo line ("stage"):
//     input + feedback  ->  [user filters if "All echoes"]  ->  MACHINE (record path)  ->  delay line
//     delay line read   ->  wet out
//                       ->  [user filters if "Repeats"]  ->  [diffusers]  ->  x feedback  ->  next stage / back
// Because the machine sits in the record path, the FIRST echo already has the character of the mode and
// every further repeat gets one more pass through it (generation loss), like a real tape echo or BBD pedal.
//
// Machines (mode):
//   0 DIGITAL   : clean, integer-sample reads (bit-transparent repeats), crossfaded time changes.
//   1 TAPE      : pre-emphasis -> ADAA tanh saturation -> de-emphasis (highs saturate first, like tape),
//                 head bump (speed dependent, peak-normalised), HF loss per pass, LF loss, hiss,
//                 wow (two sines + random drift) and flutter (two sines + jitter), pitch-gliding time changes.
//   2 ANALOG    : bucket-brigade model: 4th-order anti-alias filter -> 2:1 compressor -> BBD (biased soft clip,
//                 noise) -> 4th-order reconstruction filter -> 1:2 expander. Bandwidth follows the virtual clock
//                 (longer delay = slower clock = darker repeats). Companded noise breathes with the signal.
//   3 DIFFUSE   : all-pass diffusers in the feedback loop, echoes smear into a reverb-like wash.
//   4 MULTI-HEAD: tape loop with three playback heads at 1x, 2x, 3x the time, any combination.
//   5 REVERSE   : each echo plays backwards (two overlapping windowed grains, constant-power sum).
//   6 CASSETTE  : narrow-band lo-fi tape: strong irregular wow, flutter, early saturation, hiss and dropouts.
// Stereo: 0 Stereo, 1 Ping-Pong (mono in, L<->R), 2 Wide (R offset + cross-feed), 3 Mono.
// Groove (swing) uses a two-stage loop: echoes alternate 2T*sw and 2T*(1-sw); at 50 % it is the plain delay.
// Mode/stereo changes crossfade (25 ms) between two complete processing "slots".
// Feedback: every linear part of the loop has |H| <= 1 and every saturator has unity small-signal gain,
// so the loop decays for feedback < 100 %; above that a soft limiter holds controlled self-oscillation.

#include <array>
#include <atomic>
#include <cmath>
#include <complex>
#include <cstdint>
#include <vector>
#include <juce_audio_basics/juce_audio_basics.h>

namespace cy
{

enum Mode { modeDigital = 0, modeTape, modeAnalog, modeDiffuse, modeMulti, modeReverse, modeCassette, numModes };
enum StereoMode { stStereo = 0, stPingPong, stWide, stMono };

inline const std::array<double, 15>& divisionBeats()
{
    static const std::array<double, 15> d { 1.0 / 16, 1.0 / 8, 1.0 / 6, 1.0 / 4, 1.0 / 3, 3.0 / 8,
                                            1.0 / 2, 2.0 / 3, 3.0 / 4, 1.0, 4.0 / 3, 3.0 / 2, 2.0, 3.0, 4.0 };
    return d;
}

struct Params
{
    int   mode = modeTape;
    int   stereo = stStereo;
    bool  sync = true;
    int   divL = 6, divR = 8;
    float msL = 375.0f, msR = 500.0f;
    int   link = 1;              // 0 free, 1 link, 2 ratio
    float feedback = 0.45f;      // 0..1.1
    float lowCutHz = 120.0f, highCutHz = 9000.0f;
    float drive = 0.25f;         // 0..1
    float mod = 0.3f;            // 0..1
    float diffusion = 0.6f;      // 0..1
    float duck = 0.0f;           // 0..1
    float duckReleaseMs = 250.0f;
    bool  freeze = false;
    float width = 1.0f;          // 0..1.5
    float mix = 0.3f, outDb = 0.0f;
    // v2
    float groove = 0.5f;         // 0.5 straight .. 0.75 heavy swing
    float feelMs = 0.0f;         // -50..+50 (negative = rush)
    float ratio = 0.75f;         // R = L * ratio (link == 2)
    int   heads = 6;             // multi-head combination
    int   timeChange = 0;        // 0 auto, 1 glide, 2 jump (crossfade)
    int   filterPos = 0;         // 0 repeats only, 1 all echoes
    float noise = 0.0f;          // 0..1
    float duckAttackMs = 4.0f;
    bool  dryKill = false;
    float glideMs = 120.0f;
    float modRate = 1.0f;        // 0.25..4
};

struct BlockInfo { double bpm = 120.0; };

//==============================================================================
namespace detail
{
    constexpr float twoPi = juce::MathConstants<float>::twoPi;
    constexpr float pi = juce::MathConstants<float>::pi;

    inline float logCosh (float x)
    {
        const float a = std::abs (x);
        return a + std::log1p (std::exp (-2.0f * a)) - 0.69314718f;
    }

    // first-order ADAA for tanh (unity small-signal gain); bias adds even harmonics, DC is removed later.
    struct AdaaTanh
    {
        float u1 = 0.0f, f1 = 0.0f;
        void reset() { u1 = 0.0f; f1 = 0.0f; }
        inline float process (float u)
        {
            const float F = logCosh (u);
            const float d = u - u1;
            const float y = std::abs (d) > 1.0e-4f ? (F - f1) / d : std::tanh (0.5f * (u + u1));
            u1 = u; f1 = F;
            return y;
        }
        inline float process (float u, float bias)
        {
            const float tb = std::tanh (bias);
            const float norm = 1.0f / (1.0f - tb * tb);
            const float F = logCosh (u + bias) - u * tb;
            const float d = u - u1;
            float y;
            if (std::abs (d) > 1.0e-4f) y = (F - f1) / d;
            else                         y = std::tanh (0.5f * (u + u1) + bias) - tb;
            u1 = u; f1 = F;
            return y * norm;
        }
    };

    struct OnePoleLP
    {
        float a = 0.0f, z = 0.0f;
        void set (float hz, float sr) { a = std::exp (-twoPi * juce::jlimit (5.0f, sr * 0.45f, hz) / sr); }
        inline float process (float x) { z = x + (z - x) * a; return z; }
        void reset() { z = 0.0f; }
    };

    // Simper SVF, single channel
    struct SVF
    {
        float g = 0, k = 1.414f, a1 = 0, a2 = 0, a3 = 0, ic1 = 0, ic2 = 0;
        void set (float hz, float sr, float q = 0.7071f)
        {
            g = std::tan (pi * juce::jlimit (5.0f, sr * 0.45f, hz) / sr);
            k = 1.0f / q; a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
        }
        void reset() { ic1 = ic2 = 0.0f; }
        inline void tick (float x, float& lp, float& bp, float& hp)
        {
            const float v3 = x - ic2;
            const float v1 = a1 * ic1 + a2 * v3;
            const float v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2.0f * v1 - ic1; ic2 = 2.0f * v2 - ic2;
            lp = v2; bp = v1; hp = x - k * v1 - v2;
        }
        inline float lp (float x) { float l, b, h; tick (x, l, b, h); return l; }
        inline float hp (float x) { float l, b, h; tick (x, l, b, h); return h; }
    };

    // first-order filter from an analog prototype (b1 s + b0) / (a1 s + a0), bilinear with prewarp at fw
    struct FirstOrder
    {
        float b0 = 1, b1 = 0, a1 = 0, z = 0;
        void setShelf (float fz, float fp, float sr)   // DC gain 1, HF gain fp/fz
        {
            const float wz = twoPi * fz, wp = twoPi * fp;
            const float K = twoPi * fz / std::tan (pi * fz / sr);   // prewarp at the zero
            // H(s) = (wp/wz) (s + wz) / (s + wp)
            const float g = wp / wz;
            const float nb1 = g, nb0 = g * wz, da1 = 1.0f, da0 = wp;
            const float A0 = da1 * K + da0;
            b0 = (nb1 * K + nb0) / A0;
            b1 = (nb0 - nb1 * K) / A0;
            a1 = (da0 - da1 * K) / A0;
        }
        void reset() { z = 0.0f; }
        inline float process (float x) { const float y = b0 * x + z; z = b1 * x - a1 * y; return y; }
    };

    // RBJ biquad (peaking) - transposed direct form II
    struct Biquad
    {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        void setPeak (float hz, float q, float gainDb, float sr)
        {
            const float A = std::pow (10.0f, gainDb / 40.0f);
            const float w = twoPi * juce::jlimit (10.0f, sr * 0.45f, hz) / sr;
            const float al = std::sin (w) / (2.0f * q), c = std::cos (w);
            const float a0 = 1.0f + al / A;
            b0 = (1.0f + al * A) / a0; b1 = -2.0f * c / a0; b2 = (1.0f - al * A) / a0;
            a1 = -2.0f * c / a0; a2 = (1.0f - al / A) / a0;
        }
        void setHP (float hz, float q, float sr)
        {
            const float w = twoPi * juce::jlimit (5.0f, sr * 0.45f, hz) / sr;
            const float al = std::sin (w) / (2.0f * q), c = std::cos (w);
            const float a0 = 1.0f + al;
            b0 = (1.0f + c) * 0.5f / a0; b1 = -(1.0f + c) / a0; b2 = b0;
            a1 = -2.0f * c / a0; a2 = (1.0f - al) / a0;
        }
        float magnitude (float hz, float sr) const
        {
            const double w = 2.0 * juce::MathConstants<double>::pi * hz / sr;
            const std::complex<double> z1c = std::polar (1.0, -w), z2c = std::polar (1.0, -2.0 * w);
            const auto num = (double) b0 + (double) b1 * z1c + (double) b2 * z2c;
            const auto den = 1.0 + (double) a1 * z1c + (double) a2 * z2c;
            return (float) std::abs (num / den);
        }
        void reset() { z1 = z2 = 0.0f; }
        inline float process (float x)
        {
            const float y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
    };

    struct Allpass
    {
        std::vector<float> buf; int pos = 0, len = 1;
        void init (int l) { len = juce::jmax (1, l); buf.assign ((size_t) len, 0.0f); pos = 0; }
        inline float process (float x, float g)
        {
            const float d = buf[(size_t) pos];
            const float v = x + g * d;
            buf[(size_t) pos] = v;
            if (++pos >= len) pos = 0;
            return d - g * v;
        }
        void reset() { std::fill (buf.begin(), buf.end(), 0.0f); pos = 0; }
    };

    struct Rng
    {
        uint32_t s = 0x9e3779b9u;
        inline float next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (int32_t) s * (1.0f / 2147483648.0f); }
    };

    inline float softLimit (float x)
    {
        // linear up to 0.9, then smoothly limited to +-1.6 (bounds >100 % feedback)
        const float a = std::abs (x);
        if (a <= 0.9f) return x;
        const float y = 0.9f + 0.7f * std::tanh ((a - 0.9f) / 0.7f);
        return x < 0.0f ? -y : y;
    }

    // headroom guard for what is written to tape: linear up to 1.4 (+2.9 dBFS), never above 2.0 (+6 dBFS)
    inline float recordLimit (float x)
    {
        const float a = std::abs (x);
        if (a <= 1.4f) return x;
        const float y = 1.4f + 0.6f * std::tanh ((a - 1.4f) / 0.6f);
        return x < 0.0f ? -y : y;
    }

    // Kaiser-windowed sinc, 8 taps, 256 phases (linear interpolation between phases)
    struct SincTable
    {
        static constexpr int taps = 8, phases = 256;
        std::array<float, (size_t) (taps * (phases + 1))> h {};
        SincTable()
        {
            auto bessel0 = [] (double x) { double s = 1, t = 1; for (int k = 1; k < 30; ++k) { t *= (x / (2.0 * k)) * (x / (2.0 * k)); s += t; } return s; };
            const double beta = 7.0;
            for (int p = 0; p <= phases; ++p)
            {
                const double frac = (double) p / phases;
                double sum = 0; double v[taps];
                for (int k = 0; k < taps; ++k)
                {
                    const double x = (double) (k - 3) - frac;          // taps at offsets -3..+4
                    const double s = std::abs (x) < 1e-12 ? 1.0 : std::sin (juce::MathConstants<double>::pi * x * 0.94) / (juce::MathConstants<double>::pi * x) ;
                    const double r = x / 4.0;
                    const double w = std::abs (r) >= 1.0 ? 0.0 : bessel0 (beta * std::sqrt (1.0 - r * r)) / bessel0 (beta);
                    v[k] = s * w; sum += v[k];
                }
                for (int k = 0; k < taps; ++k) h[(size_t) (p * taps + k)] = (float) (v[k] / sum);
            }
        }
    };

    // 2x oversampler: linear-phase half-band FIR (Kaiser), 2*M non-zero taps per phase.
    // Up: x[n] -> (v[2n], v[2n+1]); down: (y[2n], y[2n+1]) -> w[n]. Total latency = 2*M base samples.
    struct HalfbandTable
    {
        static constexpr int M = 8;
        float h[M] {};   // h for offsets +-(2j+1) from the centre, j = 0..M-1
        HalfbandTable()
        {
            auto bessel0 = [] (double x) { double s = 1, t = 1; for (int k = 1; k < 30; ++k) { t *= (x / (2.0 * k)) * (x / (2.0 * k)); s += t; } return s; };
            const double beta = 8.0, half = 2.0 * M;   // window half-length (in 2x samples)
            double sum = 0;
            for (int j = 0; j < M; ++j)
            {
                const double k = 2.0 * j + 1.0;
                const double sinc = std::sin (juce::MathConstants<double>::halfPi * k) / (juce::MathConstants<double>::pi * k);
                const double r = k / half;
                const double w = bessel0 (beta * std::sqrt (juce::jmax (0.0, 1.0 - r * r))) / bessel0 (beta);
                h[j] = (float) (sinc * w); sum += 2.0 * h[j];
            }
            for (auto& v : h) v = (float) (v * 0.5 / sum);   // odd taps sum to 0.5 -> DC gain 1
        }
    };

    struct Oversampler2x
    {
        static constexpr int M = HalfbandTable::M;
        float xh[2 * M] {};          // base-rate input history (ring), newest at xi
        float yh[4 * M + 2] {};      // 2x-rate output history
        int xi = 0, yi = 0;
        void reset() { std::fill (std::begin (xh), std::end (xh), 0.0f); std::fill (std::begin (yh), std::end (yh), 0.0f); xi = yi = 0; }
        inline void up (const HalfbandTable& t, float x, float& v0, float& v1)
        {
            xi = (xi + 1) % (2 * M); xh[xi] = x;
            auto X = [&] (int back) { return xh[(xi - back + 4 * M) % (2 * M)]; };   // x[n - back]
            v0 = X (M);
            float acc = 0.0f;
            for (int j = 0; j < M; ++j) acc += t.h[j] * (X (M - 1 - j) + X (M + j));
            v1 = 2.0f * acc;
        }
        inline float down (const HalfbandTable& t, float y0, float y1)
        {
            constexpr int L = 4 * M + 2;
            yi = (yi + 1) % L; yh[yi] = y0;
            yi = (yi + 1) % L; yh[yi] = y1;
            // output aligned to y0's time index: centre is 2M 2x-samples before y0 (= 2M+1 before y1)
            auto Y = [&] (int back) { return yh[(yi - back + 2 * L) % L]; };            // back from newest (y1)
            const int c = 2 * M + 1;
            float acc = 0.5f * Y (c);
            for (int j = 0; j < M; ++j) acc += t.h[j] * (Y (c - (2 * j + 1)) + Y (c + (2 * j + 1)));
            return acc;
        }
    };
}

//==============================================================================
class Engine
{
public:
    static constexpr double kMaxSeconds = 4.0;        // longest echo time (stage 1 holds up to 8.5 s for heads/swing/reverse)
    static constexpr double kStage1Seconds = 8.6, kStage2Seconds = 4.3;
    static constexpr int kMinDelay = 8;

    // UI feedback
    std::atomic<float> uiTimeL { 0.25f }, uiTimeR { 0.25f };
    std::atomic<float> uiInput { 0.0f }, uiWet { 0.0f }, uiDuck { 1.0f };
    std::atomic<float> tailSeconds { 8.0f };

    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        auto alloc = [] (std::vector<float>& b, int& mask, double secs, double rate)
        {
            const int need = (int) (secs * rate) + 64;
            int len = 1; while (len < need) len <<= 1;
            b.assign ((size_t) len, 0.0f); mask = len - 1;
        };
        for (int c = 0; c < 2; ++c) { alloc (buf1[c], mask1, kStage1Seconds, sampleRate); alloc (buf2[c], mask2, kStage2Seconds, sampleRate); }
        driftCoef = 1.0f - std::exp (-detail::twoPi * 0.5f / sr);
        jitCoef = 1.0f - std::exp (-detail::twoPi * 25.0f / sr);
        { const float a = 1.0f - jitCoef; jitNorm = std::sqrt (3.0f) / std::sqrt ((1.0f - a) / (1.0f + a)); }
        envCoef = 1.0f - std::exp (-1.0f / (0.010f * sr));
        dcR = 1.0f - detail::twoPi * 4.0f / sr;
        const int apLens[4] = { 142, 107, 379, 277 };
        for (auto& s : slots)
            for (int st = 0; st < 2; ++st)
                for (int c = 0; c < 2; ++c)
                    for (int i = 0; i < 4; ++i)
                        s.ch[st][c].ap[i].init ((int) (apLens[i] * (c == 0 ? 1.0f : 1.13f) * (st == 0 ? 1.0f : 1.07f) * sr / 44100.0f));
        reset();
    }

    void reset()
    {
        for (int c = 0; c < 2; ++c) { std::fill (buf1[c].begin(), buf1[c].end(), 0.0f); std::fill (buf2[c].begin(), buf2[c].end(), 0.0f); }
        wpos = 0;
        for (auto& s : slots) resetSlot (s);
        active = 0; fade = 1.0f; fading = false; pendingChange = false;
        slots[0].mode = params.mode; slots[0].stereo = params.stereo; slots[0].two = wantTwo();
        for (auto& h : heads) for (auto& hh : h) hh = { -1.0, -1.0, 1.0f };
        wowPh = wow2Ph = flutPh = flut2Ph = 0.0f; driftA = driftB = driftT = 0.0f; jitter = jitLP = 0.0f; driftCount = 0;
        dropGain = 1.0f; dropLeft = 0; dropTarget = 1.0f;
        duckEnv = 0.0f; duckGain = 1.0f;
        smFb = target (params.freeze ? 1.0f : params.feedback);
        smMix = params.mix; smWidth = params.width; smDuck = params.duck; smOut = juce::Decibels::decibelsToGain (params.outDb);
        smDrive = driveGainFor (params.drive); smNoise = params.noise; smMod = params.mod; smFreeze = params.freeze ? 1.0f : 0.0f;
        smDry = params.dryKill ? 0.0f : 1.0f;
        smLow = params.lowCutHz; smHigh = params.highCutHz;
        filtersDirty = true; coefCounter = 0;
        firstBlock = true;
    }

    void setParams (const Params& p)
    {
        params = p;
        params.mode = juce::jlimit (0, numModes - 1, p.mode);
        params.stereo = juce::jlimit (0, 3, p.stereo);
        if (! fading && ! sameConfig (slots[(size_t) active]))
            startFade();
        else if (fading && ! sameConfig (slots[(size_t) (active ^ 1)]))
            pendingChange = true;
    }

    // echo spacing for channel c in seconds (before swing), as used by the engine
    double baseSeconds (int ch, const BlockInfo& info) const
    {
        const auto& p = params;
        auto timeFor = [&] (bool left)
        {
            double s;
            if (p.sync)
            {
                const int idx = juce::jlimit (0, (int) divisionBeats().size() - 1, left ? p.divL : p.divR);
                s = divisionBeats()[(size_t) idx] * 60.0 / juce::jlimit (20.0, 999.0, info.bpm);
            }
            else s = (left ? p.msL : p.msR) * 0.001;
            return s;
        };
        double s;
        if (ch == 0 || p.link == 1) s = timeFor (true);
        else if (p.link == 2)       s = timeFor (true) * juce::jlimit (0.25, 2.0, (double) p.ratio);
        else                        s = timeFor (false);
        s += p.feelMs * 0.001;
        return juce::jlimit (0.001, kMaxSeconds - 0.05, s);
    }

    void process (float* L, float* R, int n, const BlockInfo& info)
    {
        const auto& p = params;
        const bool stereoIn = R != nullptr;

        // ---- block constants ----
        const float T[2] = { (float) baseSeconds (0, info), (float) baseSeconds (1, info) };
        uiTimeL.store (T[0]); uiTimeR.store (T[1]);
        updateTail (T);

        const float fbTarget = target (p.feedback);
        const float coef20 = smoothCoef (0.020f), coef30 = smoothCoef (0.030f), coef50 = smoothCoef (0.050f);
        const float glideCoef = 1.0f - std::exp (-1.0f / (juce::jlimit (5.0f, 5000.0f, p.glideMs) * 0.001f * sr));
        const float xfadeInc = 1.0f / (0.045f * sr);
        const float slotInc = 1.0f / (0.025f * sr);
        const float duckAtt = 1.0f - std::exp (-1.0f / (juce::jlimit (0.1f, 500.0f, p.duckAttackMs) * 0.001f * sr));
        const float duckRel = 1.0f - std::exp (-1.0f / (juce::jmax (10.0f, p.duckReleaseMs) * 0.001f * sr));
        const float duckSm = smoothCoef (0.002f);
        const float outTarget = juce::Decibels::decibelsToGain (p.outDb);
        const float driveTarget = driveGainFor (p.drive);
        const float rate = juce::jlimit (0.25f, 4.0f, p.modRate);
        float peakIn = 0.0f, peakWet = 0.0f;
        if (firstBlock)
        {
            smFb = fbTarget; smMix = p.mix; smWidth = p.width; smDuck = p.duck; smOut = outTarget; smDrive = driveTarget;
            smNoise = p.noise; smMod = p.mod; smFreeze = p.freeze ? 1.0f : 0.0f; smDry = p.dryKill ? 0.0f : 1.0f;
            smLow = p.lowCutHz; smHigh = p.highCutHz; filtersDirty = true; coefCounter = 0;
        }

        for (int i = 0; i < n; ++i)
        {
            // ---- per-sample smoothing ----
            smFreeze += ((p.freeze ? 1.0f : 0.0f) - smFreeze) * coef20;
            smFb     += (fbTarget - smFb) * coef30;
            smMix    += (p.mix - smMix) * coef20;
            smWidth  += (p.width - smWidth) * coef20;
            smDuck   += (p.duck - smDuck) * coef20;
            smOut    += (outTarget - smOut) * coef20;
            smDrive  += (driveTarget - smDrive) * coef30;
            smNoise  += (p.noise - smNoise) * coef50;
            smMod    += (p.mod - smMod) * coef50;
            smDry    += ((p.dryKill ? 0.0f : 1.0f) - smDry) * coef20;
            const float fz = smFreeze;

            if ((coefCounter++ & 15) == 0) updateCoefficients (T);

            const float inL = L[i], inR = stereoIn ? R[i] : L[i];
            peakIn = juce::jmax (peakIn, std::abs (inL), std::abs (inR));

            // ---- modulation sources ----
            advanceModulation (rate);

            // ---- time heads (shared by both slots) ----
            updateHeads (T, glideCoef, xfadeInc);

            // ---- slots ----
            float wOut[2][2] = { { 0, 0 }, { 0, 0 } };   // [stage][ch] values to write
            float wet[2] = { 0, 0 };
            const float fbEff = smFb + (1.0f - smFb) * fz;
            const float inGain = 1.0f - fz;
            if (! fading)
                runSlot (slots[(size_t) active], inL * inGain, inR * inGain, fbEff, fz, 1.0f, wOut, wet);
            else
            {
                const float w = 0.5f - 0.5f * std::cos (detail::pi * fade);
                runSlot (slots[(size_t) active], inL * inGain, inR * inGain, fbEff, fz, 1.0f - w, wOut, wet);
                runSlot (slots[(size_t) (active ^ 1)], inL * inGain, inR * inGain, fbEff, fz, w, wOut, wet);
                fade += slotInc;
                if (fade >= 1.0f) finishFade();
            }

            // ---- write ----
            for (int c = 0; c < 2; ++c)
            {
                buf1[c][(size_t) (wpos & mask1)] = sanitize (wOut[0][c]);
                buf2[c][(size_t) (wpos & mask2)] = sanitize (wOut[1][c]);
            }
            ++wpos;

            // ---- ducking ----
            const float lvl = juce::jmax (std::abs (inL), std::abs (inR));
            duckEnv += (lvl - duckEnv) * (lvl > duckEnv ? duckAtt : duckRel);
            const float dTarget = 1.0f - smDuck * juce::jlimit (0.0f, 1.0f, duckEnv * 4.0f);
            duckGain += (dTarget - duckGain) * duckSm;

            // ---- width + mix ----
            float wl = wet[0] * duckGain, wr = wet[1] * duckGain;
            if (! stereoIn)
            {
                // mono output: ping-pong alternates sides, so its two sides are summed; other modes are averaged
                const float m = slots[(size_t) active].stereo == stPingPong ? wl + wr : 0.5f * (wl + wr);
                wl = wr = m;
            }
            const float mid = 0.5f * (wl + wr), side = 0.5f * (wl - wr) * smWidth;
            wl = mid + side; wr = mid - side;
            peakWet = juce::jmax (peakWet, std::abs (wl), std::abs (wr));

            const float dryG = (1.0f - smMix) * smDry;
            L[i] = (inL * dryG + wl * smMix) * smOut;
            if (stereoIn) R[i] = (inR * dryG + wr * smMix) * smOut;
        }

        uiInput.store (peakIn);
        uiWet.store (peakWet);
        uiDuck.store (duckGain);
        firstBlock = false;
    }

    int activeMode() const { return slots[(size_t) active].mode; }

private:
    //==========================================================================
    struct Chain
    {
        detail::SVF userHP, userLP;                 // feedback or record path (filterPos)
        detail::FirstOrder pre, de;                 // tape / cassette emphasis
        detail::AdaaTanh sat;
        detail::Oversampler2x os;
        detail::Biquad bump, lfLoss;
        detail::OnePoleLP hfLoss;
        detail::SVF lp2a, lp2b;                     // cassette LP / BBD anti-alias (pre)
        detail::SVF post1, post2;                   // BBD reconstruction
        float env1 = 0.0f, env2 = 0.0f;             // BBD compander
        float dcX = 0.0f, dcY = 0.0f;
        float bumpNorm = 1.0f, groupDelay = 0.0f;   // samples
        float lastD = -1.0f; int lastMode = -1;
        detail::Allpass ap[4];
        void reset()
        {
            userHP.reset(); userLP.reset(); pre.reset(); de.reset(); sat.reset(); os.reset(); bump.reset(); lfLoss.reset();
            hfLoss.reset(); lp2a.reset(); lp2b.reset(); post1.reset(); post2.reset();
            env1 = env2 = 0.0f; dcX = dcY = 0.0f;
            for (auto& a : ap) a.reset();
        }
    };

    struct Reverser
    {
        int nA = 0, nB = 0, lenA = 0, lenB = 0;
        bool fadingB = false, started = false;
        void reset() { nA = nB = lenA = lenB = 0; fadingB = false; started = false; }
    };

    struct Slot
    {
        int mode = modeTape, stereo = stStereo;
        bool two = false;        // two-stage loop (swing); with straight timing one stage does the same job at half the cost
        Chain ch[2][2];          // [stage][channel]
        Reverser rev[2];
    };

    struct Head { double a, b; float x; };

    static void resetSlot (Slot& s)
    {
        for (auto& st : s.ch) for (auto& c : st) c.reset();
        for (auto& r : s.rev) r.reset();
    }

    void startFade()
    {
        auto& next = slots[(size_t) (active ^ 1)];
        next.mode = params.mode; next.stereo = params.stereo; next.two = wantTwo();
        resetSlot (next);
        filtersDirty = true;
        if (firstBlock) { active ^= 1; fading = false; fade = 1.0f; updateCoefficientsNow(); return; }
        fading = true; fade = 0.0f;
        updateCoefficientsNow();
    }

    void finishFade()
    {
        active ^= 1; fading = false; fade = 1.0f;
        if (pendingChange) { pendingChange = false; if (! sameConfig (slots[(size_t) active])) startFade(); }
    }

    float smoothCoef (float seconds) const { return 1.0f - std::exp (-1.0f / (seconds * sr)); }
    static float target (float fb) { return juce::jlimit (0.0f, 1.1f, fb); }
    static float driveGainFor (float d) { return 1.0f + 5.0f * juce::jlimit (0.0f, 1.0f, d); }
    static inline float sanitize (float x) { return (std::isfinite (x) && std::abs (x) < 64.0f) ? x : 0.0f; }

    static bool isTapeLike (int m) { return m == modeTape || m == modeMulti || m == modeCassette; }
    static bool twoStageFor (const Slot& s) { return s.two; }
    bool wantTwo() const { return params.groove > 0.5005f && params.stereo != stPingPong && params.mode != modeMulti && params.mode != modeReverse; }
    bool sameConfig (const Slot& s) const { return s.mode == params.mode && s.stereo == params.stereo && s.two == wantTwo(); }

    bool glides (int mode) const
    {
        if (params.timeChange == 1) return true;
        if (params.timeChange == 2) return false;
        return mode == modeTape || mode == modeAnalog || mode == modeMulti || mode == modeCassette;
    }

    // ---- delay targets per [stage][channel] in samples (integer) ----
    void stageTargets (const float* T, double out[2][2]) const
    {
        const float sw = juce::jlimit (0.5f, 0.75f, params.groove);
        const auto& s = slots[(size_t) (fading ? (active ^ 1) : active)];
        const double cap1 = kStage1Seconds * sr - 64.0, cap2 = kStage2Seconds * sr - 64.0;
        for (int c = 0; c < 2; ++c)
        {
            double t = T[c];
            if (s.stereo == stWide && c == 1) t += 0.017;
            double d1, d2;
            if (s.stereo == stPingPong)
            {
                d1 = 2.0 * t * (c == 0 ? sw : 1.0 - sw);   // L tap, R tap
                d2 = d1;
            }
            else if (s.two)
            {
                d1 = 2.0 * t * sw;
                d2 = 2.0 * t * (1.0 - sw);
            }
            else d1 = d2 = t;
            if (s.mode == modeMulti || s.mode == modeReverse) d1 = t;
            const double max1 = s.mode == modeMulti ? cap1 / 3.0 : (s.mode == modeReverse ? cap1 * 0.49 : cap1);
            out[0][c] = juce::jlimit ((double) kMinDelay + 4.0, max1, std::round (d1 * sr));
            out[1][c] = juce::jlimit ((double) kMinDelay + 4.0, cap2, std::round (d2 * sr));
        }
    }

    void updateHeads (const float* T, float glideCoef, float xfadeInc)
    {
        double tg[2][2];
        stageTargets (T, tg);
        const int mode = slots[(size_t) (fading ? (active ^ 1) : active)].mode;
        const bool glide = glides (mode);
        for (int st = 0; st < 2; ++st)
            for (int c = 0; c < 2; ++c)
            {
                auto& h = heads[st][c];
                const double t = tg[st][c];
                if (h.a < 0.0) { h = { t, -1.0, 1.0f }; continue; }
                if (glide && h.b < 0.0)
                {
                    const double d = t - h.a;
                    h.a = std::abs (d) < 1.0e-3 ? t : h.a + d * glideCoef;
                }
                else
                {
                    if (h.b < 0.0 && std::abs (h.a - t) > 0.5) { h.b = t; h.x = 0.0f; }
                    if (h.b >= 0.0)
                    {
                        h.x += xfadeInc;
                        if (h.x >= 1.0f) { h.a = h.b; h.b = -1.0; h.x = 1.0f; }
                    }
                }
            }
    }

    // ---- modulation ----
    void advanceModulation (float rate)
    {
        auto wrap = [] (float& ph, float inc) { ph += inc; if (ph >= 1.0f) ph -= 1.0f; };
        const float base = rate / sr;
        wrap (wowPh, 0.55f * base);
        wrap (wow2Ph, 0.55f * 2.7f * base);
        wrap (flutPh, 6.3f * base);
        wrap (flut2Ph, 9.7f * base);
        wowVal = std::sin (detail::twoPi * wowPh) + 0.35f * std::sin (detail::twoPi * wow2Ph + 1.3f);
        flutVal = std::sin (detail::twoPi * flutPh) + 0.4f * std::sin (detail::twoPi * flut2Ph + 0.7f);
        // random drift: sample & hold every 0.4..1.2 s, smoothed by a 2-pole low-pass (~0.5 Hz): +-1
        if (--driftCount <= 0)
        {
            driftT = rng.next();
            driftCount = (int) ((0.4f + 0.8f * std::abs (rng.next())) * sr / rate);
        }
        driftA += (driftT - driftA) * driftCoef * rate;
        driftB += (driftA - driftB) * driftCoef * rate;
        // jitter: white noise low-passed at ~25 Hz, normalised to unit rms
        jitLP += (rng.next() - jitLP) * jitCoef;
        jitter = jitLP * jitNorm;

        // cassette dropouts
        if (dropLeft > 0) { if (--dropLeft == 0) dropTarget = 1.0f; }
        else if (smNoise > 0.01f && rng.next() > 1.0f - 2.0f * smNoise * 0.35f / sr)
        {
            dropLeft = (int) ((0.03f + 0.09f * std::abs (rng.next())) * sr);
            dropTarget = juce::Decibels::decibelsToGain (-3.0f - 6.0f * std::abs (rng.next()) * smNoise);
        }
        dropGain += (dropTarget - dropGain) * (1.0f - std::exp (-1.0f / (0.008f * sr)));
    }

    // modulation offset in samples for a mode and channel
    float modSamples (int mode, int c) const
    {
        const float wow = wowVal, flut = flutVal;
        const float m = smMod * (1.0f - smFreeze);
        const float cs = c == 0 ? 1.0f : 0.92f;
        switch (mode)
        {
            case modeTape: case modeMulti:
                return (wow * 0.0035f * cs + driftB * 0.0008f + flut * 0.00020f + jitter * 0.000010f) * m * sr;
            case modeAnalog:
                return (wow * 0.0012f * cs + jitter * 0.000004f) * m * sr;
            case modeDiffuse:
                return wow * 0.0006f * cs * m * sr;
            case modeCassette:
                return (wow * 0.0028f * cs + driftB * 0.0025f + flut * 0.00030f + jitter * 0.000025f) * m * sr;
            default: return 0.0f;
        }
    }

    // ---- reading ----
    inline float readInt (const std::vector<float>& b, int mask, int d) const { return b[(size_t) ((wpos - d) & mask)]; }

    inline float readFrac (const std::vector<float>& b, int mask, double d) const
    {
        d = juce::jmax ((double) kMinDelay, d);
        const int di = (int) d;
        const float f = (float) (d - (double) di);
        if (f <= 1.0e-6f) return readInt (b, mask, di);
        // position = wpos - d = (wpos - di - 1) + (1 - f)
        const int i1 = wpos - di - 1;
        const float t = (1.0f - f) * (float) detail::SincTable::phases;
        const int ph = juce::jlimit (0, detail::SincTable::phases - 1, (int) t);
        const float pf = t - (float) ph;
        const float* h0 = &sinc.h[(size_t) (ph * detail::SincTable::taps)];
        const float* h1 = h0 + detail::SincTable::taps;
        float acc = 0.0f;
        for (int k = 0; k < detail::SincTable::taps; ++k)
            acc += (h0[k] + pf * (h1[k] - h0[k])) * b[(size_t) ((i1 + k - 3) & mask)];
        return acc;
    }

    inline float readHead (const std::vector<float>& b, int mask, const Head& h, double mult, double off) const
    {
        float v = readFrac (b, mask, h.a * mult + off);
        if (h.b >= 0.0)
        {
            const float w = 0.5f - 0.5f * std::cos (detail::pi * h.x);
            v = v * (1.0f - w) + readFrac (b, mask, h.b * mult + off) * w;
        }
        return v;
    }

    // Reverse: one backwards segment at a time; consecutive segments crossfade (constant amplitude) over ~12 ms.
    // Within a segment the read pointer moves backwards (delay grows 2 samples per sample).
    float readReverse (Reverser& r, int c, double lenSamples)
    {
        const int L = juce::jlimit (256, mask1 / 2 - 64, (int) lenSamples);
        const int F = juce::jmax (32, juce::jmin ((int) (0.012f * sr), L / 4));
        if (! r.started) { r.started = true; r.fadingB = true; r.nB = 0; r.lenB = L; r.nA = 0; r.lenA = 0; }
        auto rd = [&] (int n) { return readInt (buf1[c], mask1, kMinDelay + 2 * n); };
        float y;
        if (r.fadingB)
        {
            const float t = (float) r.nB / (float) F;
            const float gB = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * t), gA = 1.0f - gB;   // constant amplitude
            y = gB * rd (r.nB) + (r.lenA > 0 ? gA * rd (r.nA) : 0.0f);
            ++r.nA; ++r.nB;
            if (r.nB >= F) { r.nA = r.nB; r.lenA = r.lenB; r.fadingB = false; }
        }
        else
        {
            y = rd (r.nA);
            ++r.nA;
            if (r.nA >= r.lenA - F) { r.fadingB = true; r.nB = 0; r.lenB = L; }
        }
        return y;
    }

    //==========================================================================
    // Machine (record path). x = input + feedback for this line.
    // tanh saturation at 2x (half-band FIR) with first-order ADAA; unity small-signal gain
    inline float sat2x (Chain& s, float x, float g, bool linear)
    {
        float v0, v1;
        s.os.up (hb, x, v0, v1);
        if (! linear)
        {
            v0 = s.sat.process (v0 * g) / g;
            v1 = s.sat.process (v1 * g) / g;
        }
        return s.os.down (hb, v0, v1);
    }

    float machine (Chain& s, int mode, float x, float fz)
    {
        if (mode == modeDigital || fz >= 0.999f) return x;
        const float g = smDrive;
        float y = x;
        switch (mode)
        {
            case modeTape: case modeMulti:
            {
                float v = s.pre.process (x);
                v = sat2x (s, v, g, false);
                v = s.de.process (v);
                v = s.lfLoss.process (v);
                v = s.bump.process (v) * s.bumpNorm;
                v = s.hfLoss.process (v);
                v += rng.next() * smNoise * 0.00025f;                 // tape hiss (~ -72 dBFS at 100 %)
                y = v;
                break;
            }
            case modeCassette:
            {
                float v = s.lfLoss.process (x);
                v = s.pre.process (v);
                v = sat2x (s, v, g * 1.6f, false);
                v = s.de.process (v);
                v = s.lp2a.lp (v);
                v = s.hfLoss.process (v);
                v = v * dropGain + rng.next() * smNoise * 0.0006f;   // hiss (~ -64 dBFS at 100 %)
                y = v;
                break;
            }
            case modeAnalog:
            {
                // anti-alias filter -> 2:1 compressor -> BBD (biased soft clip + noise) -> reconstruction filter -> 1:2 expander.
                // The expander is linked to the compressor's envelope (exact inverse), so the compander is
                // transparent in the loop (no gain creep), while the BBD noise rides up and down with the signal.
                float a = s.lp2a.lp (x);
                const float envC = envCoef;
                s.env1 += (std::abs (a) - s.env1) * (std::abs (a) > s.env1 ? envC * 4.0f : envC);
                constexpr float kS = 0.5f;
                const float root = std::sqrt (juce::jmax (s.env1, 1.0e-4f));
                float c = a * kS / root;
                const float gb = 1.0f + 0.6f * (g - 1.0f);
                c = s.sat.process (c * gb, 0.15f) / gb;
                c += rng.next() * (0.00005f + 0.004f * smNoise);      // BBD noise (companded)
                // expander gain follows the compressor envelope, smoothed like the reconstruction filter delays it
                s.env2 += (root - s.env2) * envC * 4.0f;
                y = s.post1.lp (c) * s.env2 / kS;
                // DC block (bias asymmetry)
                const float dc = y - s.dcX + dcR * s.dcY; s.dcX = y; s.dcY = dc; y = dc;
                break;
            }
            case modeDiffuse: case modeReverse:
                y = sat2x (s, x, g, g <= 1.001f);   // same latency with or without drive
                break;
            default: break;
        }
        return fz > 0.001f ? y + (x - y) * fz : y;
    }

    // feedback-path processing of one line's output
    float feedbackPath (Chain& s, int mode, float o, float fz)
    {
        float x = o;
        if (params.filterPos == 0) x = userFilter (s, x);
        if (fz > 0.001f) x += (o - x) * fz;
        if (mode == modeDiffuse)
        {
            const float g = 0.35f + 0.4f * params.diffusion;
            for (auto& a : s.ap) x = a.process (x, g);   // diffusers stay active in freeze (as in v1)
        }
        return x;
    }

    float userFilter (Chain& s, float x)
    {
        if (smLow > 20.5f)    x = s.userHP.hp (x);
        if (smHigh < 19900.0f) x = s.userLP.lp (x);
        return x;
    }

    void runSlot (Slot& s, float inL, float inR, float fbEff, float fz, float w, float wOut[2][2], float wet[2])
    {
        const int mode = s.mode;
        // wet level matching between modes + make-up for the level the saturation takes away (outside the loop)
        const float trim = wetTrim (mode) * juce::Decibels::decibelsToGain (driveMakeupDb (mode) * (smDrive - 1.0f) / 5.0f);
        const float comp = mode == modeDigital ? 0.0f : 1.0f - fz;
        auto lineOut = [&] (int st, int c, float& fbSrc) -> float
        {
            const auto& h = heads[st][c];
            const auto& b = st == 0 ? buf1[c] : buf2[c];
            const int mask = st == 0 ? mask1 : mask2;
            const double off = modSamples (mode, c) - (double) comp * s.ch[st][c].groupDelay;
            if (st == 0 && mode == modeMulti)
            {
                const int hs = juce::jlimit (0, 6, params.heads);
                static constexpr int mask3[7] = { 1, 2, 4, 3, 5, 6, 7 };
                const int m = mask3[hs];
                float sum = 0.0f; int cnt = 0;
                for (int k = 0; k < 3; ++k)
                    if (m & (1 << k)) { sum += readHead (b, mask, h, (double) (k + 1), off); ++cnt; }
                const float nrm = 1.0f / (float) juce::jmax (1, cnt);
                fbSrc = sum * nrm;
                return sum / std::sqrt ((float) juce::jmax (1, cnt));
            }
            if (st == 0 && mode == modeReverse)
            {
                const float y = readReverse (s.rev[c], c, h.a);
                fbSrc = y;
                return y;
            }
            const float y = readHead (b, mask, h, 1.0, off);
            fbSrc = y;
            return y;
        };

        auto record = [&] (Chain& ch, float x) -> float
        {
            if (params.filterPos == 1) { const float f = userFilter (ch, x); x = f + (x - f) * fz; }
            return detail::recordLimit (machine (ch, mode, x, fz));
        };

        float o1[2] = { 0, 0 }, o2[2] = { 0, 0 }, f1[2] = { 0, 0 }, f2[2] = { 0, 0 };
        const bool two = twoStageFor (s);
        const int nch = s.stereo == stMono ? 1 : 2;
        for (int c = 0; c < nch; ++c)
        {
            float src;
            o1[c] = lineOut (0, c, src);
            f1[c] = detail::softLimit (feedbackPath (s.ch[0][c], mode, src, fz) * fbEff);
            if (two)
            {
                o2[c] = lineOut (1, c, src);
                f2[c] = detail::softLimit (feedbackPath (s.ch[1][c], mode, src, fz) * fbEff);
            }
        }

        float r1[2] = { 0, 0 }, r2[2] = { 0, 0 };
        switch (s.stereo)
        {
            case stPingPong:
            {
                const float mono = 0.5f * (inL + inR);
                r1[0] = record (s.ch[0][0], mono + f1[1]);
                r1[1] = record (s.ch[0][1], f1[0]);
                break;
            }
            case stMono:
            {
                const float mono = 0.5f * (inL + inR);
                if (two) { r1[0] = record (s.ch[0][0], mono + f2[0]); r2[0] = record (s.ch[1][0], f1[0]); }
                else       r1[0] = record (s.ch[0][0], mono + f1[0]);
                break;
            }
            case stWide:
            {
                if (two)
                {
                    r1[0] = record (s.ch[0][0], inL + f2[0] * 0.8f + f2[1] * 0.2f);
                    r1[1] = record (s.ch[0][1], inR + f2[1] * 0.8f + f2[0] * 0.2f);
                    r2[0] = record (s.ch[1][0], f1[0] * 0.8f + f1[1] * 0.2f);
                    r2[1] = record (s.ch[1][1], f1[1] * 0.8f + f1[0] * 0.2f);
                }
                else
                {
                    r1[0] = record (s.ch[0][0], inL + f1[0] * 0.8f + f1[1] * 0.2f);
                    r1[1] = record (s.ch[0][1], inR + f1[1] * 0.8f + f1[0] * 0.2f);
                }
                break;
            }
            default:
            {
                const float in[2] = { inL, inR };
                for (int c = 0; c < 2; ++c)
                {
                    if (two) { r1[c] = record (s.ch[0][c], in[c] + f2[c]); r2[c] = record (s.ch[1][c], f1[c]); }
                    else       r1[c] = record (s.ch[0][c], in[c] + f1[c]);
                }
                break;
            }
        }

        for (int c = 0; c < 2; ++c) { wOut[0][c] += r1[c] * w; wOut[1][c] += r2[c] * w; }
        if (s.stereo == stMono)
        {
            const float m = (o1[0] + o2[0]) * trim * w;
            wet[0] += m; wet[1] += m;
        }
        else
            for (int c = 0; c < 2; ++c) wet[c] += (o1[c] + o2[c]) * trim * w;
    }

    static float wetTrim (int mode)
    {
        // level matching of the wet signal between modes (pink noise, measured by the test harness)
        switch (mode)
        {
            case modeTape:     return 1.387f;
            case modeAnalog:   return 1.265f;
            case modeDiffuse:  return 0.965f;
            case modeMulti:    return 1.387f;
            case modeReverse:  return 0.955f;
            case modeCassette: return 1.355f;
            default:           return 1.0f;
        }
    }

    static float driveMakeupDb (int mode)   // dB at 100 % drive (music-like material, measured)
    {
        switch (mode)
        {
            case modeTape: case modeMulti: return 2.8f;
            case modeAnalog:   return 1.75f;
            case modeDiffuse: case modeReverse: return 2.9f;
            case modeCassette: return 4.35f;
            default:           return 0.0f;
        }
    }

    //==========================================================================
    void updateCoefficientsNow() { filtersDirty = true; coefCounter = 0; }

    void updateCoefficients (const float* T)
    {
        // user filters: smoothed in the log domain, recomputed only when moving
        const float k = 1.0f - std::exp (-16.0f / (0.03f * sr));
        const float nl = std::exp (std::log (juce::jmax (20.0f, smLow)) + (std::log (juce::jmax (20.0f, params.lowCutHz)) - std::log (juce::jmax (20.0f, smLow))) * k);
        const float nh = std::exp (std::log (smHigh) + (std::log (params.highCutHz) - std::log (smHigh)) * k);
        const bool userMoved = std::abs (nl - smLow) > 1.0e-3f * smLow || std::abs (nh - smHigh) > 1.0e-3f * smHigh;
        smLow = std::abs (nl - params.lowCutHz) < 0.01f ? params.lowCutHz : nl;
        smHigh = std::abs (nh - params.highCutHz) < 0.01f ? params.highCutHz : nh;

        for (int si = 0; si < 2; ++si)
        {
            auto& s = slots[(size_t) si];
            if (! fading && si != active) continue;
            for (int st = 0; st < 2; ++st)
                for (int c = 0; c < 2; ++c)
                {
                    auto& ch = s.ch[st][c];
                    if (userMoved || filtersDirty) { ch.userHP.set (smLow, sr); ch.userLP.set (smHigh, sr); }
                    // delay of this line in seconds (machine character follows the "tape speed / clock")
                    const auto& h = heads[st][c];
                    const float d = juce::jmax (0.005f, (float) (h.a > 0.0 ? h.a : (double) T[c] * sr) / sr);
                    updateMachine (ch, s.mode, d);
                }
        }
        filtersDirty = false;
    }

    void updateMachine (Chain& ch, int mode, float d)
    {
        // only recompute when the line time moved > 0.5 % (or on demand)
        if (! filtersDirty && std::abs (d - ch.lastD) < 0.005f * ch.lastD && ch.lastMode == mode) return;
        ch.lastD = d; ch.lastMode = mode;
        const float w = detail::twoPi;
        switch (mode)
        {
            case modeTape: case modeMulti:
            {
                const float speed = std::pow (0.25f / d, 0.3f);
                ch.pre.setShelf (3000.0f, 6000.0f, sr);
                ch.de.setShelf (6000.0f, 3000.0f, sr);
                const float fb = juce::jlimit (45.0f, 160.0f, 90.0f * speed);
                ch.bump.setPeak (fb, 1.1f, 1.3f, sr);
                ch.lfLoss.setHP (fb * 0.42f, 0.7071f, sr);
                float pk = 1.0f;
                for (float f = fb * 0.6f; f < fb * 1.8f; f *= 1.05f) pk = juce::jmax (pk, ch.bump.magnitude (f, sr) * ch.lfLoss.magnitude (f, sr));
                ch.bumpNorm = 1.0f / pk;
                const float hf = juce::jlimit (3500.0f, 12000.0f, 7000.0f * std::pow (0.25f / d, 0.35f));
                ch.hfLoss.set (hf, sr);
                ch.groupDelay = osDelay() + onePoleDelay (hf) - 0.3f;
                break;
            }
            case modeCassette:
            {
                ch.lfLoss.setHP (55.0f, 0.7071f, sr);
                ch.pre.setShelf (2500.0f, 6300.0f, sr);
                ch.de.setShelf (6300.0f, 2500.0f, sr);
                ch.lp2a.set (9500.0f, sr, 0.65f);
                const float hf = juce::jlimit (3000.0f, 8000.0f, 5200.0f * std::pow (0.25f / d, 0.25f));
                ch.hfLoss.set (hf, sr);
                ch.groupDelay = osDelay() + onePoleDelay (hf) + sr / (0.65f * w * 9500.0f) - 0.78f;
                break;
            }
            case modeAnalog:
            {
                // virtual 4096-stage BBD; delay = N / (2 fclk); cascaded chips above 300 ms
                float fc;
                if (d <= 0.3f) fc = 0.33f * 4096.0f / (2.0f * d);
                else           fc = 0.33f * 4096.0f / 0.6f * std::pow (0.3f / d, 0.25f);
                fc = juce::jlimit (1200.0f, juce::jmin (12000.0f, sr * 0.42f), fc);
                // anti-alias (2-pole) + reconstruction (2-pole): 24 dB/oct per pass above ~fc
                const float fa = juce::jmin (sr * 0.42f, fc * 1.3f);
                ch.lp2a.set (fa, sr, 0.6f);
                ch.post1.set (fa, sr, 0.8f);
                ch.groupDelay = sr * (1.0f / (0.6f * w * fa) + 1.0f / (0.8f * w * fa)) + 0.5f + bbdTimingTrim;
                break;
            }
            case modeDiffuse: case modeReverse:
                ch.groupDelay = osDelay();
                break;
            default:
                ch.groupDelay = 0.0f;
                break;
        }
    }

    static float osDelay() { return 2.0f * (float) detail::HalfbandTable::M + 0.25f; }   // FIR up+down + ADAA half-sample at 2x
    float onePoleDelay (float hz) const { const float a = std::exp (-detail::twoPi * hz / sr); return a / (1.0f - a); }
    static constexpr float bbdTimingTrim = 1.1f;

    void updateTail (const float* T)
    {
        const float t = juce::jmax (T[0], T[1]);
        const float fb = params.freeze ? 1.0f : params.feedback;
        float tail;
        if (fb >= 0.98f) tail = 30.0f;
        else if (fb < 0.01f) tail = t * 2.0f + 0.1f;
        else tail = t * (1.0f + std::log (0.001f) / std::log (fb)) + 0.2f;
        if (params.mode == modeMulti) tail *= 3.0f;
        if (params.mode == modeDiffuse) tail += 1.0f;
        tailSeconds.store (juce::jlimit (0.5f, 30.0f, tail));
    }

    //==========================================================================
    float sr = 48000.0f;
    Params params;
    detail::SincTable sinc;
    detail::HalfbandTable hb;
    std::vector<float> buf1[2], buf2[2];
    int mask1 = 0, mask2 = 0, wpos = 0;

    Slot slots[2];
    int active = 0;
    float fade = 1.0f;
    bool fading = false, pendingChange = false, filtersDirty = true, firstBlock = true;
    unsigned coefCounter = 0;

    Head heads[2][2] {};

    float wowPh = 0, wow2Ph = 0, flutPh = 0, flut2Ph = 0, driftA = 0, driftB = 0, driftT = 0, jitter = 0, jitLP = 0;
    float driftCoef = 0, jitCoef = 0, jitNorm = 1, envCoef = 0, dcR = 0.9995f;
    int driftCount = 0;
    float wowVal = 0.0f, flutVal = 0.0f;
    float dropGain = 1.0f, dropTarget = 1.0f; int dropLeft = 0;
    detail::Rng rng;

    float duckEnv = 0.0f, duckGain = 1.0f;
    float smFb = 0.45f, smMix = 0.3f, smWidth = 1.0f, smDuck = 0.0f, smOut = 1.0f, smDrive = 1.0f, smNoise = 0.0f,
          smMod = 0.3f, smFreeze = 0.0f, smDry = 1.0f, smLow = 120.0f, smHigh = 9000.0f;
};

} // namespace cy
