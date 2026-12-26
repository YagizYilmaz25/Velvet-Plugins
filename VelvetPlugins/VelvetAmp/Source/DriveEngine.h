#pragma once

// Velvet Drive – guitar distortion / amp engine
//
// Signal path (per channel):
//   input -> TIGHT high-pass -> [ oversampled 4x / 8x:
//       PEDAL (Overdrive TS-style | Distortion RAT-style | Fuzz Muff-style)
//       -> PREAMP (2-4 asymmetric triode stages with coupling caps, grid-conduction bias shift,
//                  Miller roll-off, bright cap)
//       -> TONE STACK (3rd-order passive TMB network, D.T. Yeh's analytic model, per-amp parts)
//       -> POWER AMP (push-pull saturation, supply sag, presence / resonance, output transformer) ]
//   -> NOISE GATE (keyed from the clean input, hysteresis + hold) -> CAB (convolution, done by the
//      processor) -> MIX / OUTPUT
//
// The engine works through every host block in slices of at most 32 samples: knob positions are
// smoothed (~30 ms) and every gain, filter and tone-stack coefficient is recomputed per slice (in double
// precision for the tone stack), so automation and fast knob turns never step audibly ("zipper").

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <cmath>
#include <complex>
#include <memory>
#include <vector>

namespace dv
{

constexpr int kScope = 2048;

inline float fastTanh (float x)
{
    x = juce::jlimit (-4.97f, 4.97f, x);
    const float x2 = x * x;
    return x * (135135.0f + x2 * (17325.0f + x2 * (378.0f + x2))) / (135135.0f + x2 * (62370.0f + x2 * (3150.0f + x2 * 28.0f)));
}

// smooth knees without pow(): u / (1 + u^k)^(1/k) for k = 4 and k = 8
inline float knee4 (float u) { const float u2 = u * u; return u / std::sqrt (std::sqrt (1.0f + u2 * u2)); }
inline float knee8 (float u) { const float u2 = u * u, u4 = u2 * u2; return u / std::sqrt (std::sqrt (std::sqrt (1.0f + u4 * u4))); }

//==============================================================================
struct OnePole
{
    float a = 0.0f, z = 0.0f;
    void set (float hz, float fs) { a = std::exp (-juce::MathConstants<float>::twoPi * juce::jlimit (1.0f, 0.45f * fs, hz) / fs); }
    inline float lp (float x) { z = x + (z - x) * a; return z; }
    inline float hp (float x) { z = x + (z - x) * a; return x - z; }
    void reset() { z = 0.0f; }
};

// Simper TPT state-variable filter, stable at any sample rate / frequency
struct SVF
{
    enum Mode { LP, HP, BP, Bell, LowShelf, HighShelf };
    float g = 0, k = 1, a1 = 0, a2 = 0, a3 = 0, m0 = 0, m1 = 0, m2 = 0, ic1 = 0, ic2 = 0;
    void set (Mode mode, float hz, float q, float gainDb, float fs)
    {
        const float A = std::pow (10.0f, gainDb / 40.0f);
        g = std::tan (juce::MathConstants<float>::pi * juce::jlimit (5.0f, 0.49f * fs, hz) / fs);
        k = 1.0f / juce::jmax (0.05f, q);
        switch (mode)
        {
            case LP: m0 = 0; m1 = 0; m2 = 1; break;
            case HP: m0 = 1; m1 = -k; m2 = -1; break;
            case BP: m0 = 0; m1 = 1; m2 = 0; break;
            case Bell: k = 1.0f / (juce::jmax (0.05f, q) * A); m0 = 1; m1 = k * (A * A - 1); m2 = 0; break;
            case LowShelf: g /= std::sqrt (A); m0 = 1; m1 = k * (A - 1); m2 = A * A - 1; break;
            case HighShelf: g *= std::sqrt (A); m0 = A * A; m1 = k * (1 - A) * A; m2 = 1 - A * A; break;
        }
        a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    inline float process (float v0)
    {
        const float v3 = v0 - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2;
        return m0 * v0 + m1 * v1 + m2 * v2;
    }
    void reset() { ic1 = ic2 = 0; }
};

//==============================================================================
// Passive Treble/Middle/Bass tone stack (Fender / Marshall topology), D.T. Yeh, DAFx 2006.
struct ToneStackParts { double C1, C2, C3, R1, R2, R3, R4; };

class ToneStack
{
public:
    void setParts (const ToneStackParts& p) { parts = p; }
    // t, m, l in 0..1 (pot rotation). Bass pot is log taper, middle and treble linear.
    void update (double t, double m, double l, double fs)
    {
        const auto& P = parts;
        const double C1 = P.C1, C2 = P.C2, C3 = P.C3, R1 = P.R1, R2 = P.R2, R3 = P.R3, R4 = P.R4;
        l = std::pow (juce::jlimit (0.0, 1.0, l), 2.0) ;   // audio taper approximation
        m = juce::jlimit (0.001, 1.0, m);
        t = juce::jlimit (0.0, 1.0, t);
        const double b1 = t * C1 * R1 + m * C3 * R3 + l * (C1 * R2 + C2 * R2) + (C1 * R3 + C2 * R3);
        const double b2 = t * (C1 * C2 * R1 * R4 + C1 * C3 * R1 * R4) - m * m * (C1 * C3 * R3 * R3 + C2 * C3 * R3 * R3)
                        + m * (C1 * C3 * R1 * R3 + C1 * C3 * R3 * R3 + C2 * C3 * R3 * R3)
                        + l * (C1 * C2 * R1 * R2 + C1 * C2 * R2 * R4 + C1 * C3 * R2 * R4)
                        + l * m * (C1 * C3 * R2 * R3 + C2 * C3 * R2 * R3)
                        + (C1 * C2 * R1 * R3 + C1 * C2 * R3 * R4 + C1 * C3 * R3 * R4);
        const double b3 = l * m * (C1 * C2 * C3 * R1 * R2 * R3 + C1 * C2 * C3 * R2 * R3 * R4)
                        - m * m * (C1 * C2 * C3 * R1 * R3 * R3 + C1 * C2 * C3 * R3 * R3 * R4)
                        + m * (C1 * C2 * C3 * R1 * R3 * R3 + C1 * C2 * C3 * R3 * R3 * R4)
                        + t * C1 * C2 * C3 * R1 * R3 * R4 - t * m * C1 * C2 * C3 * R1 * R3 * R4
                        + t * l * C1 * C2 * C3 * R1 * R2 * R4;
        const double a0 = 1.0;
        const double a1 = (C1 * R1 + C1 * R3 + C2 * R3 + C2 * R4 + C3 * R4) + m * C3 * R3 + l * (C1 * R2 + C2 * R2);
        const double a2 = m * (C1 * C3 * R1 * R3 - C2 * C3 * R3 * R4 + C1 * C3 * R3 * R3 + C2 * C3 * R3 * R3)
                        + l * m * (C1 * C3 * R2 * R3 + C2 * C3 * R2 * R3)
                        - m * m * (C1 * C3 * R3 * R3 + C2 * C3 * R3 * R3)
                        + l * (C1 * C2 * R2 * R4 + C1 * C2 * R1 * R2 + C1 * C3 * R2 * R4 + C2 * C3 * R2 * R4)
                        + (C1 * C2 * R1 * R4 + C1 * C3 * R1 * R4 + C1 * C2 * R3 * R4 + C1 * C2 * R1 * R3 + C1 * C3 * R3 * R4 + C2 * C3 * R3 * R4);
        const double a3 = l * m * (C1 * C2 * C3 * R1 * R2 * R3 + C1 * C2 * C3 * R2 * R3 * R4)
                        - m * m * (C1 * C2 * C3 * R1 * R3 * R3 + C1 * C2 * C3 * R3 * R3 * R4)
                        + m * (C1 * C2 * C3 * R3 * R3 * R4 + C1 * C2 * C3 * R1 * R3 * R3 - C1 * C2 * C3 * R1 * R3 * R4)
                        + l * C1 * C2 * C3 * R1 * R2 * R4 + C1 * C2 * C3 * R1 * R3 * R4;
        // bilinear transform, s = c (1 - z^-1) / (1 + z^-1)
        const double c = 2.0 * fs, c2 = c * c, c3 = c2 * c;
        const double B0 = -b1 * c - b2 * c2 - b3 * c3;   // numerator has no s^0 term
        const double B1 = -b1 * c + b2 * c2 + 3 * b3 * c3;
        const double B2 = b1 * c + b2 * c2 - 3 * b3 * c3;
        const double B3 = b1 * c - b2 * c2 + b3 * c3;
        const double A0 = -a0 - a1 * c - a2 * c2 - a3 * c3;
        const double A1 = -3 * a0 - a1 * c + a2 * c2 + 3 * a3 * c3;
        const double A2 = -3 * a0 + a1 * c + a2 * c2 - 3 * a3 * c3;
        const double A3 = -a0 + a1 * c - a2 * c2 + a3 * c3;
        b[0] = B0 / A0; b[1] = B1 / A0; b[2] = B2 / A0; b[3] = B3 / A0;
        a[1] = A1 / A0; a[2] = A2 / A0; a[3] = A3 / A0;
    }
    inline float process (float xf)
    {
        const double x = xf;
        const double y = b[0] * x + s[0];
        s[0] = b[1] * x - a[1] * y + s[1];
        s[1] = b[2] * x - a[2] * y + s[2];
        s[2] = b[3] * x - a[3] * y;
        return (float) y;
    }
    void reset() { s[0] = s[1] = s[2] = 0.0; }
    // analytic magnitude (for tests / UI)
    double magnitudeAt (double hz, double fs) const
    {
        const std::complex<double> z = std::polar (1.0, juce::MathConstants<double>::twoPi * hz / fs);
        const auto zi = 1.0 / z;
        const auto num = b[0] + zi * (b[1] + zi * (b[2] + zi * b[3]));
        const auto den = 1.0 + zi * (a[1] + zi * (a[2] + zi * a[3]));
        return std::abs (num / den);
    }
private:
    ToneStackParts parts { 250e-12, 20e-9, 20e-9, 250e3, 1e6, 25e3, 56e3 };
    double b[4] {}, a[4] {}, s[3] {};
};

namespace stacks
{
    inline const ToneStackParts fender   { 250e-12, 20e-9, 20e-9, 250e3, 1e6, 25e3, 56e3 };   // '59 Bassman / tweed-blackface style
    inline const ToneStackParts marshall { 470e-12, 22e-9, 22e-9, 220e3, 1e6, 22e3, 33e3 };   // Plexi / JCM800 style
    inline const ToneStackParts modern   { 470e-12, 47e-9, 22e-9, 250e3, 250e3, 25e3, 47e3 }; // tighter bass, deeper mid control
    inline const ToneStackParts tweed50  { 250e-12, 47e-9, 22e-9, 220e3, 1e6, 25e3, 39e3 };   // 90s tweed-covered EL84 combo: full-range mid pot
    inline const ToneStackParts custom   { 330e-12, 22e-9, 22e-9, 220e3, 1e6, 25e3, 22e3 };   // 70s British 100 W: small slope resistor, little mid scoop
    inline const ToneStackParts blue     { 500e-12, 22e-9, 22e-9, 250e3, 1e6, 25e3, 39e3 };   // US-built boutique lead channel: smooth, round lows
    inline const ToneStackParts german   { 470e-12, 33e-9, 22e-9, 220e3, 500e3, 25e3, 27e3 }; // German 4-channel lead: tight lows, thick mids
    inline const ToneStackParts iron     { 500e-12, 47e-9, 22e-9, 250e3, 1e6, 25e3, 22e3 };   // dual-rectifier style: deep mid scoop, big loose lows
    inline const ToneStackParts thrash   { 250e-12, 47e-9, 22e-9, 250e3, 250e3, 25e3, 47e3 }; // US high-gain red channel: firm lows, forward upper mids
    inline const ToneStackParts steel    { 470e-12, 33e-9, 33e-9, 250e3, 250e3, 25e3, 56e3 }; // modern ultra-tight: shallow scoop, controlled lows
}

//==============================================================================
struct Params
{
    float inputDb = 0.0f, tightHz = 20.0f;
    bool  gateOn = true; float gateDb = -60.0f, gateReleaseMs = 120.0f;
    int   pedal = 0;            // 0 off, 1 overdrive, 2 distortion, 3 fuzz
    float pDrive = 0.5f, pTone = 0.5f, pLevelDb = 0.0f, pBias = 0.0f;
    bool  ampOn = true; int amp = 1;   // 0 clean, 1 crunch, 2 lead, 3 modern, 4 tweed 50 (EL84), 5 custom 100, 6 blue lead, 7 german lead,
                                       // 8 iron dual, 9 red thrash, 10 steel modern
    float gain = 5.0f, bass = 5.0f, mid = 5.0f, treble = 5.0f, presence = 5.0f, master = 5.0f, sag = 0.5f, bright = 0.0f;
    float depth = 5.0f;                // power-amp low resonance (speaker impedance peak), 5 = the model's own amount
    float mix = 1.0f, outDb = 0.0f;
};

//==============================================================================
struct AmpModel
{
    int stages;
    float g1, gainRange, g3, g4;
    float couple[5], miller[5];       // per stage: coupling high-pass and Miller low-pass (Hz); a 5th stage is optional
    float coldBias;         // stage-2 bias offset (cold clipper), 0 = none
    float brightHz, brightMaxDb;
    const ToneStackParts* stack;
    float stackMakeupDb;
    float paDriveMin, paDriveMax, paHeadroom;
    float outTrimDb;
    // power-amp voicing (defaults = the original four models)
    float paAsym = 0.0f;          // push-pull imbalance: adds even harmonics as the power tubes break up
    float presenceHz = 3200.0f;
    float resonanceDb = -100.0f;  // -100: 2.5 dB for 3+ stage amps, 1 dB otherwise
    float g5 = 1.0f;              // gain of the optional 5th stage
    float coldBias3 = 0.0f;       // stage-4 bias offset (second cold clipper in cascaded high-gain preamps)
    float resonanceHz = 95.0f;    // speaker impedance peak the power amp "sees"
};

inline AmpModel* ampModels()
{
    static AmpModel m[11] = {
        // CLEAN: two stages, lots of headroom, Fender stack, power amp does the breakup
        { 2, 2.24f, 1.89f, 1.0f, 1.0f, { 15, 20, 20, 20 }, { 14000, 11000, 9000, 9000 }, 0.0f, 1200.0f, 9.0f, &stacks::fender, 17.0f, 0.4f, 3.0f, 1.0f, 2.9f },
        // CRUNCH: Plexi-style, two stages into a cathode follower, Marshall stack
        { 3, 3.08f, 3.12f, 2.68f, 1.0f, { 10, 25, 30, 30 }, { 12000, 9000, 7500, 7000 }, 0.0f, 1800.0f, 7.0f, &stacks::marshall, 15.0f, 0.6f, 4.0f, 1.0f, -5.9f },
        // LEAD: JCM800-style with a cold-biased clipper stage
        { 3, 1.75f, 19.2f, 3.8f, 1.0f, { 10, 60, 120, 120 }, { 11000, 8000, 6000, 6000 }, -0.55f, 2200.0f, 5.0f, &stacks::marshall, 15.0f, 0.5f, 3.0f, 1.0f, -8.0f },
        // MODERN: four cascaded stages, tight coupling, deep mid control
        { 4, 3.5f, 3.5f, 9.4f, 5.2f, { 10, 90, 160, 120 }, { 10000, 8000, 6500, 5500 }, -0.35f, 2500.0f, 4.0f, &stacks::modern, 14.0f, 0.5f, 2.5f, 1.0f, -8.4f },
        // TWEED 50: three-stage lead channel (pre gain) into four EL84s. Breaks up early and stays
        // touch-sensitive, chimey upper mids, power tubes compress and add even harmonics when pushed.
        { 3, 2.6f, 7.5f, 2.3f, 1.0f, { 12, 35, 45, 40 }, { 12500, 9500, 8000, 7500 }, -0.2f, 2000.0f, 6.0f, &stacks::tweed50, 16.0f, 0.9f, 5.5f, 0.95f, -6.0f,
          0.35f, 4200.0f, 1.2f },
        // CUSTOM 100: 70s British 100 W head (four EL34s, big transformers). Two clean preamp stages and huge
        // headroom: it stays clean and loud and lets a fuzz in front do the distortion, with a firm, punchy low end.
        { 2, 2.6f, 3.2f, 1.0f, 1.0f, { 12, 30, 30, 30 }, { 15000, 12000, 10000, 9000 }, 0.0f, 1500.0f, 6.0f, &stacks::custom, 16.0f, 0.35f, 2.6f, 1.0f, 0.0f,
          0.1f, 3600.0f, 1.5f },
        // BLUE LEAD: boutique US lead channel (EL34). Four stages, smooth and compressed singing sustain,
        // softer coupling than MODERN so the low end stays round.
        { 4, 3.0f, 3.8f, 7.5f, 4.0f, { 10, 60, 110, 100 }, { 9500, 7500, 6000, 5200 }, -0.4f, 2200.0f, 4.5f, &stacks::blue, 14.5f, 0.55f, 3.0f, 1.0f, -8.2f,
          0.15f, 3000.0f, 2.2f },
        // GERMAN LEAD: German four-channel head, lead channel (KT77/6550). Very tight bass, thick upper mids,
        // high gain that stays articulate.
        { 4, 3.6f, 3.8f, 9.0f, 5.5f, { 10, 100, 180, 140 }, { 9000, 7200, 6000, 5200 }, -0.35f, 2600.0f, 3.5f, &stacks::german, 14.5f, 0.5f, 2.4f, 1.0f, -9.6f,
          0.0f, 2800.0f, 3.0f },
        // IRON DUAL: dual-rectifier style modern channel (6L6, silicon rectifier). Four hot stages, the bass is
        // left loose and huge, a deep mid scoop in the tone stack, creamy saturation, a big speaker thump (Depth).
        { 4, 3.3f, 4.2f, 8.5f, 6.0f, { 10, 40, 75, 60 }, { 9000, 7000, 5600, 5000 }, -0.3f, 2400.0f, 4.0f, &stacks::iron, 15.5f, 0.6f, 3.2f, 1.0f, -9.0f,
          0.15f, 3400.0f, 3.5f, 1.0f, 0.0f, 85.0f },
        // RED THRASH: US high-gain red channel (6L6). Five cascaded stages with two cold-biased clippers and very
        // tight coupling: palm mutes stop dead, upper mids bite, the low end is firm rather than big.
        { 5, 3.2f, 4.0f, 9.0f, 6.5f, { 10, 120, 200, 160, 120 }, { 9500, 7500, 6200, 5600, 5200 }, -0.6f, 2600.0f, 3.5f, &stacks::thrash, 14.0f, 0.5f, 2.6f, 1.0f, -10.0f,
          0.1f, 3800.0f, 2.2f, 3.2f, -0.4f, 100.0f },
        // STEEL MODERN: contemporary ultra-tight high gain (KT88-style power section) for low tunings: very tight
        // coupling before the clipping stages, more top-end clarity, a shallow scoop and controlled lows.
        { 4, 3.6f, 3.8f, 9.5f, 6.5f, { 10, 150, 220, 180 }, { 10500, 8500, 7000, 6200 }, -0.45f, 2800.0f, 3.0f, &stacks::steel, 14.0f, 0.45f, 2.2f, 1.0f, -9.5f,
          0.05f, 4200.0f, 1.8f, 1.0f, 0.0f, 105.0f },
    };
    return m;
}
inline constexpr int kNumAmpModels = 11;
inline const AmpModel& ampModel (int i) { return ampModels()[juce::jlimit (0, kNumAmpModels - 1, i)]; }

//==============================================================================
// One channel of the oversampled nonlinear chain
struct Channel
{
    // pedal
    OnePole tsHp, tsFb, ratPre, ratHp60, ratHp1k5, ratGbw, ratFilt, fzHp1, fzHp2, fzLp, fzHpT;
    SVF tsTone, tsLp;
    float fzEnv = 0.0f;
    // preamp
    OnePole couple[5], miller[5];
    float shift[5] {};
    SVF bright;
    ToneStack stack;
    // power amp
    float sagEnv = 0.0f;
    SVF presence, resonance;
    OnePole otHp, otLp, dc;

    void reset()
    {
        for (auto* f : { &tsHp, &tsFb, &ratPre, &ratHp60, &ratHp1k5, &ratGbw, &ratFilt, &fzHp1, &fzHp2, &fzLp, &fzHpT, &otHp, &otLp, &dc }) f->reset();
        for (auto& c : couple) c.reset();
        for (auto& c : miller) c.reset();
        for (auto& s : shift) s = 0.0f;
        tsTone.reset(); tsLp.reset(); bright.reset(); stack.reset(); presence.reset(); resonance.reset();
        fzEnv = 0.0f; sagEnv = 0.0f;
    }
};

//==============================================================================
class Engine
{
public:
    // ---- UI feedback ----
    std::array<std::atomic<float>, kScope> uiScopeIn {}, uiScopeOut {};
    std::atomic<float> uiInPeak { 0 }, uiOutPeak { 0 }, uiHeat { 0 }, uiGate { 1 };
    std::atomic<int> uiScopePos { 0 };   // oldest sample of the scope ring (kScope is a power of two)

    void prepare (double sampleRate, int maxBlock, int oversampleLog2)
    {
        fs = sampleRate;
        osLog2 = juce::jlimit (1, 4, oversampleLog2);
        os = std::make_unique<juce::dsp::Oversampling<float>> (2, (size_t) osLog2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
        os->initProcessing ((size_t) maxBlock);
        fsO = fs * (double) (1 << osLog2);
        dryDelayLen = juce::jmax (1, (int) std::round (os->getLatencyInSamples())) ;
        for (auto& d : dry) d.assign ((size_t) dryDelayLen + 1, 0.0f);
        scratch.setSize (2, maxBlock);
        blockIn.assign ((size_t) juce::jmax (1, maxBlock), 0.0f);
        gateBuf.assign ((size_t) kSlice, 0.0f);
        for (auto& t : tight) t.reset();
        reset();
        lastAmp = -1; lastPedalKey = -1.0f; lastCoefKey.fill (-1.0e9f);
    }

    float latencySamples() const { return os != nullptr ? os->getLatencyInSamples() : 0.0f; }
    int oversampling() const { return 1 << osLog2; }

    void reset()
    {
        if (os) os->reset();
        for (auto& c : ch) c.reset();
        for (auto& d : dry) std::fill (d.begin(), d.end(), 0.0f);
        dryPos = 0; gateEnv = 0.0f; gateGain = 0.0f; gateOpen = false; holdCount = 0;
        for (auto& t : tight) t.reset();
        firstBlock = true;
        lastCoefKey.fill (-1.0e9f);
    }

    void setParams (const Params& p) { target = p; }

    // processes the buffer in slices of kSlice samples (see the note at the top of the file)
    void process (juce::AudioBuffer<float>& buffer)
    {
        const int n = buffer.getNumSamples();
        if (n == 0 || buffer.getNumChannels() == 0) return;
        const int keep = juce::jmin (n, (int) blockIn.size());
        std::copy (buffer.getReadPointer (0) + (n - keep), buffer.getReadPointer (0) + n, blockIn.begin());   // clean input for the scope
        peakIn = peakOut = 0.0f;
        for (int s = 0; s < n; s += kSlice)
        {
            juce::AudioBuffer<float> sub (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), s, juce::jmin (kSlice, n - s));
            processSlice (sub);
        }
        uiInPeak.store (peakIn); uiOutPeak.store (peakOut);
        // scope: ring buffer of the last kScope samples of channel 0 (input / output); the UI reads it from uiScopePos on
        const int sN = juce::jmin (keep, kScope);
        int w = uiScopePos.load (std::memory_order_relaxed);
        for (int i = 0; i < sN; ++i)
        {
            uiScopeIn[(size_t) w].store (blockIn[(size_t) (keep - sN + i)], std::memory_order_relaxed);
            uiScopeOut[(size_t) w].store (buffer.getSample (0, n - sN + i), std::memory_order_relaxed);
            w = (w + 1) & (kScope - 1);
        }
        uiScopePos.store (w, std::memory_order_release);
    }

private:
    static constexpr int kSlice = 32;

    void processSlice (juce::AudioBuffer<float>& buffer)
    {
        const int n = buffer.getNumSamples();
        const int nch = juce::jmin (2, buffer.getNumChannels());
        if (n == 0 || nch == 0) return;
        const auto& p = target;
        if (firstBlock) { cur = p; firstBlock = false; }

        // ---- block-rate parameter work ----
        const auto& M = ampModel (p.amp);
        const bool ampChanged = p.amp != lastAmp;
        if (ampChanged) { for (auto& c : ch) { c.stack.setParts (*M.stack); for (auto& s : c.shift) s = 0.0f; } lastAmp = p.amp; }
        // smoothing of knob positions per block (~30 ms)
        const float k = 1.0f - std::exp (-(float) n / (0.03f * (float) fs));
        // smooth towards the target and land on it exactly, so the coefficient work below can be skipped once a knob rests
        auto sm = [k] (float& c, float t) { c += (t - c) * k; if (std::abs (t - c) <= 1.0e-5f * (1.0f + std::abs (t))) c = t; };
        sm (cur.inputDb, p.inputDb); sm (cur.pDrive, p.pDrive); sm (cur.pTone, p.pTone); sm (cur.pLevelDb, p.pLevelDb); sm (cur.pBias, p.pBias);
        sm (cur.gain, p.gain); sm (cur.bass, p.bass); sm (cur.mid, p.mid); sm (cur.treble, p.treble); sm (cur.presence, p.presence);
        sm (cur.master, p.master); sm (cur.sag, p.sag); sm (cur.bright, p.bright); sm (cur.mix, p.mix); sm (cur.outDb, p.outDb); sm (cur.depth, p.depth);
        if (ampChanged) { cur.gain = p.gain; cur.bass = p.bass; cur.mid = p.mid; cur.treble = p.treble; }
        const float fo = (float) fsO;
        const std::array<float, 12> coefKey { cur.treble, cur.mid, cur.bass, cur.bright, cur.gain, cur.presence, cur.depth, cur.pDrive, cur.pTone,
                                              (float) p.amp, p.tightHz, fo };
        const bool coefsChanged = ampChanged || coefKey != lastCoefKey;
        lastCoefKey = coefKey;
        for (int c = 0; coefsChanged && c < 2; ++c)
        {
            auto& C = ch[c];
            C.stack.update (cur.treble / 10.0, cur.mid / 10.0, cur.bass / 10.0, fsO);
            for (int s = 0; s < 5; ++s) { C.couple[s].set (juce::jmax (1.0f, M.couple[s]), fo); C.miller[s].set (M.miller[s] > 0.0f ? M.miller[s] : 20000.0f, fo); }
            // bright cap: strongest at low gain (it bypasses the volume pot)
            C.bright.set (SVF::HighShelf, M.brightHz, 0.6f, cur.bright * M.brightMaxDb * (1.0f - 0.8f * cur.gain / 10.0f), fo);
            C.presence.set (SVF::HighShelf, M.presenceHz, 0.7f, (cur.presence - 5.0f) * 1.6f, fo);
            {
                // DEPTH: the speaker's impedance peak as seen by the power amp. 5 = the model's own amount, each step +-1 dB
                const float baseRes = M.resonanceDb > -99.0f ? M.resonanceDb : (M.stages >= 3 ? 2.5f : 1.0f);
                C.resonance.set (SVF::Bell, M.resonanceHz, 1.2f, juce::jmax (-4.0f, baseRes + (cur.depth - 5.0f) * 1.0f), fo);
            }
            C.otHp.set (45.0f, fo); C.otLp.set (12500.0f, fo); C.dc.set (8.0f, fo);
            // pedals
            const float d = cur.pDrive;
            C.tsHp.set (720.0f, fo);
            C.tsFb.set ((float) (1.0 / (juce::MathConstants<double>::twoPi * 51e-12 * (51e3 + d * d * 500e3))), fo);
            C.tsTone.set (SVF::HighShelf, 1400.0f, 0.6f, -14.0f + cur.pTone * 20.0f, fo);
            C.tsLp.set (SVF::LP, 7500.0f, 0.6f, 0.0f, fo);
            C.ratPre.set (25.0f, fo); C.ratHp60.set (60.0f, fo); C.ratHp1k5.set (1540.0f, fo);
            {
                const float rd = d * d * d * 100e3f;
                const float hfGain = 1.0f + rd / 560.0f + rd / 47.0f;
                C.ratGbw.set (juce::jlimit (2500.0f, 30000.0f, 4.0e6f / hfGain), fo);
            }
            C.ratFilt.set (32000.0f * std::pow (475.0f / 32000.0f, cur.pTone), fo);
            C.fzHp1.set (90.0f, fo); C.fzHp2.set (90.0f, fo); C.fzLp.set (420.0f, fo); C.fzHpT.set (1100.0f, fo);
        }
        if (coefsChanged) for (auto& t : tight) t.set (SVF::HP, juce::jmax (20.0f, p.tightHz), 0.7071f, 0.0f, (float) fs);

        const float inGain = juce::Decibels::decibelsToGain (cur.inputDb) * 0.6f;   // 0 dBFS -> 0.6 "volts"
        const float preGain = std::pow (cur.gain / 10.0f, 2.2f) * M.gainRange + 0.02f;
        const float paDrive = M.paDriveMin + std::pow (cur.master / 10.0f, 1.6f) * (M.paDriveMax - M.paDriveMin);
        const float stackMakeup = juce::Decibels::decibelsToGain (M.stackMakeupDb);
        const float paAsymBias = fastTanh (M.paAsym);
        const float pedalLevel = juce::Decibels::decibelsToGain (cur.pLevelDb);
        const float outGain = juce::Decibels::decibelsToGain (cur.outDb + (p.ampOn ? M.outTrimDb : 0.0f));

        // ---- gate detector (on the clean input) + tight filter, at base rate ----
        const float gateThr = juce::Decibels::decibelsToGain (p.gateDb);
        const float gateRel = std::exp (-1.0f / (0.001f * juce::jmax (5.0f, p.gateReleaseMs) * (float) fs));
        const float gateAtk = std::exp (-1.0f / (0.0008f * (float) fs));
        const float envRel = std::exp (-1.0f / (0.012f * (float) fs));
        const int holdLen = (int) (0.04 * fs);
        float inPk = 0.0f;
        gateBuf.resize ((size_t) n);
        for (int i = 0; i < n; ++i)
        {
            float a = 0.0f;
            for (int c = 0; c < nch; ++c) a = juce::jmax (a, std::abs (buffer.getSample (c, i)));
            inPk = juce::jmax (inPk, a);
            a *= juce::Decibels::decibelsToGain (cur.inputDb);
            gateEnv = a > gateEnv ? a : gateEnv * envRel;
            if (! p.gateOn) gateOpen = true;
            else if (gateOpen) { if (gateEnv < gateThr * 0.5f) { if (++holdCount > holdLen) gateOpen = false; } else holdCount = 0; }   // 6 dB hysteresis
            else if (gateEnv > gateThr) { gateOpen = true; holdCount = 0; }
            const float tgt = gateOpen ? 1.0f : 0.0f;
            gateGain = tgt + (gateGain - tgt) * (tgt > gateGain ? gateAtk : gateRel);
            gateBuf[(size_t) i] = gateGain;
        }
        uiGate.store (gateGain);

        // keep the clean signal for the dry mix and the scope
        for (int c = 0; c < 2; ++c) scratch.copyFrom (c, 0, buffer, juce::jmin (c, nch - 1), 0, n);

        // input gain + tight (base rate)
        for (int c = 0; c < nch; ++c)
        {
            float* x = buffer.getWritePointer (c);
            for (int i = 0; i < n; ++i) x[i] = tight[c].process (x[i]) * inGain;
        }

        // ---- oversampled nonlinear chain ----
        juce::dsp::AudioBlock<float> block (buffer.getArrayOfWritePointers(), (size_t) nch, (size_t) n);
        auto up = os->processSamplesUp (block);
        const int no = (int) up.getNumSamples();
        const float fz1 = 0.9995f;
        const float sagAtk = 1.0f - std::exp (-1.0f / (0.008f * fo)), sagRel = 1.0f - std::exp (-1.0f / (0.18f * fo));
        const float shAtk = 1.0f - std::exp (-1.0f / (0.002f * fo)), shRel = 1.0f - std::exp (-1.0f / (0.04f * fo));
        float heat = 0.0f;
        for (int c = 0; c < nch; ++c)
        {
            auto& C = ch[c];
            float* x = up.getChannelPointer ((size_t) c);
            for (int i = 0; i < no; ++i)
            {
                float v = x[i];
                // ---------- pedal ----------
                switch (p.pedal)
                {
                    case 1:   // Overdrive: mids-only gain, soft feedback clipping, clean bass added back
                    {
                        const float G = 1.0f + cur.pDrive * cur.pDrive * 117.0f;
                        const float w = C.tsFb.lp (C.tsHp.hp (v) * G);
                        float y = v + w / std::sqrt (1.0f + (w / 0.55f) * (w / 0.55f));   // diodes in the feedback loop
                        y = C.tsLp.process (C.tsTone.process (y));
                        v = y * pedalLevel * 0.6f;
                        break;
                    }
                    case 2:   // Distortion: op-amp gain with two frequency-dependent legs, GBW roll-off, hard diodes
                    {
                        const float rd = cur.pDrive * cur.pDrive * cur.pDrive * 100e3f;
                        const float u = C.ratPre.hp (v);
                        float w = u + rd * (C.ratHp60.hp (u) / 560.0f + C.ratHp1k5.hp (u) / 47.0f);
                        w = C.ratGbw.lp (w);
                        w = 4.5f * fastTanh (w / 4.5f);                  // op-amp rails
                        w = 0.6f * knee8 (w / 0.6f);                     // silicon diodes to ground
                        v = C.ratFilt.lp (w) * pedalLevel * 0.5f;
                        break;
                    }
                    case 3:   // Fuzz: two high-gain asymmetric stages, bias starve, Muff-style tone
                    {
                        const float g = 8.0f + cur.pDrive * cur.pDrive * 220.0f;
                        const float b = cur.pBias * 0.8f;
                        float u = C.fzHp1.hp (v) * g - C.fzEnv;
                        u = (u >= -b ? fastTanh (u + b) - fastTanh (b) : 0.6f * (fastTanh ((u + b) / 0.6f)) - fastTanh (b));
                        C.fzEnv = C.fzEnv * fz1 + juce::jmax (0.0f, u) * (1.0f - fz1) * (0.6f + 2.0f * cur.pBias);   // blocking / sputter
                        float w = C.fzHp2.hp (u) * (1.5f + 9.0f * cur.pDrive);
                        w = fastTanh (w);
                        const float lo = C.fzLp.lp (w), hi = C.fzHpT.hp (w);
                        v = ((1.0f - cur.pTone) * lo + cur.pTone * hi) * 0.55f * pedalLevel;
                        break;
                    }
                    default: break;
                }

                if (p.ampOn)
                {
                    // ---------- preamp ----------
                    float y = v;
                    for (int s = 0; s < M.stages; ++s)
                    {
                        float gs = s == 0 ? M.g1 : (s == 1 ? preGain : (s == 2 ? M.g3 : (s == 3 ? M.g4 : M.g5)));
                        float u = C.couple[s].hp (y) * gs;
                        if (s == 0) u = C.bright.process (u);
                        u -= C.shift[s];
                        float o;
                        if (s == 1 && M.coldBias != 0.0f) o = triode (u + M.coldBias) - triode (M.coldBias);
                        else if (s == 3 && M.coldBias3 != 0.0f) o = triode (u + M.coldBias3) - triode (M.coldBias3);
                        else o = triode (u);
                        // grid conduction shifts the operating point (blocking distortion on hard hits)
                        const float ex = juce::jmax (0.0f, u - 0.6f) * 0.35f;
                        C.shift[s] += (ex - C.shift[s]) * (ex > C.shift[s] ? shAtk : shRel);
                        y = -C.miller[s].lp (o);   // each stage inverts
                    }
                    heat += y * y;
                    // ---------- tone stack ----------
                    y = C.stack.process (y) * stackMakeup;
                    // ---------- power amp ----------
                    const float sagged = 1.0f / (1.0f + cur.sag * 1.6f * C.sagEnv);
                    float pa = (fastTanh (y * paDrive * sagged + M.paAsym) - paAsymBias) * M.paHeadroom;
                    C.sagEnv += (std::abs (pa) - C.sagEnv) * (std::abs (pa) > C.sagEnv ? sagAtk : sagRel);
                    pa = C.resonance.process (C.presence.process (pa));
                    pa = C.otLp.lp (C.otHp.hp (pa));
                    v = pa * 0.5f / paDriveNorm (paDrive);
                }
                v = C.dc.hp (v);
                x[i] = v;
            }
        }
        os->processSamplesDown (block);
        uiHeat.store (juce::jlimit (0.0f, 1.0f, std::sqrt (heat / (float) juce::jmax (1, no * nch)) * 1.3f));

        // ---- gate, dry mix, output (base rate) ----
        float outPk = 0.0f;
        const float wet = cur.mix, dryG = 1.0f - cur.mix;
        for (int c = 0; c < nch; ++c)
        {
            float* x = buffer.getWritePointer (c);
            const float* d = scratch.getReadPointer (c);
            int pos = dryPos;
            for (int i = 0; i < n; ++i)
            {
                const float delayed = dry[c][(size_t) pos];
                dry[c][(size_t) pos] = d[i];
                pos = (pos + 1) % (dryDelayLen + 1);
                x[i] = (x[i] * gateBuf[(size_t) i] * wet + delayed * dryG * (p.ampOn ? 0.5f : 1.0f)) * outGain;
                outPk = juce::jmax (outPk, std::abs (x[i]));
            }
            if (c == nch - 1) dryPos = pos;
        }
        peakIn = juce::jmax (peakIn, inPk); peakOut = juce::jmax (peakOut, outPk);
    }

public:
    // tone-stack magnitude of the current settings (for tests)
    double stackMagnitude (double hz) const { return ch[0].stack.magnitudeAt (hz, fsO); }

    // asymmetric triode: grid conduction rounds the positive side, cutoff clips the negative side harder,
    // plus a little square-law curvature for the 2nd harmonic at low levels
    static inline float triode (float u)
    {
        u = u + 0.08f * u * u / (1.0f + 0.5f * u * u);
        return u >= 0.0f ? fastTanh (u) : 1.5f * knee4 (u / 1.5f);
    }

private:
    static float paDriveNorm (float d) { return fastTanh (d * 0.35f) / 0.35f * 0.6f + 0.4f; }

    double fs = 48000.0, fsO = 192000.0;
    int osLog2 = 2;
    std::unique_ptr<juce::dsp::Oversampling<float>> os;
    Params target, cur;
    std::array<Channel, 2> ch;
    SVF tight[2];
    std::vector<float> dry[2];
    int dryDelayLen = 1, dryPos = 0;
    juce::AudioBuffer<float> scratch;
    std::vector<float> gateBuf, blockIn;
    float peakIn = 0.0f, peakOut = 0.0f;
    std::array<float, 12> lastCoefKey {};
    float gateEnv = 0.0f, gateGain = 1.0f;
    bool gateOpen = true, firstBlock = true;
    int holdCount = 0, lastAmp = -1;
    float lastPedalKey = -1.0f;
};

} // namespace dv
