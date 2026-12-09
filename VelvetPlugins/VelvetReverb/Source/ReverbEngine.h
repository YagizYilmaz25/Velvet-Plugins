#pragma once

// Velvet Reverb v3 DSP engine (plain C++17, no JUCE dependency).
//
//   input -> bandwidth LP -> pre-delay -> early reflections (20 taps/ch + diffusion)
//                                     \-> 4 input diffusers -> late network
//   late network (all modes): 16-line FDN, Hadamard mixing, every line has an
//       in-loop modulated allpass (density), smooth random delay modulation
//       (no periodic chorus), two-band decay + in-loop high damping.
//       Plate = short, very diffuse network with no early reflections
//       (measured: noise-like tail, dense within ~40 ms).
//   wet -> colour (lo-fi hold) -> ducking -> low/high cut -> width

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace velvet
{

constexpr float kPi    = 3.14159265358979f;
constexpr float kTwoPi = 6.28318530717959f;

inline float fastTanh (float x)
{
    x = std::clamp (x, -3.0f, 3.0f);
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

inline float onePoleCoef (float freq, float sampleRate)
{
    freq = std::clamp (freq, 1.0f, 0.49f * sampleRate);
    return 1.0f - std::exp (-kTwoPi * freq / sampleRate);
}

//==============================================================================
class DelayLine
{
public:
    void setMaxSamples (int maxDelay)
    {
        int size = 1;
        while (size < maxDelay + 8) size <<= 1;
        buffer.assign ((size_t) size, 0.0f);
        mask = size - 1;
        writePos = 0;
    }
    void clear() { std::fill (buffer.begin(), buffer.end(), 0.0f); }
    void push (float x) { buffer[(size_t) writePos] = x; writePos = (writePos + 1) & mask; }
    float readInt (int d) const { return buffer[(size_t) ((writePos - d) & mask)]; }
    float readFrac (float d) const
    {
        d = std::clamp (d, 2.0f, (float) (mask - 4));
        const int i = (int) d;
        const float f = d - (float) i;
        const float y0 = readInt (i - 1), y1 = readInt (i), y2 = readInt (i + 1), y3 = readInt (i + 2);
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }
private:
    std::vector<float> buffer;
    int mask = 0, writePos = 0;
};

struct Allpass
{
    DelayLine line;
    float process (float x, float delay, float g)
    {
        const float delayed = line.readFrac (delay);
        const float w = x - g * delayed;
        line.push (w);
        return delayed + g * w;
    }
};

struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void design (float sampleRate, float freq, bool lowPass)
    {
        freq = std::clamp (freq, 10.0f, 0.45f * sampleRate);
        const float w = kTwoPi * freq / sampleRate, cs = std::cos (w), sn = std::sin (w);
        const float alpha = sn / (2.0f * 0.70710678f), a0 = 1.0f + alpha;
        if (lowPass) { b0 = (1.0f - cs) * 0.5f; b1 = 1.0f - cs;    b2 = b0; }
        else         { b0 = (1.0f + cs) * 0.5f; b1 = -(1.0f + cs); b2 = b0; }
        a1 = -2.0f * cs; a2 = 1.0f - alpha;
        b0 /= a0; b1 /= a0; b2 /= a0; a1 /= a0; a2 /= a0;
    }
    float process (float x)
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void clear() { z1 = z2 = 0.0f; }
};

// Smoothly interpolated random walk in -1..1 (cosine-interpolated targets)
struct SmoothRandom
{
    uint32_t seed = 1;
    float from = 0, to = 0, phase = 1.0f;
    float rnd() { seed = seed * 1664525u + 1013904223u; return (float) (seed >> 8) * (2.0f / 16777216.0f) - 1.0f; }
    float next (float inc)
    {
        phase += inc;
        if (phase >= 1.0f) { phase -= 1.0f; from = to; to = rnd(); }
        return from + (to - from) * (0.5f - 0.5f * std::cos (kPi * phase));
    }
};

//==============================================================================
struct Params
{
    int   mode       = 2;        // 0 Room, 1 Chamber, 2 Hall, 3 Plate
    int   color      = 0;        // 0 Modern, 1 1970s, 2 1980s, 3 Lo-Fi
    float decaySec   = 2.5f;
    float size       = 0.6f;     // 0..1
    float predelayMs = 15.0f;
    float diffusion  = 0.75f;    // 0..1
    float earlyLate  = 0.7f;     // 0 = only early, 1 = only late
    float modDepth   = 0.4f;     // 0..1
    float modRate    = 0.6f;     // Hz
    float bassMult   = 1.2f;     // low-frequency decay multiplier
    float bassXHz    = 250.0f;   // crossover for Bass Mult
    float hiDampHz   = 7000.0f;  // in-loop high damping
    float lowCutHz   = 120.0f;
    float highCutHz  = 12000.0f;
    float width      = 1.0f;
    float duck       = 0.0f;     // 0..1 ducking amount
    float duckRelMs  = 300.0f;
    bool  freeze     = false;
};

//==============================================================================
class ReverbEngine
{
public:
    enum Mode  { Room = 0, Chamber, Hall, Plate };
    enum Color { Modern = 0, Seventies, Eighties, LoFi };
    static constexpr int NL = 16;

    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        auto ms = [this] (float m) { return (int) std::ceil (m * 0.001f * sr); };

        for (auto& l : inputLine) l.setMaxSamples (ms (260.0f + 200.0f));
        for (auto& ch : diffusers) for (auto& ap : ch) ap.line.setMaxSamples (ms (20.0f));
        for (auto& ch : erDiff) for (auto& ap : ch) ap.line.setMaxSamples (ms (8.0f));
        for (auto& l : lines) l.setMaxSamples (ms (170.0f));
        for (auto& a : loopAp) a.line.setMaxSamples (ms (16.0f));


        sizeSmooth = 1.0f - std::exp (-1.0f / (0.12f * sr));

        // Early-reflection pattern: 20 taps per channel, denser towards the end
        for (int ch = 0; ch < 2; ++ch)
        {
            SmoothRandom r; r.seed = ch == 0 ? 1234u : 98765u;
            float energy = 0.0f;
            for (int k = 0; k < kErTaps; ++k)
            {
                const float u = ((float) k + 0.5f + 0.4f * r.rnd()) / (float) kErTaps;
                erTime[ch][(size_t) k] = 2.0f + 78.0f * std::pow (u, 1.5f);
                const float g = (1.0f - 0.75f * u) * (0.6f + 0.4f * std::abs (r.rnd())) * (r.rnd() < 0.0f ? -1.0f : 1.0f);
                erGain[ch][(size_t) k] = g;
                energy += g * g;
            }
            for (auto& g : erGain[ch]) g /= std::sqrt (energy);
        }

        for (int i = 0; i < NL; ++i)
        {
            mods[(size_t) i].seed = 777u + (uint32_t) i * 7919u;
            mods[(size_t) i].phase = (float) i / NL;
            modRateMul[(size_t) i] = 0.75f + 0.5f * (float) i / (NL - 1);
        }

        duckAtt = 1.0f - std::exp (-1.0f / (0.004f * sr));
        firstParams = true;
        reset();
    }

    void reset()
    {
        for (auto& l : inputLine) l.clear();
        for (auto& ch : diffusers) for (auto& ap : ch) ap.line.clear();
        for (auto& ch : erDiff) for (auto& ap : ch) ap.line.clear();
        clearLate();
        bwL = bwR = erLpL = erLpR = 0.0f;
        for (auto& f : wetLowCut)  f.clear();
        for (auto& f : wetHighCut) f.clear();
        holdCount = 0; heldL = heldR = 0.0f;
        duckEnv = 0.0f; duckGain = 1.0f;
    }

    void setParams (const Params& np)
    {
        if (! firstParams && np.mode != p.mode)
            needsClear = true;

        p = np;
        p.mode  = std::clamp (p.mode, 0, 3);
        p.color = std::clamp (p.color, 0, 3);
        const auto& c = colors[(size_t) p.color];

        targetSize = 0.5f + std::clamp (p.size, 0.0f, 1.0f);
        if (firstParams) curSize = targetSize;

        const float T60  = std::max (0.05f, p.decaySec) * kDecayFix;
        const float T60L = std::max (0.05f, p.decaySec * p.bassMult) * kDecayFix;

        // FDN loop gains (loop = delay line + in-loop allpass)
        const float ms  = fdnModeScale[(size_t) p.mode];
        const float aps = apScale (ms);
        for (size_t i = 0; i < NL; ++i)
        {
            const float sec = (fdnBaseMs[i] * ms * targetSize + apBaseMs[i] * aps) * 0.001f;
            gHigh[i] = p.freeze ? 1.0f : std::pow (10.0f, -3.0f * sec / T60);
            gLow[i]  = p.freeze ? 1.0f : std::pow (10.0f, -3.0f * sec / T60L);
        }


        xoverCoef = onePoleCoef (std::clamp (p.bassXHz, 50.0f, 2000.0f), sr);
        dampCoef  = onePoleCoef (std::min (p.hiDampHz * c.dampMult, c.highCap * 1.5f), sr);
        inCoef    = onePoleCoef (c.highCap, sr);
        erCoef    = onePoleCoef (std::min (p.hiDampHz * 1.5f, c.highCap), sr);
        drive     = c.drive;

        const float depth = std::clamp (p.modDepth, 0.0f, 1.0f) * c.modMult;
        // Small depth, fast smooth-random motion: smears modes (low coloration) with ~8 cents of
        // pitch movement at the default setting (measured in tests)
        fdnModSamples   = depth * 0.00125f * sr * (p.mode == Plate ? 1.5f : 1.0f);
        modInc = 4.0f * std::max (0.02f, p.modRate) / sr;

        targetPredelay = std::clamp (p.predelayMs, 0.0f, 250.0f) * 0.001f * sr;
        if (firstParams) curPredelay = targetPredelay;

        const float diff = std::clamp (p.diffusion, 0.0f, 1.0f);
        diffG1 = 0.75f * diff;
        diffG2 = 0.625f * diff;
        loopApG = p.mode == Plate ? 0.55f + 0.15f * diff : 0.25f + 0.4f * diff;

        const float el = std::clamp (p.earlyLate, 0.0f, 1.0f);
        earlyGain = std::sqrt (1.0f - el) * erModeGain[(size_t) p.mode] * 0.9f;
        lateGain  = std::sqrt (el);

        const float lc = std::max (p.lowCutHz, c.lowMin);
        const float hc = std::min (p.highCutHz, c.highCap);
        if (firstParams || lc != lastLowCut || hc != lastHighCut)
        {
            for (auto& f : wetLowCut)  f.design (sr, lc, false);
            for (auto& f : wetHighCut) f.design (sr, hc, true);
            lastLowCut = lc; lastHighCut = hc;
        }

        holdLength = c.lofiRate > 0.0f ? std::max (1, (int) std::lround (sr / c.lofiRate)) : 1;
        duckRel = std::exp (-1.0f / (std::max (20.0f, p.duckRelMs) * 0.001f * sr));
        outputGain = modeLevel[(size_t) p.mode] * c.level;

        firstParams = false;
    }

    void process (const float* inL, const float* inR, float* outL, float* outR, int numSamples)
    {
        if (needsClear) { clearLate(); needsClear = false; }

        const float msToSamples = 0.001f * sr;
        const float erMode = erModeScale[(size_t) p.mode];
        const float inputMute = p.freeze ? 0.0f : 1.0f;
        const float width = std::clamp (p.width, 0.0f, 1.0f);
        const float duckAmt = std::clamp (p.duck, 0.0f, 1.0f);

        for (int s = 0; s < numSamples; ++s)
        {
            curSize     += sizeSmooth * (targetSize - curSize);
            curPredelay += sizeSmooth * (targetPredelay - curPredelay);

            bwL += inCoef * (inL[s] - bwL);
            bwR += inCoef * (inR[s] - bwR);

            // Pre-delay + early reflections
            const float pre = curPredelay + 2.0f;
            float xL = inputLine[0].readFrac (pre);
            float xR = inputLine[1].readFrac (pre);

            float eL = 0.0f, eR = 0.0f;
            const float erScale = curSize * erMode * msToSamples;
            for (size_t k = 0; k < (size_t) kErTaps; ++k)
            {
                eL += erGain[0][k] * inputLine[0].readFrac (pre + erTime[0][k] * erScale);
                eR += erGain[1][k] * inputLine[1].readFrac (pre + erTime[1][k] * erScale);
            }
            eL = erDiff[0][0].process (erDiff[0][1].process (eL, 1.9f * msToSamples, 0.55f), 3.1f * msToSamples, 0.5f);
            eR = erDiff[1][0].process (erDiff[1][1].process (eR, 2.3f * msToSamples, 0.55f), 2.7f * msToSamples, 0.5f);
            erLpL += erCoef * (eL - erLpL);
            erLpR += erCoef * (eR - erLpR);

            inputLine[0].push (bwL);
            inputLine[1].push (bwR);

            // Ducking envelope follows the dry input
            const float a = std::max (std::abs (inL[s]), std::abs (inR[s]));
            duckEnv = a > duckEnv ? duckEnv + duckAtt * (a - duckEnv) : duckEnv * duckRel;

            // Input diffusion
            xL *= inputMute; xR *= inputMute;
            for (size_t k = 0; k < 4; ++k)
            {
                const float g = k < 2 ? diffG1 : diffG2;
                xL = diffusers[0][k].process (xL, diffMs[k] * msToSamples, g);
                xR = diffusers[1][k].process (xR, diffMs[k] * 1.087f * msToSamples, g);
            }

            float lateL, lateR;
            processFdn (xL, xR, lateL, lateR);

            float wL = erLpL * earlyGain * inputMute + lateL * lateGain;
            float wR = erLpR * earlyGain * inputMute + lateR * lateGain;

            if (holdLength > 1)
            {
                if (holdCount == 0) { heldL = wL; heldR = wR; }
                holdCount = (holdCount + 1) % holdLength;
                wL = heldL; wR = heldR;
            }

            // Ducking: up to -18 dB while the dry signal is loud
            if (duckAmt > 0.001f)
            {
                const float envDb = 20.0f * std::log10 (duckEnv + 1e-9f);
                const float red = duckAmt * 18.0f * std::clamp ((envDb + 36.0f) / 24.0f, 0.0f, 1.0f);
                const float target = std::pow (10.0f, -red / 20.0f);
                duckGain += (target < duckGain ? 0.02f : 0.002f) * (target - duckGain);
                wL *= duckGain; wR *= duckGain;
            }

            wL = wetHighCut[0].process (wetLowCut[0].process (wL));
            wR = wetHighCut[1].process (wetLowCut[1].process (wR));

            const float mid  = 0.5f * (wL + wR) * outputGain;
            const float side = 0.5f * (wL - wR) * width * outputGain;
            outL[s] = mid + side;
            outR[s] = mid - side;
        }
    }

private:
    //==========================================================================
    struct ColorSettings { float highCap, lowMin, modMult, drive, dampMult, lofiRate, level; };
    static constexpr std::array<ColorSettings, 4> colors {{
        { 20000.0f,  20.0f, 1.0f, 0.0f, 1.00f,     0.0f, 1.00f },  // Modern
        {  7500.0f,  60.0f, 0.6f, 1.2f, 0.60f,     0.0f, 1.35f },  // 1970s
        { 13000.0f,  40.0f, 1.7f, 0.0f, 1.25f,     0.0f, 1.08f },  // 1980s
        {  4200.0f, 180.0f, 1.3f, 2.0f, 0.45f, 14000.0f, 1.70f },  // Lo-Fi
    }};

    static constexpr float kDecayFix = 1.1f;   // calibrated in tests (T30 matched to the Decay knob)
    static constexpr int kErTaps = 20;

    // 16 mutually-prime-ish delay lengths (ms, Hall scale) and in-loop allpass lengths
    static constexpr std::array<float, NL> fdnBaseMs { 31.7f, 37.1f, 41.3f, 43.9f, 47.3f, 53.1f, 56.9f, 61.3f,
                                                       64.7f, 69.1f, 73.3f, 79.9f, 83.1f, 89.3f, 94.7f, 101.3f };
    static constexpr std::array<float, NL> apBaseMs  { 5.3f, 6.1f, 7.3f, 4.7f, 8.9f, 3.9f, 6.7f, 5.9f,
                                                       4.3f, 7.9f, 3.7f, 8.3f, 5.1f, 6.9f, 4.9f, 7.1f };
    static constexpr std::array<float, 4> fdnModeScale { 0.45f, 0.65f, 1.0f, 0.5f };
    static constexpr std::array<float, 4> erModeScale  { 0.45f, 0.7f, 1.15f, 0.35f };
    static constexpr std::array<float, 4> erModeGain   { 1.2f, 1.0f, 0.75f, 0.3f };
    static constexpr std::array<float, 4> diffMs       { 4.771f, 3.595f, 12.73f, 9.307f };
    static constexpr std::array<float, 4> modeLevel    { 0.944f, 1.122f, 1.445f, 1.585f };   // level-matched with noise, decay 2.5 s

    static constexpr float fdnInject = 0.35f;
    static constexpr float fdnOut    = 0.22f;

    static float apScale (float modeScale) { return std::sqrt (modeScale); }

    float loopFilter (float v, float& xover, float& damp, float gL, float gH) const
    {
        xover += xoverCoef * (v - xover);
        v = xover * gL + (v - xover) * gH;
        if (! p.freeze)
        {
            damp += dampCoef * (v - damp);
            v = damp;
            if (drive > 0.0f) v = fastTanh (v * drive) / drive;
        }
        return v;
    }

    void processFdn (float inL, float inR, float& outL, float& outR)
    {
        const float ms = fdnModeScale[(size_t) p.mode];
        const float lenScale = ms * curSize * 0.001f * sr;
        const float apLen = apScale (ms) * 0.001f * sr;
        std::array<float, NL> y {};

        for (size_t i = 0; i < NL; ++i)
        {
            const float m = mods[i].next (modInc * modRateMul[i]) * fdnModSamples;
            float v = lines[i].readFrac (fdnBaseMs[i] * lenScale + m);
            v = loopFilter (v, fdnXover[i], fdnDamp[i], gLow[i], gHigh[i]);
            y[i] = loopAp[i].process (v, apBaseMs[i] * apLen + 0.35f * m, loopApG);
        }

        float l = 0.0f, r = 0.0f;
        for (size_t i = 0; i < NL; ++i)
        {
            l += y[i] * ((i & 1) ? -1.0f : 1.0f);   // Hadamard row 1
            r += y[i] * ((i & 2) ? -1.0f : 1.0f);   // Hadamard row 2
        }
        outL = l * fdnOut;
        outR = r * fdnOut;

        // Fast Walsh-Hadamard transform, 16 points
        for (size_t len = 1; len < NL; len <<= 1)
            for (size_t i = 0; i < NL; i += 2 * len)
                for (size_t j = i; j < i + len; ++j)
                {
                    const float a = y[j], b = y[j + len];
                    y[j] = a + b; y[j + len] = a - b;
                }

        for (size_t i = 0; i < NL; ++i)
        {
            const float sgn = ((i ^ (i >> 2)) & 1) ? -1.0f : 1.0f;   // Hadamard row 5
            const float in = (i % 2 == 0 ? inL : inR) * sgn * fdnInject;
            lines[i].push (y[i] * 0.25f + in);
        }
    }

    void clearLate()
    {
        for (auto& l : lines) l.clear();
        for (auto& a : loopAp) a.line.clear();
        fdnXover.fill (0.0f);
        fdnDamp.fill (0.0f);
    }

    //==========================================================================
    Params p;
    float sr = 44100.0f;
    bool firstParams = true, needsClear = false;

    std::array<DelayLine, 2> inputLine;
    std::array<std::array<Allpass, 4>, 2> diffusers;
    std::array<std::array<Allpass, 2>, 2> erDiff;
    std::array<std::array<float, kErTaps>, 2> erTime {}, erGain {};

    std::array<DelayLine, NL> lines;
    std::array<Allpass, NL> loopAp;
    std::array<SmoothRandom, NL> mods;
    std::array<float, NL> fdnXover {}, fdnDamp {}, gLow {}, gHigh {}, modRateMul {};


    float targetSize = 1.1f, curSize = 1.1f, sizeSmooth = 0.001f;
    float targetPredelay = 0.0f, curPredelay = 0.0f;
    float xoverCoef = 0.0f, dampCoef = 0.0f, inCoef = 1.0f, erCoef = 1.0f, drive = 0.0f;
    float fdnModSamples = 0.0f, modInc = 0.0f;
    float diffG1 = 0.5f, diffG2 = 0.5f, loopApG = 0.5f;
    float earlyGain = 0.0f, lateGain = 1.0f, outputGain = 1.0f;

    float bwL = 0, bwR = 0, erLpL = 0, erLpR = 0;
    std::array<Biquad, 2> wetLowCut, wetHighCut;
    float lastLowCut = -1.0f, lastHighCut = -1.0f;

    int holdLength = 1, holdCount = 0;
    float heldL = 0.0f, heldR = 0.0f;

    float duckEnv = 0.0f, duckGain = 1.0f, duckAtt = 0.01f, duckRel = 0.999f;
};

} // namespace velvet
