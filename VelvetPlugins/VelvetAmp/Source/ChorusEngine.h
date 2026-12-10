#pragma once

// Velvet Chorus – DSP engine
//
// Modes (each a voice recipe on one modulated-delay core):
//   JUNO I / JUNO II / JUNO I+II : the classic two-line BBD chorus with inverse triangle LFOs
//                                  (0.5 Hz, 0.86 Hz, and the fast 9.75 Hz vibrato-ish I+II)
//   DIMENSION : four subtle modes of the famous rack unit – slow, shallow, cross-mixed
//               with inverted wet signals for width without obvious wobble
//   ENSEMBLE  : string-machine ensemble, 3 voices each driven by a slow + fast sine (120° apart)
//   WIDE      : micro pitch-shift doubler (±cents per side via crossfaded ramp taps)
// Character: VINTAGE adds BBD band-limiting, soft companding saturation and a little hiss.
// BASS MONO keeps the low end centred and free of modulation.

#include <array>
#include <atomic>
#include <cmath>
#include <vector>
#include <juce_audio_basics/juce_audio_basics.h>

namespace ch
{

struct Voice
{
    float baseMs, depthMs;
    float rateMul;        // multiplier on the mode's base rate
    float phase;          // 0..1
    int   shape;          // 0 triangle, 1 sine, 2 ensemble (slow+fast)
    float gainL, gainR;
};

struct ModeDef
{
    const char* name;
    float rateHz;
    std::vector<Voice> voices;
    float crossInvert;    // Dimension style inverted crossmix
};

inline const std::vector<ModeDef>& modes()
{
    static const std::vector<ModeDef> m {
        { "Juno I",    0.513f, { { 3.5f, 1.85f, 1.0f, 0.0f, 0, 1.0f, 0.0f }, { 3.5f, 1.85f, 1.0f, 0.5f, 0, 0.0f, 1.0f } }, 0.0f },
        { "Juno II",   0.863f, { { 3.5f, 1.85f, 1.0f, 0.0f, 0, 1.0f, 0.0f }, { 3.5f, 1.85f, 1.0f, 0.5f, 0, 0.0f, 1.0f } }, 0.0f },
        { "Juno I+II", 9.75f,  { { 3.4f, 0.32f, 1.0f, 0.0f, 1, 1.0f, 0.0f }, { 3.4f, 0.32f, 1.0f, 0.5f, 1, 0.0f, 1.0f } }, 0.0f },
        { "Dimension", 0.25f,  { { 6.2f, 0.55f, 1.0f, 0.0f, 0, 1.0f, 0.0f }, { 6.2f, 0.55f, 1.0f, 0.5f, 0, 0.0f, 1.0f } }, 0.42f },
        { "Ensemble",  0.62f,  { { 8.0f, 1.3f, 1.0f, 0.0f, 2, 1.0f, 0.15f }, { 8.0f, 1.3f, 1.0f, 1.0f / 3.0f, 2, 0.6f, 0.6f },
                                 { 8.0f, 1.3f, 1.0f, 2.0f / 3.0f, 2, 0.15f, 1.0f } }, 0.0f },
        { "Wide",      0.0f,   {}, 0.0f },
    };
    return m;
}

struct Params
{
    int   mode = 0;
    float rate = 1.0f;       // multiplier on the mode's rate (0.25..4)
    float depth = 1.0f;      // multiplier on the mode's depth (0..2)
    float width = 1.0f;      // 0..1.5
    float toneHz = 12000.0f; // wet low-pass
    float bassMonoHz = 120.0f;   // below this the wet signal is removed (20 = off)
    float feedback = 0.0f;   // -0.9..0.9
    float vintage = 0.35f;   // 0..1
    float detuneCents = 9.0f;    // Wide mode
    float mix = 0.5f, outDb = 0.0f;
};

class Engine
{
public:
    static constexpr int kScope = 512;

    std::array<std::atomic<float>, 4> uiVoiceMs {};     // current delay of each voice (ms)
    std::array<std::atomic<float>, kScope> scopeL {}, scopeR {};
    std::atomic<int> scopePos { 0 };

    Engine() { for (auto& a : uiVoiceMs) a.store (0.0f); for (auto& a : scopeL) a.store (0.0f); for (auto& a : scopeR) a.store (0.0f); }

    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        len = (int) (0.06 * sampleRate) + 8;   // 60 ms
        for (auto& b : buf) b.assign ((size_t) len, 0.0f);
        reset();
    }

    void reset()
    {
        for (auto& b : buf) std::fill (b.begin(), b.end(), 0.0f);
        wpos = 0; phase = 0.0f; fastPh = 0.0f; rampPh = 0.0f;
        for (auto& z : lpZ) z = 0.0f;
        for (auto& z : bbdZ) z = 0.0f;
        for (auto& z : hpZ) z = 0.0f;
        dryLpZ[0] = dryLpZ[1] = 0.0f;
        wetHP.reset(); dryLP.reset();
        fbZ[0] = fbZ[1] = 0.0f;
        outGain = juce::Decibels::decibelsToGain (params.outDb);
        scopeDec = 0;
    }

    void setParams (const Params& p) { params = p; }

    void process (float* L, float* R, int n)
    {
        const auto& p = params;
        const auto& md = modes()[(size_t) juce::jlimit (0, (int) modes().size() - 1, p.mode)];
        const bool wide = md.voices.empty();
        const bool stereoIn = R != nullptr;

        const float rate = md.rateHz * juce::jlimit (0.05f, 8.0f, p.rate);
        const float inc = rate / sr;
        const float fastInc = 6.1f / sr;
        const float toneA = std::exp (-juce::MathConstants<float>::twoPi * juce::jlimit (500.0f, 20000.0f, p.toneHz) / sr);
        const float bbdA  = std::exp (-juce::MathConstants<float>::twoPi * (19000.0f - 11500.0f * p.vintage) / sr);
        const float hpA   = std::exp (-juce::MathConstants<float>::twoPi * juce::jlimit (10.0f, 1000.0f, p.bassMonoHz) / sr);
        const bool bassMono = p.bassMonoHz > 20.5f;
        if (p.bassMonoHz != lastBassHz) { wetHP.set (p.bassMonoHz, sr); dryLP.set (p.bassMonoHz, sr); lastBassHz = p.bassMonoHz; }
        const float dryG = std::cos (p.mix * juce::MathConstants<float>::halfPi);
        const float wetG = std::sin (p.mix * juce::MathConstants<float>::halfPi);
        const float makeup = 1.0f + 0.2f * std::sin (p.mix * juce::MathConstants<float>::pi);   // keeps 50% mix level-matched
        const float sat = 1.0f + 2.5f * p.vintage;
        const float hiss = p.vintage * 0.0004f;
        const float fb = juce::jlimit (-0.9f, 0.9f, p.feedback);
        const float outTarget = juce::Decibels::decibelsToGain (p.outDb);
        const float outCoef = 1.0f - std::exp (-1.0f / (0.02f * sr));

        // Wide: ramp taps (pitch shift = -d(delay)/dt). Window 30 ms.
        const float winS = 0.030f * sr;
        const float ratio = std::pow (2.0f, p.detuneCents / 1200.0f) - 1.0f;   // pitch change
        const float rampInc = std::abs (ratio) / winS * (float) 1.0f;          // phase per sample (delay changes by ratio per sample)

        for (int i = 0; i < n; ++i)
        {
            const float inL = L[i], inR = stereoIn ? R[i] : L[i];
            const float mono = 0.5f * (inL + inR);

            // write (with optional feedback from the voices)
            buf[0][(size_t) wpos] = inL + fbZ[0] * fb;
            buf[1][(size_t) wpos] = inR + fbZ[1] * fb;

            float wl = 0.0f, wr = 0.0f;
            lowFill[0] = lowFill[1] = 0.0f;
            if (! wide)
            {
                phase += inc; if (phase >= 1.0f) phase -= 1.0f;
                fastPh += fastInc; if (fastPh >= 1.0f) fastPh -= 1.0f;
                int vi = 0;
                float w[4] {};
                for (const auto& v : md.voices)
                {
                    float ph = phase * v.rateMul + v.phase; ph -= std::floor (ph);
                    float lfo;
                    if (v.shape == 0) lfo = 4.0f * std::abs (ph - 0.5f) - 1.0f;                       // triangle -1..1
                    else if (v.shape == 1) lfo = std::sin (juce::MathConstants<float>::twoPi * ph);
                    else
                    {
                        float fph = fastPh + v.phase; fph -= std::floor (fph);
                        lfo = 0.8f * std::sin (juce::MathConstants<float>::twoPi * ph) + 0.2f * std::sin (juce::MathConstants<float>::twoPi * fph);
                    }
                    const float dMs = v.baseMs + v.depthMs * juce::jlimit (0.0f, 2.0f, p.depth) * lfo;
                    if (vi < 4) uiVoiceMsLocal[vi] = dMs;
                    const float x = read (vi % 2 == 0 ? 0 : 1, juce::jmax (0.3f, dMs) * 0.001f * sr, md.voices.size() == 3 ? -1 : vi % 2);
                    w[vi] = x;
                    wl += x * v.gainL; wr += x * v.gainR;
                    ++vi;
                }
                if (md.voices.size() == 3) { wl *= 0.8f; wr *= 0.8f; }
                if (md.crossInvert > 0.0f)
                {
                    const float a = w[0], b = w[1];
                    wl = a - md.crossInvert * b;
                    wr = b - md.crossInvert * a;
                }
            }
            else
            {
                // two crossfaded ramp taps per side; L pitched up, R pitched down
                rampPh += rampInc; if (rampPh >= 1.0f) rampPh -= 1.0f;
                for (int c = 0; c < 2; ++c)
                {
                    float acc = 0.0f;
                    for (int t = 0; t < 2; ++t)
                    {
                        float ph = rampPh + 0.5f * (float) t; ph -= std::floor (ph);
                        const float d = c == 0 ? (1.0f - ph) : ph;              // falling delay = pitch up
                        const float dS = 0.002f * sr + d * winS;
                        const float g = std::sin (juce::MathConstants<float>::pi * ph);
                        acc += read (c, dS, c) * g * g;
                    }
                    (c == 0 ? wl : wr) = acc;
                }
                uiVoiceMsLocal[0] = 2.0f + (1.0f - rampPh) * 30.0f;
                uiVoiceMsLocal[1] = 2.0f + rampPh * 30.0f;
            }

            fbZ[0] = wl; fbZ[1] = wr;

            // BBD character: band-limit + soft saturation + hiss
            for (int c = 0; c < 2; ++c)
            {
                float& x = c == 0 ? wl : wr;
                if (p.vintage > 0.0f)
                {
                    bbdZ[c] = x + (bbdZ[c] - x) * bbdA;
                    bbdZ[c + 2] = bbdZ[c] + (bbdZ[c + 2] - bbdZ[c]) * bbdA;
                    x = std::tanh (bbdZ[c + 2] * sat) / sat;
                    x += hiss * (rng.nextFloat() * 2.0f - 1.0f);
                }
                lpZ[c] = x + (lpZ[c] - x) * toneA;
                x = lpZ[c];
                if (bassMono)
                {
                    // lows bypass the chorus: 12 dB/oct high-pass on the wet, the dry lows take their place
                    float lp, bp, hp;
                    wetHP.tick (x, c, lp, bp, hp);
                    float dlp, dbp, dhp;
                    dryLP.tick (c == 0 ? inL : inR, c, dlp, dbp, dhp);
                    x = hp;
                    lowFill[c] = dlp;   // added back at the output so lows stay exactly dry
                }
            }

            // width on the wet signal
            const float mid = 0.5f * (wl + wr), side = 0.5f * (wl - wr) * p.width;
            wl = mid + side; wr = mid - side;

            outGain += (outTarget - outGain) * outCoef;
            const float dryL = inL, dryR = inR;
            juce::ignoreUnused (mono);
            float oL = ((dryL * dryG + wl * wetG) * makeup + lowFill[0] * (1.0f - dryG * makeup)) * outGain;
            float oR = ((dryR * dryG + wr * wetG) * makeup + lowFill[1] * (1.0f - dryG * makeup)) * outGain;
            L[i] = oL;
            if (stereoIn) R[i] = oR;

            wpos = (wpos + 1) % len;

            if (++scopeDec >= 4)
            {
                scopeDec = 0;
                const int sp = scopePos.load (std::memory_order_relaxed);
                scopeL[(size_t) sp].store (oL, std::memory_order_relaxed);
                scopeR[(size_t) sp].store (oR, std::memory_order_relaxed);
                scopePos.store ((sp + 1) % kScope, std::memory_order_relaxed);
            }
        }
        for (int v = 0; v < 4; ++v) uiVoiceMs[(size_t) v].store (uiVoiceMsLocal[v]);
    }

private:
    // channel -1 = mono sum of both lines
    inline float read (int /*line*/, float d, int channel) const
    {
        d = juce::jlimit (1.0f, (float) (len - 4), d);
        float rp = (float) wpos - d;
        while (rp < 0.0f) rp += (float) len;
        int i1 = (int) rp;
        if (i1 >= len) i1 -= len;
        const float f = juce::jlimit (0.0f, 1.0f, rp - (float) (int) rp);
        auto tap = [&] (const std::vector<float>& b)
        {
            const int i0 = (i1 - 1 + len) % len, i2 = (i1 + 1) % len, i3 = (i1 + 2) % len;
            const float y0 = b[(size_t) i0], y1 = b[(size_t) i1], y2 = b[(size_t) i2], y3 = b[(size_t) i3];
            const float c1 = 0.5f * (y2 - y0);
            const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
            const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
            return ((c3 * f + c2) * f + c1) * f + y1;
        };
        if (channel < 0) return 0.5f * (tap (buf[0]) + tap (buf[1]));
        return tap (buf[channel]);
    }

    float sr = 48000.0f;
    Params params;
    std::vector<float> buf[2];
    int len = 1, wpos = 0;
    float phase = 0, fastPh = 0, rampPh = 0;
    float lpZ[2] {}, bbdZ[4] {}, hpZ[2] {}, fbZ[2] {}, dryLpZ[2] {};
    float outGain = 1.0f;
    float uiVoiceMsLocal[4] {};
    int scopeDec = 0;
    juce::Random rng { 1234 };
    struct SVF
    {
        float g = 0, k = 1.414f, a1 = 0, a2 = 0, a3 = 0, ic1[2] {}, ic2[2] {};
        void set (float hz, float sr)
        {
            g = std::tan (juce::MathConstants<float>::pi * juce::jlimit (10.0f, sr * 0.45f, hz) / sr);
            k = 1.41421356f; a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
        }
        void reset() { for (int c = 0; c < 2; ++c) ic1[c] = ic2[c] = 0.0f; }
        inline void tick (float x, int c, float& lp, float& bp, float& hp)
        {
            const float v3 = x - ic2[c];
            const float v1 = a1 * ic1[c] + a2 * v3;
            const float v2 = ic2[c] + a2 * ic1[c] + a3 * v3;
            ic1[c] = 2.0f * v1 - ic1[c]; ic2[c] = 2.0f * v2 - ic2[c];
            lp = v2; bp = v1; hp = x - k * v1 - v2;
        }
    } wetHP, dryLP;
    float lastBassHz = -1.0f, lowFill[2] {};
};

} // namespace ch
