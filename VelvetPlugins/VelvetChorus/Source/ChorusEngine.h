#pragma once

// Velvet Lagoon – modulation engine (chorus / ensemble / flanger / phaser / vibrato / rotary)
//
// Modes (indices are stored in old projects, so the order never changes):
//   0 CLASSIC I / 1 CLASSIC II / 2 CLASSIC I+II : the classic two-line 80s synth BBD chorus. Two short
//        lines (1.65-5.35 ms), inverse triangle LFOs at 0.513 / 0.863 Hz; I+II = fast 9.75 Hz shallow sine.
//   3 DIMENSIONAL : rack "spatial" chorus. Slow soft-clipped sine, shallow, each line mixed into its own
//        side and high-passed + polarity-inverted into the other side: wide but almost no audible wobble.
//   4 ENSEMBLE    : string-machine ensemble, three lines driven by slow + fast sines 120 degrees apart.
//   5 WIDE        : micro pitch-shift doubler (L up, R down by DETUNE cents), no wobble.
//   6 FLANGER     : 0.24-5 ms exponential sweep (even in pitch), +/- feedback, optional through-zero.
//   7 PHASER      : 4/6/8/12 first-order all-pass stages, exponential sweep, +/- feedback, stereo spread.
//   8 VIBRATO     : single modulated line per side (pitch wobble; use MIX 100 % for pure vibrato).
//   9 TRI-CHORUS  : three voices left / centre / right on a three-phase LFO (lush rack chorus).
//  10 ROTARY      : rotating horn + drum speaker (800 Hz crossover, Doppler + amplitude + HF shading,
//        two mics, slow/fast with separate horn and drum inertia).
//
// Shared character stage (BBD modes): fixed anti-alias/reconstruction low-pass, clock-dependent
// low-pass (a BBD's bandwidth falls as its delay gets longer), ADAA soft saturation, hiss, optional
// 2:1 compander around the delay lines. Every continuous control is smoothed per sample, modes are
// crossfaded (30 ms), bypass is crossfaded, the dry path is latency aligned (through-zero only).

#include <array>
#include <atomic>
#include <cmath>
#include <vector>
#include <juce_audio_basics/juce_audio_basics.h>
#include "LagoonDSP.h"

namespace ch
{

enum Mode
{
    ClassicI = 0, ClassicII, ClassicI_II, Dimensional, Ensemble, Wide,
    Flanger, Phaser, Vibrato, TriChorus, Rotary, kNumModes
};

inline bool isBbdMode (int m) { return m != Phaser && m != Rotary; }

struct Params
{
    int   mode = 0;
    float rate = 1.0f;           // multiplier on the mode's rate (0.25..4)
    float depth = 1.0f;          // multiplier on the mode's depth (0..2)
    float width = 1.0f;          // 0..1.5
    float toneHz = 20000.0f;     // wet low-pass (>= 19.9 kHz = open)
    float bassMonoHz = 120.0f;   // below this the wet signal is removed (<= 20.5 = off)
    float feedback = 0.0f;       // -0.9..0.9
    float vintage = 0.35f;       // 0..1
    float detuneCents = 9.0f;    // Wide mode
    float mix = 0.5f, outDb = 0.0f;
    // 2.0 additions
    bool  sync = false;
    double syncBeats = 4.0;      // LFO period in quarter notes
    double bpm = 120.0;
    bool  playing = false, ppqValid = false;
    double ppq = 0.0;
    float spread = 1.0f;         // 0..1 of the mode's stereo LFO offset
    float manual = 0.5f;         // 0..1, 0.5 = native centre delay / frequency
    int   shape = 0;             // 0 auto, 1 triangle, 2 sine, 3 rounded
    float hiss = 1.0f;           // 0..2, scales the vintage hiss
    bool  compander = false;
    bool  throughZero = false;
    int   stages = 0;            // 0:4 1:6 2:8 3:12
    bool  rotorFast = false;
    bool  bypass = false;
};

class Engine
{
public:
    static constexpr int kScope = 512;
    static constexpr float kTzMs = 2.5f;       // through-zero dry delay

    std::array<std::atomic<float>, 4> uiVoice {};       // per-voice value (ms, or Hz for the phaser)
    std::atomic<int> uiVoices { 2 }, uiUnit { 0 };       // unit 0 = ms, 1 = Hz
    std::array<std::atomic<float>, kScope> scopeL {}, scopeR {};
    std::atomic<int> scopePos { 0 };

    Engine()
    {
        for (auto& a : uiVoice) a.store (0.0f);
        for (auto& a : scopeL) a.store (0.0f);
        for (auto& a : scopeR) a.store (0.0f);
        (void) lg::SincTable::get();
    }

    int latencyFor (bool tz) const { return tz ? tzSamples : 0; }
    int getTzSamples() const { return tzSamples; }

    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        const int maxD = (int) std::ceil (0.085 * sampleRate);   // 85 ms
        for (auto* l : { &lineL, &lineR, &lineM, &hornLine, &drumLine }) l->prepare (maxD);
        tzSamples = juce::jmax (1, (int) std::lround (kTzMs * 0.001 * sampleRate));
        dryLine[0].prepare (tzSamples + 8);
        dryLine[1].prepare (tzSamples + 8);
        for (auto& c : comp) c.prepare (sr);
        for (auto& c : expd) c.prepare (sr);
        modeStep = 1.0f / (0.030f * sr);
        stepCtl = juce::jmax (1, (int) std::lround (sr / 3000.0f));   // coefficient update interval (~0.33 ms)
        dcA = std::exp (-lg::kTwoPi * 8.0f / sr);
        crossHpA = std::exp (-lg::kTwoPi * 250.0f / sr);
        cabA = std::exp (-lg::kTwoPi * 7000.0f / sr);
        for (auto& x : xover) x.set (800.0f, sr);
        firstBlock = true;
        reset();
    }

    void reset()
    {
        for (auto* l : { &lineL, &lineR, &lineM, &hornLine, &drumLine }) l->reset();
        dryLine[0].reset(); dryLine[1].reset();
        for (auto& c : comp) c.reset();
        for (auto& c : expd) c.reset();
        for (int m = 0; m < kNumModes; ++m) { modeGain[(size_t) m] = 0.0f; phase[(size_t) m] = 0.0f; }
        ensFast = 0.0f; widePh = 0.0f;
        for (auto& f : fixLp) f.z = 0.0f;
        for (auto& f : clockLp) f.reset();
        for (auto& a : sat) a.reset();
        for (auto& a : phSat) a.reset();
        for (auto& f : toneLp) f.reset();
        for (auto& f : wetHp) f.reset();
        for (auto& f : dryLp) f.reset();
        dcX[0] = dcX[1] = dcY[0] = dcY[1] = 0.0f;
        crossZ[0] = crossZ[1] = 0.0f;
        fbZ[0] = fbZ[1] = 0.0f;
        resetPhaser(); resetRotary();
        firstBlock = true;
        scopeDec = 0;
    }

    void setParams (const Params& p) { params = p; }

    void process (float* L, float* R, int n)
    {
        const Params& p = params;
        const bool stereoIn = R != nullptr;
        const int target = juce::jlimit (0, kNumModes - 1, p.mode);

        if (firstBlock) snapSmoothers (target);
        firstBlock = false;

        // ---- per block constants
        const float rateMul = juce::jlimit (0.05f, 8.0f, p.rate);
        const double bpm = (p.bpm > 1.0 && p.bpm < 1000.0) ? p.bpm : 120.0;
        const float syncHz = (float) (bpm / 60.0 / juce::jmax (0.0625, p.syncBeats));
        const float toneT = std::log (juce::jlimit (500.0f, 20000.0f, p.toneHz));
        const float openT = p.toneHz >= 19900.0f ? 1.0f : 0.0f;
        const float bassT = std::log (juce::jlimit (20.0f, 1000.0f, p.bassMonoHz));
        const float bassOnT = p.bassMonoHz > 20.5f ? 1.0f : 0.0f;
        const float outT = juce::Decibels::decibelsToGain (p.outDb);
        const float tzT = p.throughZero ? 1.0f : 0.0f;
        const float compT = p.compander ? 1.0f : 0.0f;
        const float bypT = p.bypass ? 1.0f : 0.0f;
        const float hissBase = 0.0004f * juce::jlimit (0.0f, 2.0f, p.hiss);
        const int stageSel = juce::jlimit (0, 3, p.stages);
        const float minMs = (float) (lg::DelayLine::kMinDelay + 0.5f) * 1000.0f / sr;
        const float msToS = 0.001f * sr;

        // host-synced LFO: nudge each running LFO towards the transport phase over ~150 ms
        std::array<float, kNumModes> phaseCorr {};
        const bool lock = p.sync && p.playing && p.ppqValid;
        if (lock)
        {
            const double cyc = p.ppq / juce::jmax (0.0625, p.syncBeats);
            const float tgt = (float) (cyc - std::floor (cyc));
            const float frac = juce::jmin (1.0f, (float) n / (0.15f * sr));
            for (int m = 0; m < kNumModes; ++m)
            {
                float e = tgt - phase[(size_t) m];
                e -= std::floor (e + 0.5f);
                phaseCorr[(size_t) m] = e * frac / (float) n;
            }
        }

        // rotor speeds
        const float hornT = (p.rotorFast ? 6.70f : 0.80f) * rateMul;
        const float drumT = (p.rotorFast ? 5.70f : 0.67f) * rateMul;

        for (int i = 0; i < n; ++i)
        {
            const float inL = L[i], inR = stereoIn ? R[i] : L[i];

            // ---- smoothed controls
            const float depth   = sDepth.next (juce::jlimit (0.0f, 2.0f, p.depth));
            const float manual  = sManual.next (juce::jlimit (0.0f, 1.0f, p.manual));
            const float spread  = sSpread.next (juce::jlimit (0.0f, 1.0f, p.spread));
            const float fbAmt   = sFb.next (juce::jlimit (-0.9f, 0.9f, p.feedback));
            const float vint    = sVint.next (juce::jlimit (0.0f, 1.0f, p.vintage));
            const float width   = sWidth.next (juce::jlimit (0.0f, 1.5f, p.width));
            const float mix     = sMix.next (juce::jlimit (0.0f, 1.0f, p.mix));
            const float detune  = sDetune.next (juce::jlimit (0.0f, 50.0f, p.detuneCents));
            const float outG    = sOut.next (outT);
            const float tzAmt   = sTz.next (tzT);
            const float compAmt = sComp.next (compT);
            const float bypAmt  = sByp.next (bypT);
            const float lnRate  = sRate.next (std::log (rateMul));
            const float toneLn  = sTone.next (toneT);
            const float openAmt = sOpen.next (openT);
            const float bassLn  = sBass.next (bassT);
            const float bassAmt = sBassOn.next (bassOnT);
            for (int s = 0; s < 4; ++s) stageW[(size_t) s] = sStage[(size_t) s].next (s == stageSel ? 1.0f : 0.0f);
            if (! juce::exactlyEqual (manual, cManual)) { cManual = manual; cMf = std::exp2 ((manual - 0.5f) * 4.0f); }   // x0.25 .. x4
            if (! juce::exactlyEqual (lnRate, cLnRate)) { cLnRate = lnRate; cRMul = std::exp (lnRate); }
            const float mf = cMf, rMul = cRMul;

            // mode gains (linear 30 ms crossfade)
            int activeCount = 0;
            for (int m = 0; m < kNumModes; ++m)
            {
                float& gm = modeGain[(size_t) m];
                const float t = m == target ? 1.0f : 0.0f;
                if (! juce::exactlyEqual (gm, t))
                {
                    if (juce::exactlyEqual (gm, 0.0f)) activateMode (m);
                    gm = t > gm ? juce::jmin (t, gm + modeStep) : juce::jmax (t, gm - modeStep);
                }
                if (gm > 0.0f) active[(size_t) activeCount++] = m;
            }

            // ---- coefficient updates (every ~0.33 ms)
            if (ctlCount <= 0)
            {
                ctlCount = stepCtl;
                const float th = std::exp (toneLn);
                for (auto& f : toneLp) f.set (th, sr);
                const float bh = std::exp (bassLn);
                for (auto& f : wetHp) f.set (bh, sr);
                for (auto& f : dryLp) f.set (bh, sr);
                fixA = std::exp (-lg::kTwoPi * (19000.0f - 11500.0f * vint) / sr);
                // BBD bandwidth: fclk = N / (2 d), usable audio ~0.42 fclk, blended in with VINTAGE (log domain)
                for (int c = 0; c < 2; ++c)
                {
                    constexpr float open = 24000.0f;
                    float fc = open;
                    if (clockStages > 0.0f)
                        fc = 0.42f * clockStages / (2.0f * juce::jmax (0.2f, clockMs[c]) * 0.001f);
                    clockFc[c] = fc >= open ? open : open * std::pow (fc / open, vint);
                    if (clockFc[c] < 23900.0f) clockLp[(size_t) c].set (juce::jmin (clockFc[c], 0.45f * sr), sr);
                }
            }
            --ctlCount;

            // ---- dry path (latency aligned when through-zero is on)
            dryLine[0].push (inL); dryLine[1].push (inR);
            const float dL = tzAmt > 0.0f ? inL + (dryLine[0].readInt (tzSamples) - inL) * tzAmt : inL;
            const float dR = tzAmt > 0.0f ? inR + (dryLine[1].readInt (tzSamples) - inR) * tzAmt : inR;
            const float tzOff = (float) tzSamples * tzAmt;           // extra delay on every wet path

            // ---- write the delay lines (input + feedback, optionally 2:1 compressed)
            {
                const float fL = softClip (fbZ[0]), fR = softClip (fbZ[1]);
                float wL = inL + fL, wR = inR + fR, wM = 0.5f * (inL + inR) + 0.5f * (fL + fR);
                if (compAmt > 0.0f)
                {
                    wL += (comp[0].compress (wL) - wL) * compAmt;
                    wR += (comp[1].compress (wR) - wR) * compAmt;
                    wM += (comp[2].compress (wM) - wM) * compAmt;
                }
                lineL.push (wL); lineR.push (wR); lineM.push (wM);
            }

            // ---- run every active mode
            float bbdL = 0, bbdR = 0, cleanL = 0, cleanR = 0, bbdW = 0, fbNorm = 0, dimCross = 0;
            float clockLnL = 0, clockLnR = 0, clockW = 0, stagesAcc = 0;
            for (int ai = 0; ai < activeCount; ++ai)
            {
                const int m = active[(size_t) ai];
                const float gm = modeGain[(size_t) m];
                const bool show = m == target;
                float hz = baseRate (m) * rMul;
                if (p.sync && m != Rotary && m != Wide) hz = syncHz;
                float& ph = phase[(size_t) m];
                ph += hz / sr + phaseCorr[(size_t) m];
                ph -= std::floor (ph);

                ModeOut o;
                switch (m)
                {
                    case ClassicI: case ClassicII: case ClassicI_II: case Dimensional:
                        o = runTwoLine (m, ph, depth, mf, spread, minMs, msToS, tzOff, show); break;
                    case Ensemble:  o = runEnsemble (ph, depth, mf, spread, minMs, msToS, tzOff, show); break;
                    case Wide:      o = runWide (detune, tzOff, show); break;
                    case Flanger:   o = runFlanger (ph, depth, mf, spread, minMs, msToS, tzAmt, show); break;
                    case Phaser:    o = runPhaser (ph, depth, mf, spread, fbAmt, vint, dL, dR, show); break;
                    case Vibrato:   o = runVibrato (ph, depth, mf, spread, minMs, msToS, tzOff, show); break;
                    case TriChorus: o = runTri (ph, depth, mf, spread, minMs, msToS, tzOff, show); break;
                    case Rotary:    o = runRotary (depth, spread, vint, dL, dR, hornT, drumT, show); break;
                    default: break;
                }
                const float g = gm * modeTrim (m);
                if (isBbdMode (m))
                {
                    bbdL += o.l * g; bbdR += o.r * g; bbdW += gm;
                    fbNorm += gm * o.fbNorm;
                    if (m == Dimensional) dimCross += gm;
                    if (o.clockMsL > 0.0f)
                    {
                        clockLnL += gm * o.clockMsL; clockLnR += gm * o.clockMsR; clockW += gm;
                        stagesAcc += gm * o.stagesBbd;
                    }
                }
                else { cleanL += o.l * g; cleanR += o.r * g; }
            }

            // ---- BBD character on the delay-line wet signal
            float wl = bbdL, wr = bbdR;
            if (bbdW > 0.0f)
            {
                // clock-dependent bandwidth (coefficients are refreshed at control rate)
                if (clockW > 0.0f)
                {
                    clockMs[0] = clockLnL / clockW; clockMs[1] = clockLnR / clockW;
                    clockStages = stagesAcc / clockW;
                }
                else clockStages = 0.0f;
                const bool satOn = vint > 0.0005f;
                const float s = 1.0f + 1.6f * vint, b = 0.05f * vint;
                const float hissG = hissBase * vint * (1.0f + 3.0f * compAmt);
                for (int c = 0; c < 2; ++c)
                {
                    float& x = c == 0 ? wl : wr;
                    if (satOn)
                    {
                        x += hissG * noise.gauss();
                        x = fixLp[(size_t) (c * 2)].lp (x, fixA);
                        x = fixLp[(size_t) (c * 2 + 1)].lp (x, fixA);
                        if (clockFc[c] < 23900.0f) x = clockLp[(size_t) c].lp (x);
                    }
                    x = sat[(size_t) c].process (x, s, b, satOn);   // 2x oversampled, filters always run
                    if (satOn)
                    {
                        // DC blocker (the asymmetry adds a little DC)
                        const float y = x - dcX[c] + dcA * dcY[c];
                        dcX[c] = x; dcY[c] = lg::flushDenorm (y); x = y;
                    }
                }
                if (compAmt > 0.0f)
                {
                    wl += (expd[0].expand (wl) - wl) * compAmt;
                    wr += (expd[1].expand (wr) - wr) * compAmt;
                }
                // feedback taps the processed wet (like a real BBD: repeats get darker), normalised
                const float fbScale = fbAmt * (fbNorm / juce::jmax (1.0e-6f, bbdW));
                fbZ[0] = lg::flushDenorm (wl * fbScale);
                fbZ[1] = lg::flushDenorm (wr * fbScale);
                // dimensional matrix: high-passed, polarity inverted cross feed
                if (dimCross > 0.0f)
                {
                    const float k = 0.42f * dimCross;
                    crossZ[0] = lg::flushDenorm (wl + (crossZ[0] - wl) * crossHpA);
                    crossZ[1] = lg::flushDenorm (wr + (crossZ[1] - wr) * crossHpA);
                    const float hl = wl - crossZ[0], hr = wr - crossZ[1];
                    const float a = wl, b2 = wr;
                    wl = a - k * hr;
                    wr = b2 - k * hl;
                }
            }
            else { fbZ[0] = fbZ[1] = 0.0f; }

            wl += cleanL; wr += cleanR;

            // ---- wet tone, bass keep, width
            float fillL = 0.0f, fillR = 0.0f;
            for (int c = 0; c < 2; ++c)
            {
                float& x = c == 0 ? wl : wr;
                const float t = toneLp[(size_t) c].lp (x);
                x = t + (x - t) * openAmt;
                if (bassAmt > 0.0f)
                {
                    const float h = wetHp[(size_t) c].hp (x);
                    x += (h - x) * bassAmt;
                    (c == 0 ? fillL : fillR) = dryLp[(size_t) c].lp (c == 0 ? dL : dR) * bassAmt;
                }
            }
            const float mid = 0.5f * (wl + wr), side = 0.5f * (wl - wr) * width;
            wl = mid + side; wr = mid - side;

            // ---- mix (equal power, +1.6 dB makeup around 50 % so A/B stays level matched)
            if (! juce::exactlyEqual (mix, cMix))
            {
                cMix = mix;
                cDryG = std::cos (mix * lg::kPi * 0.5f);
                cWetG = std::sin (mix * lg::kPi * 0.5f);
                cMakeup = 1.0f + 0.2f * std::sin (mix * lg::kPi);
            }
            const float dryG = cDryG, wetG = cWetG, makeup = cMakeup;
            const float fillG = 1.0f - dryG * makeup;
            float oL = ((dL * dryG + wl * wetG) * makeup + fillL * fillG) * outG;
            float oR = ((dR * dryG + wr * wetG) * makeup + fillR * fillG) * outG;
            if (bypAmt > 0.0f) { oL += (dL - oL) * bypAmt; oR += (dR - oR) * bypAmt; }

            if (stereoIn) { L[i] = oL; R[i] = oR; }
            else L[i] = 0.5f * (oL + oR);

            if (++scopeDec >= 4)
            {
                scopeDec = 0;
                const int sp = scopePos.load (std::memory_order_relaxed);
                scopeL[(size_t) sp].store (oL, std::memory_order_relaxed);
                scopeR[(size_t) sp].store (oR, std::memory_order_relaxed);
                scopePos.store ((sp + 1) % kScope, std::memory_order_relaxed);
            }
        }
        for (int v = 0; v < 4; ++v) uiVoice[(size_t) v].store (uiLocal[v], std::memory_order_relaxed);
        uiVoices.store (uiCountLocal, std::memory_order_relaxed);
        uiUnit.store (target == Phaser ? 1 : 0, std::memory_order_relaxed);
    }

    // native LFO rate of each mode (Hz) before the RATE multiplier
    static float baseRate (int m)
    {
        switch (m)
        {
            case ClassicI: return 0.513f;   case ClassicII: return 0.863f;  case ClassicI_II: return 9.75f;
            case Dimensional: return 0.25f; case Ensemble: return 0.62f;    case Wide: return 0.0f;
            case Flanger: return 0.20f;     case Phaser: return 0.40f;      case Vibrato: return 5.5f;
            case TriChorus: return 0.55f;   case Rotary: return 0.0f;
            default: return 0.5f;
        }
    }

    // wet trims that keep every mode at the same loudness (measured on pink noise, MIX 50 %)
    static float modeTrim (int m)
    {
        switch (m)
        {
            case ClassicI: case ClassicII: case ClassicI_II: return 1.0f;
            case Dimensional: return 1.0f;
            case Ensemble:    return 1.0f;
            case Wide:        return 1.0f;
            case Flanger:     return 0.92f;
            case Phaser:      return 0.72f;
            case Vibrato:     return 1.0f;
            case TriChorus:   return 0.80f;
            case Rotary:      return 1.12f;
            default: return 1.0f;
        }
    }

private:
    struct ModeOut { float l = 0, r = 0, fbNorm = 1.0f, clockMsL = 0, clockMsR = 0, stagesBbd = 0; };

    static inline float softClip (float x)
    {
        const float a = std::abs (x);
        if (a < 0.8f) return x;
        const float y = 0.8f + 0.2f * std::tanh ((a - 0.8f) * 5.0f);
        return x < 0.0f ? -y : y;
    }

    inline float shapeOf (int m, float ph) const
    {
        int s = params.shape;
        if (s == 0)
        {
            switch (m)
            {
                case ClassicI: case ClassicII: case Flanger: case Phaser: s = 1; break;
                case Dimensional: s = 3; break;
                default: s = 2; break;
            }
        }
        if (s == 1) return lg::lfoTri (ph);
        if (s == 3) return lg::lfoRound (ph);
        return lg::lfoSin (ph);
    }

    static inline float wrap01 (float x) { return x - (float) (int) x; }   // x >= 0

    // delay (ms) of a voice with base b and swing a, clamped so it never folds against the minimum
    static inline float voiceMs (float base, float swing, float lfo, float minMs)
    {
        const float a = juce::jmin (swing, juce::jmax (0.0f, base - minMs));
        return juce::jmax (minMs, base + a * lfo);
    }

    ModeOut runTwoLine (int m, float ph, float depth, float mf, float spread, float minMs, float msToS, float tzOff, bool show)
    {
        float base = 3.5f, sw = 1.85f, stages = 256.0f;
        if (m == ClassicI_II) { base = 3.4f; sw = 0.32f; }
        if (m == Dimensional) { base = 6.2f; sw = 0.55f; stages = 1024.0f; }
        base *= mf;
        const float l1 = shapeOf (m, ph), l2 = shapeOf (m, wrap01 (ph + 0.5f * spread));
        const float dl = voiceMs (base, sw * depth, l1, minMs), dr = voiceMs (base, sw * depth, l2, minMs);
        ModeOut o;
        o.l = lineL.read (dl * msToS + tzOff);
        o.r = lineR.read (dr * msToS + tzOff);
        o.clockMsL = dl; o.clockMsR = dr; o.stagesBbd = stages;
        if (show) { uiLocal[0] = dl; uiLocal[1] = dr; uiCountLocal = 2; }
        return o;
    }

    ModeOut runEnsemble (float ph, float depth, float mf, float spread, float minMs, float msToS, float tzOff, bool show)
    {
        ensFast = wrap01 (ensFast + 6.1f / sr);
        static constexpr float gL[3] { 1.0f, 0.6f, 0.15f }, gR[3] { 0.15f, 0.6f, 1.0f };
        const float base = 8.0f * mf;
        ModeOut o;
        float dsum = 0.0f;
        for (int v = 0; v < 3; ++v)
        {
            const float off = spread * (float) v / 3.0f;
            const float slow = shapeOf (Ensemble, wrap01 (ph + off));
            const float fast = lg::fastSin2Pi (ensFast + (float) v / 3.0f);
            const float d = voiceMs (base, 1.3f * depth, 0.8f * slow + 0.2f * fast, minMs);
            const float x = lineM.read (d * msToS + tzOff);
            o.l += x * gL[v]; o.r += x * gR[v];
            dsum += d;
            if (show) uiLocal[v] = d;
        }
        o.l *= 0.8f; o.r *= 0.8f;
        o.fbNorm = 1.0f / 1.4f;
        o.clockMsL = o.clockMsR = dsum / 3.0f; o.stagesBbd = 512.0f;
        if (show) uiCountLocal = 3;
        return o;
    }

    ModeOut runWide (float detune, float tzOff, bool show)
    {
        // two crossfaded ramp taps per side; L pitched up, R pitched down. R runs a quarter cycle
        // later so the crossfades of the two sides never line up (less audible "flutter" in mono).
        const float winS = 0.030f * sr;
        if (! juce::exactlyEqual (detune, cDetune)) { cDetune = detune; cRatio = std::pow (2.0f, detune / 1200.0f) - 1.0f; }
        const float ratio = cRatio;
        widePh = wrap01 (widePh + std::abs (ratio) / winS);
        ModeOut o;
        for (int c = 0; c < 2; ++c)
        {
            float acc = 0.0f;
            const float base = widePh + (c == 1 ? 0.25f : 0.0f);
            for (int t = 0; t < 2; ++t)
            {
                const float ph = wrap01 (base + 0.5f * (float) t);
                const float d = c == 0 ? (1.0f - ph) : ph;     // falling delay = pitch up
                const float dS = 0.002f * sr + d * winS;
                const float g = lg::fastSin2Pi (0.5f * ph);
                acc += (c == 0 ? lineL : lineR).read (dS + tzOff) * g * g;
            }
            (c == 0 ? o.l : o.r) = acc;
        }
        if (show)
        {
            uiLocal[0] = 2.0f + (1.0f - widePh) * 30.0f;
            uiLocal[1] = 2.0f + wrap01 (widePh + 0.25f) * 30.0f;
            uiCountLocal = 2;
        }
        o.stagesBbd = 0.0f;
        return o;
    }

    ModeOut runFlanger (float ph, float depth, float mf, float spread, float minMs, float msToS, float tzAmt, bool show)
    {
        ModeOut o;
        const float tz = (float) tzSamples / msToS;     // ms
        float d[2];
        for (int c = 0; c < 2; ++c)
        {
            const float lfo = shapeOf (Flanger, wrap01 (ph + (c == 1 ? 0.5f * spread : 0.0f)));
            // classic: exponential sweep around 1.1 ms (0.24 .. 5 ms at 100 %)
            const float classic = juce::jmax (minMs, 1.1f * mf * std::exp2 (2.2f * depth * lfo));
            // through-zero: the wet sweeps through the (delayed) dry
            const float amp = juce::jmin (2.0f * depth, tz - minMs - 0.05f);
            const float off = juce::jlimit (-(tz - minMs), 6.0f, (mf - 1.0f) * 1.0f);
            const float tzd = juce::jmax (minMs, tz + off + amp * lfo);
            d[c] = (classic + tz * tzAmt) * (1.0f - tzAmt) + tzd * tzAmt;
        }
        const float pol = 1.0f - 2.0f * tzAmt * 0.97f;   // through-zero uses the inverted wet (deep null)
        o.l = lineL.read (d[0] * msToS) * pol;
        o.r = lineR.read (d[1] * msToS) * pol;
        o.clockMsL = d[0]; o.clockMsR = d[1]; o.stagesBbd = 512.0f;
        if (show) { uiLocal[0] = d[0]; uiLocal[1] = d[1]; uiCountLocal = 2; }
        return o;
    }

    ModeOut runVibrato (float ph, float depth, float mf, float spread, float minMs, float msToS, float tzOff, bool show)
    {
        const float base = juce::jmax (1.0f, 3.0f * mf);
        // stereo vibrato: at most 90 degrees between the sides (180 would turn the mono sum into a chorus)
        const float l1 = shapeOf (Vibrato, ph), l2 = shapeOf (Vibrato, wrap01 (ph + 0.25f * spread));
        const float dl = voiceMs (base, 0.42f * depth, l1, minMs), dr = voiceMs (base, 0.42f * depth, l2, minMs);
        ModeOut o;
        o.l = lineL.read (dl * msToS + tzOff);
        o.r = lineR.read (dr * msToS + tzOff);
        o.clockMsL = dl; o.clockMsR = dr; o.stagesBbd = 512.0f;
        if (show) { uiLocal[0] = dl; uiLocal[1] = dr; uiCountLocal = 2; }
        return o;
    }

    ModeOut runTri (float ph, float depth, float mf, float spread, float minMs, float msToS, float tzOff, bool show)
    {
        const float base = 7.0f * mf;
        static constexpr float gL[3] { 1.0f, 0.7071f, 0.0f }, gR[3] { 0.0f, 0.7071f, 1.0f };
        ModeOut o;
        float dsum = 0.0f;
        for (int v = 0; v < 3; ++v)
        {
            const float lfo = shapeOf (TriChorus, wrap01 (ph + spread * (float) v / 3.0f));
            const float d = voiceMs (base, 2.0f * depth, lfo, minMs);
            const auto& line = v == 0 ? lineL : (v == 1 ? lineM : lineR);
            const float x = line.read (d * msToS + tzOff);
            o.l += x * gL[v]; o.r += x * gR[v];
            dsum += d;
            if (show) uiLocal[v] = d;
        }
        o.fbNorm = 1.0f / 1.7071f;
        o.clockMsL = o.clockMsR = dsum / 3.0f; o.stagesBbd = 1024.0f;
        if (show) uiCountLocal = 3;
        return o;
    }

    //--------------------------------------------------------------------------
    // Phaser
    std::array<std::array<lg::OnePoleAP, 12>, 2> ap {};
    std::array<float, 2> phFb {};
    std::array<float, 4> stageW { 1, 0, 0, 0 };
    std::array<lg::Smooth, 4> sStage {};
    void resetPhaser()
    {
        for (auto& c : ap) for (auto& s : c) s.s = 0.0f;
        phFb = { 0.0f, 0.0f };
    }

    // tan() via a [3/2] Pade approximant (plenty for an all-pass pre-warp, x <= 1.4)
    static inline float fastTan (float x) { const float x2 = x * x; return x * (15.0f - x2) / (15.0f - 6.0f * x2); }

    ModeOut runPhaser (float ph, float depth, float mf, float spread, float fb, float vint,
                       float dL, float dR, bool show)
    {
        static constexpr float stagger[12] { 1.0f, 1.07f, 0.94f, 1.12f, 0.9f, 1.04f, 0.97f, 1.09f, 0.92f, 1.02f, 0.96f, 1.06f };
        static constexpr int taps[4] { 4, 6, 8, 12 };
        ModeOut o;
        const float centre = 650.0f * mf;
        const float oct = juce::jmin (9.0f, 4.6f * depth);
        const float drive = 1.0f + 1.2f * vint;
        for (int c = 0; c < 2; ++c)
        {
            const float lfo = shapeOf (Phaser, wrap01 (ph + (c == 1 ? 0.5f * spread : 0.0f)));
            const float fc = juce::jlimit (20.0f, 0.42f * sr, centre * std::exp2 (0.5f * oct * lfo));
            if (show) uiLocal[c] = fc;
            float x = phSat[(size_t) c].process (c == 0 ? dL : dR, drive, 0.03f * vint, vint > 0.0005f);
            x += softClip (phFb[(size_t) c]) * fb;
            float tapOut[4] {};
            int ti = 0;
            const float w0 = lg::kPi / sr;
            for (int s = 0; s < 12; ++s)
            {
                const float g = fastTan (w0 * juce::jmin (0.42f * sr, fc * stagger[s]));
                x = ap[(size_t) c][(size_t) s].process (x, g / (1.0f + g));
                if (ti < 4 && s + 1 == taps[ti]) tapOut[ti++] = x;
            }
            float y = 0.0f;
            for (int t = 0; t < 4; ++t) y += tapOut[t] * stageW[(size_t) t];
            phFb[(size_t) c] = lg::flushDenorm (y);
            (c == 0 ? o.l : o.r) = y;
        }
        if (show) uiCountLocal = 2;
        return o;
    }

    //--------------------------------------------------------------------------
    // Rotary speaker
    std::array<lg::SVF, 4> xover {};          // LP, LP, HP, HP (Linkwitz-Riley 4th order at 800 Hz)
    float hornHz = 0.8f, drumHz = 0.67f, hornPh = 0.0f, drumPh = 0.25f;
    std::array<lg::OnePole, 2> hornShade {}, cab {};
    lg::SatOS rotDrive;
    float cabA = 0.0f;
    void resetRotary()
    {
        for (auto& x : xover) x.reset();
        for (auto& f : hornShade) f.z = 0.0f;
        for (auto& f : cab) f.z = 0.0f;
        rotDrive.reset();
        hornLine.reset(); drumLine.reset();
    }

    ModeOut runRotary (float depth, float spread, float vint, float dL, float dR, float hornT, float drumT, bool show)
    {
        // inertia: the light horn spins up in ~0.7 s, the heavy drum needs ~4 s
        const float aHu = 1.0f - std::exp (-1.0f / (0.65f * sr)), aHd = 1.0f - std::exp (-1.0f / (0.9f * sr));
        const float aDu = 1.0f - std::exp (-1.0f / (3.5f * sr)),  aDd = 1.0f - std::exp (-1.0f / (4.5f * sr));
        hornHz += (hornT - hornHz) * (hornT > hornHz ? aHu : aHd);
        drumHz += (drumT - drumHz) * (drumT > drumHz ? aDu : aDd);
        hornPh = wrap01 (hornPh + hornHz / sr);
        drumPh = wrap01 (drumPh + drumHz / sr);

        float m = 0.5f * (dL + dR);
        m = rotDrive.process (m, 1.0f + 2.0f * vint, 0.08f * vint, vint > 0.0005f);
        const float lo = xover[1].lp (xover[0].lp (m));
        const float hi = xover[3].hp (xover[2].hp (m));
        hornLine.push (hi); drumLine.push (lo);

        const float dA = juce::jmin (1.0f, depth);
        const float half = 0.5f * spread * lg::kPi;   // mics at +/- half (spread 100 % = opposite sides)
        const float msToS = 0.001f * sr;
        ModeOut o;
        for (int c = 0; c < 2; ++c)
        {
            const float mic = c == 0 ? -half : half;
            const float rh = lg::kTwoPi * hornPh - mic, rd = lg::kTwoPi * drumPh - mic;
            const float ch = std::cos (rh), cd = std::cos (rd);
            const float hd = 1.2f - 0.44f * depth * ch;      // horn radius ~15 cm -> +/-0.44 ms
            const float dd = 1.2f - 0.12f * depth * cd;
            float h = hornLine.read (juce::jmax (0.3f, hd) * msToS);
            const float shadeFc = 4000.0f + 12000.0f * (0.5f + 0.5f * ch);
            h = hornShade[(size_t) c].lp (h, std::exp (-lg::kTwoPi * shadeFc / sr));
            h = cab[(size_t) c].lp (h, cabA);
            // amplitude: loudest when the horn / drum opening faces the mic; normalised to unity average
            h *= (1.0f - 0.55f * dA * 0.5f * (1.0f - ch)) / (1.0f - 0.275f * dA);
            float d = drumLine.read (juce::jmax (0.3f, dd) * msToS);
            d *= (1.0f - 0.35f * dA * 0.5f * (1.0f - cd)) / (1.0f - 0.175f * dA);
            (c == 0 ? o.l : o.r) = h + d;
            if (show && c == 0) { uiLocal[0] = hd; uiLocal[1] = dd; }
        }
        if (show) uiCountLocal = 2;
        return o;
    }

    //--------------------------------------------------------------------------
    void activateMode (int m)
    {
        if (m == Phaser) resetPhaser();
        if (m == Rotary)
        {
            resetRotary();
            hornHz = (params.rotorFast ? 6.7f : 0.8f) * params.rate;
            drumHz = (params.rotorFast ? 5.7f : 0.67f) * params.rate;
        }
    }

    void snapSmoothers (int target)
    {
        const auto& p = params;
        for (auto* s : { &sDepth, &sManual, &sSpread, &sFb, &sVint, &sWidth, &sMix, &sDetune, &sOut, &sTz, &sComp, &sByp,
                         &sTone, &sOpen, &sBass, &sBassOn })
            s->setTime (0.02f, sr);
        sDepth.setTime (0.05f, sr); sManual.setTime (0.06f, sr); sSpread.setTime (0.08f, sr); sDetune.setTime (0.05f, sr);
        sTz.setTime (0.03f, sr); sComp.setTime (0.03f, sr);
        sRate.setTime (0.05f, sr);
        for (auto& s : sStage) s.setTime (0.03f, sr);
        sDepth.snap (juce::jlimit (0.0f, 2.0f, p.depth));
        sManual.snap (p.manual); sSpread.snap (p.spread); sFb.snap (p.feedback); sVint.snap (p.vintage);
        sWidth.snap (p.width); sMix.snap (p.mix); sDetune.snap (p.detuneCents);
        sOut.snap (juce::Decibels::decibelsToGain (p.outDb));
        sTz.snap (p.throughZero ? 1.0f : 0.0f); sComp.snap (p.compander ? 1.0f : 0.0f); sByp.snap (p.bypass ? 1.0f : 0.0f);
        sRate.snap (std::log (juce::jlimit (0.05f, 8.0f, p.rate)));
        sTone.snap (std::log (juce::jlimit (500.0f, 20000.0f, p.toneHz))); sOpen.snap (p.toneHz >= 19900.0f ? 1.0f : 0.0f);
        sBass.snap (std::log (juce::jlimit (20.0f, 1000.0f, p.bassMonoHz))); sBassOn.snap (p.bassMonoHz > 20.5f ? 1.0f : 0.0f);
        for (int s = 0; s < 4; ++s) { sStage[(size_t) s].snap (s == juce::jlimit (0, 3, p.stages) ? 1.0f : 0.0f); stageW[(size_t) s] = sStage[(size_t) s].v; }
        for (int m = 0; m < kNumModes; ++m) modeGain[(size_t) m] = m == target ? 1.0f : 0.0f;
        activateMode (target);
        ctlCount = 0;
        const float th = std::exp (sTone.v);
        for (auto& f : toneLp) f.set (th, sr);
        clockFc[0] = clockFc[1] = 24000.0f;
    }

    float sr = 48000.0f;
    Params params;
    lg::DelayLine lineL, lineR, lineM, hornLine, drumLine;
    lg::DelayLine dryLine[2];
    int tzSamples = 120;
    std::array<lg::Compander, 3> comp {};
    std::array<lg::Compander, 2> expd {};
    std::array<float, kNumModes> modeGain {}, phase {};
    std::array<int, kNumModes> active {};
    float modeStep = 0.001f;
    float ensFast = 0.0f, widePh = 0.0f;
    std::array<lg::OnePole, 4> fixLp {};
    std::array<lg::SVF, 2> clockLp {};
    std::array<lg::SatOS, 2> sat {}, phSat {};
    std::array<lg::SVF, 2> toneLp {}, wetHp {}, dryLp {};
    float clockFc[2] { 24000.0f, 24000.0f }, clockMs[2] { 3.5f, 3.5f }, clockStages = 0.0f;
    float fixA = 0.0f, dcA = 0.0f, crossHpA = 0.0f;
    float dcX[2] {}, dcY[2] {}, crossZ[2] {}, fbZ[2] {};
    int stepCtl = 16, ctlCount = 0;
    bool firstBlock = true;
    lg::Smooth sDepth, sManual, sSpread, sFb, sVint, sWidth, sMix, sDetune, sOut, sTz, sComp, sByp, sRate,
               sTone, sOpen, sBass, sBassOn;
    lg::Noise noise;
    float cDetune = -1.0f, cRatio = 0.0f, cManual = -1.0f, cMf = 1.0f, cLnRate = -100.0f, cRMul = 1.0f, cMix = -1.0f, cDryG = 0.7f, cWetG = 0.7f, cMakeup = 1.2f;
    float uiLocal[4] {};
    int uiCountLocal = 2;
    int scopeDec = 0;
};

} // namespace ch
