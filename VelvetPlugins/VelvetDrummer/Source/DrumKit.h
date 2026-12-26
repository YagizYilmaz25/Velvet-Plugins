#pragma once
// Velvet Tokmak – a small synthesised drum kit for previewing the written part (no samples needed).

#include "Generator.h"
#include <array>

namespace vdr
{
class DrumKit
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        shots.clear();
        for (int p : { (int) Kick, (int) SideStick, (int) Snare, (int) Clap, (int) TomFloor, (int) HatClosed, (int) HatPedal, (int) TomLow, (int) HatOpen,
                       (int) TomMid, (int) TomHigh, (int) Crash, (int) Ride, (int) China, (int) RideBell, (int) Crash2, (int) Shaker, (int) Cowbell })
            shots[p] = make (p);
    }

    struct Shot { std::vector<float> L, R; };
    const Shot* shot (int pitch) const { auto it = shots.find (pitch); return it == shots.end() ? nullptr : &it->second; }

    // adds the notes that sound inside [t0, t0 + n / sr) into L/R (stereo, gain applied)
    void render (const std::vector<Note>& notes, double t0, float* L, float* R, int n, float gain) const
    {
        const double t1 = t0 + n / sr;
        // notes are sorted by time; the longest shot is ~2.5 s
        auto it = std::lower_bound (notes.begin(), notes.end(), t0 - 2.6, [] (const Note& a, double t) { return a.time < t; });
        for (; it != notes.end() && it->time < t1; ++it)
        {
            const Shot* s = shot (it->pitch);
            if (s == nullptr) continue;
            const float v = std::pow (it->vel / 127.0f, 1.5f) * gain;
            const long start = (long) std::llround ((it->time - t0) * sr);   // may be negative (already ringing)
            const long len = (long) s->L.size();
            const long a = std::max (0L, start), b = std::min ((long) n, start + len);
            // hi-hat choke: a closed/pedal hat cuts an open hat (6 ms fade from the choke point)
            if (it->cut > it->time)
            {
                const long cutAt = start + (long) std::llround ((it->cut - it->time) * sr);
                const long fade = std::max (1L, (long) (0.006 * sr));
                const long e = std::min (b, cutAt + fade);
                for (long i = a; i < e; ++i)
                {
                    const float g = i < cutAt ? 1.0f : 1.0f - (float) (i - cutAt) / (float) fade;
                    L[i] += s->L[(size_t) (i - start)] * v * g; R[i] += s->R[(size_t) (i - start)] * v * g;
                }
                continue;
            }
            for (long i = a; i < b; ++i) { L[i] += s->L[(size_t) (i - start)] * v; R[i] += s->R[(size_t) (i - start)] * v; }
        }
    }

private:
    float noise() { seed = seed * 1664525u + 1013904223u; return (float) ((seed >> 9) & 0x7FFFFF) / (float) 0x400000 - 1.0f; }

    // simple state-variable filter
    struct SVF { float ic1 = 0, ic2 = 0, g = 0, k = 1; void set (float hz, float q, double sr) { g = std::tan (3.14159265f * std::min (hz, (float) sr * 0.45f) / (float) sr); k = 1.0f / q; }
                 float lp (float x) { float v3 = x - ic2, v1 = (g * v3 + ic1) / (1 + g * (g + k)) , v2 = ic2 + g * v1; ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2; return v2; }
                 float bp (float x) { float v3 = x - ic2, v1 = (g * v3 + ic1) / (1 + g * (g + k)), v2 = ic2 + g * v1; ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2; return v1; }
                 float hp (float x) { float v3 = x - ic2, v1 = (g * v3 + ic1) / (1 + g * (g + k)), v2 = ic2 + g * v1; ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2; return x - k * v1 - v2; } };

    std::vector<float> metallic (double secs, float decay, float hpHz, float tone = 1.0f)
    {
        // six square-ish oscillators at inharmonic ratios (classic cymbal recipe) + noise
        const int n = (int) (secs * sr);
        std::vector<float> y ((size_t) n);
        const float f[6] = { 205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f };
        double ph[6] = {};
        SVF h1, h2; h1.set (hpHz, 0.7f, sr); h2.set (hpHz * 1.2f, 0.7f, sr);
        for (int i = 0; i < n; ++i)
        {
            float s = 0;
            for (int k = 0; k < 6; ++k) { ph[k] += f[k] * tone * 1.7 / sr; s += (std::fmod (ph[k], 1.0) < 0.5 ? 1.0f : -1.0f); }
            s = s / 6.0f * 0.7f + noise() * 0.3f;
            const float t = (float) i / (float) sr;
            const float env = std::exp (-t / decay) * std::min (1.0f, t / 0.0008f);
            y[(size_t) i] = h2.hp (h1.hp (s)) * env;
        }
        return y;
    }

    Shot make (int p)
    {
        auto secs = [&] (double s) { return (size_t) (s * sr); };
        std::vector<float> y;
        float pan = 0.0f, gain = 1.0f;
        const float twoPi = 6.2831853f;
        switch (p)
        {
            case Kick:
            {
                y.resize (secs (0.55)); double ph = 0; SVF h; h.set (3500, 0.7f, sr);
                for (size_t i = 0; i < y.size(); ++i)
                {
                    const float t = (float) i / (float) sr;
                    const float f = 47.0f + 115.0f * std::exp (-t / 0.028f);
                    ph += f / sr;
                    float v = std::sin (twoPi * (float) ph) * std::exp (-t / 0.30f);
                    v += h.bp (noise()) * std::exp (-t / 0.0025f) * 0.6f;   // beater click
                    y[i] = std::tanh (v * 1.6f) * 0.85f;
                }
                gain = 0.75f; break;
            }
            case Snare: case Clap: case SideStick:
            {
                const bool clap = p == Clap, stick = p == SideStick;
                y.resize (secs (stick ? 0.12 : 0.45));
                SVF bp, hp; bp.set (clap ? 1200.0f : 2600.0f, clap ? 1.2f : 0.6f, sr); hp.set (stick ? 1800.0f : 700.0f, 0.7f, sr);
                double ph1 = 0, ph2 = 0;
                for (size_t i = 0; i < y.size(); ++i)
                {
                    const float t = (float) i / (float) sr;
                    float v;
                    if (stick)
                    {
                        ph1 += 520.0 / sr;
                        v = std::sin (twoPi * (float) ph1) * std::exp (-t / 0.018f) * 0.6f + hp.hp (noise()) * std::exp (-t / 0.008f) * 0.8f;
                    }
                    else if (clap)
                    {
                        float env = 0;
                        for (int k = 0; k < 3; ++k) { const float tk = t - 0.011f * k; if (tk >= 0) env = std::max (env, std::exp (-tk / 0.007f)); }
                        env = std::max (env, t > 0.022f ? std::exp (-(t - 0.022f) / 0.09f) * 0.7f : 0.0f);
                        v = bp.bp (noise()) * env * 2.2f;
                    }
                    else
                    {
                        ph1 += (185.0 + 30.0 * std::exp (-t / 0.01f)) / sr; ph2 += 330.0 / sr;
                        const float body = (std::sin (twoPi * (float) ph1) * 0.7f + std::sin (twoPi * (float) ph2) * 0.3f) * std::exp (-t / 0.09f);
                        const float wires = hp.hp (bp.bp (noise()) * 0.5f + noise() * 0.5f) * std::exp (-t / 0.16f);
                        v = body * 0.55f + wires * 0.85f;
                    }
                    y[i] = std::tanh (v * 1.3f) * 0.8f;
                }
                pan = stick ? 0.05f : 0.02f; break;
            }
            case HatClosed: y = metallic (0.12, 0.035f, 7500.0f); pan = 0.3f; gain = 0.55f; break;
            case HatPedal:  y = metallic (0.12, 0.028f, 6000.0f); pan = 0.3f; gain = 0.35f; break;
            case HatOpen:   y = metallic (0.7, 0.28f, 7000.0f);   pan = 0.3f; gain = 0.45f; break;
            case Shaker:    y = metallic (0.10, 0.03f, 9000.0f, 1.5f); pan = 0.45f; gain = 0.3f; break;
            case Ride: case RideBell:
            {
                const bool bell = p == RideBell;
                const auto shimmer = metallic (2.2, bell ? 0.9f : 1.3f, bell ? 2500.0f : 4500.0f, bell ? 1.4f : 1.1f);
                y.resize (shimmer.size()); double ph = 0;
                for (size_t i = 0; i < y.size(); ++i)
                {
                    const float t = (float) i / (float) sr;
                    ph += (bell ? 820.0 : 560.0) / sr;
                    const float ping = std::sin (twoPi * (float) ph) * std::exp (-t / (bell ? 0.5f : 0.18f)) * (bell ? 0.5f : 0.25f);
                    y[i] = shimmer[i] * 0.75f + ping;
                }
                pan = -0.35f; gain = bell ? 0.6f : 0.5f; break;
            }
            case Crash: case Crash2: case China:
            {
                const auto m = metallic (2.6, 0.9f, 3200.0f, p == China ? 0.8f : 1.0f);
                y.resize (m.size()); SVF h; h.set (4000.0f, 0.5f, sr);
                for (size_t i = 0; i < y.size(); ++i)
                {
                    const float t = (float) i / (float) sr;
                    y[i] = m[i] * 0.6f + h.hp (noise()) * std::exp (-t / 0.8f) * 0.45f * std::min (1.0f, t / 0.004f);
                }
                pan = p == Crash ? -0.4f : 0.4f; gain = 0.55f; break;
            }
            case TomHigh: case TomMid: case TomLow: case TomFloor:
            {
                const float f0 = p == TomHigh ? 210.0f : p == TomMid ? 160.0f : p == TomLow ? 125.0f : 95.0f;
                y.resize (secs (0.7)); double ph = 0; SVF h; h.set (1500.0f, 0.8f, sr);
                for (size_t i = 0; i < y.size(); ++i)
                {
                    const float t = (float) i / (float) sr;
                    ph += (f0 * (1.0f + 0.35f * std::exp (-t / 0.05f))) / sr;
                    float v = std::sin (twoPi * (float) ph) * std::exp (-t / 0.32f) + h.bp (noise()) * std::exp (-t / 0.01f) * 0.4f;
                    y[i] = std::tanh (v * 1.4f) * 0.8f;
                }
                pan = p == TomHigh ? -0.25f : p == TomMid ? -0.05f : p == TomLow ? 0.12f : 0.3f; break;
            }
            case Cowbell:
            {
                y.resize (secs (0.4)); double a = 0, b = 0;
                for (size_t i = 0; i < y.size(); ++i)
                {
                    const float t = (float) i / (float) sr; a += 540.0 / sr; b += 800.0 / sr;
                    y[i] = ((std::fmod (a, 1.0) < 0.5 ? 1.f : -1.f) + (std::fmod (b, 1.0) < 0.5 ? 1.f : -1.f)) * 0.2f * std::exp (-t / 0.09f);
                }
                pan = 0.2f; gain = 0.5f; break;
            }
            default: y.assign (1, 0.0f);
        }
        Shot s; s.L.resize (y.size()); s.R.resize (y.size());
        const float gl = gain * std::cos ((pan + 1) * 0.7853982f) * 1.41421f, gr = gain * std::sin ((pan + 1) * 0.7853982f) * 1.41421f;
        for (size_t i = 0; i < y.size(); ++i) { s.L[i] = y[i] * gl; s.R[i] = y[i] * gr; }
        return s;
    }

    double sr = 48000;
    uint32_t seed = 12345;
    std::map<int, Shot> shots;
};
//==============================================================================
// "Vinyl" colour for the preview: dull top end, soft tape-like saturation, light crackle.
class LofiFx
{
public:
    void prepare (double sampleRate) { sr = sampleRate; lpL = lpR = lp2L = lp2R = 0; }
    void process (float* L, float* R, int n, float amount = 1.0f)
    {
        if (amount <= 0.0f) return;
        const float k = 1.0f - std::exp (-2.0f * 3.14159265f * 4200.0f / (float) sr);
        const float hpK = 1.0f - std::exp (-2.0f * 3.14159265f * 70.0f / (float) sr);
        for (int i = 0; i < n; ++i)
        {
            float l = L[i], r = R[i];
            lpL += (l - lpL) * k; lp2L += (lpL - lp2L) * k;
            lpR += (r - lpR) * k; lp2R += (lpR - lp2R) * k;
            float wl = std::tanh (lp2L * 1.8f) * 0.62f, wr = std::tanh (lp2R * 1.8f) * 0.62f;
            hpL += (wl - hpL) * hpK; hpR += (wr - hpR) * hpK;
            wl -= hpL * 0.6f; wr -= hpR * 0.6f;   // thin the very low end a bit, like a sampled break
            // crackle: sparse clicks of random size
            seed = seed * 1664525u + 1013904223u;
            const float u = (float) (seed >> 8) / 16777216.0f;
            float c = 0.0f;
            if (u < 18.0f / (float) sr) { seed = seed * 1664525u + 1013904223u; c = ((float) (seed >> 8) / 16777216.0f - 0.5f) * 0.12f; }
            hiss = hiss * 0.6f + (((float) ((seed >> 4) & 0xFFFF) / 65536.0f) - 0.5f) * 0.4f;
            const float n0 = c + hiss * 0.004f;
            L[i] = l + (wl + n0 - l) * amount;
            R[i] = r + (wr + n0 - r) * amount;
        }
    }
private:
    double sr = 48000;
    float lpL = 0, lpR = 0, lp2L = 0, lp2R = 0, hpL = 0, hpR = 0, hiss = 0;
    uint32_t seed = 991;
};
} // namespace vdr
