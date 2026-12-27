#pragma once

// Velvet Yakamoz (formerly Velvet Synth) – analog-style subtractive synth engine.
// No JUCE dependency, so it can be unit tested on its own (see Tests/EngineTests.cpp).
//
// Everything in render() runs at the OVERSAMPLED rate (the processor up/down-samples around it):
//   4 band-limited oscillators per voice (BLEP / BLAMP, hard sync, through-zero FM) + noise,
//   optionally stacked up to 8 times per note ("super" unison with an uneven detune spread)
//   -> mixer with soft overdrive -> DC blocker -> optional 12 dB pre-filter high-pass
//   -> filter: 4-pole transistor ladder (24 / 18 / 12 dB taps, zero-delay feedback) or a 2-pole
//      state-variable filter (LP -> notch -> HP morph, or band-pass)
//   -> VCA with analog-style RC envelopes
//   -> drive pedal stage (also oversampled)
// post*() runs at the host rate: stereo BBD-style chorus, output gain and a soft safety limiter.
//
// Modulation runs at a control rate of 1/kCtrl of the internal rate (about 24 kHz). The control counter
// is persistent across render() calls, so the output does not depend on the host block size or on where
// MIDI events split a block. Filter coefficients and amplitudes are interpolated across each control step.
//
// Play modes:
//   POLY    up to 16 notes (polyphony parameter, 8 by default), every note has its own oscillators,
//           filter and envelopes; "super" unison stacks 1-8 detuned oscillator sets per note
//   MONO    1 note, last-note priority, optional legato; super unison works here too
//   UNISON  4 full voices stacked on one note (the 1.x unison), detuned and spread in stereo
//   PARA    up to 4 notes share ONE filter and ONE pair of envelopes, one oscillator per note

#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <algorithm>
#include <vector>
#include "Wavetables.h"

namespace vsynth
{

constexpr float kPi    = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;

#if defined (_MSC_VER)
 #define VSYNTH_NOINLINE __declspec(noinline)
#else
 #define VSYNTH_NOINLINE __attribute__((noinline))
#endif

inline float clampf (float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }
// exact float change test without -Wfloat-equal noise
inline bool differs (float a, float b) { return a < b || a > b; }
inline bool nonZero (float a) { return a < 0.0f || a > 0.0f; }
inline float dbToGain (float db) { return std::pow (10.0f, db * 0.05f); }

// 2^x, relative error below 2e-7 (0.0004 cent) for |x| < 120
inline float fastExp2 (float x)
{
    x = clampf (x, -120.0f, 120.0f);
    const float fi = std::floor (x + 0.5f);
    const float f = x - fi;                      // -0.5 .. 0.5
    const float p = 1.0f + f * (0.69314718056f + f * (0.24022650695f + f * (0.05550410866f
                    + f * (0.00961812911f + f * (0.00133335581f + f * 0.00015403530f)))));
    int32_t bits;
    std::memcpy (&bits, &p, sizeof (bits));
    bits += (int32_t) fi * (1 << 23);
    float r;
    std::memcpy (&r, &bits, sizeof (r));
    return r;
}

inline float noteToHz (float note) { return 440.0f * fastExp2 ((note - 69.0f) * (1.0f / 12.0f)); }

// Pade-style tanh, accurate to ~1e-3 in [-3, 3] and saturating cleanly outside.
inline float fastTanh (float x)
{
    if (x > 4.97f)  return 1.0f;
    if (x < -4.97f) return -1.0f;
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

// Small fast RNG (xorshift32)
struct Rng
{
    uint32_t s = 0x12345678u;
    explicit Rng (uint32_t seed = 0x12345678u) : s (seed ? seed : 1u) {}
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float uni()     { return (float) (next() >> 8) * (1.0f / 16777216.0f); }   // [0,1)
    float bi()      { return uni() * 2.0f - 1.0f; }                             // [-1,1)
};

// One-pole parameter smoother (the coefficient is passed per call, so it works at any update rate)
struct Smooth
{
    float cur = 0.0f, tgt = 0.0f;
    void  set (float t)        { tgt = t; }
    void  snap()               { cur = tgt; }
    float next (float coef)    { cur = tgt + (cur - tgt) * coef; if (std::abs (cur - tgt) < 1.0e-7f) cur = tgt; return cur; }
};

//==============================================================================
// 2.1 appends a sine and eight built-in wavetables (choice lists are append-only)
enum class Wave { Triangle, Shark, Saw, Square, WidePulse, NarrowPulse,
                  Sine, WtAnalog, WtVocal, WtDigital, WtOrgan, WtGlass, WtPwm, WtReed, WtChip, count };
inline bool isTableWave (int w) { return w >= (int) Wave::Sine && w < (int) Wave::count; }
enum class Mode { Poly, Mono, Unison, Para };
enum class LfoWave { Triangle, Square, Saw, Ramp, SampleHold, Smooth, Sine };
enum class FilterType { Ladder24, Ladder18, Ladder12, Sem, SemBand };
enum class OscPhase { Auto, Free, Random, Reset };

// modulation matrix (the order is the order of the choice lists: append only)
enum ModSrc
{
    SrcNone, SrcLfo1, SrcLfo2, SrcFiltEnv, SrcAmpEnv, SrcModEnv, SrcVelocity, SrcWheel, SrcAftertouch,
    SrcKey, SrcRandom, SrcBend, SrcUniIndex, SrcMacro1, SrcMacro2, SrcMacro3, SrcMacro4,
    SrcNoise,                                        // 2.1: smooth per-note random ("breath")
    kNumSrc
};
enum ModDst
{
    DstNone, DstPitch, DstOsc1Pitch, DstOsc2Pitch, DstOsc3Pitch, DstOsc4Pitch,
    DstOsc1Level, DstOsc2Level, DstOsc3Level, DstOsc4Level, DstPw, DstCutoff, DstReso, DstMorph,
    DstAmp, DstPan, DstLfo1Rate, DstLfo2Rate, DstDrive, DstNoise, DstUniDetune, DstFm, DstEcho, DstReverb,
    // 2.1
    DstWtPos, DstFm2, DstRing, DstNoiseTone, DstLfo1Depth, DstLfo2Depth,
    kNumDst
};
inline bool isUnipolarSource (int s)
{
    return s == SrcFiltEnv || s == SrcAmpEnv || s == SrcModEnv || s == SrcVelocity || s == SrcWheel
        || s == SrcAftertouch || (s >= SrcMacro1 && s <= SrcMacro4);
}

constexpr int kNumModSlots = 8;
constexpr int kMaxUnison = 8;

struct ModSlot { int src = SrcNone; int dst = DstNone; float amount = 0.0f; };   // amount -1..1

struct OscParams
{
    int   wave   = (int) Wave::Saw;
    int   range  = 3;          // 0 = LO, 1 = 32', 2 = 16', 3 = 8', 4 = 4', 5 = 2'
    float tune   = 0.0f;       // semitones (+/-)
    float level  = 0.0f;       // 0..1 pot position (the engine squares it: audio-taper mixer pot)
};

struct Params
{
    int   mode = (int) Mode::Poly;
    float glideSec = 0.0f;
    bool  legato = false;      // glide / no envelope retrigger only when notes overlap
    float bendRange = 2.0f;    // semitones
    float masterTune = 0.0f;   // cents
    int   transpose = 0;       // semitones

    std::array<OscParams, 4> osc;
    float noise = 0.0f;        // 0..1 pot position (squared in the engine)
    bool  pinkNoise = false;
    float mixDrive = 0.0f;     // 0..1 mixer overdrive

    float cutoffHz = 2000.0f;
    float reso = 0.2f;         // 0..1 (the ladder self-oscillates near 0.86)
    float envAmount = 0.4f;    // -1..1  (+/- 6 octaves)
    float keyTrack = 0.5f;     // 0..1
    float velToFilter = 0.3f;  // 0..1

    float fA = 0.005f, fD = 0.4f, fS = 0.3f, fR = 0.3f;
    float aA = 0.003f, aD = 0.3f, aS = 0.8f, aR = 0.25f;
    float velToAmp = 0.5f;

    int   lfoWave = 0;
    float lfoRateHz = 5.0f;
    float lfoPitch = 0.0f;     // semitones of vibrato
    float lfoFilter = 0.0f;    // octaves
    float lfoPw = 0.0f;        // 0..1
    float lfoAmp = 0.0f;       // 0..1
    float wheelDepth = 1.0f;   // 0 = LFO always full, 1 = mod wheel scales LFO 0..full
    float atFilter = 0.0f;     // aftertouch -> filter (octaves, 0..3)

    float analog = 0.35f;      // drift / component tolerance
    float uniDetune = 0.2f;    // 0..1 (UNISON mode: 0..50 cents per side; super unison: non-linear, up to 90 cents in total)
    float width = 0.6f;        // stereo spread of unison / poly voices

    bool  distOn = false;
    float distDrive = 0.5f, distTone = 0.5f, distLevel = 0.5f;

    int   chorusMode = 0;
    float chorusMix = 0.5f;

    float volumeDb = -6.0f;

    // ---- 2.0
    int   uniCount = 1;        // super unison: oscillator sets per note (POLY and MONO)
    float uniBlend = 0.7f;     // 0 = centre voice only .. 1 = side voices as loud as the centre
    int   oscPhase = (int) OscPhase::Auto;
    int   polyphony = 8;
    int   filterType = (int) FilterType::Ladder24;
    float filterMorph = 0.0f;  // SEM: 0 LP, 0.5 notch, 1 HP
    float preHpfHz = 20.0f;    // pre-filter high-pass (20 = off)
    bool  sync = false;        // osc 2 hard-synced to osc 1
    float fmAmount = 0.0f;     // osc 1 -> osc 2 FM, 0..1
    int   fmMode = 0;          // 0 linear (through zero), 1 exponential
    float lfoDelaySec = 0.0f;  // LFO 1 fade-in after each note
    bool  lfoRetrig = false;   // LFO 1 restarts with the first key (and every non-legato key in MONO / UNISON)
    int   lfo2Wave = 0;
    float lfo2RateHz = 2.0f;
    float mA = 0.01f, mD = 0.5f, mS = 0.0f, mR = 0.5f;   // mod envelope
    std::array<ModSlot, kNumModSlots> mod {};
    std::array<float, 4> macro {};
    float chorusHiss = 0.0f;   // vintage chorus modes only

    // ---- 2.1 (every default keeps the 2.0 sound)
    float wtPos = 0.0f;        // wavetable position 0..1 (all wavetable oscillators)
    float noiseTone = 0.0f;    // -1 dark (low-pass) .. 0 flat .. +1 thin (high-pass)
    float ring = 0.0f;         // osc 2 ring-modulated by osc 1, 0..1
    int   fmRatio = 0;         // 0 = osc 1 is the modulator (2.0); else a built-in sine at a fixed ratio of osc 2
    float fmFeedback = 0.0f;   // ratio mode: modulator self-feedback 0..1
    float fmEnvAmt = 0.0f;     // FM envelope -> FM 1>2 amount
    float fmDecay = 0.6f;      // FM envelope decay (s)
    float fmVel = 0.0f;        // velocity -> FM amounts (both pairs)
    float fm2Amount = 0.0f;    // FM 3>4
    int   fm2Ratio = 0;        // 0 = osc 3 is the modulator
    float fm2EnvAmt = 0.0f;
    float fm2Decay = 0.3f;
};

// FM ratio choices (modulator : carrier frequency). Index 0 = the oscillator itself is the modulator.
constexpr int kNumFmRatios = 16;
inline float fmRatioValue (int i)
{
    static const float r[kNumFmRatios] = { 0.0f, 0.5f, 1.0f, 1.5f, 2.0f, 3.0f, 3.5f, 4.0f, 5.0f, 7.0f, 9.0f, 14.0f,
                                           1.41421356f, 2.76f, 5.4f, 11.0f };
    return r[std::max (0, std::min (kNumFmRatios - 1, i))];
}

//==============================================================================
// Band-limited step (BLEP) and ramp (BLAMP) residual tables.
// A Kaiser-windowed sinc (cutoff 0.16 of the internal rate, about 28-30 kHz, 32 taps) is integrated once for the step residual
// and twice for the ramp residual. Applied with linear phase (every oscillator is delayed by kZ samples), this
// keeps aliasing far below -100 dB in the audible band at the 4x internal rate.
struct BlepTables
{
    static constexpr int kZ = 16;              // half length in samples
    static constexpr int kP = 256;             // table phases per sample
    static constexpr int kLen = 2 * kZ * kP + 1;
    std::vector<float> step, ramp;

    BlepTables()
    {
        const double fc = 0.16, beta = 9.0;
        auto bessel0 = [] (double x) { double s = 1, t = 1; for (int k = 1; k < 40; ++k) { t *= (x / (2.0 * k)) * (x / (2.0 * k)); s += t; } return s; };
        std::vector<double> h ((size_t) kLen);
        const double i0b = bessel0 (beta);
        for (int i = 0; i < kLen; ++i)
        {
            const double t = (double) (i - kZ * kP) / kP;                // samples
            const double x = 2.0 * fc * t;
            const double sinc = std::abs (x) < 1e-12 ? 1.0 : std::sin (3.14159265358979323846 * x) / (3.14159265358979323846 * x);
            const double r = t / kZ;
            const double win = std::abs (r) >= 1.0 ? 0.0 : bessel0 (beta * std::sqrt (1.0 - r * r)) / i0b;
            h[(size_t) i] = 2.0 * fc * sinc * win;
        }
        // integrate (trapezoid) -> band-limited step, normalised to end at exactly 1.
        // 'step' stores the continuous band-limited step itself (the naive jump is subtracted at lookup time,
        // on the correct side of the event); 'ramp' stores the band-limited ramp minus the naive ramp, which is
        // continuous and so safe to interpolate.
        std::vector<double> cum ((size_t) kLen, 0.0);
        for (int i = 1; i < kLen; ++i) cum[(size_t) i] = cum[(size_t) (i - 1)] + 0.5 * (h[(size_t) i] + h[(size_t) (i - 1)]) / kP;
        const double total = cum[(size_t) (kLen - 1)];
        step.resize ((size_t) kLen); ramp.resize ((size_t) kLen);
        double blr = 0.0, prevBl = 0.0;
        for (int i = 0; i < kLen; ++i)
        {
            const double t = (double) (i - kZ * kP) / kP;
            const double bl = cum[(size_t) i] / total;
            if (i > 0) blr += 0.5 * (bl + prevBl) / kP;
            prevBl = bl;
            step[(size_t) i] = (float) bl;
            ramp[(size_t) i] = (float) (blr - (t > 0.0 ? t : 0.0));
        }
        // remove the tiny numerical end offset so the ramp residual is exactly 0 at both ends
        const float endOff = ramp[(size_t) (kLen - 1)];
        for (int i = 0; i < kLen; ++i)
            ramp[(size_t) i] -= endOff * (float) i / (float) (kLen - 1);
    }

    static const BlepTables& get() { static const BlepTables t; return t; }

    static float lookup (const std::vector<float>& tab, float t)       // t in samples, -kZ..kZ
    {
        const float pos = (t + (float) kZ) * (float) kP;
        if (pos <= 0.0f || pos >= (float) (kLen - 1)) return 0.0f;
        const int i = (int) pos;
        const float f = pos - (float) i;
        return tab[(size_t) i] + f * (tab[(size_t) (i + 1)] - tab[(size_t) i]);
    }
};

//==============================================================================
// Band-limited oscillator. The phase may run forwards or backwards (through-zero FM) and can be hard-reset
// at a fractional position inside a sample (sync); every jump of the value gets a BLEP and every corner of
// the slope a BLAMP, placed at its exact sub-sample time.
class Oscillator
{
public:
    Oscillator() : tabs (&BlepTables::get()) {}

    void  setPhase (float p) { phase = p - std::floor (p); }
    float getPhase() const   { return phase; }
    void  resetBuffers()     { naiveRing.fill (0.0f); acc.fill (0.0f); }

    // samples since this oscillator wrapped forwards inside the last processed sample, or -1 (sync master)
    float wrapFrac = -1.0f;

    // dt = frequency / sampleRate (cycles per sample; negative = backwards), pw = pulse width 0.05..0.95,
    // syncFrac >= 0: hard-reset the phase 'syncFrac' samples before the current sample.
    // Output is delayed by BlepTables::kZ samples (the same for every oscillator, so it is just latency).
    enum Kind { kSaw, kPulse, kTri, kTable };
    // d = pulse width / triangle peak position. kTable: up to 4 band-limited table rows (two frames x two
    // mip levels) mixed with the weights w; the table itself is already band-limited, so only a hard-sync
    // reset needs a BLEP / BLAMP.
    struct Shape
    {
        Kind kind; float d; float up; float down;
        int nt = 0;
        std::array<const float*, 4> t {};
        std::array<float, 4> w {};
    };

    float process (Wave w, float dt, float pw, float syncFrac = -1.0f) { return process (shapeOf (w, pw), dt, syncFrac); }

    float process (const Shape& sh, float dt, float syncFrac = -1.0f)
    {
        // fast path: moving forwards and no edge inside this sample (the usual case)
        if (syncFrac < 0.0f && dt > 1.0e-7f && dt <= 0.45f)
        {
            const float p = phase + dt;
            if (p < 1.0f && (sh.kind == kSaw || ! (phase < sh.d && p >= sh.d)))
            {
                phase = p;
                wrapFrac = -1.0f;
                return output (value (sh, p));
            }
        }
        stepCore (sh, dt, syncFrac);
        return output (value (sh, phase));
    }

    // a wave change crossfades over a few ms: both shapes run on the same phase, the edges of each are
    // weighted like its share of the output, so the result is the crossfade of two band-limited oscillators
    float processXfade (const Shape& from, const Shape& to, float w, float dt, float syncFrac = -1.0f)
    {
        const float start = phase;
        edgeGain = 1.0f - w;
        stepCore (from, dt, syncFrac);
        phase = start;
        edgeGain = w;
        stepCore (to, dt, syncFrac);
        edgeGain = 1.0f;
        return output ((1.0f - w) * value (from, phase) + w * value (to, phase));
    }

    VSYNTH_NOINLINE static float tableValue (const Shape& s, float p)
    {
        constexpr int N = WavetableBank::kSize;
        const float idx = p * (float) N;
        int i = (int) idx;
        i = i < 0 ? 0 : (i > N - 1 ? N - 1 : i);
        const float fr = idx - (float) i;
        float y = 0.0f;
        for (int k = 0; k < s.nt; ++k)
        {
            const float* t = s.t[(size_t) k];
            y += s.w[(size_t) k] * (t[i] + fr * (t[i + 1] - t[i]));
        }
        return y;
    }

private:
    void stepCore (const Shape& sh, float dt, float syncFrac)
    {
        dt = clampf (dt, -0.45f, 0.45f);
        if (std::abs (dt) < 1.0e-7f) dt = 1.0e-7f;
        wrapFrac = -1.0f;

        if (syncFrac < 0.0f)
            advance (sh, dt, 1.0f, 0.0f);
        else
        {
            syncFrac = clampf (syncFrac, 0.0f, 0.99999f);
            advance (sh, dt, 1.0f - syncFrac, syncFrac);
            // hard reset to phase 0 at the sync instant
            const float jump = value (sh, 0.0f) - value (sh, phase);
            if (nonZero (jump)) addStep (jump, syncFrac);
            if (sh.kind == kTri)
            {
                const float ds = (sh.up - slope (sh, phase)) * dt;
                if (nonZero (ds)) addRamp (ds, syncFrac);
            }
            else if (sh.kind == kTable)
            {
                const float ds = (tableSlope (sh, 0.0f) - tableSlope (sh, phase)) * dt;
                if (nonZero (ds)) addRamp (ds, syncFrac);
            }
            phase = 0.0f;
            advance (sh, dt, syncFrac, 0.0f);
        }
    }

    // slope of a table shape, per cycle
    static float tableSlope (const Shape& s, float p)
    {
        constexpr int N = WavetableBank::kSize;
        int i = (int) (p * (float) N);
        i = i < 0 ? 0 : (i > N - 1 ? N - 1 : i);
        float d = 0.0f;
        for (int k = 0; k < s.nt; ++k) d += s.w[(size_t) k] * (s.t[(size_t) k][i + 1] - s.t[(size_t) k][i]);
        return d * (float) N;
    }

public:
    static Shape shapeOf (Wave w, float pw)
    {
        switch (w)
        {
            case Wave::Square:      return { kPulse, clampf (pw, 0.02f, 0.98f), 0, 0 };
            case Wave::WidePulse:   return { kPulse, clampf (pw * 0.62f, 0.02f, 0.98f), 0, 0 };
            case Wave::NarrowPulse: return { kPulse, clampf (pw * 0.22f, 0.02f, 0.98f), 0, 0 };
            // variable-slope triangle: rises for 'k' of the cycle, falls for the rest.
            // Triangle k = 0.5, Shark k = 0.84 (a bright half-saw, half-triangle shape)
            case Wave::Triangle:    return { kTri, 0.5f, 2.0f / 0.5f, -2.0f / 0.5f };
            case Wave::Shark:       return { kTri, 0.84f, 2.0f / 0.84f, -2.0f / 0.16f };
            case Wave::Saw: case Wave::Sine: case Wave::WtAnalog: case Wave::WtVocal: case Wave::WtDigital: case Wave::WtOrgan:
            case Wave::WtGlass: case Wave::WtPwm: case Wave::WtReed: case Wave::WtChip: case Wave::count:
            default: return { kSaw, 1.0f, 0, 0 };
        }
    }

    // wavetable waves: the frame pair for the position and the mip-level pair for the (highest) increment
    static Shape tableShape (int wave, float pos, float dtAbs)
    {
        const auto& bank = WavetableBank::get();
        const int table = std::max (0, std::min ((int) WavetableBank::kNumTables - 1, wave - (int) Wave::Sine));
        Shape s { kTable, 2.0f, 0.0f, 0.0f };
        const int nf = bank.numFrames (table);
        const float fp = clampf (pos, 0.0f, 1.0f) * (float) (nf - 1);
        int f0 = (int) fp;
        float wf = fp - (float) f0;
        if (f0 >= nf - 1) { f0 = nf - 1; wf = 0.0f; }
        int lv = 0;
        float wl = 0.0f;                         // weight of the next richer level (lv - 1)
        if (table != WavetableBank::Sine && dtAbs > 1.0e-9f)
        {
            const float lf = std::log2 ((float) WavetableBank::kMaxHarmonics * dtAbs / WavetableBank::kTopNorm);
            if (lf > 0.0f)
            {
                lv = (int) std::ceil (lf);
                wl = (float) lv - lf;
                if (lv > WavetableBank::kLevels - 1) { lv = WavetableBank::kLevels - 1; wl = 0.0f; }
            }
        }
        auto add = [&s, &bank, table] (int f, int l, float w)
        {
            if (w <= 1.0e-6f) return;
            s.t[(size_t) s.nt] = bank.row (table, f, l);
            s.w[(size_t) s.nt] = w;
            ++s.nt;
        };
        add (f0, lv, (1.0f - wf) * (1.0f - wl));
        if (wf > 0.0f) add (f0 + 1, lv, wf * (1.0f - wl));
        if (wl > 0.0f)
        {
            add (f0, lv - 1, (1.0f - wf) * wl);
            if (wf > 0.0f) add (f0 + 1, lv - 1, wf * wl);
        }
        if (s.nt == 0) add (f0, lv, 1.0f);
        return s;
    }

    static Shape makeShape (int wave, float pw, float dtAbs, float pos)
    {
        if (isTableWave (wave)) return tableShape (wave, pos, dtAbs);
        return shapeOf ((Wave) std::max (0, std::min ((int) Wave::NarrowPulse, wave)), pw);
    }

private:
    // linear-phase output: the naive wave delayed by kZ plus the accumulated residuals
    float output (float naive)
    {
        constexpr int Z = BlepTables::kZ;
        const int outIdx = (n - Z) & kMask;
        const float y = naiveRing[(size_t) outIdx] + acc[(size_t) outIdx];
        naiveRing[(size_t) (n & kMask)] = naive;
        acc[(size_t) outIdx] = 0.0f;
        ++n;
        return y;
    }

    static float value (const Shape& s, float p)
    {
        switch (s.kind)
        {
            case kSaw:   return 2.0f * p - 1.0f;
            case kPulse: return p < s.d ? 1.0f : -1.0f;
            case kTable: return tableValue (s, p);
            case kTri: default: return p < s.d ? -1.0f + s.up * p : 1.0f + s.down * (p - s.d);
        }
    }
    static float slope (const Shape& s, float p) { return p < s.d ? s.up : s.down; }   // triangles, per cycle

    // move the phase by dt * portion samples. An event 'x' samples before the end of this segment happened
    // x + tailBase samples before the current output sample.
    void advance (const Shape& sh, float dt, float portion, float tailBase)
    {
        const float p = phase;
        float target = p + dt * portion;
        const bool edged = sh.kind == kPulse || sh.kind == kTri;
        if (dt > 0.0f)
        {
            if (target >= 1.0f)
            {
                target -= 1.0f;
                const float tailWrap = target / dt + tailBase;
                if (edged && p < sh.d) internalEdge (sh, dt, (1.0f - sh.d) / dt + tailWrap, true);
                wrapEdge (sh, dt, tailWrap, true);
                wrapFrac = tailWrap;
                if (edged && target >= sh.d) internalEdge (sh, dt, (target - sh.d) / dt + tailBase, true);
            }
            else if (edged && p < sh.d && target >= sh.d)
                internalEdge (sh, dt, (target - sh.d) / dt + tailBase, true);
        }
        else
        {
            const float adt = -dt;
            if (target < 0.0f)
            {
                const float under = target;          // below 0
                target += 1.0f;
                if (edged && p > sh.d) internalEdge (sh, dt, (sh.d - under) / adt + tailBase, false);
                wrapEdge (sh, dt, -under / adt + tailBase, false);
                if (edged && target < sh.d) internalEdge (sh, dt, (sh.d - target) / adt + tailBase, false);
                if (target >= 1.0f) target = 0.0f;
            }
            else if (edged && p > sh.d && target <= sh.d)
                internalEdge (sh, dt, (sh.d - target) / adt + tailBase, false);
        }
        phase = target;
    }

    // the wrap point (phase 1 -> 0 forwards)
    void wrapEdge (const Shape& sh, float dt, float frac, bool forwards)
    {
        switch (sh.kind)
        {
            case kSaw:   addStep (forwards ? -2.0f : 2.0f, frac); break;
            case kPulse: addStep (forwards ? 2.0f : -2.0f, frac); break;
            case kTable: break;                   // tables are continuous across the wrap
            case kTri: default: addRamp ((sh.up - sh.down) * std::abs (dt), frac); break;
        }
    }

    // the pulse falling edge / the triangle peak
    void internalEdge (const Shape& sh, float dt, float frac, bool forwards)
    {
        if (sh.kind == kPulse) addStep (forwards ? -2.0f : 2.0f, frac);
        else                   addRamp ((sh.down - sh.up) * std::abs (dt), frac);
    }

    static constexpr int kRing = 64;           // >= 2 * kZ + 2, power of two
    static constexpr int kMask = kRing - 1;

    // a discontinuity happened 'frac' samples before the current sample n
    void addStep (float amp, float frac)
    {
        constexpr int Z = BlepTables::kZ;
        amp *= edgeGain;
        frac = clampf (frac, 0.0f, 0.99999f);
        // sample m sees the event at relative time (m - n) + frac; the naive waveform already holds the jump
        // for m >= n, so the residual is the band-limited step minus 1 there and the step itself before.
        for (int j = -Z; j <= Z; ++j)
        {
            const float rel = (float) j + frac;
            float r = BlepTables::lookup (tabs->step, rel);
            if (j >= 0) r = (rel >= (float) Z) ? 0.0f : r - 1.0f;
            acc[(size_t) ((n + j) & kMask)] += amp * r;
        }
    }

    void addRamp (float amp, float frac)
    {
        constexpr int Z = BlepTables::kZ;
        amp *= edgeGain;
        frac = clampf (frac, 0.0f, 0.99999f);
        for (int j = -Z; j <= Z; ++j)
            acc[(size_t) ((n + j) & kMask)] += amp * BlepTables::lookup (tabs->ramp, (float) j + frac);
    }

    const BlepTables* tabs;
    float phase = 0.0f;
    float edgeGain = 1.0f;
    int n = 0;
    std::array<float, kRing> naiveRing {};
    std::array<float, kRing> acc {};
};

//==============================================================================
// Analog-style envelope: RC charge curves. Attack aims above 1.0 (like a real 555/RC envelope) so it
// sounds punchy and hits the top in the set time; decay and release are exponential.
// A retrigger continues from the current level (no jump to zero), so legato and fast repeats stay smooth.
class Envelope
{
public:
    enum Stage { Idle, Attack, Decay, Sustain, Release };

    void setSampleRate (float sr) { fs = sr; }

    void set (float a, float d, float s, float r)
    {
        sustain = clampf (s, 0.0f, 1.0f);
        // attack: overshoot target 1.25, coefficient so 1.0 is reached in 'a' seconds
        attackCoef  = std::exp (-std::log (1.25f / 0.25f) / (std::max (a, 0.0005f) * fs));
        decayCoef   = std::exp (-4.6f / (std::max (d, 0.001f) * fs));     // ~99% in d seconds
        releaseCoef = std::exp (-4.6f / (std::max (r, 0.001f) * fs));
    }

    void gate (bool on, bool retrigger = true)
    {
        if (on)
        {
            if (retrigger || stage == Idle || stage == Release) stage = Attack;
        }
        else if (stage != Idle)
            stage = Release;
    }

    void kill() { stage = Idle; value = 0.0f; }

    float process()
    {
        switch (stage)
        {
            case Attack:
                value = 1.25f + (value - 1.25f) * attackCoef;
                if (value >= 1.0f) { value = 1.0f; stage = Decay; }
                break;
            case Decay:
                value = sustain + (value - sustain) * decayCoef;
                if (std::abs (value - sustain) < 1.0e-4f) { value = sustain; stage = Sustain; }
                break;
            case Sustain:
                value = sustain;
                break;
            case Release:
                value *= releaseCoef;
                if (value < 1.0e-5f) { value = 0.0f; stage = Idle; }
                break;
            case Idle: default:
                value = 0.0f;
                break;
        }
        return value;
    }

    bool  isActive() const { return stage != Idle; }
    Stage getStage() const { return stage; }
    float getValue() const { return value; }

private:
    float fs = 48000.0f;
    Stage stage = Idle;
    float value = 0.0f, sustain = 0.5f;
    float attackCoef = 0.99f, decayCoef = 0.999f, releaseCoef = 0.999f;
};

//==============================================================================
// 4-pole transistor ladder, zero-delay-feedback (TPT one-pole stages).
// The feedback loop, including the tanh of the input transistor pair, is solved per sample with Newton
// iterations, so self-oscillation stays in tune (within a cent across the keyboard) and level-stable,
// and loud signals compress into the resonance the way a real ladder does.
// The 12 and 18 dB outputs are taps after stage 2 and 3 (the feedback still comes from stage 4).
class LadderFilter
{
public:
    void reset() { s[0] = s[1] = s[2] = s[3] = 0.0f; uPrev = 0.0f; y2 = y3 = y4 = 0.0f; }

    // G = g / (1 + g) with g = tan (pi fc / fs);  k: 0..4.8 (4 = self oscillation threshold)
    float process (float x, float G, float k)
    {
        // Linear ZDF solution for the loop output estimate:
        //   y4 = G^4 * u + (G^3 * b0 + G^2 * b1 + G * b2 + b3) where bi = s_i / (1+g) = s_i * (1 - G)
        const float inv = 1.0f - G;
        const float b0 = s[0] * inv, b1 = s[1] * inv, b2 = s[2] * inv, b3 = s[3] * inv;
        const float G2 = G * G, G4 = G2 * G2;
        const float S  = G2 * G * b0 + G2 * b1 + G * b2 + b3;

        // gain compensation keeps the bass from collapsing at high resonance (partial, like many ladder mods)
        const float comp = 1.0f + 0.45f * k;
        const float xin  = x * comp;

        // Solve the loop with the input transistor pair in it:  u = tanh (xin - k * (G^4 u + S))
        // Newton iterations from the previous sample's solution (converges in 2 steps at audio rates).
        const float a = xin - k * S, c = k * G4;
        float u = uPrev;
        for (int it = 0; it < 3; ++it)
        {
            const float th = fastTanh (a - c * u);
            const float f  = u - th;
            const float df = 1.0f + c * (1.0f - th * th);
            u -= f / df;
        }
        if (! (u > -10.0f && u < 10.0f)) { reset(); u = 0.0f; }    // NaN / runaway guard
        uPrev = u;

        // run the 4 stages with the saturated input
        const float y1 = stage (0, u, G);
        y2 = stage (1, y1, G);
        y3 = stage (2, y2, G);
        y4 = stage (3, y3, G);
        return y4;
    }

    float tap12() const { return y2; }
    float tap18() const { return y3; }
    float tap24() const { return y4; }

    // The same filter for 4 independent lanes (notes / channels) in lock-step: the Newton solver is a long
    // chain of divisions, and four interleaved chains run about 3-4x faster than one after the other.
    // f[l] == nullptr marks an unused lane. x, G: n samples per lane; outputs the 24 / 18 / 12 dB taps.
    static void processLanes (LadderFilter* const* f, const float* k, int n,
                              const float (*x)[8], const float (*G)[8], float (*o24)[8], float (*o18)[8], float (*o12)[8])
    {
        constexpr int W = 4;
        float s0[W], s1[W], s2[W], s3[W], up[W], kk[W], comp[W];
        for (int l = 0; l < W; ++l)
        {
            const LadderFilter* fl = f[l];
            s0[l] = fl ? fl->s[0] : 0.0f; s1[l] = fl ? fl->s[1] : 0.0f; s2[l] = fl ? fl->s[2] : 0.0f; s3[l] = fl ? fl->s[3] : 0.0f;
            up[l] = fl ? fl->uPrev : 0.0f;
            kk[l] = fl ? k[l] : 0.0f;
            comp[l] = 1.0f + 0.45f * kk[l];
        }
        // Newton iterations: the loop gain c = k * G^4 decides how much the solution can move per sample.
        // With a small loop gain (low cutoff or little resonance) one or two steps from the previous solution
        // already land within float precision of the three-step result (see Tests/EngineTests.cpp).
        float cMax = 0.0f;
        for (int l = 0; l < W; ++l)
            if (f[l] != nullptr)
                for (int j = 0; j < n; j += std::max (1, n - 1))
                {
                    const float g2 = G[l][j] * G[l][j];
                    cMax = std::max (cMax, kk[l] * g2 * g2);
                }
        const int iterations = cMax < 1.0e-5f ? 1 : (cMax < 2.0e-3f ? 2 : 3);

        for (int j = 0; j < n; ++j)
        {
            float a[W], c[W], u[W], g[W];
            for (int l = 0; l < W; ++l)
            {
                g[l] = f[l] ? G[l][j] : 0.5f;
                const float inv = 1.0f - g[l];
                const float G2 = g[l] * g[l], G4 = G2 * G2;
                const float S = (G2 * g[l] * s0[l] + G2 * s1[l] + g[l] * s2[l] + s3[l]) * inv;
                const float xin = (f[l] ? x[l][j] : 0.0f) * comp[l];
                a[l] = xin - kk[l] * S;
                c[l] = kk[l] * G4;
                u[l] = up[l];
            }
            for (int it = 0; it < iterations; ++it)
                for (int l = 0; l < W; ++l)
                {
                    const float th = fastTanh (a[l] - c[l] * u[l]);
                    const float fv = u[l] - th;
                    const float df = 1.0f + c[l] * (1.0f - th * th);
                    u[l] -= fv / df;
                }
            for (int l = 0; l < W; ++l)
            {
                float uu = u[l];
                if (! (uu > -10.0f && uu < 10.0f)) { uu = 0.0f; s0[l] = s1[l] = s2[l] = s3[l] = 0.0f; }
                up[l] = uu;
                const float gl = g[l];
                float yv = (uu - s0[l]) * gl;    const float y1 = yv + s0[l]; s0[l] = y1 + yv;
                yv = (y1 - s1[l]) * gl;          const float y2v = yv + s1[l]; s1[l] = y2v + yv;
                yv = (y2v - s2[l]) * gl;         const float y3v = yv + s2[l]; s2[l] = y3v + yv;
                yv = (y3v - s3[l]) * gl;         const float y4v = yv + s3[l]; s3[l] = y4v + yv;
                o24[l][j] = y4v; o18[l][j] = y3v; o12[l][j] = y2v;
            }
        }
        for (int l = 0; l < W; ++l)
            if (LadderFilter* fl = f[l])
            {
                fl->s[0] = s0[l]; fl->s[1] = s1[l]; fl->s[2] = s2[l]; fl->s[3] = s3[l]; fl->uPrev = up[l];
                if (n > 0) { fl->y4 = o24[l][n - 1]; fl->y3 = o18[l][n - 1]; fl->y2 = o12[l][n - 1]; }
            }
    }

private:
    float stage (int i, float v, float G)
    {
        const float yv = (v - s[i]) * G;
        const float y  = yv + s[i];
        s[i] = y + yv;
        return y;
    }

    float s[4] = { 0, 0, 0, 0 };
    float uPrev = 0.0f, y2 = 0.0f, y3 = 0.0f, y4 = 0.0f;
};

//==============================================================================
// 2-pole state-variable filter (TPT), in the style of the 1970s multimode "SEM" filter: smooth 12 dB slopes,
// LP -> notch -> HP morph, or band-pass. A soft limit on the band state keeps maximum resonance bounded.
class SvfFilter
{
public:
    void reset() { s1 = s2 = 0.0f; lp = bp = hp = 0.0f; }

    // g = tan (pi fc / fs), k = 1/Q
    void process (float x, float g, float k)
    {
        const float a1 = 1.0f / (1.0f + g * (g + k));
        hp = (x - (g + k) * s1 - s2) * a1;
        const float v1 = g * hp;
        bp = v1 + s1;
        const float v2 = g * bp;
        lp = v2 + s2;
        s1 = bp + v1;
        s2 = lp + v2;
        s1 = 2.5f * fastTanh (s1 * 0.4f);
        if (! (s2 > -50.0f && s2 < 50.0f)) reset();               // NaN / runaway guard
    }

    // morph 0 = LP, 0.5 = notch (LP + HP), 1 = HP
    float morphed (float m) const { return m <= 0.5f ? lp + 2.0f * m * hp : (2.0f - 2.0f * m) * lp + hp; }
    float band (float k) const    { return bp * k; }              // unity gain at the centre

private:
    float s1 = 0.0f, s2 = 0.0f;
    float lp = 0.0f, bp = 0.0f, hp = 0.0f;
};

//==============================================================================
// Slow analog drift: band-limited random walk around 0, in -1..1 (runs at the control rate)
class Drift
{
public:
    void init (uint32_t seed, float sr, float rateHz) { rng = Rng (seed); setRate (sr, rateHz); a = b = target = 0.0f; countdown = 0; }
    void setRate (float sr, float rateHz) { fs = sr; coef = std::exp (-kTwoPi * rateHz / sr); }
    float process()
    {
        if (--countdown <= 0) { target = rng.bi(); countdown = (int) (fs * 0.05f); }
        a = target + (a - target) * coef;
        b = a + (b - a) * coef;
        return b;
    }
    float value() const { return b; }
private:
    Rng rng;
    float fs = 48000.0f, coef = 0.999f, target = 0.0f, a = 0.0f, b = 0.0f;
    int countdown = 0;
};

//==============================================================================
// Tiny TPT one-pole (used twice in series for the 12 dB pre-filter high-pass)
struct OnePole
{
    float s = 0.0f;
    float lp (float x, float G) { const float v = (x - s) * G; const float y = v + s; s = y + v; return y; }
    void  reset() { s = 0.0f; }
};

//==============================================================================
// One stacked oscillator set of a note (a "super" unison voice)
struct SubVoice
{
    std::array<Oscillator, 4> osc;
    std::array<Drift, 4> drift;
    std::array<float, 4> dt {};          // control-rate oscillator increments
    float pos = 0.0f;                    // detune position -1..1 (also the "unison index" mod source)
    float panPos = 0.0f;                 // stereo position before width
    float gain = 1.0f, gL = 0.7071f, gR = 0.7071f;
    float pw = 0.5f;
    float tolerance = 0.0f;              // static per-set tuning offset (component tolerance), -1..1
    // 2.1
    std::array<Oscillator::Shape, 4> shape {}, prevShape {};   // control-rate shapes (prev = during a wave crossfade)
    float wtPos = 0.0f;
    float modPhase[2] = { 0.0f, 0.0f };  // built-in FM modulators (ratio mode): A -> osc 2, B -> osc 4
    float fb1 = 0.0f, fb2 = 0.0f;        // modulator A feedback history
    float modPrev[2] = { 0.0f, 0.0f };   // last modulator outputs (phase modulation works on their change)
};

struct Voice
{
    // per-oscillator current note (PARA mode drives each oscillator from a different key)
    std::array<float, 4> oscNote {};     // current (glided) MIDI note per oscillator
    std::array<float, 4> oscTarget {};   // target MIDI note per oscillator
    std::array<SubVoice, kMaxUnison> sub;
    int   numSub = 1;
    LadderFilter ladder[2];
    SvfFilter    svf[2];
    OnePole      hp1[2], hp2[2];
    Envelope fenv, aenv, menv;           // filter and mod envelopes run at the control rate
    float velocity = 0.8f;
    int   note = -1;                     // the key that owns the voice (-1 = free)
    bool  gateOn = false;
    uint64_t age = 0;                    // for voice stealing
    float detuneCents = 0.0f;            // UNISON-mode offset
    float pan = 0.0f;                    // -1..1 (POLY spread / UNISON spread)
    float uniPos = 0.0f;                 // UNISON-mode voice position (mod source)
    float dcIn[2] = { 0, 0 }, dcL[2] = { 0, 0 };   // DC blocker state (mixer -> filter)
    float postDcX[2] = { 0, 0 }, postDcY[2] = { 0, 0 };   // DC blocker after the filter

    // control-rate results, interpolated per sample where it matters
    float G = 0.5f, Gstep = 0.0f;        // ladder coefficient (G = g / (1+g))
    float g = 1.0f, gstep = 0.0f;        // SVF coefficient
    float amp = 1.0f, ampStep = 0.0f;    // velocity * tremolo * modulation
    float k = 0.0f, svfK = 2.0f, lastReso = -1.0f;
    float panL = 0.7071f, panR = 0.7071f;
    std::array<float, 4> lev {};         // oscillator gains (squared pot positions incl. modulation)
    unsigned mask = 0;                   // oscillators to compute
    float noiseLev = 0.0f, mixNorm = 1.0f, preDrive = 1.0f, driveNorm = 1.0f;
    float fm = 0.0f;
    float morph = 0.0f;

    // 2.1: wave crossfades, FM operators, ring mod, noise tone, smooth noise source
    std::array<int, 4> curWave {}, prevWave {};
    std::array<float, 4> waveFade { { 1.0f, 1.0f, 1.0f, 1.0f } };
    // shapes that are the same for every unison sub-voice (no wavetable, no per-voice pulse width): computed
    // once per voice; bit o of sharedShape says osc o uses them instead of the sub-voice's own
    std::array<Oscillator::Shape, 4> vShape {}, vPrevShape {};
    unsigned sharedShape = 0;
    float fmEnvA = 0.0f, fmEnvB = 0.0f;  // FM envelopes (instant attack, exponential decay)
    float fm2 = 0.0f;                    // FM 3>4 amount 0..1 (after modulation, envelope and velocity)
    float fmIdxA = 0.0f, fmIdxB = 0.0f;  // ratio mode: modulation index x ratio (frequency deviation / carrier)
    float ring = 0.0f;
    float noiseG = 0.0f, noiseLp = 0.0f;
    int   noiseFilt = 0;                 // -1 low-pass, 0 off, +1 high-pass
    float noiseSrc = 0.0f, noiseSrcA = 0.0f, noiseSrcB = 0.0f;

    // per-note modulation state
    float lfo2Phase = 0.0f, lfo2Value = 0.0f, lfo2Sh = 0.0f, lfo2ShPrev = 0.0f, lfo2RateMul = 1.0f;
    float lfoFade = 1.0f;
    float random = 0.0f;
    float keyOct = 0.0f;

    // forced fade (voice steal / all sound off / mode change): fades out in 5 ms, then may start a pending note
    bool  fading = false;
    float fade = 1.0f;
    // a note whose envelope (or forced fade) ends keeps running, silent, up to the next control tick, so where
    // it stops never depends on how the host cut its audio blocks
    bool  tail = false;
    int   pendingNote = -1;
    float pendingVel = 0.0f;

    bool active() const { return aenv.isActive(); }
};

//==============================================================================
// Drive pedal: pre-emphasis, asymmetric diode clipping, tone (tilt low-pass), level.
// Coefficients are computed once per control step (setControls), not per sample.
class DriveStage
{
public:
    void setSampleRate (float sr) { fs = sr; hpC = std::exp (-kTwoPi * 720.0f / fs); reset(); }
    void reset() { hp = lp = lp2 = 0.0f; primed = false; }

    void setControls (float drive, float tone, float level)
    {
        gain  = 1.0f + drive * drive * 120.0f;
        // tone: 2-pole low-pass sweeping 900 Hz .. 9 kHz
        toneC = std::exp (-kTwoPi * 900.0f * std::pow (10.0f, tone) / fs);
        out   = 0.25f + level * 1.2f;
    }

    float process (float x)
    {
        if (! primed) { hp = x; primed = true; }   // switched on mid-note: start the filter where the signal is
        // pre-emphasis high-pass ~ 720 Hz on the clipped path keeps the low end tight
        hp = x + (hp - x) * hpC;                 // hp holds the low-passed signal
        const float bright = x - hp;
        const float pre = x * 0.35f + bright * 0.65f;

        float y = pre * gain;
        // asymmetric soft diode pair
        y = y > 0.0f ? fastTanh (y) : fastTanh (y * 0.8f) * 1.08f;
        y = clampf (y, -1.0f, 1.0f);

        lp  = y   + (lp  - y)   * toneC;
        lp2 = lp  + (lp2 - lp)  * toneC;
        return lp2 * out;
    }

private:
    float fs = 96000.0f, hp = 0.0f, lp = 0.0f, lp2 = 0.0f;
    float hpC = 0.95f, gain = 1.0f, toneC = 0.9f, out = 0.85f;
    bool primed = false;
};

//==============================================================================
// Bucket-brigade style stereo chorus: two modulated delay taps, band-limited (BBD clock lowpass) and
// gently compressed/saturated like an analog companded delay line.
//   modes 1-3: the 1.x chorus (I, II, I+II)
//   modes 4-6: "Vintage" I / II / I+II, after the measured values of a classic 1980s poly chorus:
//              one triangle LFO (0.513 Hz, 0.863 Hz, 9.75 Hz), delay swing 1.66-5.35 ms (I+II: 3.3-3.7 ms),
//              right channel on the inverted LFO (I+II: both the same), 12 dB low-pass before the delay,
//              wet about -1.6 dB under the dry signal, optional hiss.
class Chorus
{
public:
    void prepare (float sr)
    {
        fs = sr;
        buf.assign ((size_t) (sr * 0.05f) + 4, 0.0f);
        w = 0;
        phase = 0.0f;
        lastMode = 0; fadeOut = false; modeGain = 1.0f;
        lpC = std::exp (-kTwoPi * 9000.0f / fs);
        vlpC = std::exp (-kTwoPi * 8000.0f / fs);     // vintage: 2 poles at 8 kHz before the delay
        mixC = std::exp (-1.0f / (0.02f * fs));
        fadeStep = 1.0f / (0.01f * fs);
        reset();
        snapMix = true;
    }

    void reset()
    {
        std::fill (buf.begin(), buf.end(), 0.0f);
        inLp = outLpL = outLpR = b1 = b2 = 0.0f;
    }

    void process (float* L, float* R, int n, int mode, float mix, float hiss)
    {
        mixSm.set (clampf (mix, 0.0f, 1.0f));
        if (snapMix) { mixSm.snap(); snapMix = false; }
        if (mode != lastMode)
        {
            if (lastMode != 0) fadeOut = true;                    // fade the old mode out, then switch
            else { lastMode = mode; reset(); modeGain = 0.0f; }   // from off: fade the new mode in
        }
        if (lastMode == 0 || buf.empty()) { mixSm.snap(); return; }

        int i = 0;
        while (i < n)
        {
            const int m = lastMode;
            const bool vintage = m >= 4;
            // rate (Hz), depth (ms), centre delay (ms)
            float rate = 0.5f, depth = 1.9f, centre = 7.0f;
            if (m == 2) { rate = 0.83f; depth = 2.4f; centre = 6.0f; }
            if (m == 3) { rate = 1.0f;  depth = 1.2f; centre = 5.0f; }   // fast and shallow, both "buttons"
            if (m == 4) { rate = 0.513f; depth = 1.845f; centre = 3.505f; }
            if (m == 5) { rate = 0.863f; depth = 1.845f; centre = 3.505f; }
            if (m == 6) { rate = 9.75f;  depth = 0.2f;   centre = 3.5f; }

            const int size = (int) buf.size();
            bool switched = false;
            for (; i < n && ! switched; ++i)
            {
                const float wet = mixSm.next (mixC);
                const float inMono = 0.5f * (L[i] + R[i]);
                float x;
                if (vintage)
                {
                    b1 = inMono + (b1 - inMono) * vlpC;
                    b2 = b1 + (b2 - b1) * vlpC;
                    x = fastTanh (b2 * 1.05f) / 1.05f;
                }
                else
                {
                    // input anti-alias (BBD clock) low-pass
                    inLp = inMono + (inLp - inMono) * lpC;
                    x = fastTanh (inLp * 1.1f) / 1.1f;
                }
                buf[(size_t) w] = x;

                phase += rate / fs;
                if (phase >= 1.0f) phase -= 1.0f;
                const float tri = 4.0f * std::abs (phase - 0.5f) - 1.0f;          // -1..1
                float dL, dR;
                if (vintage)
                {
                    dL = (centre + depth * tri) * 0.001f * fs;
                    dR = (centre + depth * (m == 6 ? tri : -tri)) * 0.001f * fs;
                }
                else
                {
                    float tri2 = 0.0f;
                    if (m == 3) { float p2 = phase * 1.63f; p2 -= std::floor (p2); tri2 = (4.0f * std::abs (p2 - 0.5f) - 1.0f) * 0.4f; }
                    dL = (centre + depth * (tri + tri2)) * 0.001f * fs;
                    dR = (centre - depth * (tri - tri2)) * 0.001f * fs;
                }

                float yL = read ((float) w - dL, size);
                float yR = read ((float) w - dR, size);
                if (vintage && hiss > 0.0f)
                {
                    // BBD hiss: a little louder as the delay gets longer (slower clock)
                    const float h = hiss * 0.0035f;
                    yL += h * (0.8f + 0.1f * dL * 1000.0f / fs) * noise.bi();
                    yR += h * (0.8f + 0.1f * dR * 1000.0f / fs) * noise.bi();
                }
                outLpL = yL + (outLpL - yL) * lpC;
                outLpR = yR + (outLpR - yR) * lpC;

                const float wg = wet * modeGain;
                if (vintage)
                {
                    L[i] = L[i] * (1.0f - 0.4f * wg) + outLpL * wg * 0.83f;
                    R[i] = R[i] * (1.0f - 0.4f * wg) + outLpR * wg * 0.83f;
                }
                else
                {
                    L[i] = L[i] * (1.0f - 0.5f * wg) + outLpL * wg * 0.9f;
                    R[i] = R[i] * (1.0f - 0.5f * wg) + outLpR * wg * 0.9f;
                }
                if (++w >= size) w = 0;

                if (fadeOut)
                {
                    modeGain -= fadeStep;
                    if (modeGain <= 0.0f)
                    {
                        modeGain = 0.0f; fadeOut = false; lastMode = mode; reset();
                        if (mode == 0) { mixSm.snap(); return; }
                        switched = true;
                    }
                }
                else if (modeGain < 1.0f) modeGain = std::min (1.0f, modeGain + fadeStep);
            }
        }
    }

private:
    float read (float pos, int size) const
    {
        while (pos < 0.0f) pos += (float) size;
        const int i0 = (int) pos;
        const float f = pos - (float) i0;
        const int im1 = (i0 - 1 + size) % size, i1 = (i0 + 1) % size, i2 = (i0 + 2) % size;
        const float y0 = buf[(size_t) im1], y1 = buf[(size_t) (i0 % size)], y2 = buf[(size_t) i1], y3 = buf[(size_t) i2];
        // cubic Hermite
        const float c0 = y1, c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + c0;
    }

    float fs = 48000.0f;
    std::vector<float> buf;
    int w = 0;
    int lastMode = 0;
    bool fadeOut = false, snapMix = true;
    float modeGain = 1.0f, fadeStep = 0.002f, mixC = 0.99f;
    float phase = 0.0f, inLp = 0.0f, outLpL = 0.0f, outLpR = 0.0f;
    float b1 = 0.0f, b2 = 0.0f, lpC = 0.5f, vlpC = 0.5f;
    Smooth mixSm;
    Rng noise { 0xB00Bu };
};

//==============================================================================
class Engine
{
public:
    static constexpr int kMaxVoices = 16;   // internal voice pool (the polyphony parameter limits sounding notes)
    static constexpr int kCtrl = 8;         // control-rate divider (internal samples per control step)
    static_assert (kCtrl == 8, "LadderFilter::processLanes works on 8-sample control steps");

    // hostRate = plugin rate, oversampleFactor = internal / host rate. Allocates (chorus buffer).
    void prepare (double hostRate, int oversampleFactor)
    {
        hostFs = (float) hostRate;
        chorus.prepare (hostFs);
        rng = Rng (0xC0FFEEu);
        noiseRng = Rng (0x5EED5u);
        noteRng = Rng (0x1D0C5u);
        modNoiseRng = Rng (0x0B5E55u);
        setInternalRate (oversampleFactor);

        // the random draws for the first oscillator set of voices 0-7 come in the same order as in 1.x
        // (same start phases, drift and tolerances), so old patches start exactly as they did
        Rng extra (0xA5A5F00Du);
        for (int v = 0; v < kMaxVoices; ++v)
        {
            auto& voice = voices[(size_t) v];
            for (auto& f : voice.ladder) f.reset();
            for (auto& f : voice.svf) f.reset();
            auto& r = v < 8 ? rng : extra;
            for (int s = 0; s < kMaxUnison; ++s)
            {
                auto& sv = voice.sub[(size_t) s];
                for (int o = 0; o < 4; ++o)
                {
                    const uint32_t seed = s == 0 ? 0x9e3779b9u * (uint32_t) (v * 4 + o + 1)
                                                 : 0x7f4a7c15u * (uint32_t) ((v * kMaxUnison + s) * 4 + o + 1);
                    sv.drift[(size_t) o].init (seed, ctrlFs, 0.35f + 0.1f * (float) o);
                    sv.osc[(size_t) o].setPhase (s == 0 ? r.uni() : extra.uni());
                    sv.osc[(size_t) o].resetBuffers();
                }
                sv.tolerance = s == 0 ? 0.0f : extra.bi();
            }
            // fixed per-voice "component tolerance": a few cents and a few percent of cutoff
            tolerance[(size_t) v] = r.bi();
            cutoffTolerance[(size_t) v] = r.bi();
        }

        for (auto& d : distStage) d.reset();
        noteStackSize = 0;
        sustained.fill (false);
        sustainDown = false;
        lastPolyNote = -1;
        ctrlCountdown = 0;
        lfoPhase = 0.0f; lfoSmooth = 0.0f; lastLfo = 0.0f; shValue = shPrev = 0.0f;
        p0 = p1 = p2 = 0.0f;
        bendSm = {}; wheelSm = {}; pressSm = {};
        distDcX[0] = distDcX[1] = distDcY[0] = distDcY[1] = 0.0f;
        prevFilterType = params.filterType; filterXfade = 1.0f;
        globalDst.fill (0.0f);
        // the next setParams() snaps every smoother to its value (no fades from stale values after prepare)
        setSmoothTargets();
        snapSmoothers();
        updateCtl (false);
        needsSnap = true;
    }

    // changes the internal rate without allocating (prepare, HQ switch). Silences all voices.
    void setInternalRate (int oversampleFactor)
    {
        os = std::max (1, oversampleFactor);
        fs = hostFs * (float) os;
        ctrlFs = fs / (float) kCtrl;
        for (auto& voice : voices)
        {
            voice.aenv.setSampleRate (fs);
            voice.fenv.setSampleRate (ctrlFs);
            voice.menv.setSampleRate (ctrlFs);
            voice.aenv.kill(); voice.fenv.kill(); voice.menv.kill();
            voice.note = -1; voice.gateOn = false; voice.fading = false; voice.fade = 1.0f; voice.pendingNote = -1; voice.tail = false;
            for (auto& sv : voice.sub)
                for (int o = 0; o < 4; ++o) sv.drift[(size_t) o].setRate (ctrlFs, 0.35f + 0.1f * (float) o);
        }
        for (auto& d : distStage) d.setSampleRate (fs);
        fadeStep = 1.0f / (0.005f * fs);                         // 5 ms forced fade
        waveFadeStep = 1.0f / (0.008f * fs);                     // 8 ms wave crossfade
        noiseSrcC = 1.0f - std::exp (-kTwoPi * 12.0f / ctrlFs);  // smooth noise source
        dcCoef = std::exp (-kTwoPi * 5.0f / fs);                 // 5 Hz DC blockers
        lfoSmoothC = std::exp (-kTwoPi * 1500.0f / ctrlFs);
        ctrlSmoothC = std::exp (-1.0f / (0.015f * ctrlFs));      // 15 ms parameter smoothing
        wtSmoothC = std::exp (-1.0f / (0.04f * ctrlFs));         // 40 ms: a jump across a table morphs, never zips
        midiSmoothC = std::exp (-1.0f / (0.006f * ctrlFs));      // 6 ms pitch bend / mod wheel / pressure
        cutoffSmoothC = std::exp (-kTwoPi * 60.0f / ctrlFs);     // as in 1.x (one pole at 60 Hz)
        noteStackSize = 0;
        updateCoefficients();
        ctrlCountdown = 0;
    }

    int getOversampling() const { return os; }

    void setParams (const Params& p)
    {
        const Params old = params;
        params = p;
        params.uniCount  = std::max (1, std::min (kMaxUnison, params.uniCount));
        params.polyphony = std::max (1, std::min (kMaxVoices, params.polyphony));
        params.filterType = std::max (0, std::min (4, params.filterType));
        params.fmRatio  = std::max (0, std::min (kNumFmRatios - 1, params.fmRatio));
        params.fm2Ratio = std::max (0, std::min (kNumFmRatios - 1, params.fm2Ratio));
        for (auto& o : params.osc) o.wave = std::max (0, std::min ((int) Wave::count - 1, o.wave));
        if (old.mode != params.mode) allSoundOff();
        // envelope coefficients need exp(); only recompute them when an envelope changed
        if (differs (old.fA, p.fA) || differs (old.fD, p.fD) || differs (old.fS, p.fS) || differs (old.fR, p.fR)
            || differs (old.aA, p.aA) || differs (old.aD, p.aD) || differs (old.aS, p.aS) || differs (old.aR, p.aR)
            || differs (old.mA, p.mA) || differs (old.mD, p.mD) || differs (old.mS, p.mS) || differs (old.mR, p.mR)
            || old.mode != p.mode || needsSnap)
            updateCoefficients();
        if (params.filterType != old.filterType && ! needsSnap)
        {
            prevFilterType = old.filterType;
            filterXfade = 0.0f;
            const bool toSvf = isSvf (params.filterType), fromSvf = isSvf (old.filterType);
            if (toSvf != fromSvf)
                for (auto& v : voices)
                    for (int c = 0; c < 2; ++c) { if (toSvf) v.svf[c].reset(); else v.ladder[c].reset(); }
        }
        setSmoothTargets();
        if (needsSnap)
        {
            snapSmoothers();
            needsSnap = false;
            prevFilterType = params.filterType; filterXfade = 1.0f;
            distMix = params.distOn ? 1.0f : 0.0f;
            updateCtl (false);
        }
    }

    const Params& getParams() const { return params; }

    //--------------------------------------------------------------------------
    void noteOn (int note, float velocity)
    {
        note &= 127;
        const bool firstKey = noteStackSize == 0;
        pushNote (note);
        const auto mode = (Mode) params.mode;
        if (params.lfoRetrig && (firstKey || ((mode == Mode::Mono || mode == Mode::Unison) && ! params.legato)))
            lfoPhase = 0.0f;

        if (mode == Mode::Poly)
        {
            Voice* v = allocateVoice (note);
            if (v == nullptr) return;
            if (v->fading) { v->pendingNote = note; v->pendingVel = velocity; return; }
            const bool wasPlaying = v->active() && v->note >= 0;
            startVoice (*v, note, velocity, wasPlaying);
        }
        else if (mode == Mode::Mono || mode == Mode::Unison)
        {
            const bool overlap = noteStackSize > 1;
            const int count = mode == Mode::Unison ? 4 : 1;
            for (int i = 0; i < count; ++i)
            {
                auto& v = voices[(size_t) i];
                if (v.fading) { v.pendingNote = note; v.pendingVel = velocity; continue; }
                const bool fresh = ! v.active();
                const bool glide = params.glideSec > 0.0005f && (! params.legato || overlap) && v.active();
                setVoiceNote (v, (float) note, ! glide);
                v.note = note;
                v.velocity = velocity;
                v.gateOn = true;
                v.age = ++ageCounter;
                const bool retrig = ! (params.legato && overlap);
                if (fresh) beginFromSilence (v, mode == Mode::Mono ? params.uniCount : 1);
                if (retrig || fresh) retriggerMod (v);
                v.fenv.gate (true, retrig);
                v.aenv.gate (true, retrig);
                v.menv.gate (true, retrig);
                if (fresh) voiceControl (v, i, false);
            }
        }
        else // Para
        {
            auto& v = voices[0];
            if (v.fading) { v.pendingNote = note; v.pendingVel = velocity; return; }
            const bool overlap = noteStackSize > 1;
            const bool fresh = ! v.active();
            assignParaNotes (overlap);
            v.note = note;
            v.velocity = velocity;
            v.gateOn = true;
            v.age = ++ageCounter;
            const bool retrig = ! (params.legato && overlap);
            if (fresh) beginFromSilence (v, 1);
            if (retrig || fresh) retriggerMod (v);
            v.fenv.gate (true, retrig);
            v.aenv.gate (true, retrig);
            v.menv.gate (true, retrig);
            if (fresh) voiceControl (v, 0, false);
        }
    }

    void noteOff (int note)
    {
        note &= 127;
        removeNote (note);
        const auto mode = (Mode) params.mode;
        for (auto& v : voices) if (v.pendingNote == note && ! sustainDown) v.pendingNote = -1;

        if (sustainDown) { sustained[(size_t) note] = true; if (mode == Mode::Poly) return; }

        if (mode == Mode::Poly)
        {
            for (auto& v : voices)
                if (v.note == note && v.gateOn && ! v.fading) releaseVoice (v);
        }
        else if (mode == Mode::Mono || mode == Mode::Unison)
        {
            if (noteStackSize > 0)
            {
                // fall back to the previous held key
                const int prev = noteStack[(size_t) (noteStackSize - 1)];
                const int count = mode == Mode::Unison ? 4 : 1;
                for (int i = 0; i < count; ++i)
                {
                    auto& v = voices[(size_t) i];
                    setVoiceNote (v, (float) prev, params.glideSec <= 0.0005f);
                    v.note = prev;
                }
            }
            else if (! sustainDown)
            {
                const int count = mode == Mode::Unison ? 4 : 1;
                for (int i = 0; i < count; ++i) releaseVoice (voices[(size_t) i]);
            }
        }
        else // Para
        {
            if (noteStackSize > 0) assignParaNotes (true);
            else if (! sustainDown) releaseVoice (voices[0]);
        }
    }

    void setSustain (bool down)
    {
        if (down == sustainDown) return;
        sustainDown = down;
        if (! down)
        {
            const auto mode = (Mode) params.mode;
            if (mode == Mode::Poly)
            {
                for (auto& v : voices)
                    if (v.gateOn && v.note >= 0 && sustained[(size_t) v.note] && ! isHeld (v.note))
                        releaseVoice (v);
            }
            else if (noteStackSize == 0)
            {
                const int count = mode == Mode::Unison ? 4 : 1;
                for (int i = 0; i < count; ++i) releaseVoice (voices[(size_t) i]);
            }
            sustained.fill (false);
        }
    }

    void pitchBend (float v)  { bendSm.set (clampf (v, -1.0f, 1.0f)); }
    void modWheel (float v)   { wheelSm.set (clampf (v, 0.0f, 1.0f)); }
    void setPressure (float v){ pressSm.set (clampf (v, 0.0f, 1.0f)); }
    void resetControllers()   { bendSm.set (0.0f); wheelSm.set (0.0f); pressSm.set (0.0f); setSustain (false); }

    // all notes off (CC 123): every note goes into its release
    void allNotesOff()
    {
        noteStackSize = 0;
        sustained.fill (false);
        sustainDown = false;
        for (auto& v : voices) { v.pendingNote = -1; if (! v.fading) releaseVoice (v); v.gateOn = false; }
    }

    // all sound off (CC 120), mode change: every voice fades out within 5 ms
    void allSoundOff()
    {
        noteStackSize = 0;
        sustained.fill (false);
        for (auto& v : voices)
        {
            v.pendingNote = -1;
            v.gateOn = false;
            if (v.active()) v.fading = true;
            else v.note = -1;
        }
    }

    bool isSilent() const
    {
        for (const auto& v : voices) if (v.active()) return false;
        return true;
    }

    //--------------------------------------------------------------------------
    // Render n OVERSAMPLED samples (overwrites L/R).
    void render (float* L, float* R, int n)
    {
        int i = 0;
        while (i < n)
        {
            if (ctrlCountdown <= 0) { controlTick(); ctrlCountdown = kCtrl; }
            const int len = std::min (ctrlCountdown, n - i);
            renderAudio (L + i, R + i, len);
            i += len;
            ctrlCountdown -= len;
        }
    }

    // Host-rate effects after decimation
    void post (float* L, float* R, int n)
    {
        postChorus (L, R, n);
        postOutput (L, R, n);
    }

    // the processor runs its echo / reverb between these two
    void postChorus (float* L, float* R, int n)
    {
        chorus.process (L, R, n, params.chorusMode, params.chorusMix, params.chorusHiss);
    }

    // output gain (smoothed) and the soft safety limiter. (DC is blocked per note after the filter and after
    // the drive pedal, so nothing is left ringing at the output when the notes stop.)
    void postOutput (float* L, float* R, int n)
    {
        const float target = dbToGain (params.volumeDb);
        const float gc = std::exp (-1.0f / (0.02f * hostFs));
        if (needsSnapVolume) { volumeSm.cur = target; needsSnapVolume = false; }
        volumeSm.set (target);
        for (int i = 0; i < n; ++i)
        {
            const float gain = volumeSm.next (gc);
            L[i] = softLimit (L[i] * gain);
            R[i] = softLimit (R[i] * gain);
        }
    }

    // global modulation of the host-rate send effects (echo / reverb mix offsets, -1..1)
    float getEchoMod() const   { return globalDst[DstEcho]; }
    float getReverbMod() const { return globalDst[DstReverb]; }

    // UI helpers
    float getNoteLevel (int note) const
    {
        float lvl = 0.0f;
        for (const auto& v : voices)
            if (v.note == note) lvl = std::max (lvl, v.aenv.getValue());
        if ((Mode) params.mode == Mode::Para && voices[0].active())
            for (int i = 0; i < noteStackSize; ++i)
                if (noteStack[(size_t) i] == note) lvl = std::max (lvl, voices[0].aenv.getValue());
        return lvl;
    }

    int activeVoiceCount() const
    {
        int c = 0;
        for (const auto& v : voices) if (v.active()) ++c;
        return c;
    }

    float getLfoValue() const { return lastLfo; }
    float getFilterEnv() const { float m = 0.0f; for (const auto& v : voices) m = std::max (m, v.fenv.getValue()); return m; }
    float getAmpEnv() const    { float m = 0.0f; for (const auto& v : voices) m = std::max (m, v.aenv.getValue()); return m; }
    float getModEnv() const    { float m = 0.0f; for (const auto& v : voices) m = std::max (m, v.menv.getValue()); return m; }
    float getLfo2Value() const
    {
        const Voice* newest = nullptr;
        for (const auto& v : voices) if (v.active() && (newest == nullptr || v.age > newest->age)) newest = &v;
        return newest != nullptr ? newest->lfo2Value : 0.0f;
    }

    // super-unison detune curve: knob 0..1 -> total spread in cents (fine over most of the knob, wide near the top)
    static float superSpreadCents (float d)
    {
        d = clampf (d, 0.0f, 1.0f);
        const float d2 = d * d, d6 = d2 * d2 * d2;
        return 90.0f * (0.5f * d + 0.5f * d6);
    }

    // detune positions of N stacked sets, -1..1, unevenly spaced so that no single beat rate dominates
    static float unisonPosition (int i, int count)
    {
        if (count <= 1) return 0.0f;
        const float x = -1.0f + 2.0f * (float) i / (float) (count - 1);
        const float a = std::abs (x);
        float y = std::pow (a, 1.35f);
        if (x > 0.0f) y *= 0.97f;                    // slight asymmetry
        static const float scatter[kMaxUnison] = { 0.0f, 0.031f, -0.024f, 0.017f, -0.029f, 0.022f, -0.013f, 0.0f };
        if (a > 0.01f && a < 0.99f) y = clampf (y + scatter[i % kMaxUnison], 0.0f, 1.0f);
        return x < 0.0f ? -y : y;
    }

    // per-voice view for tests
    const Voice& getVoice (int i) const { return voices[(size_t) std::max (0, std::min (kMaxVoices - 1, i))]; }

private:
    static bool isSvf (int type) { return type == (int) FilterType::Sem || type == (int) FilterType::SemBand; }

    static float softLimit (float x)
    {
        const float t = 0.7f;
        const float a = std::abs (x);
        if (a <= t) return x;
        const float over = (a - t) / (1.0f - t);
        const float y = t + (1.0f - t) * fastTanh (over);
        return x < 0.0f ? -y : y;
    }

    void updateCoefficients()
    {
        const auto mode = (Mode) params.mode;
        static const float spread[4] = { -1.0f, 1.0f, -0.36f, 0.36f };
        for (int vi = 0; vi < kMaxVoices; ++vi)
        {
            auto& v = voices[(size_t) vi];
            v.fenv.set (params.fA, params.fD, params.fS, params.fR);
            v.aenv.set (params.aA, params.aD, params.aS, params.aR);
            v.menv.set (params.mA, params.mD, params.mS, params.mR);
            v.uniPos = mode == Mode::Unison ? spread[vi % 4] : 0.0f;
        }
    }

    //--------------------------------------------------------------------------
    struct SmoothedParams
    {
        std::array<Smooth, 4> osc;
        Smooth noise, mixDrive, reso, envAmt, keyTrack, velFilt, lfoPitch, lfoFilter, lfoPw, lfoAmp, atFilter,
               analog, uniDetune, width, uniBlend, morph, preHpf, fm, distDrive, distTone, distLevel, cutoff,
               wtPos, noiseTone, ring, fmFb, fmEnv, fm2, fm2Env;
        std::array<Smooth, kNumModSlots> amt;
        std::array<Smooth, 4> macro;
    } sm;

    void setSmoothTargets()
    {
        for (int o = 0; o < 4; ++o) sm.osc[(size_t) o].set (params.osc[(size_t) o].level);
        sm.noise.set (params.noise);        sm.mixDrive.set (params.mixDrive);   sm.reso.set (params.reso);
        sm.envAmt.set (params.envAmount);   sm.keyTrack.set (params.keyTrack);   sm.velFilt.set (params.velToFilter);
        sm.lfoPitch.set (params.lfoPitch);  sm.lfoFilter.set (params.lfoFilter); sm.lfoPw.set (params.lfoPw);
        sm.lfoAmp.set (params.lfoAmp);      sm.atFilter.set (params.atFilter);   sm.analog.set (params.analog);
        sm.uniDetune.set (params.uniDetune); sm.width.set (params.width);        sm.uniBlend.set (params.uniBlend);
        sm.morph.set (params.filterMorph);  sm.preHpf.set (std::log2 (clampf (params.preHpfHz, 20.0f, 4000.0f)));
        sm.fm.set (params.fmAmount);
        sm.distDrive.set (params.distDrive); sm.distTone.set (params.distTone);  sm.distLevel.set (params.distLevel);
        sm.cutoff.set (params.cutoffHz);
        sm.wtPos.set (params.wtPos);        sm.noiseTone.set (params.noiseTone); sm.ring.set (params.ring);
        sm.fmFb.set (params.fmFeedback);    sm.fmEnv.set (params.fmEnvAmt);      sm.fm2.set (params.fm2Amount);
        sm.fm2Env.set (params.fm2EnvAmt);
        for (int s = 0; s < kNumModSlots; ++s) sm.amt[(size_t) s].set (params.mod[(size_t) s].amount);
        for (int m = 0; m < 4; ++m) sm.macro[(size_t) m].set (params.macro[(size_t) m]);
    }

    void snapSmoothers()
    {
        for (auto& s : sm.osc) s.snap();
        for (auto* s : { &sm.noise, &sm.mixDrive, &sm.reso, &sm.envAmt, &sm.keyTrack, &sm.velFilt, &sm.lfoPitch, &sm.lfoFilter,
                         &sm.lfoPw, &sm.lfoAmp, &sm.atFilter, &sm.analog, &sm.uniDetune, &sm.width, &sm.uniBlend, &sm.morph,
                         &sm.preHpf, &sm.fm, &sm.distDrive, &sm.distTone, &sm.distLevel, &sm.cutoff,
                         &sm.wtPos, &sm.noiseTone, &sm.ring, &sm.fmFb, &sm.fmEnv, &sm.fm2, &sm.fm2Env })
            s->snap();
        for (auto& s : sm.amt) s.snap();
        for (auto& s : sm.macro) s.snap();
        bendSm.snap(); wheelSm.snap(); pressSm.snap();
        needsSnapVolume = true;
    }

    // values for the current control step
    struct Ctl
    {
        std::array<float, 4> oscLevel {}, rangeOffset {};
        std::array<Wave, 4> waves {};
        float noise = 0, mixDrive = 0, reso = 0, envOct = 0, keyTrack = 0, velFilt = 0, lfoPitch = 0, lfoFilter = 0,
              lfoPw = 0, lfoAmp = 0, atFilter = 0, analog = 0, uniDetune = 0, width = 0, uniBlend = 0, morph = 0,
              preHpfG = 0, fm = 0;
        bool  preHpfOn = false;
        float cutoffOct = 0, lfoDepth = 1, bendSemis = 0, baseTune = 0, glideCoef = 0, wheel = 0, pressure = 0, bend = 0;
        std::array<float, 4> macro {};
        int   numSlots = 0;
        std::array<ModSlot, kNumModSlots> slots {};
        std::array<bool, 4> oscLevelModulated {};
        bool  noiseModulated = false, fmModulated = false;
        // 2.1
        float wtPos = 0, noiseTone = 0, ring = 0, fmFb = 0, fmEnv = 0, fm2 = 0, fm2Env = 0;
        float ratioA = 0, ratioB = 0, fmDecayCoefA = 0, fmDecayCoefB = 0;
        bool  depthModulated = false, noiseSrcUsed = false;
    } ctl;

    // advance = false only refreshes the derived values (after a snap), without moving smoothers / LFOs
    void updateCtl (bool advance)
    {
        const float c  = advance ? ctrlSmoothC : 1.0f;
        const float cc = advance ? cutoffSmoothC : 1.0f;
        const float cm = advance ? midiSmoothC : 1.0f;
        for (int o = 0; o < 4; ++o)
        {
            ctl.oscLevel[(size_t) o] = sm.osc[(size_t) o].next (c);
            ctl.waves[(size_t) o] = (Wave) params.osc[(size_t) o].wave;
            const int r = params.osc[(size_t) o].range;
            ctl.rangeOffset[(size_t) o] = (r == 0 ? -48.0f : (float) (r - 3) * 12.0f) + params.osc[(size_t) o].tune;
        }
        ctl.noise = sm.noise.next (c);         ctl.mixDrive = sm.mixDrive.next (c);
        ctl.reso = sm.reso.next (c);           ctl.envOct = sm.envAmt.next (c) * 6.0f;
        ctl.keyTrack = sm.keyTrack.next (c);   ctl.velFilt = sm.velFilt.next (c) * 3.0f;
        ctl.lfoPitch = sm.lfoPitch.next (c);   ctl.lfoFilter = sm.lfoFilter.next (c);
        ctl.lfoPw = sm.lfoPw.next (c);         ctl.lfoAmp = sm.lfoAmp.next (c);
        ctl.atFilter = sm.atFilter.next (c);   ctl.analog = sm.analog.next (c);
        ctl.uniDetune = sm.uniDetune.next (c); ctl.width = sm.width.next (c);
        ctl.uniBlend = sm.uniBlend.next (c);   ctl.morph = sm.morph.next (c);
        const float hpOct = sm.preHpf.next (c);
        ctl.preHpfOn = hpOct > 4.358f;         // above ~20.5 Hz
        if (ctl.preHpfOn)
        {
            const float fc = std::min (std::exp2 (hpOct), fs * 0.2f);
            const float gg = std::tan (kPi * fc / fs);
            ctl.preHpfG = gg / (1.0f + gg);
        }
        ctl.fm = sm.fm.next (c);
        ctl.wtPos = sm.wtPos.next (advance ? wtSmoothC : 1.0f);       ctl.noiseTone = sm.noiseTone.next (c);
        ctl.ring = sm.ring.next (c);         ctl.fmFb = sm.fmFb.next (c);
        ctl.fmEnv = sm.fmEnv.next (c);       ctl.fm2 = sm.fm2.next (c);
        ctl.fm2Env = sm.fm2Env.next (c);
        ctl.ratioA = fmRatioValue (params.fmRatio);
        ctl.ratioB = fmRatioValue (params.fm2Ratio);
        ctl.fmDecayCoefA = std::exp (-4.6f * (float) kCtrl / (std::max (params.fmDecay, 0.002f) * fs));
        ctl.fmDecayCoefB = std::exp (-4.6f * (float) kCtrl / (std::max (params.fm2Decay, 0.002f) * fs));
        for (int m = 0; m < 4; ++m) ctl.macro[(size_t) m] = sm.macro[(size_t) m].next (c);

        // drive pedal: coefficients once per step
        const float dd = sm.distDrive.next (c), dtn = sm.distTone.next (c), dl = sm.distLevel.next (c);
        if (params.distOn || distMix > 0.0f)
            for (auto& d : distStage) d.setControls (dd, dtn, dl);

        const float cutoffHz = sm.cutoff.next (cc);
        ctl.cutoffOct = std::log2 (std::max (cutoffHz, 10.0f) / 261.63f);

        ctl.bend = bendSm.next (cm);
        ctl.wheel = wheelSm.next (cm);
        ctl.pressure = pressSm.next (cm);
        ctl.bendSemis = ctl.bend * params.bendRange;
        ctl.baseTune = params.masterTune / 100.0f + (float) params.transpose;
        ctl.lfoDepth = (1.0f - params.wheelDepth) + params.wheelDepth * ctl.wheel;
        ctl.glideCoef = params.glideSec > 0.0005f ? std::exp (-(float) kCtrl / (params.glideSec * 0.35f * fs)) : 0.0f;
        lfoFadeStep = params.lfoDelaySec > 0.001f ? (float) kCtrl / (params.lfoDelaySec * fs) : 1.0f;

        // active modulation slots
        ctl.numSlots = 0;
        ctl.oscLevelModulated.fill (false);
        ctl.noiseModulated = ctl.fmModulated = false;
        ctl.depthModulated = ctl.noiseSrcUsed = false;
        for (int s = 0; s < kNumModSlots; ++s)
        {
            const auto& ms = params.mod[(size_t) s];
            const float a = sm.amt[(size_t) s].next (c);
            if (ms.src <= SrcNone || ms.src >= kNumSrc || ms.dst <= DstNone || ms.dst >= kNumDst || std::abs (a) < 1.0e-5f) continue;
            ctl.slots[(size_t) ctl.numSlots++] = { ms.src, ms.dst, a };
            if (ms.dst >= DstOsc1Level && ms.dst <= DstOsc4Level) ctl.oscLevelModulated[(size_t) (ms.dst - DstOsc1Level)] = true;
            if (ms.dst == DstNoise) ctl.noiseModulated = true;
            if (ms.dst == DstFm) ctl.fmModulated = true;
            if (ms.dst == DstLfo1Depth || ms.dst == DstLfo2Depth) ctl.depthModulated = true;
            if (ms.src == SrcNoise) ctl.noiseSrcUsed = true;
        }

        // global destinations (LFO 1 rate, send effects): global sources and the newest note
        globalDst.fill (0.0f);
        if (ctl.numSlots > 0)
        {
            float src[kNumSrc] {};
            fillGlobalSources (src);
            for (int s = 0; s < ctl.numSlots; ++s)
            {
                const auto& sl = ctl.slots[(size_t) s];
                if (sl.dst == DstLfo1Rate || sl.dst == DstEcho || sl.dst == DstReverb)
                    globalDst[(size_t) sl.dst] += sl.amount * src[sl.src];
            }
        }

        if (! advance) return;

        // LFO 1 (global)
        {
            const float mod = globalDst[DstLfo1Rate];
            const float rate = params.lfoRateHz * (nonZero (mod) ? fastExp2 (4.0f * clampf (mod, -1.0f, 1.0f)) : 1.0f);
            lastLfo = advanceLfo (lfoPhase, lfoSmooth, shValue, shPrev, params.lfoWave, rate * (float) kCtrl / fs, rng, lfoSmoothC);
        }

        // filter-type and drive on/off crossfades (10 ms)
        const float step = (float) kCtrl / (0.01f * fs);
        if (filterXfade < 1.0f) filterXfade = std::min (1.0f, filterXfade + step);
        distMix = params.distOn ? std::min (1.0f, distMix + step) : std::max (0.0f, distMix - step);
    }

    void controlTick()
    {
        updateCtl (true);
        for (int vi = 0; vi < kMaxVoices; ++vi)
        {
            auto& v = voices[(size_t) vi];
            bool restarted = false;
            if (v.tail)
            {
                // notes that ended during the last control step: free them here, on the control grid
                if (v.fading && v.fade <= 0.0f) { finishFade (v, vi); restarted = v.active(); }
                else if (! v.aenv.isActive()) { v.note = -1; v.gateOn = false; }
                v.tail = false;
            }
            if (v.active() && ! restarted) voiceControl (v, vi, true);
        }
    }

    void fillGlobalSources (float* src) const
    {
        src[SrcNone] = 0.0f;
        src[SrcLfo1] = lastLfo;
        src[SrcWheel] = ctl.wheel;
        src[SrcAftertouch] = ctl.pressure;
        src[SrcBend] = ctl.bend;
        for (int m = 0; m < 4; ++m) src[SrcMacro1 + m] = ctl.macro[(size_t) m];
        // per-note sources: the newest note
        const Voice* newest = nullptr;
        for (const auto& v : voices) if (v.active() && (newest == nullptr || v.age > newest->age)) newest = &v;
        if (newest != nullptr)
        {
            src[SrcLfo2] = newest->lfo2Value;
            src[SrcFiltEnv] = newest->fenv.getValue();
            src[SrcAmpEnv] = newest->aenv.getValue();
            src[SrcModEnv] = newest->menv.getValue();
            src[SrcVelocity] = newest->velocity;
            src[SrcKey] = (newest->oscNote[0] - 60.0f) / 72.0f;
            src[SrcRandom] = newest->random;
            src[SrcNoise] = newest->noiseSrc;
        }
    }

    static float advanceLfo (float& phase, float& smooth, float& sh, float& shPrev, int wave, float dphase, Rng& r, float smoothC)
    {
        phase += dphase;
        bool wrapped = false;
        if (phase >= 1.0f) { phase -= std::floor (phase); wrapped = true; }
        float v = 0.0f;
        switch ((LfoWave) wave)
        {
            case LfoWave::Triangle:   v = 4.0f * std::abs (phase - 0.5f) - 1.0f; break;
            case LfoWave::Square:     v = phase < 0.5f ? 1.0f : -1.0f; break;
            case LfoWave::Saw:        v = 1.0f - 2.0f * phase; break;
            case LfoWave::Ramp:       v = 2.0f * phase - 1.0f; break;
            case LfoWave::SampleHold: if (wrapped) sh = r.bi(); v = sh; break;
            case LfoWave::Smooth:
                if (wrapped) { shPrev = sh; sh = r.bi(); }
                { const float t = phase; const float s = t * t * (3.0f - 2.0f * t); v = shPrev + (sh - shPrev) * s; }
                break;
            case LfoWave::Sine:       v = std::sin (kTwoPi * phase); break;
            default: break;
        }
        // de-click square/ramp edges a little
        smooth = v + (smooth - v) * smoothC;
        return smooth;
    }

    //--------------------------------------------------------------------------
    // Per-note control step. advance = false computes the values for a voice that just started (mid-step),
    // without moving its envelopes / glide / LFOs, and without interpolation.
    void voiceControl (Voice& v, int vi, bool advance)
    {
        const auto mode = (Mode) params.mode;

        if (advance)
            for (int o = 0; o < 4; ++o)
            {
                auto& cur = v.oscNote[(size_t) o];
                const float tgt = v.oscTarget[(size_t) o];
                cur = tgt + (cur - tgt) * ctl.glideCoef;
            }
        const float fe = advance ? v.fenv.process() : v.fenv.getValue();
        const float me = advance ? v.menv.process() : v.menv.getValue();
        if (advance)
        {
            v.lfoFade = std::min (1.0f, v.lfoFade + lfoFadeStep);
            v.lfo2Value = advanceLfo (v.lfo2Phase, v.lfo2Value, v.lfo2Sh, v.lfo2ShPrev, params.lfo2Wave,
                                      params.lfo2RateHz * v.lfo2RateMul * (float) kCtrl / fs, noteRng, lfoSmoothC);
            v.fmEnvA *= ctl.fmDecayCoefA;
            v.fmEnvB *= ctl.fmDecayCoefB;
            if (ctl.noiseSrcUsed)
            {
                // smooth random (two poles at ~12 Hz), its own generator so other random draws never move
                const float r = modNoiseRng.bi();
                v.noiseSrcA += (r - v.noiseSrcA) * noiseSrcC;
                v.noiseSrcB += (v.noiseSrcA - v.noiseSrcB) * noiseSrcC;
                v.noiseSrc = clampf (v.noiseSrcB * 40.0f, -1.0f, 1.0f);
            }
        }
        // a wave change crossfades (8 ms) in a sounding note; a note that just started takes the waves as they are
        for (int o = 0; o < 4; ++o)
        {
            const int w = (int) ctl.waves[(size_t) o];
            if (w != v.curWave[(size_t) o])
            {
                if (advance) { v.prevWave[(size_t) o] = v.curWave[(size_t) o]; v.waveFade[(size_t) o] = 0.0f; }
                v.curWave[(size_t) o] = w;
            }
        }
        const float lfo1 = lastLfo * v.lfoFade;

        // ---- modulation matrix
        float dst[kNumDst] {};
        float dstUni[kNumDst] {};
        float ampMod = 1.0f;
        float lfo1Mul = 1.0f, lfo2Mul = 1.0f;    // LFO depth destinations (multiplicative, like Amp)
        if (ctl.numSlots > 0)
        {
            float src[kNumSrc];
            src[SrcNone] = 0.0f;
            src[SrcLfo1] = lfo1;
            src[SrcLfo2] = v.lfo2Value;
            src[SrcFiltEnv] = fe;
            src[SrcAmpEnv] = v.aenv.getValue();
            src[SrcModEnv] = me;
            src[SrcVelocity] = v.velocity;
            src[SrcWheel] = ctl.wheel;
            src[SrcAftertouch] = ctl.pressure;
            src[SrcKey] = (v.oscNote[0] - 60.0f) / 72.0f;
            src[SrcRandom] = v.random;
            src[SrcBend] = ctl.bend;
            src[SrcUniIndex] = v.uniPos;
            for (int m = 0; m < 4; ++m) src[SrcMacro1 + m] = ctl.macro[(size_t) m];
            src[SrcNoise] = v.noiseSrc;
            if (ctl.depthModulated)
            {
                for (int s = 0; s < ctl.numSlots; ++s)
                {
                    const auto& sl = ctl.slots[(size_t) s];
                    if (sl.dst != DstLfo1Depth && sl.dst != DstLfo2Depth) continue;
                    const float sv = src[sl.src];
                    const float m = clampf (1.0f + sl.amount * (isUnipolarSource (sl.src) ? sv - 1.0f : sv), 0.0f, 2.0f);
                    (sl.dst == DstLfo1Depth ? lfo1Mul : lfo2Mul) *= m;
                }
                src[SrcLfo1] *= lfo1Mul;
                src[SrcLfo2] *= lfo2Mul;
            }
            for (int s = 0; s < ctl.numSlots; ++s)
            {
                const auto& sl = ctl.slots[(size_t) s];
                if (sl.dst == DstLfo1Depth || sl.dst == DstLfo2Depth) continue;
                if (sl.dst == DstAmp)
                {
                    const float sv = src[sl.src];
                    ampMod *= clampf (1.0f + sl.amount * (isUnipolarSource (sl.src) ? sv - 1.0f : sv), 0.0f, 2.0f);
                }
                else if (sl.src == SrcUniIndex && v.numSub > 1)
                    dstUni[sl.dst] += sl.amount;
                else
                    dst[sl.dst] += sl.amount * src[sl.src];
            }
        }
        if (advance) v.lfo2RateMul = nonZero (dst[DstLfo2Rate]) ? fastExp2 (4.0f * clampf (dst[DstLfo2Rate], -1.0f, 1.0f)) : 1.0f;

        // ---- levels / mixer
        float oscSum = 0.0f;
        v.mask = 0;
        for (int o = 0; o < 4; ++o)
        {
            float l = ctl.oscLevel[(size_t) o];
            if (ctl.oscLevelModulated[(size_t) o]) l = clampf (l + dst[DstOsc1Level + o], 0.0f, 1.0f);
            const float gl = l * l;
            v.lev[(size_t) o] = gl;
            oscSum += gl;
            if (gl > 1.0e-7f) v.mask |= 1u << o;
        }
        float nz = ctl.noise;
        if (ctl.noiseModulated) nz = clampf (nz + dst[DstNoise], 0.0f, 1.0f);
        v.noiseLev = nz * nz;
        oscSum += v.noiseLev * 0.7f;
        v.mixNorm = 1.0f / std::max (1.0f, 0.55f * oscSum + 0.45f);
        const float md = clampf (ctl.mixDrive + dst[DstDrive], 0.0f, 1.0f);
        v.preDrive = 1.0f + md * 5.0f;
        v.driveNorm = (1.0f + 0.25f * md) / (0.6f + 0.4f * v.preDrive);
        // FM amounts: knob + modulation + FM envelope, scaled by velocity (2.0 patches: envelope and velocity 0)
        const float velF = 1.0f - params.fmVel * (1.0f - v.velocity);
        v.fm  = clampf (ctl.fm + dst[DstFm] + ctl.fmEnv * v.fmEnvA, 0.0f, 1.0f) * velF;
        v.fm2 = clampf (ctl.fm2 + dst[DstFm2] + ctl.fm2Env * v.fmEnvB, 0.0f, 1.0f) * velF;
        v.ring = clampf (ctl.ring + dst[DstRing], 0.0f, 1.0f);
        const bool freeA = params.fmRatio <= 0, freeB = params.fm2Ratio <= 0;
        const bool syncOn = params.sync && mode != Mode::Para;
        // osc 1 drives sync / FM / ring even when muted; osc 3 drives FM 3>4
        if (((v.mask >> 1) & 1u) && (syncOn || (v.fm > 0.0f && freeA) || v.ring > 0.0f)) v.mask |= 1u;
        if (((v.mask >> 3) & 1u) && v.fm2 > 0.0f && freeB) v.mask |= 4u;
        // noise tone: one pole, low-pass (dark) or high-pass (thin)
        {
            const float t = clampf (ctl.noiseTone + dst[DstNoiseTone], -1.0f, 1.0f);
            v.noiseFilt = t < -0.01f ? -1 : (t > 0.01f ? 1 : 0);
            if (v.noiseFilt != 0)
            {
                const float fc = std::min (v.noiseFilt < 0 ? 18000.0f * fastExp2 (7.0f * t) : 20.0f * fastExp2 (9.0f * t), fs * 0.2f);
                const float gg = std::tan (kPi * fc / fs);
                v.noiseG = gg / (1.0f + gg);
            }
        }

        // ---- pitch
        const float analog = ctl.analog;
        const float detuneKnob = clampf (ctl.uniDetune + dst[DstUniDetune], 0.0f, 1.0f);
        if (mode == Mode::Unison) v.detuneCents = v.uniPos * detuneKnob * 50.0f;
        else v.detuneCents = 0.0f;
        const float lfo1d = lfo1 * lfo1Mul;      // LFO 1's own routes follow the LFO 1 depth destination
        const float lfoP = lfo1d * ctl.lfoPitch * ctl.lfoDepth;
        const float tolV = tolerance[(size_t) vi] * analog * 0.03f + v.detuneCents * 0.01f;
        const float pitchMod = 24.0f * dst[DstPitch];
        const float halfSpread = 0.5f * superSpreadCents (detuneKnob) * 0.01f;    // semitones per side
        const float pwBase = 0.5f + 0.42f * ctl.lfoPw * ctl.lfoDepth * lfo1d + 0.45f * dst[DstPw];
        const float invFs = 1.0f / fs;
        const float common = ctl.baseTune + ctl.bendSemis + lfoP + tolV + pitchMod;
        const float wtBase = clampf (ctl.wtPos + dst[DstWtPos], 0.0f, 1.0f);

        // ---- stereo placement and unison gains
        static const float polyPans[8] = { -0.5f, 0.5f, -0.2f, 0.2f, -0.7f, 0.7f, -0.35f, 0.35f };
        v.pan = mode == Mode::Poly ? polyPans[vi % 8] * ctl.width * 0.6f
              : (mode == Mode::Unison ? v.uniPos * ctl.width : 0.0f);
        const float panBase = v.pan + dst[DstPan];
        const int ns = v.numSub;
        if (ns <= 1)
        {
            const float p = clampf (panBase, -1.0f, 1.0f);
            v.panL = std::sqrt (0.5f * (1.0f - p));
            v.panR = std::sqrt (0.5f * (1.0f + p));
        }
        float gnorm = 1.0f;
        if (ns > 1)
        {
            float gsum = 0.0f;
            const float blend = ctl.uniBlend;
            for (int s = 0; s < ns; ++s)
            {
                auto& sv = v.sub[(size_t) s];
                const bool centre = (ns % 2 == 1) ? s == ns / 2 : (s == ns / 2 || s == ns / 2 - 1);
                sv.gain = centre ? (1.0f - 0.55f * blend) : blend;
                gsum += sv.gain * sv.gain;
            }
            gnorm = 1.0f / std::sqrt (std::max (gsum, 1.0e-6f));
        }

        for (int s = 0; s < ns; ++s)
        {
            auto& sv = v.sub[(size_t) s];
            const float uni = sv.pos;
            const float subDetune = ns > 1 ? uni * halfSpread + sv.tolerance * analog * 0.03f : 0.0f;
            for (int o = 0; o < 4; ++o)
            {
                const float dr = (advance ? sv.drift[(size_t) o].process() : sv.drift[(size_t) o].value()) * analog * 0.09f;   // up to ~ +/- 9 cents
                if (! ((v.mask >> o) & 1u)) continue;
                float note = v.oscNote[(size_t) o] + ctl.rangeOffset[(size_t) o] + common + dr + subDetune
                           + 24.0f * dst[DstOsc1Pitch + o];
                if (ns > 1) note += uni * 24.0f * (dstUni[DstPitch] + dstUni[DstOsc1Pitch + o]);
                sv.dt[(size_t) o] = noteToHz (note) * invFs;
            }
            sv.pw = clampf (pwBase + (ns > 1 ? 0.45f * uni * dstUni[DstPw] : 0.0f), 0.06f, 0.94f);
            sv.wtPos = ns > 1 ? clampf (wtBase + uni * dstUni[DstWtPos], 0.0f, 1.0f) : wtBase;
            if (ns > 1)
            {
                const float p = clampf (panBase + sv.panPos * ctl.width + uni * dstUni[DstPan], -1.0f, 1.0f);
                const float gg = sv.gain * gnorm;
                sv.gL = gg * std::sqrt (0.5f * (1.0f - p));
                sv.gR = gg * std::sqrt (0.5f * (1.0f + p));
            }
        }

        // ---- FM operators (ratio mode). The voice's saturating stages (filter, drive) multiply the FM spectrum
        //      with itself, so its third-order products reach three times its bandwidth; anything above
        //      (rate - 20 kHz) folds back into the audible band. The index is therefore limited until every sideband
        //      that matters (index + 3 of them) stays below 0.3 of the internal rate (about 57 kHz at 4x), far above
        //      hearing. That only bites on very high notes with high ratios (e.g. the 1:14 tine above C6, whose
        //      modulator alone is then above 15 kHz).
        auto opIndex = [&v, ns] (int carrier, float amount, float ratio, float fbBeta)
        {
            float dtc = 0.0f;
            for (int s = 0; s < ns; ++s) dtc = std::max (dtc, std::abs (v.sub[(size_t) s].dt[(size_t) carrier]));
            const float dtm = std::max (dtc * ratio, 1.0e-9f);
            const float lim = ((0.3f - dtc) / dtm - 3.0f) / (1.0f + 1.5f * fbBeta);
            return std::min (6.0f * amount, std::max (0.0f, lim)) * ratio;
        };
        v.fmIdxA = (! freeA && v.fm > 0.0f && (v.mask & 2u)) ? opIndex (1, v.fm, ctl.ratioA, 1.2f * ctl.fmFb) : 0.0f;
        v.fmIdxB = (! freeB && v.fm2 > 0.0f && (v.mask & 8u)) ? opIndex (3, v.fm2, ctl.ratioB, 0.0f) : 0.0f;

        // ---- oscillator shapes (wavetables pick their mip level from the highest increment, FM included)
        {
            const bool expFm = params.fmMode == 1;
            const float scale2 = freeA ? (v.fm > 0.0f ? (expFm ? fastExp2 (3.0f * v.fm) : 1.0f + 4.0f * v.fm) : 1.0f) : 1.0f + v.fmIdxA;
            const float scale4 = freeB ? (v.fm2 > 0.0f ? (expFm ? fastExp2 (3.0f * v.fm2) : 1.0f + 4.0f * v.fm2) : 1.0f) : 1.0f + v.fmIdxB;
            const bool perSubPw = ns > 1 && (dstUni[DstPw] > 0.0f || dstUni[DstPw] < 0.0f);
            auto isPulse = [] (int w) { return w == (int) Wave::Square || w == (int) Wave::WidePulse || w == (int) Wave::NarrowPulse; };
            unsigned shared = 0;
            for (int o = 0; o < 4; ++o)
            {
                if (! ((v.mask >> o) & 1u)) continue;
                const int cw = v.curWave[(size_t) o], pwv = v.prevWave[(size_t) o];
                const bool fading = v.waveFade[(size_t) o] < 1.0f;
                if (isTableWave (cw) || (fading && isTableWave (pwv))) continue;
                if (perSubPw && (isPulse (cw) || (fading && isPulse (pwv)))) continue;
                shared |= 1u << o;
                const float pw0 = v.sub[0].pw;
                v.vShape[(size_t) o] = Oscillator::makeShape (cw, pw0, 0.0f, 0.0f);
                if (fading) v.vPrevShape[(size_t) o] = Oscillator::makeShape (pwv, pw0, 0.0f, 0.0f);
            }
            v.sharedShape = shared;
            const unsigned own = v.mask & ~shared;
            for (int s = 0; s < ns && own != 0u; ++s)
            {
                auto& sv = v.sub[(size_t) s];
                for (int o = 0; o < 4; ++o)
                {
                    if (! ((own >> o) & 1u)) continue;
                    const float dtA = std::abs (sv.dt[(size_t) o]) * (o == 1 ? scale2 : (o == 3 ? scale4 : 1.0f));
                    sv.shape[(size_t) o] = Oscillator::makeShape (v.curWave[(size_t) o], sv.pw, dtA, sv.wtPos);
                    if (v.waveFade[(size_t) o] < 1.0f)
                        sv.prevShape[(size_t) o] = Oscillator::makeShape (v.prevWave[(size_t) o], sv.pw, dtA, sv.wtPos);
                }
            }
        }

        // ---- filter
        v.keyOct = (v.oscNote[0] - 60.0f) / 12.0f * ctl.keyTrack
                   + (v.velocity - 0.7f) * ctl.velFilt
                   + cutoffTolerance[(size_t) vi] * analog * 0.06f;
        const float lfoF = lfo1d * ctl.lfoFilter * ctl.lfoDepth;
        const float oct = ctl.cutoffOct + lfoF + ctl.pressure * ctl.atFilter + v.keyOct + fe * ctl.envOct + 6.0f * dst[DstCutoff];
        const float fc = clampf (261.63f * fastExp2 (clampf (oct, -5.0f, 7.0f)), 8.0f, fs * 0.45f);
        const float gT = std::tan (kPi * fc * invFs);
        const float GT = gT / (1.0f + gT);
        const float r = clampf (ctl.reso + dst[DstReso], 0.0f, 1.0f);
        if (std::abs (r - v.lastReso) > 1.0e-7f)
        {
            v.lastReso = r;
            v.k = 4.8f * std::pow (r, 1.2f);
            v.svfK = 2.0f * (1.0f - 0.99f * std::pow (r, 0.8f));
        }
        v.morph = clampf (ctl.morph + dst[DstMorph], 0.0f, 1.0f);

        // ---- amplitude
        const float velAmp = 1.0f - params.velToAmp * (1.0f - v.velocity);
        const float trem = 1.0f - ctl.lfoAmp * ctl.lfoDepth * v.lfoFade * lfo1Mul * (0.5f + 0.5f * lastLfo);
        const float ampT = velAmp * trem * ampMod;

        if (advance)
        {
            const float inv = 1.0f / (float) kCtrl;
            v.Gstep = (GT - v.G) * inv;
            v.gstep = (gT - v.g) * inv;
            v.ampStep = (ampT - v.amp) * inv;
        }
        else
        {
            v.G = GT; v.Gstep = 0.0f;
            v.g = gT; v.gstep = 0.0f;
            v.amp = ampT; v.ampStep = 0.0f;
        }
    }

    //--------------------------------------------------------------------------
    // Three passes per control step (n <= kCtrl samples):
    //   1. every note: oscillators -> mixer -> DC blocker -> pre high-pass, into per-lane filter inputs
    //   2. the filters, ladders four lanes at a time
    //   3. every note: VCA, pan, sum
    void renderAudio (float* L, float* R, int n)
    {
        for (int j = 0; j < n; ++j) { L[j] = 0.0f; R[j] = 0.0f; noiseBuf[(size_t) j] = nextNoise(); }

        const int ftype = params.filterType;
        const bool xfading = filterXfade < 1.0f;
        const int ptype = prevFilterType;
        const bool needLadder = ! isSvf (ftype) || (xfading && ! isSvf (ptype));
        const bool needSvf = isSvf (ftype) || (xfading && isSvf (ptype));
        const bool sync = params.sync && (Mode) params.mode != Mode::Para;
        const bool expFm = params.fmMode == 1;
        const bool hpOn = ctl.preHpfOn;
        const float hpG = ctl.preHpfG;

        // ---- pass 1
        int numLanes = 0;
        for (int vi = 0; vi < kMaxVoices; ++vi)
        {
            auto& v = voices[(size_t) vi];
            voiceLane[(size_t) vi] = -1;
            if (! v.active() && ! v.tail) continue;
            v.tail = true;
            const int ns = v.numSub;
            const bool stereo = ns > 1;
            const int nch = stereo ? 2 : 1;
            const unsigned mask = v.mask;
            const float l0 = v.lev[0], l1 = v.lev[1], l2 = v.lev[2], l3 = v.lev[3];
            const bool freeA = params.fmRatio <= 0, freeB = params.fm2Ratio <= 0;
            const bool doFm = v.fm > 0.0f && freeA;
            const bool doFm2 = v.fm2 > 0.0f && freeB;
            const bool opA = ! freeA && v.fmIdxA > 0.0f, opB = ! freeB && v.fmIdxB > 0.0f;
            const float fmLin = 4.0f * v.fm, fmExp = 3.0f * v.fm;
            const float fm2Lin = 4.0f * v.fm2, fm2Exp = 3.0f * v.fm2;
            const float idxA = v.fmIdxA, idxB = v.fmIdxB, rA = ctl.ratioA, rB = ctl.ratioB;
            // phase deviation in cycles: index x ratio / (2 pi ratio) of the carrier's cycle
            const float pmA = opA ? idxA / (kTwoPi * rA) : 0.0f, pmB = opB ? idxB / (kTwoPi * rB) : 0.0f;
            const float beta = 0.095f * ctl.fmFb;     // feedback (cycles per unit of the summed last two outputs)
            const bool ringOn = v.ring > 0.0f;
            const float ring = v.ring;
            bool fadingWaves = false;
            for (int o = 0; o < 4; ++o) fadingWaves = fadingWaves || v.waveFade[(size_t) o] < 1.0f;
            const int lane0 = numLanes;
            for (int c = 0; c < nch; ++c) { laneVoice[(size_t) numLanes] = vi; laneCh[(size_t) numLanes] = c; ++numLanes; }
            voiceLane[(size_t) vi] = lane0;

            for (int j = 0; j < n; ++j)
            {
                float mixC[2] = { 0.0f, 0.0f };
                for (int s = 0; s < ns; ++s)
                {
                    auto& sv = v.sub[(size_t) s];
                    float m = 0.0f, y1 = 0.0f, y3 = 0.0f;
                    if (mask & 1u) { y1 = runOsc (sv, v, 0, sv.dt[0], -1.0f); m += l0 * y1; }
                    if (mask & 2u)
                    {
                        float dt2 = sv.dt[1];
                        if (doFm) dt2 = expFm ? dt2 * fastExp2 (fmExp * y1) : dt2 * (1.0f + fmLin * y1);
                        else if (opA)
                        {
                            // built-in sine modulator at a fixed ratio of the carrier, with self-feedback
                            float ph = sv.modPhase[0] + dt2 * rA;
                            ph -= std::floor (ph);
                            sv.modPhase[0] = ph;
                            const float mo = sineAt (ph + beta * (sv.fb1 + sv.fb2));
                            sv.fb2 = sv.fb1; sv.fb1 = mo;
                            // phase modulation (as on classic FM keyboards): the carrier phase moves by
                            // pmA x modulator, so a modulator with a DC part (feedback) cannot detune the carrier
                            dt2 += pmA * (mo - sv.modPrev[0]);
                            sv.modPrev[0] = mo;
                        }
                        float y2 = runOsc (sv, v, 1, dt2, sync ? sv.osc[0].wrapFrac : -1.0f);
                        if (ringOn) y2 *= (1.0f - ring) + ring * y1;
                        m += l1 * y2;
                    }
                    if (mask & 4u) { y3 = runOsc (sv, v, 2, sv.dt[2], -1.0f); m += l2 * y3; }
                    if (mask & 8u)
                    {
                        float dt4 = sv.dt[3];
                        if (doFm2) dt4 = expFm ? dt4 * fastExp2 (fm2Exp * y3) : dt4 * (1.0f + fm2Lin * y3);
                        else if (opB)
                        {
                            float ph = sv.modPhase[1] + dt4 * rB;
                            ph -= std::floor (ph);
                            sv.modPhase[1] = ph;
                            const float mo = sineAt (ph);
                            dt4 += pmB * (mo - sv.modPrev[1]);
                            sv.modPrev[1] = mo;
                        }
                        m += l3 * runOsc (sv, v, 3, dt4, -1.0f);
                    }
                    if (stereo) { mixC[0] += m * sv.gL; mixC[1] += m * sv.gR; }
                    else mixC[0] += m;
                }
                if (fadingWaves)
                    for (auto& wf : v.waveFade) wf = std::min (1.0f, wf + waveFadeStep);
                float nzIn = noiseBuf[(size_t) j];
                if (v.noiseFilt != 0)
                {
                    const float nv = (nzIn - v.noiseLp) * v.noiseG;
                    const float lp = nv + v.noiseLp;
                    v.noiseLp = lp + nv;
                    nzIn = v.noiseFilt < 0 ? lp : nzIn - lp;
                }
                const float noiseS = v.noiseLev * nzIn;
                for (int c = 0; c < nch; ++c)
                {
                    float mix = (mixC[c] + noiseS) * v.mixNorm;
                    // mixer overdrive (the classic "feed the mixer hot" trick)
                    mix = fastTanh (mix * v.preDrive) * v.driveNorm;
                    // DC coupling (pulses with odd widths, asymmetric drive)
                    const float dcOut = mix - v.dcIn[c] + 0.9995f * v.dcL[c];
                    v.dcIn[c] = mix; v.dcL[c] = dcOut;
                    float x = dcOut;
                    if (hpOn)
                    {
                        x -= v.hp1[c].lp (x, hpG);
                        x -= v.hp2[c].lp (x, hpG);
                    }
                    laneX[(size_t) (lane0 + c)][j] = x;
                }
                // per-sample coefficient and gain (interpolated across the control step)
                for (int c = 0; c < nch; ++c) { laneG[(size_t) (lane0 + c)][j] = v.G; laneSg[(size_t) (lane0 + c)][j] = v.g; }
                v.G += v.Gstep; v.g += v.gstep;
                float gainNow = v.aenv.process() * v.amp;
                v.amp += v.ampStep;
                if (v.fading)
                {
                    v.fade = std::max (0.0f, v.fade - fadeStep);
                    gainNow *= v.fade;
                }
                voiceGain[(size_t) vi][j] = gainNow;
            }
        }

        // ---- pass 2: filters
        if (needLadder)
            for (int l0 = 0; l0 < numLanes; l0 += 4)
            {
                LadderFilter* f[4] = { nullptr, nullptr, nullptr, nullptr };
                float k[4] = { 0, 0, 0, 0 };
                for (int l = 0; l < 4 && l0 + l < numLanes; ++l)
                {
                    auto& v = voices[(size_t) laneVoice[(size_t) (l0 + l)]];
                    f[l] = &v.ladder[laneCh[(size_t) (l0 + l)]];
                    k[l] = v.k;
                }
                LadderFilter::processLanes (f, k, n, &laneX[(size_t) l0], &laneG[(size_t) l0],
                                            &out24[(size_t) l0], &out18[(size_t) l0], &out12[(size_t) l0]);
            }
        if (needSvf)
            for (int l = 0; l < numLanes; ++l)
            {
                auto& v = voices[(size_t) laneVoice[(size_t) l]];
                auto& f = v.svf[laneCh[(size_t) l]];
                for (int j = 0; j < n; ++j)
                {
                    f.process (laneX[(size_t) l][j], laneSg[(size_t) l][j], v.svfK);
                    outMorph[(size_t) l][j] = f.morphed (v.morph);
                    outBand[(size_t) l][j] = f.band (v.svfK);
                }
            }

        // ---- pass 3: VCA, pan, sum (every note rendered in pass 1, also one whose envelope just ended)
        for (int vi = 0; vi < kMaxVoices; ++vi)
        {
            auto& v = voices[(size_t) vi];
            if (voiceLane[(size_t) vi] < 0) continue;
            const bool stereo = v.numSub > 1;
            const int lane0 = voiceLane[(size_t) vi];
            for (int c = 0; c < (stereo ? 2 : 1); ++c)
            {
                const auto ln = (size_t) (lane0 + c);
                const float* y = laneOut (ln, ftype);
                const float* yp = xfading ? laneOut (ln, ptype) : nullptr;
                float* dst = stereo ? (c == 0 ? L : R) : nullptr;
                float dx = v.postDcX[c], dy = v.postDcY[c];
                for (int j = 0; j < n; ++j)
                {
                    float out = y[j];
                    if (yp != nullptr) out = yp[j] + (out - yp[j]) * filterXfade;
                    // 5 Hz DC blocker on the filter output, before the VCA: a note that fades out leaves nothing behind
                    const float blocked = out - dx + dcCoef * dy;
                    dx = out; dy = blocked;
                    out = blocked * voiceGain[(size_t) vi][j];
                    if (stereo) dst[j] += out;
                    else { L[j] += out * v.panL; R[j] += out * v.panR; }
                }
                v.postDcX[c] = dx; v.postDcY[c] = std::abs (dy) < 1.0e-20f ? 0.0f : dy;
            }
        }

        // drive pedal (oversampled with the voices), crossfaded on / off
        if (distMix > 0.0f)
        {
            for (int j = 0; j < n; ++j)
            {
                float d[2] = { distStage[0].process (L[j]), distStage[1].process (R[j]) };
                for (int c = 0; c < 2; ++c)
                {
                    // the asymmetric clipper makes DC: block it (5 Hz)
                    const float y = d[c] - distDcX[c] + dcCoef * distDcY[c];
                    distDcX[c] = d[c]; distDcY[c] = y; d[c] = y;
                }
                L[j] += (d[0] - L[j]) * distMix;
                R[j] += (d[1] - R[j]) * distMix;
            }
        }
        else if (! params.distOn) { distStage[0].reset(); distStage[1].reset(); distDcX[0] = distDcX[1] = distDcY[0] = distDcY[1] = 0.0f; }
    }

    static float runOsc (SubVoice& sv, const Voice& v, int o, float dt, float syncFrac)
    {
        const float w = v.waveFade[(size_t) o];
        const bool sh = ((v.sharedShape >> o) & 1u) != 0u;
        if (w < 1.0f) return xfadeOsc (sv, v, o, w, dt, syncFrac);
        return sv.osc[(size_t) o].process (sh ? v.vShape[(size_t) o] : sv.shape[(size_t) o], dt, syncFrac);
    }

    VSYNTH_NOINLINE static float xfadeOsc (SubVoice& sv, const Voice& v, int o, float w, float dt, float syncFrac)
    {
        const bool sh = ((v.sharedShape >> o) & 1u) != 0u;
        return sv.osc[(size_t) o].processXfade (sh ? v.vPrevShape[(size_t) o] : sv.prevShape[(size_t) o],
                                                sh ? v.vShape[(size_t) o] : sv.shape[(size_t) o], w, dt, syncFrac);
    }

    float sineAt (float ph) const
    {
        constexpr int N = WavetableBank::kSize;
        ph -= std::floor (ph);
        const float idx = ph * (float) N;
        int i = (int) idx;
        if (i > N - 1) i = N - 1;
        const float fr = idx - (float) i;
        return sineRow[i] + fr * (sineRow[i + 1] - sineRow[i]);
    }

    const float* laneOut (size_t lane, int type) const
    {
        switch ((FilterType) type)
        {
            case FilterType::Ladder18: return out18[lane];
            case FilterType::Ladder12: return out12[lane];
            case FilterType::Sem:      return outMorph[lane];
            case FilterType::SemBand:  return outBand[lane];
            case FilterType::Ladder24: default: return out24[lane];
        }
    }

    void finishFade (Voice& v, int vi)
    {
        v.aenv.kill(); v.fenv.kill(); v.menv.kill();
        v.fading = false;
        v.fade = 1.0f;
        v.gateOn = false;
        v.note = -1;
        if (v.pendingNote < 0) return;

        const int note = v.pendingNote;
        const float vel = v.pendingVel;
        v.pendingNote = -1;
        if (! isHeld (note) && ! sustainDown) return;
        const auto mode = (Mode) params.mode;
        if (mode == Mode::Poly) { startVoice (v, note, vel, false); return; }
        if (mode == Mode::Para) assignParaNotes (false);
        else setVoiceNote (v, (float) note, true);
        v.note = note; v.velocity = vel; v.gateOn = true; v.age = ++ageCounter;
        beginFromSilence (v, mode == Mode::Mono ? params.uniCount : 1);
        retriggerMod (v);
        v.fenv.gate (true); v.aenv.gate (true); v.menv.gate (true);
        voiceControl (v, vi, false);
    }

    float nextNoise()
    {
        const float white = noiseRng.bi();
        if (! params.pinkNoise) return white * 0.8f;
        // Paul Kellet's economy pink filter
        p0 = 0.99765f * p0 + white * 0.0990460f;
        p1 = 0.96300f * p1 + white * 0.2965164f;
        p2 = 0.57000f * p2 + white * 1.0526913f;
        return (p0 + p1 + p2 + white * 0.1848f) * 0.25f;
    }

    //--------------------------------------------------------------------------
    void setVoiceNote (Voice& v, float note, bool jump)
    {
        for (int o = 0; o < 4; ++o)
        {
            v.oscTarget[(size_t) o] = note;
            if (jump) v.oscNote[(size_t) o] = note;
        }
    }

    // a voice starts from silence: unison layout, oscillator phases, clean DC / high-pass state
    void beginFromSilence (Voice& v, int numSub)
    {
        v.numSub = std::max (1, std::min (kMaxUnison, numSub));
        const auto phaseMode = (OscPhase) params.oscPhase;
        const bool random = phaseMode == OscPhase::Random || (phaseMode == OscPhase::Auto && v.numSub > 1);
        for (int s = 0; s < v.numSub; ++s)
        {
            auto& sv = v.sub[(size_t) s];
            sv.pos = unisonPosition (s, v.numSub);
            sv.panPos = v.numSub == 1 || std::abs (sv.pos) < 1.0e-4f ? 0.0f
                      : ((s % 2 == 0) ? -1.0f : 1.0f) * (0.35f + 0.65f * std::abs (sv.pos));
            for (auto& osc : sv.osc)
            {
                if (random)                              { osc.setPhase (noteRng.uni()); osc.resetBuffers(); }
                else if (phaseMode == OscPhase::Reset)   { osc.setPhase (0.0f);      osc.resetBuffers(); }
            }
        }
        for (int c = 0; c < 2; ++c)
        {
            v.dcIn[c] = v.dcL[c] = 0.0f;
            v.postDcX[c] = v.postDcY[c] = 0.0f;
            v.hp1[c].reset(); v.hp2[c].reset();
        }
        v.amp = 0.0f;
        v.random = noteRng.bi();
        // 2.1 state (no random draws here: the 2.0 random sequence stays the same)
        for (int o = 0; o < 4; ++o) { v.curWave[(size_t) o] = (int) ctl.waves[(size_t) o]; v.waveFade[(size_t) o] = 1.0f; }
        for (int s = 0; s < v.numSub; ++s)
        {
            auto& sv = v.sub[(size_t) s];
            sv.modPhase[0] = sv.modPhase[1] = 0.0f;
            sv.fb1 = sv.fb2 = 0.0f;
            sv.modPrev[0] = sv.modPrev[1] = 0.0f;
        }
        v.noiseLp = 0.0f;
        v.noiseSrcA = v.noiseSrcB = v.noiseSrc = 0.0f;
    }

    // LFO 2 and the LFO 1 fade-in restart with every (non-legato) note
    void retriggerMod (Voice& v)
    {
        v.lfo2Phase = 0.0f; v.lfo2Sh = noteRng.bi(); v.lfo2ShPrev = v.lfo2Sh;
        v.lfoFade = params.lfoDelaySec > 0.001f ? 0.0f : 1.0f;
        v.fmEnvA = v.fmEnvB = 1.0f;
    }

    void startVoice (Voice& v, int note, float velocity, bool wasPlaying)
    {
        const bool glide = params.glideSec > 0.0005f && (! params.legato || (wasPlaying && noteStackSize > 1));
        setVoiceNote (v, (float) note, ! glide || lastPolyNote < 0);
        if (glide && lastPolyNote >= 0 && ! wasPlaying)
            for (auto& n : v.oscNote) n = (float) lastPolyNote;    // glide from the last played key
        const bool fresh = ! v.active();
        const int vi = (int) (&v - voices.data());
        v.note = note;
        v.velocity = velocity;
        v.gateOn = true;
        v.age = ++ageCounter;
        if (fresh) beginFromSilence (v, params.uniCount);
        retriggerMod (v);
        v.fenv.gate (true, true);
        v.aenv.gate (true, true);
        v.menv.gate (true, true);
        lastPolyNote = note;
        if (fresh) voiceControl (v, vi, false);
    }

    void releaseVoice (Voice& v)
    {
        v.gateOn = false;
        v.fenv.gate (false);
        v.aenv.gate (false);
        v.menv.gate (false);
    }

    // POLY voice allocation. Returns the voice to use; a fading voice means "start when its fade is over".
    Voice* allocateVoice (int note)
    {
        // same key re-struck: reuse its voice (phase and envelope level continue)
        for (auto& v : voices) if (v.note == note && v.active() && ! v.fading) return &v;

        // polyphony: count sounding notes; at the limit, fade out the oldest one (released notes first)
        int sounding = 0;
        for (auto& v : voices) if (v.active() && ! v.fading) ++sounding;
        if (sounding >= params.polyphony)
        {
            Voice* victim = nullptr;
            for (auto& v : voices)
                if (v.active() && ! v.fading && ! v.gateOn && (victim == nullptr || v.age < victim->age)) victim = &v;
            if (victim == nullptr)
                for (auto& v : voices)
                    if (v.active() && ! v.fading && (victim == nullptr || v.age < victim->age)) victim = &v;
            if (victim != nullptr) { victim->fading = true; victim->gateOn = false; }
        }

        // a free voice from the pool (there are twice as many as the default polyphony, so this is the usual case)
        for (auto& v : voices) if (! v.active()) { v.fading = false; v.fade = 1.0f; v.pendingNote = -1; return &v; }

        // pool exhausted: queue on the voice that finishes its fade first
        Voice* best = nullptr;
        for (auto& v : voices)
            if (v.fading && v.pendingNote < 0 && (best == nullptr || v.fade < best->fade)) best = &v;
        if (best != nullptr) return best;
        best = &voices[0];
        for (auto& v : voices) if (v.age < best->age) best = &v;
        best->fading = true; best->gateOn = false;
        return best;
    }

    void assignParaNotes (bool allowGlide)
    {
        auto& v = voices[0];
        const int count = std::min (noteStackSize, 4);
        if (count <= 0) return;
        const bool glide = params.glideSec > 0.0005f && (! params.legato || allowGlide);
        // newest notes win; oscillators cycle through the held keys so every oscillator keeps sounding
        for (int o = 0; o < 4; ++o)
        {
            const int idx = noteStackSize - count + (o % count);
            const float n = (float) noteStack[(size_t) idx];
            v.oscTarget[(size_t) o] = n;
            if (! glide || ! v.active()) v.oscNote[(size_t) o] = n;
        }
    }

    void pushNote (int note)
    {
        removeNote (note);
        if (noteStackSize >= (int) noteStack.size())
        {
            for (int i = 1; i < noteStackSize; ++i) noteStack[(size_t) (i - 1)] = noteStack[(size_t) i];
            --noteStackSize;
        }
        noteStack[(size_t) noteStackSize++] = note;
    }

    void removeNote (int note)
    {
        int w = 0;
        for (int i = 0; i < noteStackSize; ++i)
            if (noteStack[(size_t) i] != note) noteStack[(size_t) w++] = noteStack[(size_t) i];
        noteStackSize = w;
    }

    bool isHeld (int note) const
    {
        for (int i = 0; i < noteStackSize; ++i) if (noteStack[(size_t) i] == note) return true;
        return false;
    }

    Params params;
    bool needsSnap = true, needsSnapVolume = true;
    std::array<Voice, kMaxVoices> voices;
    std::array<float, kMaxVoices> tolerance {}, cutoffTolerance {};
    std::array<int, 32> noteStack {};
    int noteStackSize = 0;
    std::array<bool, 128> sustained {};
    bool sustainDown = false;
    int lastPolyNote = -1;
    uint64_t ageCounter = 0;

    std::array<DriveStage, 2> distStage;
    float distMix = 0.0f;
    Chorus chorus;
    Rng rng { 0xC0FFEEu }, noiseRng { 0x5EED5u }, noteRng { 0x1D0C5u };
    std::array<float, kCtrl> noiseBuf {};
    // per control step work buffers (lanes = note x channel)
    static constexpr int kMaxLanes = kMaxVoices * 2;
    float laneX[kMaxLanes][kCtrl] {}, laneG[kMaxLanes][kCtrl] {}, laneSg[kMaxLanes][kCtrl] {};
    float out24[kMaxLanes][kCtrl] {}, out18[kMaxLanes][kCtrl] {}, out12[kMaxLanes][kCtrl] {};
    float outMorph[kMaxLanes][kCtrl] {}, outBand[kMaxLanes][kCtrl] {};
    float voiceGain[kMaxVoices][kCtrl] {};
    std::array<int, kMaxLanes> laneVoice {}, laneCh {};
    std::array<int, kMaxVoices> voiceLane {};
    const float* sineRow = WavetableBank::get().row (WavetableBank::Sine, 0, 0);
    Rng modNoiseRng { 0x0B5E55u };
    float waveFadeStep = 0.001f, noiseSrcC = 0.003f;

    float hostFs = 48000.0f, fs = 192000.0f, ctrlFs = 24000.0f;
    int os = 4;
    int ctrlCountdown = 0;
    float fadeStep = 0.001f, lfoSmoothC = 0.6f, ctrlSmoothC = 0.99f, wtSmoothC = 0.99f, midiSmoothC = 0.99f, cutoffSmoothC = 0.98f;
    float lfoFadeStep = 1.0f;
    Smooth bendSm, wheelSm, pressSm, volumeSm;
    float lfoPhase = 0.0f, shValue = 0.0f, shPrev = 0.0f, lfoSmooth = 0.0f, lastLfo = 0.0f;
    float p0 = 0.0f, p1 = 0.0f, p2 = 0.0f;
    std::array<float, kNumDst> globalDst {};
    int prevFilterType = 0;
    float filterXfade = 1.0f;
    float distDcX[2] = { 0, 0 }, distDcY[2] = { 0, 0 }, dcCoef = 0.9998f;
};

} // namespace vsynth
