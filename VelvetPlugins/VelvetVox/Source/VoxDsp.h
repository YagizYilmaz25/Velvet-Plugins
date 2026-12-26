#pragma once

// Velvet Vox – vocal chain DSP.
//
//   input trim -> gate (downward expander) -> clean-up EQ (low cut + mud / nasal / harsh cuts,
//   the harsh band optionally dynamic) -> de-esser (split-band or wide, listen mode)
//   -> compressor (Clean / FET / Opto, parallel mix) -> leveler (slow, opto-like)
//   -> saturation (Tube / Tape / Console, 4x oversampled) -> tone EQ (body / presence / air)
//   -> doubler (two modulated voices, ADT style) -> [plate / room / hall reverb send] +
//   [tempo delay send], both fed through an extra send de-esser -> look-ahead limiter -> output
//
// The EQ bands, reverb and delay are copies of the Velvet EQ / Reverb / Delay engines (engines/),
// so changes to those plugins never change how Vox sounds. Every module switch is crossfaded.

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>

#include <juce_dsp/juce_dsp.h>
#include "engines/EqDsp.h"
#include "engines/ReverbEngine.h"
#include "engines/DelayEngine.h"

namespace vox
{

inline float dbToGain (float db) { return std::pow (10.0f, db * 0.05f); }
inline float gainToDb (float g)  { return 20.0f * std::log10 (std::max (g, 1.0e-9f)); }
inline float timeCoef (float ms, double sr) { return (float) std::exp (-1.0 / (std::max (0.01, (double) ms) * 0.001 * sr)); }

// Delay divisions offered in the UI, as indices into dl::divisionBeats()
inline const std::array<int, 6>& delayDivisionIndex() { static const std::array<int, 6> d { 3, 6, 8, 9, 11, 12 }; return d; }
// Reverb types offered in the UI, as Velvet Reverb modes (0 Room, 1 Chamber, 2 Hall, 3 Plate)
inline const std::array<int, 4>& reverbModeIndex() { static const std::array<int, 4> m { 3, 0, 1, 2 }; return m; }

struct Settings
{
    float inputDb = 0.0f;

    bool  gateOn = true;
    float gateThrDb = -60.0f, gateRangeDb = 12.0f;

    bool  cleanOn = true;
    float hpfHz = 90.0f;                         // <= 20.5 means off
    float mudHz = 300.0f, mudDb = -1.5f;
    float nasalHz = 1000.0f, nasalDb = 0.0f;
    float harshHz = 3500.0f, harshDb = 0.0f;

    bool  dsOn = true;
    float dsHz = 6500.0f, dsThrDb = -6.0f, dsRangeDb = 8.0f;    // threshold: band level relative to full level

    bool  compOn = true;
    float compThrDb = -24.0f, compRatio = 4.0f, compAttMs = 5.0f, compRelMs = 80.0f;
    float leveler = 0.4f;                        // 0..1

    bool  satOn = true;
    float satDrive = 0.25f;                      // 0..1

    bool  toneOn = true;
    float bodyDb = 0.0f, presenceHz = 4000.0f, presenceDb = 2.0f, airDb = 2.0f;

    bool  verbOn = true;
    int   verbType = 0;                          // index into reverbModeIndex()
    float verbMix = 0.16f, verbDecay = 1.6f, verbPreMs = 35.0f;

    bool  dlyOn = false;
    int   dlyDiv = 3;                            // index into delayDivisionIndex()
    float dlyMix = 0.10f, dlyFb = 0.22f;

    bool  limitOn = true;
    float outDb = 0.0f;

    // ---- added in 1.4 (the defaults here give exactly the 1.3 sound) ----
    int   compStyle = 0;                         // 0 Clean (VCA), 1 FET (fast peak, colour), 2 Opto (smooth, two-stage release)
    float compMix = 1.0f;                        // 0..1 parallel compression
    int   satType = 0;                           // 0 Tube (asymmetric), 1 Tape (soft, rounded top), 2 Console (firm knee, odd harmonics)
    float harshDyn = 0.0f;                       // 0..1: the harsh cut only acts while that band jumps up
    int   dsMode = 0;                            // 0 split band, 1 wide (whole signal)
    bool  dsListen = false;                      // hear only what the de-esser removes
    bool  dblOn = false;                         // doubler
    float dblMix = 0.35f, dblWidth = 0.8f;       // 0..1
};

//==============================================================================
// Smooth 0..1 switch (20 ms ramp)
struct Fade
{
    float v = 1.0f, step = 0.001f;
    void prepare (double sr, bool on, double seconds = 0.02) { step = 1.0f / (float) (seconds * sr); v = on ? 1.0f : 0.0f; }
    float next (bool on) { v = on ? std::min (1.0f, v + step) : std::max (0.0f, v - step); return v; }
    bool silent (bool on) const { return ! on && v <= 0.0f; }
};

//==============================================================================
// Simple trapezoidal SVF used by the detectors (separate from the audio-path EQ).
struct DetSvf
{
    float g = 0, k = 1.4142f, a1 = 0, a2 = 0, a3 = 0, ic1 = 0, ic2 = 0;
    void set (float hz, float q, double sr)
    {
        g = (float) std::tan (3.14159265358979 * std::clamp ((double) hz, 10.0, 0.45 * sr) / sr);
        k = 1.0f / q;
        a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    void reset() { ic1 = ic2 = 0.0f; }
    // returns band-pass; lp / hp optional
    float tick (float x, float* lp = nullptr, float* hp = nullptr)
    {
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1; ic2 = 2.0f * v2 - ic2;
        if (lp) *lp = v2;
        if (hp) *hp = x - k * v1 - v2;
        return v1;
    }
};

//==============================================================================
// De-esser detector: how far the sibilance band sits above / below the full signal (dB).
// Shared with the analysis so the learned threshold matches what the plugin measures.
struct DeEssDetector
{
    DetSvf band;
    float envBand = 0.0f, envFull = 0.0f, att = 0.0f, rel = 0.0f;
    void prepare (double sr, float hz) { band.set (hz, 1.2f, sr); band.reset(); att = timeCoef (0.5f, sr); rel = timeCoef (40.0f, sr); envBand = envFull = 0.0f; }
    void setFreq (float hz, double sr) { band.set (hz, 1.2f, sr); }
    // x = mono detector input. Returns relative level in dB; fullDb gets the full-band level.
    float tick (float x, float& fullDb)
    {
        const float b = std::abs (band.tick (x)), f = std::abs (x);
        envBand = b > envBand ? att * envBand + (1.0f - att) * b : rel * envBand + (1.0f - rel) * b;
        envFull = f > envFull ? att * envFull + (1.0f - att) * f : rel * envFull + (1.0f - rel) * f;
        fullDb = gainToDb (envFull + 1.0e-7f);
        return gainToDb (envBand + 1.0e-7f) - fullDb;
    }
};

//==============================================================================
// Level detector of the compressor (RMS-like, 10 ms), shared with the analysis.
struct LevelDetector
{
    float ms = 0.0f, c = 0.0f;
    void prepare (double sr) { c = timeCoef (10.0f, sr); ms = 0.0f; }
    float tick (float x) { ms = c * ms + (1.0f - c) * x * x; return 10.0f * std::log10 (ms + 1.0e-12f) + 3.01f; }   // sine peak ~ 0 dB
};

inline float softKneeGr (float levelDb, float thrDb, float ratio, float kneeDb)
{
    const float over = levelDb - thrDb;
    const float slope = 1.0f - 1.0f / std::max (1.0f, ratio);
    if (2.0f * over <= -kneeDb) return 0.0f;
    if (2.0f * over >= kneeDb)  return over * slope;
    const float t = over + 0.5f * kneeDb;
    return slope * t * t / (2.0f * kneeDb);
}

// Static make-up for a compressor: half of the reduction a level of -18 dBFS would get, so loud
// and quiet settings stay in the same range. The learn step gain-matches the whole chain anyway.
inline float compMakeup (float thrDb, float ratio) { return std::clamp (0.5f * softKneeGr (-14.0f, thrDb, ratio, 6.0f), 0.0f, 12.0f); }
inline float levelerThreshold (float amount) { return -15.0f - 15.0f * std::clamp (amount, 0.0f, 1.0f); }

//==============================================================================
// Saturation curves. Each one has a small-signal gain of 1 (u / k in, the same level out), so drive
// changes the colour, not the volume. Used at 4x the sample rate.
inline float satCurve (int type, float x, float k, float bias, float biasOff)
{
    const float u = k * x;
    switch (type)
    {
        case 1:  { // tape: soft, rounded top (arctangent), symmetric
            constexpr float a = 1.5707963f;
            return std::atan (a * u) / (a * k);
        }
        case 2:  { // console: firm knee, odd harmonics (x / (1 + x^4)^(1/4))
            const float u2 = u * u;
            return u / (std::sqrt (std::sqrt (1.0f + u2 * u2)) * k);
        }
        default: // tube: asymmetric tanh, even harmonics
            return (std::tanh (u + bias) - biasOff) / k;
    }
}

//==============================================================================
// Look-ahead peak limiter: running minimum of the needed gain over the look-ahead window, then a
// box average over the same window, so the gain is fully down before the peak leaves the delay
// (no overshoot), followed by a smooth release.
class LookaheadLimiter
{
public:
    void prepare (double sr, int lookahead)
    {
        L = std::max (1, lookahead);
        for (auto& d : delay) d.assign ((size_t) L + 1, 0.0f);
        box.assign ((size_t) L, 1.0f);
        dqVal.assign ((size_t) L + 2, 1.0f); dqIdx.assign ((size_t) L + 2, 0);
        rel = 1.0f - (float) std::exp (-1.0 / (0.08 * sr));
        reset();
    }
    void reset()
    {
        for (auto& d : delay) std::fill (d.begin(), d.end(), 0.0f);
        std::fill (box.begin(), box.end(), 1.0f);
        boxSum = (double) L; boxPos = 0; dPos = 0; t = 0; head = tail = 0; env = 1.0f;
    }
    int latency() const { return L; }

    // returns the gain applied; l / r are replaced by the delayed, limited samples
    float tick (float& l, float& r, float ceiling, float amount)
    {
        const float pk = std::max (std::abs (l), std::abs (r));
        const float need = pk > ceiling ? ceiling / pk : 1.0f;
        // monotonic deque: minimum of the last L+1 'need' values
        const int cap = (int) dqVal.size();
        while (head != tail && dqVal[(size_t) ((tail - 1 + cap) % cap)] >= need) tail = (tail - 1 + cap) % cap;
        dqVal[(size_t) tail] = need; dqIdx[(size_t) tail] = t; tail = (tail + 1) % cap;
        while (dqIdx[(size_t) head] <= t - (L + 1)) head = (head + 1) % cap;
        const float held = dqVal[(size_t) head];
        // box average over L samples
        boxSum += (double) held - (double) box[(size_t) boxPos];
        box[(size_t) boxPos] = held; boxPos = (boxPos + 1) % L;
        const float g = std::min (1.0f, (float) (boxSum / L));
        env = g < env ? g : env + rel * (g - env);
        ++t;

        auto& dl = delay[0]; auto& dr = delay[1];
        const float ol = dl[(size_t) dPos], orr = dr[(size_t) dPos];
        dl[(size_t) dPos] = l; dr[(size_t) dPos] = r;
        dPos = (dPos + 1) % (L + 1);
        const float gg = 1.0f + amount * (env - 1.0f);
        l = ol * gg; r = orr * gg;
        return gg;
    }

private:
    int L = 64, boxPos = 0, dPos = 0, head = 0, tail = 0;
    long long t = 0;
    std::array<std::vector<float>, 2> delay;
    std::vector<float> box, dqVal;
    std::vector<long long> dqIdx;
    double boxSum = 0.0;
    float env = 1.0f, rel = 0.001f;
};

//==============================================================================
// Doubler: two copies of the voice through short delays that drift slowly (12-28 ms, smooth random
// motion), which also moves their pitch by a few cents, band limited and panned left / right.
class Doubler
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        size = 1; while (size < (int) (sr * 0.06)) size <<= 1;
        buf.assign ((size_t) size, 0.0f);
        hp.set (160.0f, 0.707f, sr); lp.set (8500.0f, 0.707f, sr);
        for (int v = 0; v < 2; ++v) { lfo[v] = { 0.0f, 0.0f, 0.0f }; }
        seed = 0x1234567u;
        pos = 0;
        hp.reset(); lp.reset();
    }
    void reset() { std::fill (buf.begin(), buf.end(), 0.0f); hp.reset(); lp.reset(); }

    // adds the two voices to l / r (r may equal l for mono: then both voices are summed)
    void tick (float in, float& outL, float& outR)
    {
        float lpOut = 0.0f, hpOut = 0.0f;
        hp.tick (in, nullptr, &hpOut);
        lp.tick (hpOut, &lpOut, nullptr);
        buf[(size_t) pos] = lpOut;

        float v[2];
        for (int k = 0; k < 2; ++k)
        {
            auto& o = lfo[k];
            // smooth random: a new target every ~1 / rate seconds, followed with a 2-pole glide
            if (--o.count <= 0)
            {
                o.target = rnd();
                o.count = (int) (sr / (k == 0 ? 0.55 : 0.4));
            }
            const float c = (float) (1.0 - std::exp (-1.0 / (0.6 * sr)));
            o.s1 += c * (o.target - o.s1);
            o.value += c * (o.s1 - o.value);
            const double baseMs = k == 0 ? 15.0 : 22.0, depthMs = k == 0 ? 3.5 : 4.5;
            const double d = (baseMs + depthMs * o.value) * 0.001 * sr;
            v[k] = read (d);
        }
        outL = v[0]; outR = v[1];
        pos = (pos + 1) & (size - 1);
    }

private:
    float read (double d) const
    {
        const double rp = (double) pos - d;
        const double fl = std::floor (rp);
        const int i1 = (int) fl;
        const float f = (float) (rp - fl);
        auto at = [this] (int i) { return buf[(size_t) (i & (size - 1))]; };
        const float y0 = at (i1 - 1), y1 = at (i1), y2 = at (i1 + 1), y3 = at (i1 + 2);
        // 4-point Hermite
        const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }
    float rnd() { seed = seed * 1664525u + 1013904223u; return (float) ((seed >> 8) & 0xffff) / 32767.5f - 1.0f; }

    struct Lfo { float value = 0, s1 = 0, target = 0; int count = 0; };
    double sr = 44100.0;
    int size = 4096, pos = 0;
    std::vector<float> buf;
    DetSvf hp, lp;
    std::array<Lfo, 2> lfo {};
    uint32_t seed = 1;
};

//==============================================================================
class Chain
{
public:
    // UI readouts (written on the audio thread)
    std::atomic<float> uiIn { -100.0f }, uiOut { -100.0f };
    std::atomic<float> uiGate { 0.0f }, uiDs { 0.0f }, uiComp { 0.0f }, uiLev { 0.0f }, uiLim { 0.0f };

    static constexpr int kOsFactorLog2 = 2;    // 4x oversampled saturation

    void prepare (double sampleRate, int maxBlock)
    {
        sr = sampleRate;
        maxN = std::max (1, maxBlock);
        for (auto& b : eq) b.prepare (sr);
        smoothK = 1.0f - (float) std::exp (-16.0 / (0.025 * sr));
        smoothKFast = 1.0f - (float) std::exp (-16.0 / (0.004 * sr));

        gateDet.set (80.0f, 0.7f, sr); gateDet.reset();
        gateAtt = timeCoef (1.0f, sr); gateRel = timeCoef (90.0f, sr);
        gateEnvAtt = timeCoef (0.3f, sr); gateEnvRel = timeCoef (40.0f, sr);
        holdSamples = (int) (0.06 * sr);

        dsDet.prepare (sr, s.dsHz);
        for (auto& f : dsSplit) { f.set (s.dsHz * 0.7f, 0.707f, sr); f.reset(); }
        for (auto& f : sendSplit) { f.set (s.dsHz * 0.7f, 0.707f, sr); f.reset(); }
        lastDsHz = s.dsHz;
        dsAtt = timeCoef (0.5f, sr); dsRel = timeCoef (45.0f, sr);

        harshDet.prepare (sr, s.harshHz);
        harshAvg = 0.0f; harshAct = 0.0f; lastHarshHz = s.harshHz;
        harshAvgCoef = timeCoef (400.0f, sr);

        compDet.prepare (sr, 10.0f);
        optoDet.prepare (sr, 30.0f);
        levDet.prepare (sr, 10.0f);
        fetEnv = 0.0f; optoMem = 0.0f;
        fetPrev[0] = fetPrev[1] = 0.0f;

        for (auto& d : dc) d = {};
        dcCoef = 1.0f - (float) (6.28318530718 * 8.0 / sr);

        os = std::make_unique<juce::dsp::Oversampling<float>> (2, kOsFactorLog2,
                juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
        os->initProcessing ((size_t) maxN);
        os->reset();
        tapeLp = 1.0f - (float) std::exp (-6.28318530718 * 15000.0 / (sr * (1 << kOsFactorLog2)));
        tapeZ[0] = tapeZ[1] = 0.0f;
        {
            // 16th-order Butterworth low-pass at the oversampled rate, before the decimation: removes the
            // harmonics just above the original Nyquist that the half-band filters would let fold back
            const double osr = sr * (1 << kOsFactorLog2);
            const double fc = std::min (19500.0, 0.40 * sr);
            const double qs[8] = { 0.50242, 0.52250, 0.56694, 0.64682, 0.78815, 1.06068, 1.72245, 5.10115 };
            for (int c = 0; c < 2; ++c) for (int i = 0; i < 8; ++i) aaLp[c][(size_t) i].lowpass (fc, osr, qs[i]);
        }

        reverb.prepare (sr);
        delay.prepare (sr);
        dbl.prepare (sr);
        sendL.assign ((size_t) maxN, 0.0f);
        sendR = sendL; wetL = sendL; wetR = sendL; dlyL = sendL; dlyR = sendL; dsCut = sendL;
        satL = sendL; satR = sendL;

        limLook = std::max (1, (int) std::lround (0.0015 * sr));
        limiter.prepare (sr, limLook);

        fGate.prepare (sr, s.gateOn); fDs.prepare (sr, s.dsOn); fComp.prepare (sr, s.compOn, 0.06); fSat.prepare (sr, s.satOn);
        fVerb.prepare (sr, s.verbOn); fDly.prepare (sr, s.dlyOn); fLim.prepare (sr, s.limitOn); fDbl.prepare (sr, s.dblOn, 0.04);
        fListen.prepare (sr, s.dsListen);
        for (int i = 0; i < 3; ++i) fCompStyle[i].prepare (sr, s.compStyle == i, 0.03);
        inGain = dbToGain (s.inputDb); outGain = dbToGain (s.outDb);
        compGrSm = optoGrSm = levGrSm = gateGainSm = 1.0f; dsGrSm = 0.0f; gateEnv = 0.0f; holdCount = 0;
        compMixSm = s.compMix; dblMixSm = s.dblMix; dblWidthSm = s.dblWidth;
        verbMixSm = s.verbMix; dlyMixSm = s.dlyMix;
        satTypeCur = s.satType; satXfade = 1.0f;
        prepared = true;
        applySettings();
    }

    int latencySamples() const { return limLook; }

    void setSettings (const Settings& ns) { s = ns; if (prepared) applySettings(); }

    // L / R in place. R may be null (mono).
    void process (float* L, float* R, int n, double bpm)
    {
        const bool stereo = R != nullptr;
        if (n > maxN) return;   // host broke its promise on block size; leave audio untouched

        const float inTarget = dbToGain (s.inputDb), outTarget = dbToGain (s.outDb);
        const float gStep = 1.0f / (float) (0.03 * sr);
        const float mixStep = 1.0f / (float) (0.02 * sr);
        float peakIn = 0.0f, peakOut = 0.0f, maxGate = 0.0f, maxDs = 0.0f, maxComp = 0.0f, maxLev = 0.0f, maxLim = 0.0f;

        // ---- input, gate ----
        const float gateFloor = dbToGain (-s.gateRangeDb);
        for (int i = 0; i < n; ++i)
        {
            inGain += std::clamp (inTarget - inGain, -gStep * inGain, gStep * inGain);
            float l = L[i] * inGain, r = stereo ? R[i] * inGain : l;
            peakIn = std::max (peakIn, std::max (std::abs (L[i]), stereo ? std::abs (R[i]) : 0.0f));

            const float fg = fGate.next (s.gateOn);
            if (fg > 0.0f || ! fGate.silent (s.gateOn))
            {
                float hp = 0.0f;
                gateDet.tick (0.5f * (l + r), nullptr, &hp);
                const float a = std::abs (hp);
                gateEnv = a > gateEnv ? gateEnvAtt * gateEnv + (1.0f - gateEnvAtt) * a : gateEnvRel * gateEnv + (1.0f - gateEnvRel) * a;
                const float envDb = gainToDb (gateEnv);
                float target = 1.0f;
                if (envDb >= s.gateThrDb) holdCount = holdSamples;
                else if (holdCount > 0) --holdCount;
                else target = std::max (gateFloor, dbToGain (-2.0f * (s.gateThrDb - envDb)));   // 1:3 expander
                gateGainSm = target > gateGainSm ? gateAtt * gateGainSm + (1.0f - gateAtt) * target
                                                 : gateRel * gateGainSm + (1.0f - gateRel) * target;
                const float g = 1.0f + fg * (gateGainSm - 1.0f);
                l *= g; r *= g;
                maxGate = std::max (maxGate, -gainToDb (g));
            }
            L[i] = l; if (stereo) R[i] = r;
        }

        // ---- clean-up EQ (the harsh band can follow its own level: dynamic EQ) ----
        if (s.harshHz != lastHarshHz) { harshDet.setFreq (s.harshHz, sr); lastHarshHz = s.harshHz; }
        const bool harshDynamic = s.cleanOn && s.harshDyn > 0.001f && s.harshDb < -0.05f;
        for (int start = 0; start < n; start += 16)
        {
            const int len = std::min (16, n - start);
            if (harshDynamic)
            {
                // band level relative to the full signal, against its own slow average:
                // only a jump of the band above its usual share counts as harshness
                float relMax = -100.0f;
                for (int i = 0; i < len; ++i)
                {
                    float full = 0.0f;
                    const float x = stereo ? 0.5f * (L[start + i] + R[start + i]) : L[start + i];
                    const float rel = harshDet.tick (x, full);
                    if (full > -65.0f) harshAvg = harshAvgCoef * harshAvg + (1.0f - harshAvgCoef) * rel;
                    relMax = std::max (relMax, rel);
                }
                const float act = std::clamp ((relMax - harshAvg - 1.0f) / 5.0f, 0.0f, 1.0f);
                harshAct = act > harshAct ? act : harshAct + 0.2f * (act - harshAct);
                const float k = std::clamp (s.harshDyn, 0.0f, 1.0f);
                eq[3].setTarget (band (true, veq::Bell, s.harshHz, s.harshDb * ((1.0f - k) + k * harshAct), 2.5f), 1.0f);
            }
            for (int b = 0; b < 4; ++b)
                eq[(size_t) b].process (L + start, stereo ? R + start : nullptr, len, (b == 3 && harshDynamic) ? smoothKFast : smoothK);
        }

        // ---- de-esser, compressor, leveler ----
        if (s.dsHz != lastDsHz)
        {
            dsDet.setFreq (s.dsHz, sr);
            for (auto& f : dsSplit) f.set (s.dsHz * 0.7f, 0.707f, sr);
            for (auto& f : sendSplit) f.set (s.dsHz * 0.7f, 0.707f, sr);
            lastDsHz = s.dsHz;
        }
        const float compMk = dbToGain (compMakeup (s.compThrDb, s.compRatio));
        const float levThr = levelerThreshold (s.leveler);
        const float levMk = dbToGain (compMakeup (levThr, 3.0f) * std::clamp (s.leveler * 2.0f, 0.0f, 1.0f));
        const float cAtt = timeCoef (s.compAttMs, sr), cRel = timeCoef (s.compRelMs, sr);
        const float fAtt = timeCoef (std::max (0.05f, s.compAttMs * 0.2f), sr);                 // FET: 5x faster attack
        const float oAtt = timeCoef (std::max (10.0f, s.compAttMs), sr);                         // opto: ~10 ms
        const float oRelFast = timeCoef (60.0f, sr);
        const float levAtt = timeCoef (12.0f, sr), levRelFast = timeCoef (120.0f, sr), levRelSlow = timeCoef (900.0f, sr);
        const float memCoef = timeCoef (2500.0f, sr);
        const bool listenWanted = s.dsListen && s.dsOn;

        for (int i = 0; i < n; ++i)
        {
            float l = L[i], r = stereo ? R[i] : L[i];

            // de-esser: reduce the high band (split) or everything (wide) when sibilance stands out
            const float fd = fDs.next (s.dsOn);
            float remL = 0.0f, remR = 0.0f;
            dsCut[(size_t) i] = 0.0f;
            if (fd > 0.0f || ! fDs.silent (s.dsOn))
            {
                float fullDb = 0.0f;
                const float rel = dsDet.tick (0.5f * (l + r), fullDb);
                float red = fullDb > -70.0f ? std::clamp ((rel - s.dsThrDb) * 0.8f, 0.0f, s.dsRangeDb) : 0.0f;
                dsGrSm = red > dsGrSm ? dsAtt * dsGrSm + (1.0f - dsAtt) * red : dsRel * dsGrSm + (1.0f - dsRel) * red;
                const float grDb = dsGrSm * fd;
                float hpL = 0.0f, hpR = 0.0f;
                dsSplit[0].tick (l, nullptr, &hpL);
                dsSplit[1].tick (r, nullptr, &hpR);
                if (s.dsMode == 1)
                {
                    const float g = dbToGain (-grDb * 0.75f);   // wide: the whole voice dips a little less
                    remL = l * (1.0f - g); remR = r * (1.0f - g);
                }
                else
                {
                    const float cut = 1.0f - dbToGain (-grDb);
                    remL = cut * hpL; remR = cut * hpR;
                }
                l -= remL; r -= remR;
                dsCut[(size_t) i] = grDb;
                maxDs = std::max (maxDs, grDb);
            }
            // listen: only the removed part goes on (the rest of the chain is skipped below)
            const float fls = fListen.next (listenWanted);
            if (fls > 0.0f)
            {
                l += fls * (remL * 2.0f - l);   // +6 dB so the removed esses are easy to hear
                r += fls * (remR * 2.0f - r);
            }

            // compressor (stereo linked): Clean = RMS VCA, FET = fast peak + colour, Opto = smooth, program-dependent release
            const float fc = fComp.next (s.compOn);
            if ((fc > 0.0f || ! fComp.silent (s.compOn)) && fls < 1.0f)
            {
                const float pk = std::max (std::abs (l), std::abs (r));
                float g = 1.0f, grShown = 0.0f;
                float wClean = fCompStyle[0].next (s.compStyle == 0), wFet = fCompStyle[1].next (s.compStyle == 1), wOpto = fCompStyle[2].next (s.compStyle == 2);
                const float wSum = std::max (1.0e-6f, wClean + wFet + wOpto);
                wClean /= wSum; wFet /= wSum; wOpto /= wSum;

                // Clean (VCA, RMS 10 ms, 6 dB knee) - the 1.3 compressor
                const float lev = compDet.tick (pk);
                {
                    const float tg = dbToGain (-softKneeGr (lev, s.compThrDb, s.compRatio, 6.0f));
                    compGrSm = tg < compGrSm ? cAtt * compGrSm + (1.0f - cAtt) * tg : cRel * compGrSm + (1.0f - cRel) * tg;
                }
                // FET: peak detector, fast attack, release a bit longer after heavy reduction
                fetEnv = pk > fetEnv ? pk : fetEnv * fetRelEnv;
                {
                    const float grDb = softKneeGr (gainToDb (fetEnv + 1.0e-9f), s.compThrDb + 3.0f, s.compRatio, 3.0f);
                    const float tg = dbToGain (-grDb);
                    const float relScale = 0.7f + 0.06f * std::min (grDb, 10.0f);
                    const float fr = timeCoef (s.compRelMs * relScale, sr);
                    fetGrSm = tg < fetGrSm ? fAtt * fetGrSm + (1.0f - fAtt) * tg : fr * fetGrSm + (1.0f - fr) * tg;
                }
                // Opto: RMS 30 ms, wide knee, first half of the recovery fast (~60 ms), the rest slow (0.4-2.5 s after long reduction)
                {
                    const float olev = optoDet.tick (pk);
                    const float grDb = softKneeGr (olev, s.compThrDb, s.compRatio, 12.0f);
                    const float tg = dbToGain (-grDb);
                    optoMem = std::max (grDb, memCoef * optoMem);
                    const float cur = -gainToDb (optoGrSm);
                    const float slowMs = 400.0f + 2100.0f * std::clamp (optoMem / 8.0f, 0.0f, 1.0f);
                    const float rc = cur > 0.5f * optoMem ? oRelFast : timeCoef (slowMs, sr);
                    optoGrSm = tg < optoGrSm ? oAtt * optoGrSm + (1.0f - oAtt) * tg : rc * optoGrSm + (1.0f - rc) * tg;
                }
                const float gc = compGrSm, gf = fetGrSm, go = optoGrSm;
                g = wClean * gc + wFet * gf + wOpto * go;
                grShown = -gainToDb (g);
                g *= compMk;

                if (s.leveler > 0.001f)
                {
                    const float lv = levDet.tick (pk * g);
                    const float lgDb = softKneeGr (lv, levThr, 3.0f, 10.0f);
                    const float lt = dbToGain (-lgDb);
                    // opto-like release: quick while it is pulling hard, slow near the top
                    const float lRel = gainToDb (levGrSm) < -2.0f ? levRelFast : levRelSlow;
                    levGrSm = lt < levGrSm ? levAtt * levGrSm + (1.0f - levAtt) * lt : lRel * levGrSm + (1.0f - lRel) * lt;
                    g *= levGrSm * levMk;
                    maxLev = std::max (maxLev, -gainToDb (levGrSm) * fc);
                }

                compMixSm += std::clamp (s.compMix - compMixSm, -mixStep, mixStep);
                float cl = l * g, cr = r * g;
                if (wFet > 0.001f)
                {
                    // FET colour: a little odd-harmonic grit that grows with the gain reduction
                    const float grit = wFet * 0.35f * std::clamp (-gainToDb (gf) / 10.0f, 0.0f, 1.0f);
                    if (grit > 0.0005f)
                    {
                        cl += grit * (fetSat (0, cl * 1.6f) / 1.6f - cl);
                        cr += grit * (fetSat (1, cr * 1.6f) / 1.6f - cr);
                    }
                    else { fetPrev[0] = cl * 1.6f; fetPrev[1] = cr * 1.6f; }
                }
                const float m = fc * compMixSm;            // parallel: dry and compressed are sample aligned
                l += m * (cl - l); r += m * (cr - r);
                maxComp = std::max (maxComp, grShown * fc);
            }

            L[i] = l; if (stereo) R[i] = r;
        }
        const bool listening = listenWanted && fListen.v >= 1.0f;

        // ---- saturation (4x oversampled) ----
        const float fs0 = fSat.v;
        if (! listening && (fs0 > 0.0f || ! fSat.silent (s.satOn)) && s.satDrive > 0.001f)
        {
            if (s.satType != satTypeCur && satXfade >= 1.0f) { satTypePrev = satTypeCur; satTypeCur = s.satType; satXfade = 0.0f; }
            for (int i = 0; i < n; ++i) { satL[(size_t) i] = L[i]; satR[(size_t) i] = stereo ? R[i] : L[i]; }
            float* chans[2] = { satL.data(), satR.data() };
            juce::dsp::AudioBlock<float> block (chans, 2, (size_t) n);
            auto up = os->processSamplesUp (block);
            const float k = 1.0f + 5.0f * s.satDrive, bias = 0.12f * s.satDrive, biasOff = std::tanh (bias);
            const int un = (int) up.getNumSamples();
            const float xfStep = 1.0f / (float) (0.03 * sr * (1 << kOsFactorLog2));
            float xf = satXfade;
            for (int c = 0; c < 2; ++c)
            {
                auto* d = up.getChannelPointer ((size_t) c);
                xf = satXfade;
                for (int i = 0; i < un; ++i)
                {
                    float y = satCurve (satTypeCur, d[i], k, bias, biasOff);
                    if (xf < 1.0f)
                    {
                        y = satCurve (satTypePrev, d[i], k, bias, biasOff) + xf * (y - satCurve (satTypePrev, d[i], k, bias, biasOff));
                        xf = std::min (1.0f, xf + xfStep);
                    }
                    if (satTypeCur == 1 || (xf < 1.0f && satTypePrev == 1))
                    {
                        // tape: gentle top-end loss that grows with drive
                        const float t = tapeZ[c] + tapeLp * (y - tapeZ[c]);
                        tapeZ[c] = t;
                        const float w = (satTypeCur == 1 ? 1.0f : 0.0f) * 0.6f * s.satDrive;
                        y += w * (t - y);
                    }
                    for (auto& bq : aaLp[c]) y = bq.tick (y);
                    d[i] = y;
                }
            }
            satXfade = xf;
            os->processSamplesDown (block);
            for (int i = 0; i < n; ++i)
            {
                const float fs = fSat.next (s.satOn);
                float l = L[i] + fs * (satL[(size_t) i] - L[i]);
                float r = (stereo ? R[i] : L[i]);
                r += fs * (satR[(size_t) i] - r);
                // DC blocker (the asymmetric tube curve adds a little DC)
                l = dcBlock (0, l); r = dcBlock (1, r);
                L[i] = l; if (stereo) R[i] = r;
            }
        }
        else if (! listening)
        {
            for (int i = 0; i < n; ++i) { fSat.next (s.satOn); L[i] = dcBlock (0, L[i]); if (stereo) R[i] = dcBlock (1, R[i]); }
        }

        // ---- tone EQ ----
        if (! listening)
            for (int start = 0; start < n; start += 16)
            {
                const int len = std::min (16, n - start);
                for (int b = 4; b < 7; ++b)
                    eq[(size_t) b].process (L + start, stereo ? R + start : nullptr, len, smoothK);
            }

        // ---- doubler ----
        const bool dblActive = ! listening && ! fDbl.silent (s.dblOn);
        if (dblActive)
        {
            for (int i = 0; i < n; ++i)
            {
                const float f = fDbl.next (s.dblOn);
                dblMixSm += std::clamp (s.dblMix - dblMixSm, -mixStep, mixStep);
                dblWidthSm += std::clamp (s.dblWidth - dblWidthSm, -mixStep, mixStep);
                const float in = stereo ? 0.5f * (L[i] + R[i]) : L[i];
                float a = 0.0f, b = 0.0f;
                dbl.tick (in, a, b);
                const float g = f * dblMixSm * 0.75f;   // 100 % = each voice about -2.5 dB under the lead
                const float w = 0.5f + 0.5f * std::clamp (dblWidthSm, 0.0f, 1.0f);
                if (stereo) { L[i] += g * (a * w + b * (1.0f - w)); R[i] += g * (b * w + a * (1.0f - w)); }
                else L[i] += g * 0.5f * (a + b);
            }
        }
        else if (! listening) { for (int i = 0; i < n; ++i) fDbl.next (s.dblOn); }

        // ---- sends ----
        const bool verbActive = ! listening && (! fVerb.silent (s.verbOn) || reverbTail > 0);
        const bool dlyActive = ! listening && (! fDly.silent (s.dlyOn) || delayTail > 0);
        if (verbActive || dlyActive)
        {
            // send de-esser: the effects get a deeper cut of the same esses (bright reverbs exaggerate them)
            for (int i = 0; i < n; ++i)
            {
                float a = L[i], b = stereo ? R[i] : L[i];
                const float gr = dsCut[(size_t) i];
                float hpA = 0.0f, hpB = 0.0f;
                sendSplit[0].tick (a, nullptr, &hpA);
                sendSplit[1].tick (b, nullptr, &hpB);
                if (gr > 0.01f)
                {
                    const float c = 1.0f - dbToGain (-std::min (18.0f, 1.5f * gr + 2.0f));
                    a -= c * hpA; b -= c * hpB;
                }
                sendL[(size_t) i] = a;
                sendR[(size_t) i] = b;
            }
        }
        if (verbActive)
        {
            for (int i = 0; i < n; ++i)
            {
                const float f = fVerb.next (s.verbOn);
                dlyL[(size_t) i] = sendL[(size_t) i] * f;
                dlyR[(size_t) i] = sendR[(size_t) i] * f;
            }
            reverb.process (dlyL.data(), dlyR.data(), wetL.data(), wetR.data(), n);
            for (int i = 0; i < n; ++i)
            {
                verbMixSm += 0.002f * (s.verbMix - verbMixSm);
                const float m = verbMixSm * verbMixSm * 2.0f;        // perceptual send curve, 50 % ~ -6 dB
                if (stereo) { L[i] += wetL[(size_t) i] * m; R[i] += wetR[(size_t) i] * m; }
                else L[i] += 0.5f * (wetL[(size_t) i] + wetR[(size_t) i]) * m;
            }
            reverbTail = s.verbOn ? (int) (sr * (s.verbDecay * 1.5 + 0.5)) : std::max (0, reverbTail - n);
        }
        if (dlyActive)
        {
            for (int i = 0; i < n; ++i)
            {
                const float f = fDly.next (s.dlyOn);
                dlyL[(size_t) i] = sendL[(size_t) i] * f;
                dlyR[(size_t) i] = sendR[(size_t) i] * f;
            }
            dl::BlockInfo info; info.bpm = bpm > 1.0 ? bpm : 120.0;
            delay.process (dlyL.data(), dlyR.data(), n, info);
            for (int i = 0; i < n; ++i)
            {
                dlyMixSm += 0.002f * (s.dlyMix - dlyMixSm);
                const float m = dlyMixSm * dlyMixSm * 2.0f;
                if (stereo) { L[i] += dlyL[(size_t) i] * m; R[i] += dlyR[(size_t) i] * m; }
                else L[i] += 0.5f * (dlyL[(size_t) i] + dlyR[(size_t) i]) * m;
            }
            delayTail = s.dlyOn ? (int) (sr * 6.0) : std::max (0, delayTail - n);
        }

        // ---- output gain + look-ahead limiter (-1 dBFS) ----
        const float ceiling = dbToGain (-1.0f);
        for (int i = 0; i < n; ++i)
        {
            outGain += std::clamp (outTarget - outGain, -gStep * outGain, gStep * outGain);
            float l = L[i] * outGain, r = stereo ? R[i] * outGain : l;
            const float fl = fLim.next (s.limitOn);
            const float g = limiter.tick (l, r, ceiling, fl);
            if (fl > 0.0f)
            {
                const float c = ceiling + (1.0f - fl) * 4.0f;   // last-resort clip only while the limiter is on (rarely touched now)
                l = std::clamp (l, -c, c); r = std::clamp (r, -c, c);
            }
            maxLim = std::max (maxLim, -gainToDb (g));
            L[i] = l; if (stereo) R[i] = r;
            peakOut = std::max (peakOut, std::max (std::abs (l), std::abs (r)));
        }

        uiIn.store (gainToDb (peakIn)); uiOut.store (gainToDb (peakOut));
        uiGate.store (maxGate); uiDs.store (maxDs); uiComp.store (maxComp); uiLev.store (maxLev); uiLim.store (maxLim);
    }

    const Settings& settings() const { return s; }

private:
    static veq::BandParams band (bool on, int type, float f, float g, float q, int slope = 1)
    {
        veq::BandParams b; b.on = on; b.type = type; b.freq = f; b.gain = g; b.q = q; b.slope = slope; return b;
    }

    void applySettings()
    {
        eq[0].setTarget (band (s.cleanOn && s.hpfHz > 20.5f, veq::LowCut, s.hpfHz, 0.0f, 0.707f, 1), 1.0f);
        eq[1].setTarget (band (s.cleanOn, veq::Bell, s.mudHz,   s.mudDb,   1.3f), 1.0f);
        eq[2].setTarget (band (s.cleanOn, veq::Bell, s.nasalHz, s.nasalDb, 1.8f), 1.0f);
        if (! (s.harshDyn > 0.001f && s.harshDb < -0.05f && s.cleanOn))
            eq[3].setTarget (band (s.cleanOn, veq::Bell, s.harshHz, s.harshDb, 2.5f), 1.0f);
        eq[4].setTarget (band (s.toneOn, veq::LowShelf,  180.0f,       s.bodyDb,     0.7f), 1.0f);
        eq[5].setTarget (band (s.toneOn, veq::Bell,      s.presenceHz, s.presenceDb, 0.9f), 1.0f);
        eq[6].setTarget (band (s.toneOn, veq::HighShelf, 11000.0f,     s.airDb,      0.7f), 1.0f);

        fetRelEnv = timeCoef (std::max (5.0f, s.compRelMs * 0.25f), sr);

        velvet::Params rp;
        rp.mode = reverbModeIndex()[(size_t) std::clamp (s.verbType, 0, 3)];
        rp.decaySec = s.verbDecay;
        rp.predelayMs = s.verbPreMs;
        rp.size = rp.mode == 0 ? 0.35f : (rp.mode == 3 ? 0.55f : 0.65f);
        rp.diffusion = 0.8f; rp.earlyLate = rp.mode == 0 ? 0.55f : 0.8f;
        rp.modDepth = 0.35f; rp.bassMult = 0.9f; rp.hiDampHz = 8000.0f;
        rp.lowCutHz = 220.0f; rp.highCutHz = 10000.0f; rp.width = 1.0f;
        rp.duck = 0.25f; rp.duckRelMs = 300.0f;
        reverb.setParams (rp);

        dl::Params dp;
        dp.mode = 1; dp.stereo = 1; dp.sync = true;
        dp.divL = dp.divR = delayDivisionIndex()[(size_t) std::clamp (s.dlyDiv, 0, 5)];
        dp.link = true; dp.feedback = s.dlyFb;
        dp.lowCutHz = 300.0f; dp.highCutHz = 5000.0f; dp.drive = 0.2f; dp.mod = 0.25f;
        dp.duck = 0.6f; dp.duckReleaseMs = 250.0f; dp.width = 1.0f; dp.mix = 1.0f; dp.outDb = 0.0f;
        delay.setParams (dp);
    }

    float fetSat (int ch, float u)
    {
        // ADAA-1 of tanh: F(u) = log cosh u
        auto F = [] (float x) { const float a = std::abs (x); return a + std::log1p (std::exp (-2.0f * a)) - 0.69314718f; };
        const float prev = fetPrev[ch];
        fetPrev[ch] = u;
        const float d = u - prev;
        if (std::abs (d) < 1.0e-4f) return std::tanh (0.5f * (u + prev));
        return (F (u) - F (prev)) / d;
    }

    float dcBlock (int ch, float x)
    {
        auto& d = dc[(size_t) ch];
        const float y = x - d.x1 + dcCoef * d.y1;
        d.x1 = x; d.y1 = y;
        return y;
    }

    // RMS-like level detector with a chosen time constant
    struct RmsDet
    {
        float ms = 0.0f, c = 0.0f;
        void prepare (double sampleRate, float timeMs) { c = timeCoef (timeMs, sampleRate); ms = 0.0f; }
        float tick (float x) { ms = c * ms + (1.0f - c) * x * x; return 10.0f * std::log10 (ms + 1.0e-12f) + 3.01f; }
    };

    double sr = 44100.0;
    int maxN = 512;
    Settings s;
    bool prepared = false;
    float smoothK = 0.1f, smoothKFast = 0.3f;
    std::array<veq::BandProcessor, 7> eq;

    DetSvf gateDet;
    float gateEnv = 0.0f, gateGainSm = 1.0f, gateAtt = 0, gateRel = 0, gateEnvAtt = 0, gateEnvRel = 0;
    int holdSamples = 0, holdCount = 0;

    DeEssDetector dsDet, harshDet;
    std::array<DetSvf, 2> dsSplit, sendSplit;
    float dsGrSm = 0.0f, dsAtt = 0, dsRel = 0, lastDsHz = 0;
    float harshAvg = 0.0f, harshAct = 0.0f, harshAvgCoef = 0.999f, lastHarshHz = 0.0f;

    RmsDet compDet, optoDet, levDet;
    float compGrSm = 1.0f, fetGrSm = 1.0f, optoGrSm = 1.0f, levGrSm = 1.0f;
    float fetEnv = 0.0f, fetRelEnv = 0.999f, optoMem = 0.0f, compMixSm = 1.0f;
    float fetPrev[2] {};
    std::array<Fade, 3> fCompStyle;

    std::unique_ptr<juce::dsp::Oversampling<float>> os;
    struct Bq
    {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        void lowpass (double f, double fs, double q)
        {
            const double w = 6.283185307179586 * f / fs, c = std::cos (w), al = std::sin (w) / (2.0 * q), a0 = 1.0 + al;
            b0 = (float) ((1 - c) / 2 / a0); b1 = (float) ((1 - c) / a0); b2 = b0;
            a1 = (float) (-2 * c / a0); a2 = (float) ((1 - al) / a0); z1 = z2 = 0;
        }
        float tick (float x) { const float y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    };
    std::array<std::array<Bq, 8>, 2> aaLp;
    std::vector<float> satL, satR;
    int satTypeCur = 0, satTypePrev = 0;
    float satXfade = 1.0f, tapeLp = 0.5f, tapeZ[2] {};

    struct Dc { float x1 = 0, y1 = 0; };
    std::array<Dc, 2> dc {};
    float dcCoef = 0.999f;

    Doubler dbl;
    float dblMixSm = 0.0f, dblWidthSm = 0.8f;

    velvet::ReverbEngine reverb;
    dl::Engine delay;
    std::vector<float> sendL, sendR, wetL, wetR, dlyL, dlyR, dsCut;
    float verbMixSm = 0.0f, dlyMixSm = 0.0f;
    int reverbTail = 0, delayTail = 0;

    LookaheadLimiter limiter;
    int limLook = 64;

    float inGain = 1.0f, outGain = 1.0f;
    Fade fGate, fDs, fComp, fSat, fVerb, fDly, fLim, fDbl, fListen;
};

} // namespace vox
