#pragma once

// Velvet Delay – DSP engine
//
// Four echo characters sharing one stereo feedback network:
//   DIGITAL : clean, Hermite-interpolated taps; time changes crossfade (no pitch glide)
//   TAPE    : wow + flutter, tanh saturation, head-bump/HF loss, time changes glide (pitch)
//   ANALOG  : bucket-brigade style – band-limited (dark) repeats, soft clipping, slow chorus
//   DIFFUSE : 4 allpass diffusers inside the loop – echoes smear into a reverb-like wash
// Stereo modes: Stereo (L->L, R->R), Ping-Pong (mono in, L<->R), Wide (R offset, cross-feed).
// Extras: in-loop low/high cut, drive, ducking, freeze, width, safe feedback up to 110%.

#include <array>
#include <atomic>
#include <cmath>
#include <vector>
#include <juce_audio_basics/juce_audio_basics.h>

namespace dl
{

inline const std::array<double, 15>& divisionBeats()
{
    // 1/64 .. 1 bar, with triplets and dotted values (in quarter-note beats)
    static const std::array<double, 15> d { 1.0 / 16, 1.0 / 8, 1.0 / 6, 1.0 / 4, 1.0 / 3, 3.0 / 8,
                                            1.0 / 2, 2.0 / 3, 3.0 / 4, 1.0, 4.0 / 3, 3.0 / 2, 2.0, 3.0, 4.0 };
    return d;
}

struct Params
{
    int   mode = 1;           // 0 Digital, 1 Tape, 2 Analog, 3 Diffuse
    int   stereo = 0;         // 0 Stereo, 1 Ping-Pong, 2 Wide
    bool  sync = true;
    int   divL = 6, divR = 6; // index into divisionBeats (6 = 1/8)
    float msL = 375.0f, msR = 375.0f;
    bool  link = true;
    float feedback = 0.45f;   // 0..1.1
    float lowCutHz = 120.0f, highCutHz = 9000.0f;
    float drive = 0.25f;      // 0..1
    float mod = 0.3f;         // wow/flutter/chorus amount 0..1
    float diffusion = 0.6f;   // 0..1 (Diffuse mode)
    float duck = 0.0f;        // 0..1
    float duckReleaseMs = 250.0f;
    bool  freeze = false;
    float width = 1.0f;       // 0..1.5
    float mix = 0.3f, outDb = 0.0f;
};

struct OnePole
{
    float a = 0.0f, z[2] { 0.0f, 0.0f };
    void setLP (float hz, float sr) { a = std::exp (-juce::MathConstants<float>::twoPi * juce::jlimit (5.0f, sr * 0.45f, hz) / sr); }
    inline float lp (float x, int c) { z[c] = x + (z[c] - x) * a; return z[c]; }
    inline float hp (float x, int c) { return x - lp (x, c); }
    void reset() { z[0] = z[1] = 0.0f; }
};

// 2-pole state-variable (Simper) for the loop filters (12 dB/oct)
struct SVF
{
    float g = 0, k = 1.414f, a1 = 0, a2 = 0, a3 = 0, ic1[2] {}, ic2[2] {};
    void set (float hz, float sr, float q = 0.7071f)
    {
        g = std::tan (juce::MathConstants<float>::pi * juce::jlimit (10.0f, sr * 0.45f, hz) / sr);
        k = 1.0f / q; a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    void reset() { for (int c = 0; c < 2; ++c) ic1[c] = ic2[c] = 0.0f; }
    inline void tick (float x, int c, float& lp, float& hp)
    {
        const float v3 = x - ic2[c];
        const float v1 = a1 * ic1[c] + a2 * v3;
        const float v2 = ic2[c] + a2 * ic1[c] + a3 * v3;
        ic1[c] = 2.0f * v1 - ic1[c]; ic2[c] = 2.0f * v2 - ic2[c];
        lp = v2; hp = x - k * v1 - v2;
    }
};

struct Allpass
{
    std::vector<float> buf; int pos = 0;
    void init (int len) { buf.assign ((size_t) juce::jmax (1, len), 0.0f); pos = 0; }
    inline float process (float x, float g)
    {
        const float d = buf[(size_t) pos];
        const float v = x + g * d;
        buf[(size_t) pos] = v;
        pos = (pos + 1) % (int) buf.size();
        return d - g * v;
    }
    void reset() { std::fill (buf.begin(), buf.end(), 0.0f); }
};

struct BlockInfo { double bpm = 120.0; };

class Engine
{
public:
    static constexpr double kMaxSeconds = 4.0;

    // UI feedback
    std::atomic<float> uiTimeL { 0.25f }, uiTimeR { 0.25f };   // seconds (current, smoothed)
    std::atomic<float> uiInput { 0.0f }, uiWet { 0.0f }, uiDuck { 1.0f };

    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        const int len = (int) (kMaxSeconds * sampleRate) + 16;
        for (auto& b : buf) b.assign ((size_t) len, 0.0f);
        bufLen = len;
        const int apLens[4] = { 142, 107, 379, 277 };   // at 44.1k, scaled
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < 4; ++i)
                ap[c][i].init ((int) (apLens[i] * (c == 0 ? 1.0f : 1.13f) * sr / 44100.0f));
        reset();
    }

    void reset()
    {
        for (auto& b : buf) std::fill (b.begin(), b.end(), 0.0f);
        wpos = 0;
        for (auto& f : loopHP) f.reset();
        for (auto& f : loopLP) f.reset();
        colourLP.reset(); bump.reset();
        for (auto& c : ap) for (auto& a : c) a.reset();
        duckEnv = 0.0f; duckGain = 1.0f;
        fbState[0] = fbState[1] = 0.0f;
        timeSm[0] = timeSm[1] = -1.0f;
        for (auto& h : heads) h = { -1.0f, -1.0f, 1.0f };
        wowPh = wow2Ph = flutPh = chorusPh = 0.0f;
        outGain = juce::Decibels::decibelsToGain (params.outDb);
    }

    void setParams (const Params& p)
    {
        const bool filt = p.lowCutHz != params.lowCutHz || p.highCutHz != params.highCutHz || p.mode != params.mode || ! ready;
        params = p;
        if (filt)
        {
            for (auto& f : loopHP) f.set (params.lowCutHz, sr);
            for (auto& f : loopLP) f.set (params.highCutHz, sr);
            colourLP.setLP (params.mode == 2 ? 3200.0f : 7000.0f, sr);   // BBD / tape HF loss per pass
            bump.setLP (110.0f, sr);
            ready = true;
        }
    }

    float targetSeconds (int ch, const BlockInfo& info) const
    {
        const bool useLeft = ch == 0 || params.link;
        double s;
        if (params.sync)
        {
            const int idx = juce::jlimit (0, (int) divisionBeats().size() - 1, useLeft ? params.divL : params.divR);
            s = divisionBeats()[(size_t) idx] * 60.0 / juce::jlimit (20.0, 999.0, info.bpm);
        }
        else s = (useLeft ? params.msL : params.msR) * 0.001;
        if (params.stereo == 2 && ch == 1 && params.link) s *= 1.0 + 0.0;   // wide: offset handled below
        return juce::jlimit (0.001, kMaxSeconds - 0.05, s);
    }

    void process (float* L, float* R, int n, const BlockInfo& info)
    {
        const auto& p = params;
        const bool stereoIn = R != nullptr;
        float tgt[2] = { (float) targetSeconds (0, info) * sr, (float) targetSeconds (1, info) * sr };
        if (p.stereo == 2) tgt[1] = juce::jmin ((float) (bufLen - 64), tgt[1] + 0.017f * sr);   // Wide: Haas-offset right tap

        const bool glide = p.mode == 1 || p.mode == 2;
        const float glideCoef = 1.0f - std::exp (-1.0f / (0.12f * sr));
        const float xfadeInc = 1.0f / (0.045f * sr);
        const float fb = p.freeze ? 1.0f : juce::jlimit (0.0f, 1.1f, p.feedback);
        const float inGain = p.freeze ? 0.0f : 1.0f;
        const float drive = p.mode == 0 ? 0.0f : p.drive;
        const float driveGain = 1.0f + drive * 5.0f;
        const float wowDepth = (p.mode == 1 ? 0.0035f : (p.mode == 2 ? 0.0012f : (p.mode == 3 ? 0.0006f : 0.0f))) * p.mod * sr;
        const float flutDepth = (p.mode == 1 ? 0.00025f : 0.0f) * p.mod * sr;
        const float wowInc = (p.mode == 2 ? 0.6f : 0.55f) / sr, flutInc = 6.3f / sr;
        const float diff = p.mode == 3 ? 0.35f + 0.4f * p.diffusion : 0.0f;
        const float duckAtt = 1.0f - std::exp (-1.0f / (0.004f * sr));
        const float duckRel = 1.0f - std::exp (-1.0f / (juce::jmax (10.0f, p.duckReleaseMs) * 0.001f * sr));
        const float outTarget = juce::Decibels::decibelsToGain (p.outDb);
        const float outCoef = 1.0f - std::exp (-1.0f / (0.02f * sr));
        float peakIn = 0.0f, peakWet = 0.0f;

        for (int c = 0; c < 2; ++c)
            if (timeSm[c] < 0.0f) { timeSm[c] = tgt[c]; heads[c] = { tgt[c], -1.0f, 1.0f }; }

        for (int i = 0; i < n; ++i)
        {
            const float inL = L[i], inR = stereoIn ? R[i] : L[i];
            peakIn = juce::jmax (peakIn, std::abs (inL), std::abs (inR));

            // ---- modulation ----
            wowPh += wowInc; if (wowPh >= 1.0f) wowPh -= 1.0f;
            wow2Ph += wowInc * 2.7f; if (wow2Ph >= 1.0f) wow2Ph -= 1.0f;   // own phase: no jump when wowPh wraps
            flutPh += flutInc; if (flutPh >= 1.0f) flutPh -= 1.0f;
            const float wow = std::sin (juce::MathConstants<float>::twoPi * wowPh) + 0.35f * std::sin (juce::MathConstants<float>::twoPi * wow2Ph + 1.3f);
            const float flut = std::sin (juce::MathConstants<float>::twoPi * flutPh);

            // ---- read taps ----
            float wet[2];
            for (int c = 0; c < 2; ++c)
            {
                if (glide)
                {
                    timeSm[c] += (tgt[c] - timeSm[c]) * glideCoef;
                    heads[c].a = timeSm[c];
                    heads[c].b = -1.0f;
                    heads[c].x = 1.0f;
                }
                else
                {
                    timeSm[c] = tgt[c];
                    auto& h = heads[c];
                    if (h.b < 0.0f && std::abs (h.a - tgt[c]) > 0.5f) { h.b = tgt[c]; h.x = 0.0f; }   // start crossfade
                    if (h.b >= 0.0f)
                    {
                        h.x += xfadeInc;
                        if (h.x >= 1.0f) { h.a = h.b; h.b = -1.0f; h.x = 1.0f; }
                    }
                }
                const float m = wow * wowDepth * (c == 0 ? 1.0f : 0.92f) + flut * flutDepth;
                auto& h = heads[c];
                float v = read (c, h.a + m);
                if (h.b >= 0.0f)
                {
                    const float w = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * h.x);
                    v = v * (1.0f - w) + read (c, h.b + m) * w;
                }
                wet[c] = v;
            }

            // ---- feedback conditioning ----
            float fbSig[2];
            for (int c = 0; c < 2; ++c)
            {
                float x = wet[c];
                if (! p.freeze)
                {
                    float lp, hp, lp2, hp2;
                    if (p.lowCutHz > 20.5f)    { loopHP[c].tick (x, c, lp, hp); x = hp; }
                    if (p.highCutHz < 19900.0f) { loopLP[c].tick (x, c, lp2, hp2); x = lp2; }
                    if (p.mode == 1) x = x * 0.82f + bump.lp (x, c) * 0.45f;      // tape head bump
                    if (p.mode == 1 || p.mode == 2) x = colourLP.lp (x, c);       // per-pass HF loss
                    if (drive > 0.0f) x = std::tanh (x * driveGain) / std::tanh (driveGain);
                }
                if (diff > 0.0f)
                    for (auto& a : ap[c]) x = a.process (x, diff);
                fbSig[c] = softLimit (x * fb);
            }

            // ---- write ----
            float wL, wR;
            if (p.stereo == 1)
            {
                const float mono = 0.5f * (inL + inR) * inGain;
                wL = mono + fbSig[1];
                wR = fbSig[0];
            }
            else if (p.stereo == 2)
            {
                wL = inL * inGain + fbSig[0] * 0.8f + fbSig[1] * 0.2f;
                wR = inR * inGain + fbSig[1] * 0.8f + fbSig[0] * 0.2f;
            }
            else
            {
                wL = inL * inGain + fbSig[0];
                wR = inR * inGain + fbSig[1];
            }
            buf[0][(size_t) wpos] = wL;
            buf[1][(size_t) wpos] = wR;
            wpos = (wpos + 1) % bufLen;

            // ---- ducking (wet dips while the input plays) ----
            const float lvl = juce::jmax (std::abs (inL), std::abs (inR));
            duckEnv += (lvl - duckEnv) * (lvl > duckEnv ? duckAtt : duckRel);
            const float dTarget = 1.0f - p.duck * juce::jlimit (0.0f, 1.0f, duckEnv * 4.0f);
            duckGain += (dTarget - duckGain) * 0.01f;

            // ---- width + mix ----
            float wl = wet[0] * duckGain, wr = wet[1] * duckGain;
            const float mid = 0.5f * (wl + wr), side = 0.5f * (wl - wr) * p.width;
            wl = mid + side; wr = mid - side;
            peakWet = juce::jmax (peakWet, std::abs (wl), std::abs (wr));

            outGain += (outTarget - outGain) * outCoef;
            L[i] = (inL * (1.0f - p.mix) + wl * p.mix) * outGain;
            if (stereoIn) R[i] = (inR * (1.0f - p.mix) + wr * p.mix) * outGain;
        }

        uiTimeL.store (timeSm[0] / sr);
        uiTimeR.store (timeSm[1] / sr);
        uiInput.store (peakIn);
        uiWet.store (peakWet);
        uiDuck.store (duckGain);
    }

private:
    static inline float softLimit (float x)
    {
        // linear up to 0.9, then smoothly limited to +-1.6 (keeps 110% feedback bounded)
        const float a = std::abs (x);
        if (a <= 0.9f) return x;
        const float over = a - 0.9f;
        const float y = 0.9f + 0.7f * std::tanh (over / 0.7f);
        return x < 0.0f ? -y : y;
    }

    inline float read (int c, float delaySamples) const
    {
        delaySamples = juce::jlimit (1.0f, (float) (bufLen - 4), delaySamples);
        float rp = (float) wpos - delaySamples;
        while (rp < 0.0f) rp += (float) bufLen;
        int i1 = (int) rp;
        if (i1 >= bufLen) i1 -= bufLen;
        const float f = juce::jlimit (0.0f, 1.0f, rp - (float) (int) rp);
        const auto& b = buf[c];
        const int i0 = (i1 - 1 + bufLen) % bufLen, i2 = (i1 + 1) % bufLen, i3 = (i1 + 2) % bufLen;
        const float y0 = b[(size_t) i0], y1 = b[(size_t) i1], y2 = b[(size_t) i2], y3 = b[(size_t) i3];
        // 4-point, 3rd-order Hermite
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }

    struct Head { float a, b, x; };

    float sr = 48000.0f;
    Params params;
    bool ready = false;
    std::vector<float> buf[2];
    int bufLen = 1, wpos = 0;
    SVF loopHP[2], loopLP[2];
    OnePole colourLP, bump;
    Allpass ap[2][4];
    float duckEnv = 0.0f, duckGain = 1.0f, outGain = 1.0f;
    float fbState[2] {}, timeSm[2] { -1.0f, -1.0f };
    Head heads[2] { { -1, -1, 1 }, { -1, -1, 1 } };
    float wowPh = 0, wow2Ph = 0, flutPh = 0, chorusPh = 0;
};

} // namespace dl
