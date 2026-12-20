#pragma once

// Velvet Vox – vocal chain DSP.
//
//   input trim -> gate (downward expander) -> clean-up EQ (low cut + mud / nasal / harsh cuts)
//   -> de-esser (relative split-band) -> compressor -> leveler (slow, opto-like)
//   -> saturation (asymmetric tanh, anti-aliased) -> tone EQ (body / presence / air)
//   -> [plate / room / hall reverb send] + [tempo delay send] -> safety limiter -> output
//
// The EQ bands reuse Velvet EQ's SVF bands, the sends reuse the Velvet Reverb and Velvet Delay
// engines. Every module switch is crossfaded, so nothing clicks when a module is turned on or off.

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>

#include "../../VelvetEQ/Source/EqDsp.h"
#include "../../VelvetReverb/Source/ReverbEngine.h"
#include "../../VelvetDelay/Source/DelayEngine.h"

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
class Chain
{
public:
    // UI readouts (written on the audio thread)
    std::atomic<float> uiIn { -100.0f }, uiOut { -100.0f };
    std::atomic<float> uiGate { 0.0f }, uiDs { 0.0f }, uiComp { 0.0f }, uiLev { 0.0f }, uiLim { 0.0f };

    void prepare (double sampleRate, int maxBlock)
    {
        sr = sampleRate;
        for (auto& b : eq) b.prepare (sr);
        smoothK = 1.0f - (float) std::exp (-16.0 / (0.025 * sr));

        gateDet.set (80.0f, 0.7f, sr); gateDet.reset();
        gateAtt = timeCoef (1.0f, sr); gateRel = timeCoef (90.0f, sr);
        gateEnvAtt = timeCoef (0.3f, sr); gateEnvRel = timeCoef (40.0f, sr);
        holdSamples = (int) (0.06 * sr);

        dsDet.prepare (sr, s.dsHz);
        for (auto& f : dsSplit) { f.set (s.dsHz * 0.7f, 0.707f, sr); f.reset(); }
        lastDsHz = s.dsHz;
        dsAtt = timeCoef (0.5f, sr); dsRel = timeCoef (45.0f, sr);

        compDet.prepare (sr);
        levDet.prepare (sr);

        for (auto& d : dc) d = {};
        dcCoef = 1.0f - (float) (6.28318530718 * 8.0 / sr);

        reverb.prepare (sr);
        delay.prepare (sr);
        sendL.assign ((size_t) std::max (1, maxBlock), 0.0f);
        sendR = sendL; wetL = sendL; wetR = sendL; dlyL = sendL; dlyR = sendL;

        limLook = std::max (1, (int) std::lround (0.0015 * sr));
        for (auto& l : limBuf) { l.assign ((size_t) limLook + 1, 0.0f); }
        limGainBuf.assign ((size_t) limLook + 1, 1.0f);
        limPos = 0; limGain = 1.0f;
        limAtt = 1.0f - std::exp (-5.0f / (float) limLook);
        limRel = 1.0f - timeCoef (80.0f, sr);

        fGate.prepare (sr, s.gateOn); fDs.prepare (sr, s.dsOn); fComp.prepare (sr, s.compOn, 0.06); fSat.prepare (sr, s.satOn);
        fVerb.prepare (sr, s.verbOn); fDly.prepare (sr, s.dlyOn); fLim.prepare (sr, s.limitOn);
        inGain = dbToGain (s.inputDb); outGain = dbToGain (s.outDb);
        compGrSm = levGrSm = gateGainSm = 1.0f; dsGrSm = 0.0f; gateEnv = 0.0f; holdCount = 0;
        satPrev[0] = satPrev[1] = 0.0f;
        verbMixSm = s.verbMix; dlyMixSm = s.dlyMix;
        first = true;
        prepared = true;
        applySettings();
    }

    int latencySamples() const { return limLook; }

    void setSettings (const Settings& ns) { s = ns; if (prepared) applySettings(); }

    // L / R in place. R may be null (mono).
    void process (float* L, float* R, int n, double bpm)
    {
        const bool stereo = R != nullptr;
        if ((int) sendL.size() < n) return;   // host broke its promise on block size; leave audio untouched

        const float inTarget = dbToGain (s.inputDb), outTarget = dbToGain (s.outDb);
        const float gStep = 1.0f / (float) (0.03 * sr);
        float peakIn = 0.0f, peakOut = 0.0f, maxGate = 0.0f, maxDs = 0.0f, maxComp = 0.0f, maxLev = 0.0f, maxLim = 0.0f;

        // ---- input, gate, clean-up EQ ----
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

        for (int start = 0; start < n; start += 16)
        {
            const int len = std::min (16, n - start);
            for (int b = 0; b < 4; ++b)
                eq[(size_t) b].process (L + start, stereo ? R + start : nullptr, len, smoothK);
        }

        // ---- de-esser, compressor, leveler, saturation ----
        if (s.dsHz != lastDsHz) { dsDet.setFreq (s.dsHz, sr); for (auto& f : dsSplit) f.set (s.dsHz * 0.7f, 0.707f, sr); lastDsHz = s.dsHz; }
        const float compMk = dbToGain (compMakeup (s.compThrDb, s.compRatio));
        const float levThr = levelerThreshold (s.leveler);
        const float levMk = dbToGain (compMakeup (levThr, 3.0f) * std::clamp (s.leveler * 2.0f, 0.0f, 1.0f));
        const float cAtt = timeCoef (s.compAttMs, sr), cRel = timeCoef (s.compRelMs, sr);
        const float levAtt = timeCoef (12.0f, sr), levRelFast = timeCoef (120.0f, sr), levRelSlow = timeCoef (900.0f, sr);
        const float k = 1.0f + 5.0f * s.satDrive, bias = 0.12f * s.satDrive;
        const float satNorm = 1.0f / k, satDcOff = std::tanh (bias);

        for (int i = 0; i < n; ++i)
        {
            float l = L[i], r = stereo ? R[i] : L[i];

            // de-esser: reduce the high band when it rises above the full signal
            const float fd = fDs.next (s.dsOn);
            if (fd > 0.0f || ! fDs.silent (s.dsOn))
            {
                float fullDb = 0.0f;
                const float rel = dsDet.tick (0.5f * (l + r), fullDb);
                float red = fullDb > -70.0f ? std::clamp ((rel - s.dsThrDb) * 0.8f, 0.0f, s.dsRangeDb) : 0.0f;
                dsGrSm = red > dsGrSm ? dsAtt * dsGrSm + (1.0f - dsAtt) * red : dsRel * dsGrSm + (1.0f - dsRel) * red;
                const float cut = 1.0f - dbToGain (-dsGrSm * fd);
                float hpL = 0.0f, hpR = 0.0f;
                dsSplit[0].tick (l, nullptr, &hpL);
                dsSplit[1].tick (r, nullptr, &hpR);
                l -= cut * hpL; r -= cut * hpR;
                maxDs = std::max (maxDs, dsGrSm * fd);
            }

            // compressor (stereo linked) + leveler
            const float fc = fComp.next (s.compOn);
            if (fc > 0.0f || ! fComp.silent (s.compOn))
            {
                const float lev = compDet.tick (std::max (std::abs (l), std::abs (r)));
                const float grDb = softKneeGr (lev, s.compThrDb, s.compRatio, 6.0f);
                const float tg = dbToGain (-grDb);
                compGrSm = tg < compGrSm ? cAtt * compGrSm + (1.0f - cAtt) * tg : cRel * compGrSm + (1.0f - cRel) * tg;
                float g = compGrSm * compMk;

                if (s.leveler > 0.001f)
                {
                    const float lv = levDet.tick (std::max (std::abs (l), std::abs (r)) * g);
                    const float lgDb = softKneeGr (lv, levThr, 3.0f, 10.0f);
                    const float lt = dbToGain (-lgDb);
                    // opto-like release: quick while it is pulling hard, slow near the top
                    const float lRel = gainToDb (levGrSm) < -2.0f ? levRelFast : levRelSlow;
                    levGrSm = lt < levGrSm ? levAtt * levGrSm + (1.0f - levAtt) * lt : lRel * levGrSm + (1.0f - lRel) * lt;
                    g *= levGrSm * levMk;
                    maxLev = std::max (maxLev, -gainToDb (levGrSm) * fc);
                }
                const float gg = 1.0f + fc * (g - 1.0f);
                l *= gg; r *= gg;
                maxComp = std::max (maxComp, -gainToDb (compGrSm) * fc);
            }

            // saturation (asymmetric tanh, first-order anti-aliasing)
            const float fs = fSat.next (s.satOn);
            if ((fs > 0.0f || ! fSat.silent (s.satOn)) && s.satDrive > 0.001f)
            {
                const float ls = (sat (0, k * l + bias) - satDcOff) * satNorm;
                const float rs = (sat (1, k * r + bias) - satDcOff) * satNorm;
                l += fs * (ls - l); r += fs * (rs - r);
            }
            // DC blocker (the asymmetric curve adds a little DC)
            l = dcBlock (0, l); r = dcBlock (1, r);

            L[i] = l; if (stereo) R[i] = r;
        }

        // ---- tone EQ ----
        for (int start = 0; start < n; start += 16)
        {
            const int len = std::min (16, n - start);
            for (int b = 4; b < 7; ++b)
                eq[(size_t) b].process (L + start, stereo ? R + start : nullptr, len, smoothK);
        }

        // ---- sends ----
        const bool verbActive = ! fVerb.silent (s.verbOn) || reverbTail > 0;
        const bool dlyActive = ! fDly.silent (s.dlyOn) || delayTail > 0;
        if (verbActive || dlyActive)
        {
            for (int i = 0; i < n; ++i)
            {
                sendL[(size_t) i] = L[i];
                sendR[(size_t) i] = stereo ? R[i] : L[i];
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

        // ---- output gain + look-ahead safety limiter (-1 dBFS) ----
        const float ceiling = dbToGain (-1.0f);
        for (int i = 0; i < n; ++i)
        {
            outGain += std::clamp (outTarget - outGain, -gStep * outGain, gStep * outGain);
            float l = L[i] * outGain, r = stereo ? R[i] * outGain : l;

            const float fl = fLim.next (s.limitOn);
            const float pk = std::max (std::abs (l), std::abs (r));
            const float need = pk > ceiling ? ceiling / pk : 1.0f;
            limGainBuf[(size_t) limPos] = need;
            float mn = 1.0f;
            for (float v : limGainBuf) mn = std::min (mn, v);
            limGain += (mn < limGain ? limAtt : limRel) * (mn - limGain);

            const int rd = (limPos + 1) % (limLook + 1);
            limBuf[0][(size_t) limPos] = l; limBuf[1][(size_t) limPos] = r;
            float dl = limBuf[0][(size_t) rd], dr = limBuf[1][(size_t) rd];
            limPos = rd;

            const float g = 1.0f + fl * (limGain - 1.0f);
            dl *= g; dr *= g;
            if (fl > 0.0f)
            {
                const float c = ceiling + (1.0f - fl) * 4.0f;   // hard safety clip only while the limiter is on
                dl = std::clamp (dl, -c, c); dr = std::clamp (dr, -c, c);
            }
            maxLim = std::max (maxLim, -gainToDb (g));
            L[i] = dl; if (stereo) R[i] = dr;
            peakOut = std::max (peakOut, std::max (std::abs (dl), std::abs (dr)));
        }

        uiIn.store (gainToDb (peakIn)); uiOut.store (gainToDb (peakOut));
        uiGate.store (maxGate); uiDs.store (maxDs); uiComp.store (maxComp); uiLev.store (maxLev); uiLim.store (maxLim);
        first = false;
    }

    const Settings& settings() const { return s; }

private:
    void applySettings()
    {
        auto band = [] (bool on, int type, float f, float g, float q, int slope = 1)
        {
            veq::BandParams b; b.on = on; b.type = type; b.freq = f; b.gain = g; b.q = q; b.slope = slope; return b;
        };
        eq[0].setTarget (band (s.cleanOn && s.hpfHz > 20.5f, veq::LowCut, s.hpfHz, 0.0f, 0.707f, 1), 1.0f);
        eq[1].setTarget (band (s.cleanOn, veq::Bell, s.mudHz,   s.mudDb,   1.3f), 1.0f);
        eq[2].setTarget (band (s.cleanOn, veq::Bell, s.nasalHz, s.nasalDb, 1.8f), 1.0f);
        eq[3].setTarget (band (s.cleanOn, veq::Bell, s.harshHz, s.harshDb, 2.5f), 1.0f);
        eq[4].setTarget (band (s.toneOn, veq::LowShelf,  180.0f,       s.bodyDb,     0.7f), 1.0f);
        eq[5].setTarget (band (s.toneOn, veq::Bell,      s.presenceHz, s.presenceDb, 0.9f), 1.0f);
        eq[6].setTarget (band (s.toneOn, veq::HighShelf, 11000.0f,     s.airDb,      0.7f), 1.0f);

        gateDet.set (80.0f, 0.7f, sr);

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

    float sat (int ch, float u)
    {
        // ADAA-1 of tanh: F(u) = log cosh u
        auto F = [] (float x) { const float a = std::abs (x); return a + std::log1p (std::exp (-2.0f * a)) - 0.69314718f; };
        const float prev = satPrev[ch];
        satPrev[ch] = u;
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

    double sr = 44100.0;
    Settings s;
    bool first = true, prepared = false;
    float smoothK = 0.1f;
    std::array<veq::BandProcessor, 7> eq;

    DetSvf gateDet;
    float gateEnv = 0.0f, gateGainSm = 1.0f, gateAtt = 0, gateRel = 0, gateEnvAtt = 0, gateEnvRel = 0;
    int holdSamples = 0, holdCount = 0;

    DeEssDetector dsDet;
    std::array<DetSvf, 2> dsSplit;
    float dsGrSm = 0.0f, dsAtt = 0, dsRel = 0, lastDsHz = 0;

    LevelDetector compDet, levDet;
    float compGrSm = 1.0f, levGrSm = 1.0f;

    float satPrev[2] {};
    struct Dc { float x1 = 0, y1 = 0; };
    std::array<Dc, 2> dc {};
    float dcCoef = 0.999f;

    velvet::ReverbEngine reverb;
    dl::Engine delay;
    std::vector<float> sendL, sendR, wetL, wetR, dlyL, dlyR;
    float verbMixSm = 0.0f, dlyMixSm = 0.0f;
    int reverbTail = 0, delayTail = 0;

    std::array<std::vector<float>, 2> limBuf;
    std::vector<float> limGainBuf;
    int limLook = 64, limPos = 0;
    float limGain = 1.0f, limAtt = 0.2f, limRel = 0.001f;

    float inGain = 1.0f, outGain = 1.0f;
    Fade fGate, fDs, fComp, fSat, fVerb, fDly, fLim;
};

} // namespace vox
