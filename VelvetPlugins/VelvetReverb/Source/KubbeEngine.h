#pragma once

// Velvet Kubbe 2.0 reverb engine (plain C++17, no JUCE dependency).
//
// Grew out of ReverbEngine.h (Velvet Reverb 1.x), which stays untouched because Velvet Yakamoz and
// Velvet Rewind include it. Everything here lives in namespace kubbe.
//
//   dry -> stereo cross -> bandwidth LP -> pre-delay line -+-> early reflections (per-mode tap pattern)
//                                                           +-> bloom taps (Attack) -> input diffusers -> late
//   late, modes 0-3 and 5-8: 16-line FDN, Hadamard mixing, modulated in-loop allpass per line,
//        per-line 3-band decay (low / mid / high gains from each line's real loop time, Jot-style),
//        smooth-random or chorus delay modulation (computed every 16 samples, ramped per sample),
//        Shimmer: delay-line pitch shifters inside 4 of the loops, Gated: input-keyed gate on the output
//   late, mode 4 (Vintage Plate): Dattorro / Griesinger figure-eight allpass tank, stereo input,
//        modulated decay diffusers, 3-band decay, 7 output taps per side
//   core out -> lo-fi sample & hold (Color) ->  [two cores crossfaded on mode / colour / style changes]
//   -> ducking -> low cut -> low shelf -> mid bell -> high shelf -> high cut -> width -> output
//
// Control-rate work (gains, coefficients, modulation targets) happens every 16 samples on a counter
// that runs continuously across blocks, so the output does not depend on the host block size.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace kubbe
{

constexpr float kPi    = 3.14159265358979f;
constexpr float kTwoPi = 6.28318530717959f;
constexpr int   kCtl   = 16;          // control-rate interval in samples
constexpr int   kNumModes = 9;
constexpr float kAntiDenormal = 1.0e-20f;

inline float fastTanh (float x)
{
    x = std::clamp (x, -3.0f, 3.0f);
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

// cos (2 pi p) for any p, max error ~0.001 (parabolic sine approximation with one refinement)
inline float fastCos2Pi (float p)
{
    float q = p + 0.25f;                          // cos (2 pi p) = sin (2 pi q)
    q -= std::floor (q);
    const float z = q * kTwoPi - kPi;             // sin (2 pi q) = -sin (z), z in -pi..pi
    float s = 1.2732395f * z - 0.4052847f * z * std::abs (z);
    s = 0.225f * (s * std::abs (s) - s) + s;
    return -s;
}

inline float onePoleCoef (float freq, float sampleRate)
{
    freq = std::clamp (freq, 1.0f, 0.49f * sampleRate);
    return 1.0f - std::exp (-kTwoPi * freq / sampleRate);
}

inline float timeCoef (float seconds, float sampleRate, float stepSamples = 1.0f)
{
    return 1.0f - std::exp (-stepSamples / (std::max (1.0e-4f, seconds) * sampleRate));
}

inline bool same (float a, float b) { return ! (a < b) && ! (b < a); }   // exact compare without -Wfloat-equal

inline float dbToGain (float db) { return std::pow (10.0f, db * 0.05f); }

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
    float readLinear (float d) const
    {
        d = std::clamp (d, 1.0f, (float) (mask - 4));
        const int i = (int) d;
        const float f = d - (float) i;
        const float a = readInt (i), b = readInt (i + 1);
        return a + f * (b - a);
    }
    float readFrac (float d) const      // cubic (Catmull-Rom) interpolation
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
    int capacity() const { return mask - 4; }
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

    void set (float nb0, float nb1, float nb2, float a0, float na1, float na2)
    {
        b0 = nb0 / a0; b1 = nb1 / a0; b2 = nb2 / a0; a1 = na1 / a0; a2 = na2 / a0;
    }
    void lowPass (float sr, float f)  { pass (sr, f, true); }
    void highPass (float sr, float f) { pass (sr, f, false); }
    void pass (float sr, float freq, bool lp)
    {
        freq = std::clamp (freq, 10.0f, 0.45f * sr);
        const float w = kTwoPi * freq / sr, cs = std::cos (w), sn = std::sin (w);
        const float alpha = sn / (2.0f * 0.70710678f);
        if (lp) set ((1.0f - cs) * 0.5f, 1.0f - cs, (1.0f - cs) * 0.5f, 1.0f + alpha, -2.0f * cs, 1.0f - alpha);
        else    set ((1.0f + cs) * 0.5f, -(1.0f + cs), (1.0f + cs) * 0.5f, 1.0f + alpha, -2.0f * cs, 1.0f - alpha);
    }
    void shelf (float sr, float freq, float gainDb, bool low)
    {
        freq = std::clamp (freq, 10.0f, 0.45f * sr);
        const float A = std::pow (10.0f, gainDb / 40.0f);
        const float w = kTwoPi * freq / sr, cs = std::cos (w), sn = std::sin (w);
        const float alpha = sn * 0.5f * std::sqrt (2.0f);      // shelf slope S = 1
        const float sq = 2.0f * std::sqrt (A) * alpha;
        if (low)
            set (A * ((A + 1) - (A - 1) * cs + sq), 2 * A * ((A - 1) - (A + 1) * cs), A * ((A + 1) - (A - 1) * cs - sq),
                 (A + 1) + (A - 1) * cs + sq, -2 * ((A - 1) + (A + 1) * cs), (A + 1) + (A - 1) * cs - sq);
        else
            set (A * ((A + 1) + (A - 1) * cs + sq), -2 * A * ((A - 1) + (A + 1) * cs), A * ((A + 1) + (A - 1) * cs - sq),
                 (A + 1) - (A - 1) * cs + sq, 2 * ((A - 1) - (A + 1) * cs), (A + 1) - (A - 1) * cs - sq);
    }
    void peak (float sr, float freq, float gainDb, float q)
    {
        freq = std::clamp (freq, 10.0f, 0.45f * sr);
        const float A = std::pow (10.0f, gainDb / 40.0f);
        const float w = kTwoPi * freq / sr, cs = std::cos (w), sn = std::sin (w);
        const float alpha = sn / (2.0f * q);
        set (1 + alpha * A, -2 * cs, 1 - alpha * A, 1 + alpha / A, -2 * cs, 1 - alpha / A);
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
        if (phase >= 1.0f) { phase -= std::floor (phase); from = to; to = rnd(); }
        return from + (to - from) * (0.5f - 0.5f * std::cos (kPi * phase));
    }
};

// Two-window delay-line pitch shifter (Hann crossfade), used inside the shimmer loops
struct PitchShifter
{
    DelayLine buf;
    float phase = 0.0f, window = 3000.0f, ratio = 2.0f;

    void prepare (float sr, float windowMs, float startPhase)
    {
        window = windowMs * 0.001f * sr;
        buf.setMaxSamples ((int) (window + 24.0f));
        phase = startPhase;
    }
    void clear() { buf.clear(); }
    float process (float x)
    {
        buf.push (x);
        phase += (1.0f - ratio) / window;
        phase -= std::floor (phase);
        float p2 = phase + 0.5f; p2 -= std::floor (p2);
        const float w1 = 0.5f - 0.5f * fastCos2Pi (phase);     // Hann, w1 + w2 = 1
        const float w2 = 1.0f - w1;
        return w1 * buf.readFrac (3.0f + phase * window) + w2 * buf.readFrac (3.0f + p2 * window);
    }
};

//==============================================================================
struct Params
{
    // 1.x parameters
    int   mode       = 2;        // 0 Room, 1 Chamber, 2 Hall, 3 Plate, 4 Vintage Plate, 5 Cathedral, 6 Shimmer, 7 Ambience, 8 Gated
    int   color      = 0;        // 0 Modern, 1 1970s, 2 1980s, 3 Lo-Fi
    float decaySec   = 2.5f;
    float size       = 0.6f;     // 0..1
    float predelayMs = 15.0f;
    float diffusion  = 0.75f;    // 0..1
    float earlyLate  = 0.7f;     // 0 = only early, 1 = only late
    float modDepth   = 0.4f;     // 0..1
    float modRate    = 0.6f;     // Hz
    float bassMult   = 1.2f;     // low-band decay multiplier
    float bassXHz    = 250.0f;   // low crossover
    float hiDampHz   = 7000.0f;  // high crossover
    float lowCutHz   = 100.0f;
    float highCutHz  = 12000.0f;
    float width      = 1.0f;
    float duck       = 0.0f;     // 0..1
    float duckRelMs  = 300.0f;
    bool  freeze     = false;
    // 2.0 parameters (defaults keep the 1.x sound)
    float highMult   = 0.25f;    // high-band decay multiplier
    float attack     = 0.0f;     // 0..1 bloom
    int   modStyle   = 0;        // 0 Random, 1 Chorus
    float shimmer    = 0.5f;     // 0..1 (Shimmer mode)
    int   shimPitch  = 0;        // 0 +12, 1 +7, 2 +19, 3 -12
    float eqLowDb    = 0.0f;
    float eqMidDb    = 0.0f;
    float eqMidHz    = 1500.0f;
    float eqHighDb   = 0.0f;
    float cross      = 0.0f;     // 0 true stereo .. 1 mono sum
    float outputDb   = 0.0f;
};

//==============================================================================
struct Structure
{
    int mode = 2, color = 0, modStyle = 0, shimPitch = 0;
    bool operator== (const Structure& o) const { return mode == o.mode && color == o.color && modStyle == o.modStyle && shimPitch == o.shimPitch; }
    bool operator!= (const Structure& o) const { return ! (*this == o); }
};

struct ModeDef
{
    int   engine;          // 0 FDN, 1 Dattorro plate
    float fdnScale;        // FDN line length scale (Hall = 1)
    float inDiffScale;     // input diffuser length scale
    float loopApBase, loopApDiff;
    float modMult;
    float bloom;           // intrinsic attack amount
    float hiMultScale;     // High Mult scale (small spaces keep their darker 1.x high-frequency decay)
    bool  gated, shimmer;
    // early reflections: 0 = 1.x generator (scale, gain), otherwise own pattern
    int   erKind; float erScale, erGain;
    int   erTaps; float erStartMs, erSpanMs, erExp, erSlope; uint32_t erSeed;
};

// Index = mode parameter value. Modes 0-3 keep their 1.x geometry.
inline const std::array<ModeDef, kNumModes>& modeDefs()
{
    static const std::array<ModeDef, kNumModes> d {{
        //  eng  fdnS  inD   apB   apD  modM bloom  hiM  gated  shim   erK erScale erGain taps start span  exp  slope seed
        {   0, 0.45f, 1.0f, 0.25f, 0.4f, 1.0f, 0.0f, 0.75f, false, false, 0, 0.45f, 1.20f,  20,  0.0f,  0.0f, 0.0f, 0.0f, 0u },   // Room
        {   0, 0.65f, 1.0f, 0.25f, 0.4f, 1.0f, 0.0f, 0.85f, false, false, 0, 0.70f, 1.00f,  20,  0.0f,  0.0f, 0.0f, 0.0f, 0u },   // Chamber
        {   0, 1.00f, 1.0f, 0.25f, 0.4f, 1.0f, 0.0f, 1.00f, false, false, 0, 1.15f, 0.75f,  20,  0.0f,  0.0f, 0.0f, 0.0f, 0u },   // Hall
        {   0, 0.50f, 1.0f, 0.55f, 0.15f,1.5f, 0.0f, 0.75f, false, false, 0, 0.35f, 0.30f,  20,  0.0f,  0.0f, 0.0f, 0.0f, 0u },   // Plate
        {   1, 1.00f, 1.0f, 0.00f, 0.0f, 1.0f, 0.0f, 1.00f, false, false, 1, 1.00f, 0.00f,   0,  0.0f,  0.0f, 0.0f, 0.0f, 0u },   // Vintage Plate
        {   0, 1.60f, 1.3f, 0.30f, 0.4f, 1.2f, 0.5f, 1.00f, false, false, 1, 1.00f, 0.60f,  24, 14.0f,150.0f, 1.0f, 0.6f, 4242u }, // Cathedral
        {   0, 1.00f, 1.0f, 0.30f, 0.4f, 1.0f, 0.2f, 1.00f, false, true,  0, 1.15f, 0.60f,  20,  0.0f,  0.0f, 0.0f, 0.0f, 0u },   // Shimmer
        {   0, 0.30f, 0.6f, 0.35f, 0.3f, 0.6f, 0.0f, 0.90f, false, false, 1, 1.00f, 1.50f,  24,  1.2f, 26.0f, 1.3f, 0.7f, 777u },  // Ambience
        {   0, 0.40f, 0.8f, 0.45f, 0.3f, 0.5f, 0.0f, 1.00f, true,  false, 1, 1.00f, 1.10f,  24,  2.0f, 55.0f, 1.0f, 0.1f, 1981u }, // Gated
    }};
    return d;
}

struct ColorSettings { float highCap, lowMin, modMult, drive, dampMult, lofiRate, level; };
inline const std::array<ColorSettings, 4>& colorDefs()
{
    static const std::array<ColorSettings, 4> c {{
        { 20000.0f,  20.0f, 1.0f, 0.0f, 1.00f,     0.0f, 1.00f },  // Modern
        {  7500.0f,  60.0f, 0.6f, 1.2f, 0.60f,     0.0f, 1.35f },  // 1970s
        { 13000.0f,  40.0f, 1.7f, 0.0f, 1.25f,     0.0f, 1.08f },  // 1980s
        {  4200.0f, 180.0f, 1.3f, 2.0f, 0.45f, 15000.0f, 1.70f },  // Lo-Fi
    }};
    return c;
}

// Mutable calibration tables (filled from measurements; tests may override them)
struct Calibration
{
    std::array<float, kNumModes> decayFix { 0.9987f, 0.9949f, 0.9939f, 0.9932f, 0.9168f, 0.9936f, 0.9955f, 0.9951f, 1.0f };
    std::array<float, kNumModes> level    { 0.9136f, 1.1113f, 1.4317f, 1.3747f, 2.0694f, 1.8504f, 1.6090f, 0.7041f, 0.4451f };
    std::array<float, 4> colorLevel { 1.0f, 1.0809f, 1.0051f, 1.3150f };
};
inline Calibration& calibration() { static Calibration c; return c; }

//==============================================================================
// One complete reverb (one mode / colour / modulation style). The Engine runs two of these and
// crossfades when the structure changes.
class Core
{
public:
    static constexpr int NL = 16;
    static constexpr int kErMax = 24;
    static constexpr int kBloomTaps = 7;

    void prepare (float sampleRate)
    {
        sr = sampleRate;
        auto ms = [this] (float m) { return (int) std::ceil (m * 0.001f * sr); };

        for (auto& l : inputLine) l.setMaxSamples (ms (1150.0f));
        for (auto& ch : diffusers) for (auto& ap : ch) ap.line.setMaxSamples (ms (25.0f));
        for (auto& ch : erDiff) for (auto& ap : ch) ap.line.setMaxSamples (ms (8.0f));
        for (auto& l : lines) l.setMaxSamples (ms (262.0f));
        for (auto& a : loopAp) a.line.setMaxSamples (ms (16.0f));

        const float k = sr / 29761.0f;
        auto dsz = [&] (float samples) { return (int) std::ceil (samples * k * 1.15f) + 64; };
        for (auto& ch : pDiff) for (auto& ap : ch) ap.line.setMaxSamples (dsz (380.0f));
        pAp1[0].line.setMaxSamples (dsz (672.0f + 40.0f)); pAp1[1].line.setMaxSamples (dsz (908.0f + 40.0f));
        pD1[0].setMaxSamples (dsz (4453.0f)); pD1[1].setMaxSamples (dsz (4217.0f));
        pAp2[0].line.setMaxSamples (dsz (1800.0f)); pAp2[1].line.setMaxSamples (dsz (2656.0f));
        pD2[0].setMaxSamples (dsz (3720.0f)); pD2[1].setMaxSamples (dsz (3163.0f));

        const float winMs[4] = { 71.0f, 77.0f, 67.0f, 83.0f };
        for (size_t i = 0; i < shifters.size(); ++i)
            shifters[i].prepare (sr, winMs[i], 0.25f * (float) i);

        for (int i = 0; i < NL; ++i)
            modRateMul[(size_t) i] = 0.75f + 0.5f * (float) i / (NL - 1);

        ctlSmooth  = timeCoef (0.03f, sr, (float) kCtl);
        sizeSmooth = timeCoef (0.12f, sr);
        fastSmooth = timeCoef (0.02f, sr);
        frzSmooth  = timeCoef (0.04f, sr, (float) kCtl);
        startStep = 1.0f / (0.012f * sr);
        gateAtt = timeCoef (0.0008f, sr);
        gateRel = timeCoef (0.010f, sr);
        gatePeakRel = std::exp (-1.0f / (2.0f * sr));
        configure (st);
    }

    void configure (const Structure& s)
    {
        st = s;
        st.mode  = std::clamp (st.mode, 0, kNumModes - 1);
        st.color = std::clamp (st.color, 0, 3);
        def = &modeDefs()[(size_t) st.mode];
        buildEarlyReflections();
        static const float ratios[4] = { 2.0f, 1.4983071f, 2.9966142f, 0.5f };
        const float detune[4] = { 1.0f, 1.0017f, 0.9983f, 1.0009f };   // a few cents apart: no common flutter
        for (size_t i = 0; i < shifters.size(); ++i)
            shifters[i].ratio = ratios[std::clamp (st.shimPitch, 0, 3)] * detune[i];
        for (int i = 0; i < NL; ++i)
        {
            mods[(size_t) i].seed = 777u + (uint32_t) i * 7919u;
            mods[(size_t) i].phase = (float) i / NL;
            mods[(size_t) i].from = mods[(size_t) i].to = 0.0f;
            lfoPhase[(size_t) i] = (float) i / NL;
        }
        firstParams = true;
        reset();
    }

    const Structure& structure() const { return st; }

    void reset()
    {
        for (auto& l : inputLine) l.clear();
        for (auto& ch : diffusers) for (auto& ap : ch) ap.line.clear();
        for (auto& ch : erDiff) for (auto& ap : ch) ap.line.clear();
        for (auto& l : lines) l.clear();
        for (auto& a : loopAp) a.line.clear();
        for (auto& ch : pDiff) for (auto& ap : ch) ap.line.clear();
        for (size_t c = 0; c < 2; ++c) { pAp1[c].line.clear(); pAp2[c].line.clear(); pD1[c].clear(); pD2[c].clear(); }
        for (auto& s : shifters) s.clear();
        lpLow.fill (0.0f); lpHigh.fill (0.0f);
        pLow.fill (0.0f); pHigh.fill (0.0f);
        bwL = bwR = erLpL = erLpR = 0.0f;
        holdPhase = 1.0f; heldL = heldR = 0.0f;
        gateEnv = 0.0f; gatePeak = 0.0f; gateHold = 0; gateGain = 0.0f;
        ctlCount = 0;
        firstParams = true;
        startRamp = 1.0f;
    }

    // a core that takes over during a crossfade fades its input in (no step into an empty network)
    void beginFadeIn() { startRamp = 0.0f; }

    void setParams (const Params& np)
    {
        p = np;
        const auto& c = colorDefs()[(size_t) st.color];
        const auto& cal = calibration();

        targetSize = 0.5f + std::clamp (p.size, 0.0f, 1.0f);

        float dec = std::max (0.05f, p.decaySec);
        if (def->gated)
            dec = std::max (3.0f, 10.0f * gateTimeSec());     // nearly flat inside the gate
        float T = dec * cal.decayFix[(size_t) st.mode];
        if (def->shimmer)
        {
            // the octave loop drains energy at a roughly constant extra rate r (measured: 1/T60 = 1/T + r);
            // a longer base decay gives it back, up to 4x (very long shimmer tails stay a little shorter)
            const float sh = std::clamp (p.shimmer, 0.0f, 1.0f);
            const float r = 0.145f * (1.0f - std::pow (1.0f - sh, 2.2f)) * (1.1f / targetSize);
            T = T / std::max (0.25f, 1.0f - r * T);
        }
        tMid  = T;
        tLow  = std::max (0.05f, T * std::clamp (p.bassMult, 0.1f, 4.0f));
        tHigh = std::max (0.03f, T * std::clamp (p.highMult * def->hiMultScale, 0.02f, def->shimmer ? 0.8f : 2.0f));

        cLow  = onePoleCoef (std::clamp (p.bassXHz, 40.0f, 2000.0f), sr);
        // the High Damp knob sits where the high-band decay is clearly shorter; the one-pole band
        // split crosses over a little lower (0.7 x, matched to the 1.x damping curve in tests)
        const float hiX = std::clamp (0.7f * std::min (p.hiDampHz * c.dampMult, c.highCap * 1.5f), 400.0f, 0.45f * sr);
        cHigh = onePoleCoef (std::max (hiX, p.bassXHz * 1.5f), sr);
        inCoef = onePoleCoef (c.highCap, sr);
        erCoef = onePoleCoef (std::min (p.hiDampHz * 1.5f, c.highCap), sr);
        drive  = c.drive;

        const float depth = std::clamp (p.modDepth, 0.0f, 1.0f) * c.modMult * def->modMult;
        modDepthSamples = depth * 0.00125f * sr * (st.modStyle == 1 ? 1.6f : 1.0f);
        modRateHz = std::max (0.02f, p.modRate);

        targetPredelay = std::clamp (p.predelayMs, 0.0f, 520.0f) * 0.001f * sr;

        const float diff = std::clamp (p.diffusion, 0.0f, 1.0f);
        tDiffG1 = 0.75f * diff;
        tDiffG2 = 0.625f * diff;
        tLoopApG = def->loopApBase + def->loopApDiff * diff;
        if (def->engine == 1)   // Dattorro's values at the default Diffusion (75 %), a little more above it
        {
            const float f = std::min (1.12f, 0.2f + 1.0667f * diff);
            tDiffG1 = 0.75f * f; tDiffG2 = 0.625f * f;
        }

        const float el = std::clamp (p.earlyLate, 0.0f, 1.0f);
        tEarly = std::sqrt (1.0f - el) * def->erGain * 0.9f;
        tLate  = std::sqrt (el);

        bloomAmt = std::clamp (std::max (p.attack, def->bloom), 0.0f, 1.0f);
        bloomSpread = std::clamp (std::max (0.05f, p.decaySec) / 2.0f, 0.3f, 1.0f);   // short decays: shorter swell
        shimAmt = def->shimmer ? std::clamp (p.shimmer, 0.0f, 1.0f) : 0.0f;
        cross = 0.5f * std::clamp (p.cross, 0.0f, 1.0f);

        holdInc = c.lofiRate > 0.0f ? c.lofiRate / sr : 0.0f;
        tOut = cal.level[(size_t) st.mode] * cal.colorLevel[(size_t) st.color];
        gateHoldSamples = (int) (gateTimeSec() * sr);

        if (! same (tMid, lastT[0]) || ! same (tLow, lastT[1]) || ! same (tHigh, lastT[2]))
        {
            lastT[0] = tMid; lastT[1] = tLow; lastT[2] = tHigh;
            gainsDirty = true;
        }

        if (firstParams)
        {
            curSize = targetSize; curPredelay = targetPredelay;
            diffG1 = tDiffG1; diffG2 = tDiffG2; loopApG = tLoopApG;
            early = tEarly; late = tLate; outGain = tOut;
            frz = p.freeze ? 1.0f : 0.0f; inMute = 1.0f - frz;
            computeGainTargets (curSize);
            gainSize = curSize; gainsDirty = false;
            gL = tgL; gM = tgM; gH = tgH; pgL = tpgL; pgM = tpgM; pgH = tpgH;
            firstParams = false;
            controlTick (true);
        }
    }

    float gateTimeSec() const { return std::clamp (p.decaySec, 0.05f, 2.0f); }
    bool isGated() const { return def->gated; }

    // Adds the core's wet output into outL/outR scaled by gain.
    void process (const float* inL, const float* inR, float* outL, float* outR, int numSamples, float gain0, float gain1)
    {
        const float msToSamples = 0.001f * sr;
        const float gStep = numSamples > 1 ? (gain1 - gain0) / (float) numSamples : 0.0f;

        for (int s = 0; s < numSamples; ++s)
        {
            if (ctlCount == 0) controlTick (false);
            ctlCount = (ctlCount + 1) % kCtl;

            curSize     += sizeSmooth * (targetSize - curSize);
            if (std::abs (targetSize - curSize) < 1.0e-6f) curSize = targetSize;
            curPredelay += sizeSmooth * (targetPredelay - curPredelay);
            early   += fastSmooth * (tEarly - early);
            late    += fastSmooth * (tLate - late);
            outGain += fastSmooth * (tOut - outGain);
            inMute  += fastSmooth * ((1.0f - frzTarget()) - inMute);

            // + a tiny DC (-400 dBFS) keeps every recursive state out of the denormal range even when the
            // host does not flush denormals; the output high-pass removes it
            float dl = inL[s] + kAntiDenormal, dr = inR[s] + kAntiDenormal;
            if (startRamp < 1.0f)
            {
                // a freshly started core (mode switch) fades its input in: no step into an empty network
                startRamp = std::min (1.0f, startRamp + startStep);
                dl *= startRamp; dr *= startRamp;
            }
            if (cross > 0.0f) { const float a = dl, b = dr; dl = a + cross * (b - a); dr = b + cross * (a - b); }

            bwL += inCoef * (dl - bwL);
            bwR += inCoef * (dr - bwR);

            const float pre = curPredelay + 2.0f;
            float xL = inputLine[0].readFrac (pre);
            float xR = inputLine[1].readFrac (pre);

            // Early reflections
            float eL = 0.0f, eR = 0.0f;
            if (erCount > 0)
            {
                const float erScale = (def->erKind == 0 ? curSize * def->erScale : (0.55f + 0.45f * curSize)) * msToSamples;
                for (int k = 0; k < erCount; ++k)
                {
                    eL += erGain[0][(size_t) k] * inputLine[0].readLinear (pre + erTime[0][(size_t) k] * erScale);
                    eR += erGain[1][(size_t) k] * inputLine[1].readLinear (pre + erTime[1][(size_t) k] * erScale);
                }
                eL = erDiff[0][0].process (erDiff[0][1].process (eL, 1.9f * msToSamples, 0.55f), 3.1f * msToSamples, 0.5f);
                eR = erDiff[1][0].process (erDiff[1][1].process (eR, 2.3f * msToSamples, 0.55f), 2.7f * msToSamples, 0.5f);
                erLpL += erCoef * (eL - erLpL);
                erLpR += erCoef * (eR - erLpR);
            }

            // Bloom (Attack): the input enters the late network as a swelling train of taps
            if (bloomAmt > 0.0f)
            {
                float bL = 0.0f, bR = 0.0f;
                for (int k = 0; k < kBloomTaps; ++k)
                {
                    bL += bloomGain[(size_t) k] * inputLine[0].readLinear (pre + bloomDelay[(size_t) k]);
                    bR += bloomGain[(size_t) k] * inputLine[1].readLinear (pre + bloomDelay[(size_t) k] * 1.031f);
                }
                xL = bloomDry * xL + bloomWet * bL;
                xR = bloomDry * xR + bloomWet * bR;
            }

            inputLine[0].push (bwL);
            inputLine[1].push (bwR);

            // Gate detector follows the pre-delayed input
            if (def->gated)
            {
                const float a = std::max (std::abs (xL), std::abs (xR));
                gatePeak = std::max (a, gatePeak * gatePeakRel);
                const float thr = std::max (3.0e-4f, 0.1f * gatePeak);
                if (a > thr) gateHold = gateHoldSamples; else if (gateHold > 0) --gateHold;
                const float tgt = gateHold > 0 ? 1.0f : 0.0f;
                gateGain += (tgt > gateGain ? gateAtt : gateRel) * (tgt - gateGain);
            }

            xL *= inMute; xR *= inMute;

            float lateL, lateR;
            if (def->engine == 1)
                processPlate (xL, xR, lateL, lateR);
            else
            {
                const float ds = def->inDiffScale * msToSamples;
                for (size_t k = 0; k < 4; ++k)
                {
                    const float g = k < 2 ? diffG1 : diffG2;
                    xL = diffusers[0][k].process (xL, diffMs[k] * ds, g);
                    xR = diffusers[1][k].process (xR, diffMs[k] * 1.087f * ds, g);
                }
                processFdn (xL, xR, lateL, lateR);
            }

            float wL = erLpL * early * inMute + lateL * late;
            float wR = erLpR * early * inMute + lateR * late;

            if (def->gated) { wL *= gateGain; wR *= gateGain; }

            if (holdInc > 0.0f)
            {
                holdPhase += holdInc;
                if (holdPhase >= 1.0f) { holdPhase -= 1.0f; heldL = wL; heldR = wR; }
                wL = heldL; wR = heldR;
            }

            const float g = (gain0 + gStep * (float) s) * outGain;
            outL[s] += wL * g;
            outR[s] += wR * g;
        }
    }

    // Test access
    float modulationDepthSamples() const { return modDepthSamples; }
    float modulationRateHz() const { return modRateHz; }
    float loopTimeSec (int i) const { return loopSec ((size_t) i, targetSize); }

private:
    float frzTarget() const { return frz; }

    void buildEarlyReflections()
    {
        erCount = 0;
        if (def->erKind == 0)
        {
            // 1.x pattern (20 taps per channel, denser towards the end), scaled per mode
            for (int ch = 0; ch < 2; ++ch)
            {
                SmoothRandom r; r.seed = ch == 0 ? 1234u : 98765u;
                float energy = 0.0f;
                for (int k = 0; k < 20; ++k)
                {
                    const float u = ((float) k + 0.5f + 0.4f * r.rnd()) / 20.0f;
                    erTime[(size_t) ch][(size_t) k] = 2.0f + 78.0f * std::pow (u, 1.5f);
                    const float g = (1.0f - 0.75f * u) * (0.6f + 0.4f * std::abs (r.rnd())) * (r.rnd() < 0.0f ? -1.0f : 1.0f);
                    erGain[(size_t) ch][(size_t) k] = g;
                    energy += g * g;
                }
                for (int k = 0; k < 20; ++k) erGain[(size_t) ch][(size_t) k] /= std::sqrt (energy);
            }
            erCount = 20;
        }
        else if (def->erTaps > 0)
        {
            const int n = std::min (def->erTaps, kErMax);
            for (int ch = 0; ch < 2; ++ch)
            {
                SmoothRandom r; r.seed = def->erSeed + (uint32_t) ch * 31337u;
                float energy = 0.0f;
                for (int k = 0; k < n; ++k)
                {
                    const float u = ((float) k + 0.5f + 0.45f * r.rnd()) / (float) n;
                    erTime[(size_t) ch][(size_t) k] = def->erStartMs + def->erSpanMs * std::pow (std::clamp (u, 0.0f, 1.0f), def->erExp);
                    const float g = (1.0f - def->erSlope * u) * (0.55f + 0.45f * std::abs (r.rnd())) * (r.rnd() < 0.0f ? -1.0f : 1.0f);
                    erGain[(size_t) ch][(size_t) k] = g;
                    energy += g * g;
                }
                for (int k = 0; k < n; ++k) erGain[(size_t) ch][(size_t) k] /= std::sqrt (energy);
            }
            erCount = n;
        }
    }

    float loopSec (size_t i, float sizeFactor) const
    {
        const float ms = def->fdnScale;
        return (fdnBaseMs[i] * ms * sizeFactor + apBaseMs[i] * std::sqrt (ms)) * 0.001f;
    }

    float plateScale (float sizeFactor) const { return 0.75f * sizeFactor; }

    float plateHalfSec (int side, float sizeFactor) const
    {
        const float k = plateScale (sizeFactor) / 29761.0f;
        return side == 0 ? (672.0f + 4453.0f + 1800.0f + 3720.0f) * k : (908.0f + 4217.0f + 2656.0f + 3163.0f) * k;
    }

    static float decayGain (float sec, float t60) { return std::exp (-6.9077553f * sec / t60); }

    void computeGainTargets (float sizeFactor)
    {
        for (size_t i = 0; i < NL; ++i)
        {
            const float sec = loopSec (i, sizeFactor);
            tgL[i] = decayGain (sec, tLow);
            tgM[i] = decayGain (sec, tMid);
            tgH[i] = decayGain (sec, tHigh);
        }
        for (int c = 0; c < 2; ++c)
        {
            const float sec = 0.5f * plateHalfSec (c, sizeFactor);   // applied twice per half
            tpgL[(size_t) c] = decayGain (sec, tLow);
            tpgM[(size_t) c] = decayGain (sec, tMid);
            tpgH[(size_t) c] = decayGain (sec, tHigh);
        }
    }

    void controlTick (bool snap)
    {
        const float k = snap ? 1.0f : ctlSmooth;
        frz += (snap ? 1.0f : frzSmooth) * ((p.freeze ? 1.0f : 0.0f) - frz);
        if (frz < 1.0e-4f) frz = 0.0f;
        if (frz > 0.9999f) frz = 1.0f;

        // gains follow the smoothed size so the decay time stays right while Size moves
        if (gainsDirty || ! same (curSize, gainSize))
        {
            computeGainTargets (curSize);
            gainSize = curSize;
            gainsDirty = false;
        }
        for (size_t i = 0; i < NL; ++i)
        {
            gL[i] += k * (tgL[i] - gL[i]); gM[i] += k * (tgM[i] - gM[i]); gH[i] += k * (tgH[i] - gH[i]);
            egL[i] = gL[i] + frz * (1.0f - gL[i]);
            egM[i] = gM[i] + frz * (1.0f - gM[i]);
            egH[i] = gH[i] + frz * (1.0f - gH[i]);
        }
        for (size_t c = 0; c < 2; ++c)
        {
            pgL[c] += k * (tpgL[c] - pgL[c]); pgM[c] += k * (tpgM[c] - pgM[c]); pgH[c] += k * (tpgH[c] - pgH[c]);
            epgL[c] = pgL[c] + frz * (1.0f - pgL[c]);
            epgM[c] = pgM[c] + frz * (1.0f - pgM[c]);
            epgH[c] = pgH[c] + frz * (1.0f - pgH[c]);
        }
        auto settle = [] (float& v, float t) { if (std::abs (v - t) < 1.0e-7f) v = t; };
        settle (early, tEarly); settle (late, tLate); settle (outGain, tOut); settle (inMute, 1.0f - frz);
        if (gateGain < 1.0e-9f) gateGain = 0.0f;
        if (gatePeak < 1.0e-12f) gatePeak = 0.0f;
        diffG1  += k * (tDiffG1 - diffG1);
        diffG2  += k * (tDiffG2 - diffG2);
        loopApG += k * (tLoopApG - loopApG);
        driveAmt = drive * (1.0f - frz);
        {
            // frozen shimmer holds its cloud instead of shifting (and slowly losing) it further
            // the shifted copy can be coherent with the line signal (low frequencies, stationary tones), so
            // the blend weights sum to 1: the loop gain can never exceed the decay gain (unconditionally
            // stable). The energy this costs is given back through a longer base decay (shimComp).
            const float th = 0.7853982f * shimAmt * (1.0f - frz);
            const float c = std::cos (th), sn = std::sin (th);
            shimC = c / (c + sn); shimS = sn / (c + sn);
        }

        // modulation targets for the next kCtl samples
        const float step = (float) kCtl / sr;
        const float lenScale = def->fdnScale * curSize * 0.001f * sr;
        const float apLen = std::sqrt (def->fdnScale) * 0.001f * sr;
        for (size_t i = 0; i < NL; ++i)
        {
            float m;
            if (st.modStyle == 1)
            {
                lfoPhase[i] += modRateHz * modRateMul[i] * step;
                lfoPhase[i] -= std::floor (lfoPhase[i]);
                m = std::sin (kTwoPi * lfoPhase[i]);
            }
            else
                m = mods[i].next (4.0f * modRateHz * modRateMul[i] * step);
            m *= modDepthSamples;

            const float dT = fdnBaseMs[i] * lenScale + m;
            const float aT = apBaseMs[i] * apLen + 0.35f * m;
            if (snap) { dCur[i] = dT; aCur[i] = aT; dInc[i] = aInc[i] = 0.0f; }
            else { dInc[i] = (dT - dCur[i]) / (float) kCtl; aInc[i] = (aT - aCur[i]) / (float) kCtl; }
        }

        // plate modulation (two decay diffusers)
        {
            const float ps = plateScale (curSize) * sr / 29761.0f;
            const float exc = std::min (16.0f * (sr / 29761.0f) * 2.0f * std::clamp (p.modDepth, 0.0f, 1.0f) * colorDefs()[(size_t) st.color].modMult, 200.0f);
            for (size_t c = 0; c < 2; ++c)
            {
                float m;
                if (st.modStyle == 1)
                {
                    plfo[c] += modRateHz * 1.4f * step;
                    plfo[c] -= std::floor (plfo[c]);
                    m = std::sin (kTwoPi * (plfo[c] + 0.25f * (float) c));
                }
                else
                    m = mods[c].from + (mods[c].to - mods[c].from) * (0.5f - 0.5f * std::cos (kPi * mods[c].phase));
                const float t = (c == 0 ? 672.0f : 908.0f) * ps + exc * m;
                if (snap) { pApCur[c] = t; pApInc[c] = 0.0f; }
                else pApInc[c] = (t - pApCur[c]) / (float) kCtl;
            }
        }

        // bloom taps
        if (bloomAmt > 0.0f)
        {
            static const float tapMs[kBloomTaps] = { 23.0f, 51.0f, 89.0f, 137.0f, 197.0f, 263.0f, 341.0f };
            float e = 0.0f;
            for (int t = 0; t < kBloomTaps; ++t)
            {
                const float u = ((float) t + 1.0f) / (float) (kBloomTaps + 1);
                const float g = std::pow (std::sin (kPi * u), 1.5f) * (0.6f + 0.4f * u) * ((t & 1) ? -1.0f : 1.0f);
                bloomGain[(size_t) t] = g;
                e += g * g;
                bloomDelay[(size_t) t] = tapMs[t] * (0.6f + 0.6f * (curSize - 0.5f)) * bloomSpread * 0.001f * sr * (def->fdnScale > 1.2f ? 1.3f : 1.0f);
            }
            for (auto& g : bloomGain) g /= std::sqrt (e);
            bloomDry = std::sqrt (1.0f - 0.9f * bloomAmt);
            bloomWet = std::sqrt (0.9f * bloomAmt);
        }
    }

    float loopFilter (float v, float& lo, float& hi, float gl, float gm, float gh, float drv) const
    {
        lo += cLow * (v - lo);
        const float rest = v - lo;
        hi += cHigh * (rest - hi);
        v = gl * lo + gm * hi + gh * (rest - hi);
        if (drv > 0.0f) v = fastTanh (v * drv) / drv;
        return v;
    }

    void processFdn (float inL, float inR, float& outL, float& outR)
    {
        std::array<float, NL> y;

        for (size_t i = 0; i < NL; ++i)
        {
            dCur[i] += dInc[i];
            aCur[i] += aInc[i];
            float v = lines[i].readFrac (dCur[i]);
            if (shimAmt > 0.0f && i < 4)
                v = shimC * v + shimS * shifters[i].process (v);   // power-preserving blend: stable
            v = loopFilter (v, lpLow[i], lpHigh[i], egL[i], egM[i], egH[i], driveAmt);
            y[i] = loopAp[i].process (v, aCur[i], loopApG);
        }

        float l = 0.0f, r = 0.0f;
        for (size_t i = 0; i < NL; ++i)
        {
            l += y[i] * ((i & 1) ? -1.0f : 1.0f);   // Hadamard row 1
            r += y[i] * ((i & 2) ? -1.0f : 1.0f);   // Hadamard row 2
        }
        outL = l * fdnOut;
        outR = r * fdnOut;

        // Fast Walsh-Hadamard transform, 16 points (x 1/4 = orthonormal)
        for (size_t len = 1; len < NL; len <<= 1)
            for (size_t i = 0; i < NL; i += 2 * len)
                for (size_t j = i; j < i + len; ++j)
                {
                    const float a = y[j], b = y[j + len];
                    y[j] = a + b; y[j + len] = a - b;
                }

        for (size_t i = 0; i < NL; ++i)
        {
            const float sgn = ((i ^ (i >> 2)) & 1) ? -1.0f : 1.0f;
            const float in = (i % 2 == 0 ? inL : inR) * sgn * fdnInject;
            float w = y[i] * 0.25f + in;
            if (std::abs (w) > 8.0f) w = 8.0f * fastTanh (w * 0.125f);   // safety (never hit in normal use)
            lines[i].push (w);
        }
    }

    void processPlate (float inL, float inR, float& outL, float& outR)
    {
        const float k = plateScale (curSize) * sr / 29761.0f;

        // input diffusion, separately per channel (true stereo input)
        static const float dl[4] = { 142.0f, 107.0f, 379.0f, 277.0f };
        for (size_t s = 0; s < 4; ++s)
        {
            const float g = s < 2 ? diffG1 : diffG2;
            inL = pDiff[0][s].process (inL, dl[s] * k, g);
            inR = pDiff[1][s].process (inR, dl[s] * 1.07f * k, g);
        }

        // figure-eight tank
        const float fbL = pD2[1].readFrac (3163.0f * k);
        const float fbR = pD2[0].readFrac (3720.0f * k);
        pApCur[0] += pApInc[0]; pApCur[1] += pApInc[1];

        auto half = [&] (int c, float in, float fb, float d1, float ap2)
        {
            float v = pAp1[(size_t) c].process (in + fb, pApCur[(size_t) c], -0.7f);
            pD1[(size_t) c].push (v);
            v = pD1[(size_t) c].readFrac (d1 * k);
            v = loopFilter (v, pLow[(size_t) c], pHigh[(size_t) c], epgL[(size_t) c], epgM[(size_t) c], epgH[(size_t) c], driveAmt);
            v = pAp2[(size_t) c].process (v, ap2 * k, 0.5f);
            v = loopFilter (v, pLow[(size_t) c + 2], pHigh[(size_t) c + 2], epgL[(size_t) c], epgM[(size_t) c], epgH[(size_t) c], 0.0f);
            pD2[(size_t) c].push (v);
        };
        half (0, inL * plateInject, fbL, 4453.0f, 1800.0f);
        half (1, inR * plateInject, fbR, 4217.0f, 2656.0f);

        auto tap = [&] (const DelayLine& d, float t) { return d.readLinear (t * k); };
        const float yl = tap (pD1[1], 266) + tap (pD1[1], 2974) - tap (pAp2[1].line, 1913) + tap (pD2[1], 1996)
                       - tap (pD1[0], 1990) - tap (pAp2[0].line, 187) - tap (pD2[0], 1066);
        const float yr = tap (pD1[0], 353) + tap (pD1[0], 3627) - tap (pAp2[0].line, 1228) + tap (pD2[0], 2673)
                       - tap (pD1[1], 2111) - tap (pAp2[1].line, 335) - tap (pD2[1], 121);
        outL = 0.6f * plateOut * yl;
        outR = 0.6f * plateOut * yr;
    }

    //==========================================================================
    static constexpr std::array<float, NL> fdnBaseMs { 31.7f, 37.1f, 41.3f, 43.9f, 47.3f, 53.1f, 56.9f, 61.3f,
                                                       64.7f, 69.1f, 73.3f, 79.9f, 83.1f, 89.3f, 94.7f, 101.3f };
    static constexpr std::array<float, NL> apBaseMs  { 5.3f, 6.1f, 7.3f, 4.7f, 8.9f, 3.9f, 6.7f, 5.9f,
                                                       4.3f, 7.9f, 3.7f, 8.3f, 5.1f, 6.9f, 4.9f, 7.1f };
    static constexpr std::array<float, 4> diffMs { 4.771f, 3.595f, 12.73f, 9.307f };
    static constexpr float fdnInject = 0.35f;
    static constexpr float fdnOut    = 0.22f;
    static constexpr float plateInject = 0.6f;
    static constexpr float plateOut    = 0.5f;

    Params p;
    Structure st;
    const ModeDef* def = &modeDefs()[2];
    float sr = 44100.0f;
    bool firstParams = true;
    int ctlCount = 0;
    float startRamp = 1.0f, startStep = 0.001f;

    std::array<DelayLine, 2> inputLine;
    std::array<std::array<Allpass, 4>, 2> diffusers;
    std::array<std::array<Allpass, 2>, 2> erDiff;
    std::array<std::array<float, kErMax>, 2> erTime {}, erGain {};
    int erCount = 0;

    std::array<DelayLine, NL> lines;
    std::array<Allpass, NL> loopAp;
    std::array<SmoothRandom, NL> mods;
    std::array<float, NL> lfoPhase {}, modRateMul {}, lpLow {}, lpHigh {};
    std::array<float, NL> gL {}, gM {}, gH {}, tgL {}, tgM {}, tgH {}, egL {}, egM {}, egH {};
    std::array<float, NL> dCur {}, dInc {}, aCur {}, aInc {};
    std::array<PitchShifter, 4> shifters;

    // Dattorro plate
    std::array<std::array<Allpass, 4>, 2> pDiff;
    std::array<Allpass, 2> pAp1, pAp2;
    std::array<DelayLine, 2> pD1, pD2;
    std::array<float, 4> pLow {}, pHigh {};
    std::array<float, 2> pgL {}, pgM {}, pgH {}, tpgL {}, tpgM {}, tpgH {}, epgL {}, epgM {}, epgH {};
    std::array<float, 2> pApCur {}, pApInc {}, plfo {};

    std::array<float, kBloomTaps> bloomGain {}, bloomDelay {};
    float bloomAmt = 0.0f, bloomDry = 1.0f, bloomWet = 0.0f, bloomSpread = 1.0f;

    float targetSize = 1.1f, curSize = 1.1f, sizeSmooth = 0.001f, fastSmooth = 0.01f, ctlSmooth = 0.1f, frzSmooth = 0.1f;
    float targetPredelay = 0.0f, curPredelay = 0.0f;
    float tMid = 2.5f, tLow = 3.0f, tHigh = 1.0f, gainSize = -1.0f;
    std::array<float, 3> lastT { -1.0f, -1.0f, -1.0f };
    bool gainsDirty = true;
    float cLow = 0.0f, cHigh = 0.0f, inCoef = 1.0f, erCoef = 1.0f, drive = 0.0f, driveAmt = 0.0f;
    float modDepthSamples = 0.0f, modRateHz = 0.6f;
    float tDiffG1 = 0.5f, tDiffG2 = 0.5f, tLoopApG = 0.5f, diffG1 = 0.5f, diffG2 = 0.5f, loopApG = 0.5f;
    float tEarly = 0.0f, tLate = 1.0f, early = 0.0f, late = 1.0f, tOut = 1.0f, outGain = 1.0f;
    float frz = 0.0f, inMute = 1.0f;
    float shimAmt = 0.0f, shimC = 1.0f, shimS = 0.0f, cross = 0.0f;

    float bwL = 0, bwR = 0, erLpL = 0, erLpR = 0;
    float holdInc = 0.0f, holdPhase = 1.0f, heldL = 0.0f, heldR = 0.0f;

    float gateEnv = 0.0f, gatePeak = 0.0f, gateGain = 0.0f, gateAtt = 0.01f, gateRel = 0.01f, gatePeakRel = 0.9999f;
    int gateHold = 0, gateHoldSamples = 0;
};

//==============================================================================
class Engine
{
public:
    static constexpr int kChunk = 256;

    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        for (auto& c : cores) c.prepare (sr);
        xfadeStep = 1.0f / (0.04f * sr);
        duckAtt = 1.0f - std::exp (-1.0f / (0.004f * sr));
        duckGainAtt = timeCoef (0.006f, sr);
        duckGainRel = timeCoef (0.060f, sr);
        smooth = timeCoef (0.02f, sr);
        eqSmooth = timeCoef (0.03f, sr, (float) kCtl);
        firstParams = true;
        reset();
    }

    void reset()
    {
        for (auto& c : cores) c.reset();
        for (auto& ch : eq) for (auto& f : ch) f.clear();
        duckEnv = 0.0f; duckGain = 1.0f; duckTarget = 1.0f;
        ctlCount = 0;
        fading = false; xf = 0.0f;
        if (! firstParams) { cores[(size_t) active].setParams (p); }
    }

    void setParams (const Params& np)
    {
        p = np;
        p.mode  = std::clamp (p.mode, 0, kNumModes - 1);
        p.color = std::clamp (p.color, 0, 3);
        p.modStyle = std::clamp (p.modStyle, 0, 1);
        p.shimPitch = std::clamp (p.shimPitch, 0, 3);
        Structure want { p.mode, p.color, p.modStyle, p.shimPitch };

        if (firstParams)
        {
            cores[0].configure (want);
            active = 0;
        }
        else if (! fading && want != cores[(size_t) active].structure())
        {
            const int other = 1 - active;
            cores[(size_t) other].configure (want);
            cores[(size_t) other].beginFadeIn();
            fading = true; xf = 0.0f;
        }

        cores[(size_t) active].setParams (p);
        if (fading) cores[(size_t) (1 - active)].setParams (p);

        const auto& c = colorDefs()[(size_t) p.color];
        tLowCut  = std::max (p.lowCutHz, c.lowMin);
        tHighCut = std::min (p.highCutHz, c.highCap);
        tEqLow = std::clamp (p.eqLowDb, -18.0f, 18.0f);
        tEqMid = std::clamp (p.eqMidDb, -18.0f, 18.0f);
        tEqMidHz = std::clamp (p.eqMidHz, 100.0f, 10000.0f);
        tEqHigh = std::clamp (p.eqHighDb, -18.0f, 18.0f);
        duckRel = std::exp (-1.0f / (std::max (20.0f, p.duckRelMs) * 0.001f * sr));
        tWidth = std::clamp (p.width, 0.0f, 1.0f);
        tOutput = dbToGain (std::clamp (p.outputDb, -60.0f, 24.0f));

        if (firstParams)
        {
            lowCut = tLowCut; highCut = tHighCut; eqLow = tEqLow; eqMid = tEqMid; eqMidHz = tEqMidHz; eqHigh = tEqHigh;
            width = tWidth; output = tOutput;
            designEq();
            firstParams = false;
        }
    }

    void process (const float* inL, const float* inR, float* outL, float* outR, int numSamples)
    {
        int done = 0;
        while (done < numSamples)
        {
            const int n = std::min (kChunk, numSamples - done);
            processChunk (inL + done, inR + done, outL + done, outR + done, n);
            done += n;
        }
    }

    float tailSeconds() const
    {
        if (p.freeze) return 60.0f;
        const float t = std::max (0.05f, p.decaySec) * std::max ({ 1.0f, p.bassMult, p.highMult });
        return std::min (60.0f, 0.52f + 0.4f + 1.2f * t);
    }

    bool isCrossfading() const { return fading; }
    const Core& activeCore() const { return cores[(size_t) active]; }

private:
    void processChunk (const float* inL, const float* inR, float* outL, float* outR, int n)
    {
        std::fill (outL, outL + n, 0.0f);
        std::fill (outR, outR + n, 0.0f);

        if (! fading)
            cores[(size_t) active].process (inL, inR, outL, outR, n, 1.0f, 1.0f);
        else
        {
            // equal-power crossfade: old structure out, new structure in
            int s = 0;
            while (s < n)
            {
                const int m = std::min (n - s, 32);
                const float x0 = xf, x1 = std::min (1.0f, xf + xfadeStep * (float) m);
                cores[(size_t) active].process (inL + s, inR + s, outL + s, outR + s, m,
                                                std::cos (x0 * kPi * 0.5f), std::cos (x1 * kPi * 0.5f));
                cores[(size_t) (1 - active)].process (inL + s, inR + s, outL + s, outR + s, m,
                                                      std::sin (x0 * kPi * 0.5f), std::sin (x1 * kPi * 0.5f));
                xf = x1;
                s += m;
                if (xf >= 1.0f)
                {
                    active = 1 - active;
                    fading = false;
                    if (s < n) cores[(size_t) active].process (inL + s, inR + s, outL + s, outR + s, n - s, 1.0f, 1.0f);
                    break;
                }
            }
            if (! fading)
            {
                // a structure change that came in during the fade starts now
                Structure want { p.mode, p.color, p.modStyle, p.shimPitch };
                if (want != cores[(size_t) active].structure())
                {
                    cores[(size_t) (1 - active)].configure (want);
                    cores[(size_t) (1 - active)].beginFadeIn();
                    cores[(size_t) (1 - active)].setParams (p);
                    fading = true; xf = 0.0f;
                }
            }
        }

        const float duckAmt = std::clamp (p.duck, 0.0f, 1.0f);

        for (int s = 0; s < n; ++s)
        {
            if (ctlCount == 0) controlTick();
            ctlCount = (ctlCount + 1) % kCtl;

            // ducking follows the dry input
            const float a = std::max (std::abs (inL[s]), std::abs (inR[s]));
            duckEnv = a > duckEnv ? duckEnv + duckAtt * (a - duckEnv) : duckEnv * duckRel;
            if (duckAmt > 0.001f || duckGain < 0.9999f)
                duckGain += (duckTarget < duckGain ? duckGainAtt : duckGainRel) * (duckTarget - duckGain);

            float wL = outL[s] * duckGain, wR = outR[s] * duckGain;
            for (auto& f : eq[0]) wL = f.process (wL);
            for (auto& f : eq[1]) wR = f.process (wR);

            width  += smooth * (tWidth - width);
            output += smooth * (tOutput - output);
            const float mid  = 0.5f * (wL + wR) * output;
            const float side = 0.5f * (wL - wR) * width * output;
            outL[s] = safety (mid + side);
            outR[s] = safety (mid - side);
        }
    }

    // transparent below 0 dBFS; above it the wet signal bends smoothly towards +6 dBFS (only extreme
    // settings such as 100 % wet, 20 s decay, frozen shimmer on a full-scale input get there)
    static float safety (float x)
    {
        const float a = std::abs (x);
        if (a <= 1.0f) return x;
        const float e = a - 1.0f;
        return std::copysign (1.0f + e / (1.0f + e), x);
    }

    void controlTick()
    {
        if (duckEnv < 1.0e-12f) duckEnv = 0.0f;
        if (std::abs (width - tWidth) < 1.0e-7f) width = tWidth;
        if (std::abs (output - tOutput) < 1.0e-7f) output = tOutput;
        const float duckAmt = std::clamp (p.duck, 0.0f, 1.0f);
        if (duckAmt > 0.001f)
        {
            const float envDb = 20.0f * std::log10 (duckEnv + 1e-9f);
            const float red = duckAmt * 18.0f * std::clamp ((envDb + 36.0f) / 24.0f, 0.0f, 1.0f);
            duckTarget = dbToGain (-red);
        }
        else duckTarget = 1.0f;

        bool changed = false;
        auto glide = [&] (float& v, float t, bool logDomain)
        {
            if (same (v, t)) return;
            if (logDomain) v = std::exp (std::log (v) + eqSmooth * (std::log (t) - std::log (v)));
            else v += eqSmooth * (t - v);
            if (std::abs (v - t) < (logDomain ? 0.0005f * t : 0.002f)) v = t;
            changed = true;
        };
        glide (lowCut, tLowCut, true);
        glide (highCut, tHighCut, true);
        glide (eqMidHz, tEqMidHz, true);
        glide (eqLow, tEqLow, false);
        glide (eqMid, tEqMid, false);
        glide (eqHigh, tEqHigh, false);
        if (changed) designEq();
    }

    void designEq()
    {
        for (int c = 0; c < 2; ++c)
        {
            auto& f = eq[(size_t) c];
            // high-pass last: it removes the anti-denormal DC after every other recursive stage
            f[0].shelf (sr, 220.0f, eqLow, true);
            f[1].peak (sr, eqMidHz, eqMid, 0.9f);
            f[2].shelf (sr, 5500.0f, eqHigh, false);
            f[3].lowPass (sr, highCut);
            f[4].highPass (sr, lowCut);
        }
    }

    std::array<Core, 2> cores;
    int active = 0;
    bool fading = false, firstParams = true;
    float xf = 0.0f, xfadeStep = 0.001f;

    Params p;
    float sr = 44100.0f;
    int ctlCount = 0;

    std::array<std::array<Biquad, 5>, 2> eq;
    float lowCut = 100, highCut = 12000, eqLow = 0, eqMid = 0, eqMidHz = 1500, eqHigh = 0;
    float tLowCut = 100, tHighCut = 12000, tEqLow = 0, tEqMid = 0, tEqMidHz = 1500, tEqHigh = 0, eqSmooth = 0.1f;

    float duckEnv = 0.0f, duckGain = 1.0f, duckTarget = 1.0f, duckAtt = 0.01f, duckRel = 0.999f, duckGainAtt = 0.01f, duckGainRel = 0.001f;
    float width = 1.0f, tWidth = 1.0f, output = 1.0f, tOutput = 1.0f, smooth = 0.01f;
};

} // namespace kubbe
