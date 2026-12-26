#pragma once

// Velvet Sepia – SPACE module: small rooms and a spring tank, voiced for old-media colour.
//
//  * Room / Chamber: 8-line feedback delay network (Hadamard mixing), input diffusion,
//    frequency-dependent decay (one-pole damping in every line), decay set as RT60 in seconds.
//  * Spring: two dispersive loops (one per side). Every loop has a cascade of first-order
//    all-passes that spreads the high frequencies in time (the "boing" chirp of a spring tank),
//    a band-limit like the transducers and a feedback gain from RT60.
//
// Everything is allocated in prepare(); process() is allocation free and sample-rate independent
// (delays in ms, filters from Hz, all-pass coefficients from a corner frequency).

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace vlofi
{

struct SpaceDelay
{
    std::vector<float> buf;
    int mask = 0, pos = 0;

    void prepare (int maxSamples)
    {
        int size = 1;
        while (size < maxSamples + 2) size <<= 1;
        buf.assign ((size_t) size, 0.0f);
        mask = size - 1;
        pos = 0;
    }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); pos = 0; }
    inline float read (int delay) const { return buf[(size_t) ((pos - delay) & mask)]; }
    inline void write (float v) { buf[(size_t) pos] = v; pos = (pos + 1) & mask; }
};

// Schroeder all-pass with a fixed delay (diffusion)
struct SpaceAllpass
{
    SpaceDelay d;
    int len = 1;
    float g = 0.6f;
    void prepare (int samples, float gain) { d.prepare (samples + 1); len = std::max (1, samples); g = gain; }
    void clear() { d.clear(); }
    inline float process (float x)
    {
        const float z = d.read (len);
        const float v = x + g * z;
        d.write (v);
        return z - g * v;
    }
};

//==============================================================================
class SpaceFdn
{
public:
    static constexpr int N = 8;

    // baseMs: the 8 line lengths in ms
    void prepare (float sampleRate, const std::array<float, N>& baseMs, float diffusionMs)
    {
        fs = sampleRate;
        for (int i = 0; i < N; ++i)
        {
            len[(size_t) i] = std::max (8, (int) std::round (baseMs[(size_t) i] * 0.001f * fs));
            lines[(size_t) i].prepare (len[(size_t) i] + 4);
        }
        const float apMs[4] = { diffusionMs * 0.31f, diffusionMs * 0.47f, diffusionMs * 0.71f, diffusionMs };
        for (int s = 0; s < 2; ++s)
            for (int k = 0; k < 4; ++k)
                diff[(size_t) s][(size_t) k].prepare (std::max (1, (int) std::round (apMs[k] * (s == 0 ? 1.0f : 1.13f) * 0.001f * fs)), 0.62f);
        clear();
        setDecay (1.0f, 0.5f);
    }

    void clear()
    {
        for (auto& l : lines) l.clear();
        for (auto& s : diff) for (auto& a : s) a.clear();
        lp.fill (0.0f);
    }

    // rt60 in seconds, tone 0 (dark) .. 1 (bright)
    void setDecay (float rt60, float tone)
    {
        rt60 = std::max (0.05f, rt60);
        // the damping filter shortens the high-frequency decay: cutoff 1.8 kHz .. 14 kHz
        const float cutoff = 1800.0f * std::pow (14000.0f / 1800.0f, std::clamp (tone, 0.0f, 1.0f));
        lpA = std::exp (-6.28318531f * std::min (cutoff, 0.45f * fs) / fs);
        for (int i = 0; i < N; ++i)
            g[(size_t) i] = std::pow (10.0f, -3.0f * (float) len[(size_t) i] / (fs * rt60));
    }

    inline void process (float inL, float inR, float& outL, float& outR)
    {
        float l = inL, r = inR;
        for (auto& a : diff[0]) l = a.process (l);
        for (auto& a : diff[1]) r = a.process (r);

        std::array<float, N> v;
        for (int i = 0; i < N; ++i)
        {
            const float y = lines[(size_t) i].read (len[(size_t) i]);
            // damping: one-pole low-pass inside the loop
            lp[(size_t) i] = y + (lp[(size_t) i] - y) * lpA;
            v[(size_t) i] = lp[(size_t) i] * g[(size_t) i];
        }

        outL = 0.5f * (v[0] - v[2] + v[4] - v[6]);
        outR = 0.5f * (v[1] - v[3] + v[5] - v[7]);

        hadamard (v);
        for (int i = 0; i < N; ++i)
            lines[(size_t) i].write (v[(size_t) i] + (i < N / 2 ? l : r) * 0.5f);
    }

private:
    static inline void hadamard (std::array<float, N>& v)
    {
        for (int h = 1; h < N; h <<= 1)
            for (int i = 0; i < N; i += h * 2)
                for (int j = i; j < i + h; ++j)
                {
                    const float a = v[(size_t) j], b = v[(size_t) (j + h)];
                    v[(size_t) j] = a + b;
                    v[(size_t) (j + h)] = a - b;
                }
        const float s = 0.35355339f;   // 1 / sqrt (8)
        for (auto& x : v) x *= s;
    }

    float fs = 48000.0f, lpA = 0.5f;
    std::array<SpaceDelay, N> lines;
    std::array<int, N> len {};
    std::array<float, N> g {}, lp {};
    std::array<std::array<SpaceAllpass, 4>, 2> diff;
};

//==============================================================================
// Spring tank: per side a loop  x -> [+ fb * dispersion(lowpass(highpass(y)))] -> delay -> y
class SpaceSpring
{
public:
    static constexpr int kStages = 24;

    void prepare (float sampleRate)
    {
        fs = sampleRate;
        const float lenMs[2] = { 37.0f, 43.5f };
        for (int s = 0; s < 2; ++s)
        {
            len[(size_t) s] = (int) std::round (lenMs[s] * 0.001f * fs);
            loop[(size_t) s].prepare (len[(size_t) s] + 4);
        }
        // dispersion all-pass coefficient from a corner frequency, so the chirp is the same at every rate
        const float t = std::tan (3.14159265f * std::min (2600.0f, 0.4f * fs) / fs);
        apA = (1.0f - t) / (1.0f + t);
        hpA = std::exp (-6.28318531f * 90.0f / fs);
        clear();
        setDecay (1.0f, 0.5f);
    }

    void clear()
    {
        for (auto& l : loop) l.clear();
        for (auto& s : ap) s.fill (0.0f);
        lpz.fill (0.0f); lpz2.fill (0.0f); hpx.fill (0.0f); hpy.fill (0.0f);
    }

    void setDecay (float rt60, float tone)
    {
        rt60 = std::max (0.05f, rt60);
        const float cutoff = 2400.0f * std::pow (7500.0f / 2400.0f, std::clamp (tone, 0.0f, 1.0f));
        lpA = std::exp (-6.28318531f * std::min (cutoff, 0.45f * fs) / fs);
        // the band-limit inside the loop costs about 0.022 (log10) per round trip: give it back
        for (int s = 0; s < 2; ++s)
            fb[(size_t) s] = std::min (0.995f, std::pow (10.0f, -3.0f * (float) len[(size_t) s] / (fs * rt60) + 0.022f));
    }

    inline void process (float inL, float inR, float& outL, float& outR)
    {
        const float in[2] = { inL * 0.8f + inR * 0.2f, inR * 0.8f + inL * 0.2f };
        float out[2];
        for (int s = 0; s < 2; ++s)
        {
            const size_t si = (size_t) s;
            const float y = loop[si].read (len[si]);

            // transducer band-limit (high-pass 90 Hz, two one-pole low-passes)
            const float h = hpA * (hpy[si] + y - hpx[si]);
            hpx[si] = y; hpy[si] = h;
            lpz[si]  = h + (lpz[si] - h) * lpA;
            lpz2[si] = lpz[si] + (lpz2[si] - lpz[si]) * lpA;

            // dispersion: the highs arrive later than the lows on every round trip
            float d = lpz2[si];
            for (int k = 0; k < kStages; ++k)
            {
                const float z = ap[si][(size_t) k];
                const float o = z - apA * d;
                ap[si][(size_t) k] = d + apA * o;
                d = o;
            }

            loop[si].write (in[s] + fb[si] * d);
            out[s] = d;
        }
        outL = out[0];
        outR = out[1];
    }

private:
    float fs = 48000.0f, apA = 0.5f, lpA = 0.5f, hpA = 0.99f;
    std::array<SpaceDelay, 2> loop;
    std::array<int, 2> len {};
    std::array<float, 2> fb {}, lpz {}, lpz2 {}, hpx {}, hpy {};
    std::array<std::array<float, kStages>, 2> ap {};
};

//==============================================================================
// The SPACE module: Room, Spring, Chamber; type changes crossfade, inactive types are cleared.
class SpaceModule
{
public:
    static constexpr int kTypes = 3;

    void prepare (float sampleRate)
    {
        fs = sampleRate;
        room.prepare (fs, { 7.3f, 9.1f, 11.7f, 13.9f, 16.1f, 19.3f, 22.7f, 25.9f }, 6.0f);
        chamber.prepare (fs, { 19.7f, 23.1f, 27.3f, 31.9f, 36.7f, 41.3f, 46.1f, 52.3f }, 11.0f);
        spring.prepare (fs);
        weights.fill (0.0f);
        active.fill (false);
        fadeStep = 1.0f / (0.03f * fs);
    }

    void clear()
    {
        room.clear(); chamber.clear(); spring.clear();
        active.fill (false);
    }

    void setType (int t) { type = std::clamp (t, 0, kTypes - 1); }

    // rt60: the decay time the user sets. The damping in the loops shortens the broadband decay, so
    // the rooms run a little longer internally (measured: the result is then close to the knob).
    // A longer decay builds up more energy: the output is normalised so the level stays similar.
    void setDecay (float rt60, float tone)
    {
        room.setDecay (rt60 * 1.2f, tone);
        chamber.setDecay (rt60 * 1.18f, tone);
        spring.setDecay (rt60, tone);
        normRoom = 1.15f * std::pow (std::max (0.1f, rt60), -0.22f);
        normChamber = 1.3f * std::pow (std::max (0.1f, rt60), -0.22f);
        normSpring = 1.3f * std::pow (std::max (0.1f, rt60), -0.1f);
    }

    // returns the wet signal only (gain-normalised so a steady signal has about the input level)
    inline void process (float inL, float inR, float& outL, float& outR)
    {
        outL = outR = 0.0f;
        for (int t = 0; t < kTypes; ++t)
        {
            const size_t ti = (size_t) t;
            const float target = t == type ? 1.0f : 0.0f;
            float& w = weights[ti];
            if (w < target) w = std::min (target, w + fadeStep);
            else if (w > target) w = std::max (target, w - fadeStep);

            if (w <= 0.0f)
            {
                if (active[ti]) { clearType (t); active[ti] = false; }
                continue;
            }
            active[ti] = true;
            float l = 0.0f, r = 0.0f;
            if (t == 0)      { room.process (inL, inR, l, r);    l *= 0.95f * normRoom;    r *= 0.95f * normRoom; }
            else if (t == 1) { spring.process (inL, inR, l, r);  l *= 0.55f * normSpring;  r *= 0.55f * normSpring; }
            else             { chamber.process (inL, inR, l, r); l *= 0.8f * normChamber;  r *= 0.8f * normChamber; }
            outL += w * l;
            outR += w * r;
        }
    }

private:
    void clearType (int t)
    {
        if (t == 0) room.clear();
        else if (t == 1) spring.clear();
        else chamber.clear();
    }

    float fs = 48000.0f, fadeStep = 0.001f, normRoom = 1.0f, normChamber = 1.0f, normSpring = 1.0f;
    int type = 0;
    SpaceFdn room, chamber;
    SpaceSpring spring;
    std::array<float, kTypes> weights {};
    std::array<bool, kTypes> active {};
};

} // namespace vlofi
