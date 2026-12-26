#pragma once

// Velvet Syrup (formerly Velvet HalfTime) – tempo-synced speed / time engine (plain C++17, no JUCE).
//
// Every loop cycle (locked to the host's bar grid; free-running at the
// project tempo while the transport is stopped) one or more read heads play
// the history back with a time map chosen by Speed:
//   1/2, 2/3, 1/4, 1/8   first part of the cycle, slowed to fill the cycle
//   Double               the previous cycle, twice as fast, twice
//   Reverse, Reverse 1/2 the previous cycle backwards (1/2: its last half, slowed)
//   Tape Stop / Start    the tape brakes to a halt / spins up from a halt (Ramp, Curve)
//   Repeat x2/x4/x8      the first 1/N of the cycle, repeated N times
// Mode picks how slowed audio is rendered: Tape (pitch follows speed,
// band-limited sinc reads), Keep Pitch (WSOLA), Granular, Spectral (phase
// vocoder) – the last three keep the pitch and preserve transients.
//
// Head changes are crossfaded (Smooth). When the next boundary is known in
// advance (always while playing steadily), the new head starts Smooth ms
// BEFORE the boundary, playing the input unprocessed, so the downbeat lands
// at full level. The dry signal is delayed by the reported latency.

#include "SyrupStretch.h"
#include <atomic>

namespace syrup
{

struct Transport
{
    bool   playing  = false;
    double ppq      = 0.0;    // quarter notes at the start of the block
    double bpm      = 120.0;
    double barBeats = 4.0;    // quarter notes per bar
    bool   hasBarStart = false;
    double barStart = 0.0;    // ppq of the last bar start
};

struct Params
{
    bool  power      = true;
    bool  bypass     = false;   // host bypass: fade the effect out, keep the latency
    float fadeBeats  = 0.0f;
    int   loop       = 5;
    int   speed      = 0;
    int   mode       = 0;       // 0 Tape, 1 Keep Pitch, 2 Granular, 3 Spectral
    int   split      = 0;       // 0 full, 1 low band only, 2 high band only
    float smoothMs   = 8.0f;
    float grainMs    = 50.0f;
    float splitHz    = 250.0f;
    float lowCutHz   = 20.0f;
    float highCutHz  = 20000.0f;
    float mix        = 1.0f;
    float outDb      = 0.0f;
    float transient  = 0.5f;    // 0 = off
    float ramp       = 1.0f;    // tape stop/start length, fraction of the loop
    float curve      = 0.0f;    // -1..1
    float wobble     = 0.0f;    // 0..1
    float texture    = 0.5f;    // granular randomness 0..1
    int   latMode    = 0;       // 0 fixed, 1 low latency in Tape mode
};

enum Mode { modeTape = 0, modeKeepPitch = 1, modeGranular = 2, modeSpectral = 3 };

inline const std::array<double, 9>& loopBars()
{
    static const std::array<double, 9> l { 1.0 / 16.0, 1.0 / 12.0, 1.0 / 8.0, 1.0 / 4.0, 1.0 / 2.0, 1.0, 2.0, 4.0, 8.0 };
    return l;
}

enum class Map { linear, tapeStop, tapeStart };

struct SpeedDef
{
    double rate;     // source samples per output sample (negative = backwards)
    int    nSub;     // heads per cycle
    int    src;      // 0: S = head start, 1: S = cycle start - loop (previous cycle), 2: S = cycle start
    Map    map;
    bool   stretch;  // rendered by the pitch-keeping cores in those modes
    float  uiFrac;   // part of the input loop used (display)
};

constexpr int kNumSpeeds = 12;
inline const SpeedDef& speedDef (int i)
{
    static const SpeedDef d[kNumSpeeds] = {
        { 0.5,        1, 0, Map::linear,    true,  0.5f },    // 1/2
        { 2.0 / 3.0,  1, 0, Map::linear,    true,  0.6667f }, // 2/3
        { 0.25,       1, 0, Map::linear,    true,  0.25f },   // 1/4
        { 0.125,      1, 0, Map::linear,    true,  0.125f },  // 1/8
        { 2.0,        2, 1, Map::linear,    true,  1.0f },    // Double
        { -1.0,       1, 2, Map::linear,    false, 1.0f },    // Reverse
        { -0.5,       1, 2, Map::linear,    true,  0.5f },    // Reverse 1/2
        { 1.0,        1, 0, Map::tapeStop,  false, 0.5f },    // Tape Stop
        { 1.0,        1, 0, Map::tapeStart, false, 1.0f },    // Tape Start
        { 1.0,        2, 2, Map::linear,    false, 0.5f },    // Repeat x2
        { 1.0,        4, 2, Map::linear,    false, 0.25f },   // Repeat x4
        { 1.0,        8, 2, Map::linear,    false, 0.125f },  // Repeat x8
    };
    return d[std::clamp (i, 0, kNumSpeeds - 1)];
}

//==============================================================================
class Engine
{
public:
    static constexpr int kPeakDecim = 128;
    static constexpr int kPeakRing  = 1 << 14;
    static constexpr int kHeads = 4;
    static constexpr int kLowLatency = SincTable::kHalf + 8;

    static int fixedLatency (double sampleRate)
    {
        return (int) std::ceil (0.080 * sampleRate) + (int) std::ceil (0.010 * sampleRate) + (int) std::ceil (0.003 * sampleRate) + 64;
    }
    static int latencyFor (int mode, int latMode, double sampleRate)
    {
        return (mode == modeTape && latMode == 1) ? kLowLatency : fixedLatency (sampleRate);
    }

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        fixedLat = fixedLatency (sr);

        // history: long enough for 2 loops (Double/Reverse read the previous loop) + latency
        const int64_t histLen = sr > 50000.0 ? ((int64_t) 1 << 22) : ((int64_t) 1 << 21);
        hist.setSize (histLen);
        other.setSize (fixedLat + 256);
        int pn = 1; while (pn < fixedLat + 256) pn <<= 1;
        playRing.assign ((size_t) pn, 0); playMask = pn - 1;
        maxCycle = (hist.capacity() - fixedLat - (int64_t) (0.2 * sr) - 4096) / 2;

        tabNormal.design (0.45);
        tabHalf.design (0.22);

        ctx.hist = &hist; ctx.onsets = &onsets; ctx.writeIdx = &writeIdx; ctx.sr = sr;
        ctx.maxGrain = (int) std::ceil (0.080 * sr);
        ctx.maxGran  = (int) std::ceil (0.120 * sr);
        ctx.search   = (int) std::ceil (0.010 * sr);
        int n = 1; while (n < (int) (0.0427 * sr)) n <<= 1;
        ctx.pvN = std::max (512, n);
        for (auto& v : voices) v.prepare (ctx);

        detector.prepare (sr);
        dcL.prepare (sr, 8.0); dcR.prepare (sr, 8.0);
        int wn = 1; while (wn < (int) (0.02 * sr) + 64) wn <<= 1;
        wobL.assign ((size_t) wn, 0.0f); wobR.assign ((size_t) wn, 0.0f); wobMask = wn - 1;
        aSmooth = (float) (1.0 - std::exp (-1.0 / (0.015 * sr)));
        aSlow   = (float) (1.0 - std::exp (-1.0 / (0.050 * sr)));
        reset();
    }

    void reset()
    {
        hist.clear(); other.clear(); onsets.clear(); detector.reset();
        crossL.clear(); crossR.clear();
        for (auto& f : wetLC) f.clear();
        for (auto& f : wetHC) f.clear();
        dcL.clear(); dcR.clear();
        std::fill (wobL.begin(), wobL.end(), 0.0f); std::fill (wobR.begin(), wobR.end(), 0.0f);
        for (auto& h : heads) h.active = false;
        for (auto& v : voices) v.active = false;
        rng.seed (0x51a7u); seedCounter = 1;
        writeIdx = 0; wobIdx = 0;
        C = 0; L = (int64_t) sr; curItem = 0; nextSub = 1;
        bqHead = bqCount = 0; lastKey = kNoKey; lastPpq = 0.0; lastPlaying = false;
        std::fill (playRing.begin(), playRing.end(), (uint8_t) 0);
        pending = false; forceRestart = true;
        firstParams = true;
        wowPh = 0.0; flut = flutTarget = 0.0f; flutCount = 0;
        for (auto& v : peakRing) v.store (0.0f);
        peakAcc = 0.0f;
    }

    void setParams (const Params& np)
    {
        const bool modeChanged = ! firstParams && np.mode != p.mode;
        p = np;
        const int newLat = latencyFor (p.mode, p.latMode, sr);
        if (! firstParams && newLat != latency) forceRestart = true;
        latency = newLat;
        if (modeChanged) forceRestart = true;
        detector.setSensitivity (p.transient);

        if (firstParams)
        {
            powerAmt = (p.power && ! p.bypass) ? 1.0f : 0.0f;
            mixS = std::clamp (p.mix, 0.0f, 1.0f);
            outS = std::pow (10.0f, p.outDb / 20.0f);
            splitHzS = p.splitHz; lcS = p.lowCutHz; hcS = p.highCutHz;
            wobS = p.wobble;
            hcAmt = p.highCutHz < 19900.0f ? 1.0f : 0.0f;
            const float tw[3][3] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };
            const int s = std::clamp (p.split, 0, 2);
            wF = tw[s][0]; wLo = tw[s][1]; wHi = tw[s][2];
            designFilters (true);
        }
        firstParams = false;
    }

    int getLatency() const { return latency; }
    double tailSeconds() const { return (double) (fixedLat + uiCycleLen.load (std::memory_order_relaxed)) / sr; }

    // In place. R may be null (mono).
    void process (float* Lp, float* Rp, int n, const Transport& t)
    {
        const double bps = std::max (1.0, t.bpm) / 60.0 / sr;   // quarter notes per sample
        cycleBeats = loopBars()[(size_t) std::clamp (p.loop, 0, 8)] * std::max (0.25, t.barBeats);
        const int64_t Lnow = std::clamp<int64_t> ((int64_t) std::llround (cycleBeats / bps), 64, maxCycle);
        double align = 0.0;
        if (t.hasBarStart && cycleBeats <= t.barBeats + 1e-9 && t.barStart <= t.ppq + 1e-6 && t.ppq - t.barStart < t.barBeats + 1e-6)
        {
            align = t.barStart - cycleBeats * std::floor (t.barStart / cycleBeats);
            if (align < 1e-6 || cycleBeats - align < 1e-6) align = 0.0;
        }
        const int X = std::max (16, (int) (p.smoothMs * 0.001 * sr));
        const double fadeSamples = p.bypass ? 0.010 * sr : std::max ((double) p.fadeBeats / bps, 0.005 * sr);
        const float fadeStep = (float) (1.0 / fadeSamples);
        const float outTarget = std::pow (10.0f, p.outDb / 20.0f);
        const float mixTarget = std::clamp (p.mix, 0.0f, 1.0f);
        const bool powerTarget = p.power && ! p.bypass;
        const bool detectOn = p.transient > 0.0f;
        const int sTarget = std::clamp (p.split, 0, 2);

        for (int i = 0; i < n; ++i)
        {
            const float inL = Lp[i], inR = Rp != nullptr ? Rp[i] : inL;

            // ---- band split (weights glide, so switching is click-free)
            if ((i & 15) == 0) designFilters (false);
            wF  += aSmooth * ((sTarget == 0 ? 1.0f : 0.0f) - wF);
            wLo += aSmooth * ((sTarget == 1 ? 1.0f : 0.0f) - wLo);
            wHi += aSmooth * ((sTarget == 2 ? 1.0f : 0.0f) - wHi);
            float lowL, highL, lowR, highR;
            crossL.process (inL, lowL, highL);
            crossR.process (inR, lowR, highR);
            const float tl = wF * inL + wLo * lowL + wHi * highL;
            const float tr = wF * inR + wLo * lowR + wHi * highR;
            const float ol = wLo * highL + wHi * lowL;
            const float orr = wLo * highR + wHi * lowR;
            hist.write (writeIdx, tl, tr);
            other.write (writeIdx, ol, orr);
            if (detectOn)
            {
                const int64_t o = detector.process (writeIdx, 0.5f * (tl + tr));
                if (o >= 0) onsets.add (o);
            }

            const int64_t vnow = writeIdx - latency;
            noteInputTimeline (t.playing, t.ppq + (double) i * bps, bps, align);
            handleEvents (vnow, X, Lnow);

            // ---- heads
            float wl = 0.0f, wr = 0.0f;
            for (int h = 0; h < kHeads; ++h)
                if (heads[(size_t) h].active)
                {
                    float a, b;
                    const float g = tickHead (h, vnow, a, b);
                    wl += a * g; wr += b * g;
                }

            wl = dcL.process (wl); wr = dcR.process (wr);
            lcS += aSlow * (p.lowCutHz - lcS);
            hcS += aSlow * (p.highCutHz - hcS);
            // LOW CUT at "Off" still guards below 20 Hz (as in 1.x: slowed kicks drop into the subsonic range);
            // HIGH CUT at "Off" is fully out of the path (faded in/out, so moving the knob never clicks)
            hcAmt += aSmooth * ((p.highCutHz < 19900.0f ? 1.0f : 0.0f) - hcAmt);
            {
                wl = wetLC[0].process (wl); wr = wetLC[1].process (wr);
                const float hl = wetHC[0].process (wl), hr = wetHC[1].process (wr);
                wl += hcAmt * (hl - wl); wr += hcAmt * (hr - wr);
            }
            applyWobble (wl, wr);

            powerAmt += std::clamp ((powerTarget ? 1.0f : 0.0f) - powerAmt, -fadeStep, fadeStep);
            mixS += aSmooth * (mixTarget - mixS);
            outS += aSmooth * (outTarget - outS);
            const float w = mixS * powerAmt;

            const float dl = hist.l (vnow), dr = hist.r (vnow);
            const float outL = other.l (vnow) + dl * (1.0f - w) + wl * w;
            const float outR = other.r (vnow) + dr * (1.0f - w) + wr * w;
            Lp[i] = sanitise (outL * outS);
            if (Rp != nullptr) Rp[i] = sanitise (outR * outS);

            // UI data
            peakAcc = std::max (peakAcc, std::max (std::abs (dl), std::abs (dr)));
            if ((vnow & (kPeakDecim - 1)) == 0)
            {
                peakRing[(size_t) ((vnow / kPeakDecim) & (kPeakRing - 1))].store (peakAcc, std::memory_order_relaxed);
                peakAcc = 0.0f;
            }
            ++writeIdx;
        }

        const int64_t vnow = writeIdx - latency;
        uiPhase.store ((float) std::clamp ((double) (vnow - C) / (double) L, 0.0, 1.0), std::memory_order_relaxed);
        uiCycleStartPeak.store (C / kPeakDecim, std::memory_order_relaxed);
        uiCycleLenPeaks.store ((int) (L / kPeakDecim), std::memory_order_relaxed);
        uiCycleLen.store (L, std::memory_order_relaxed);
        uiNowPeak.store (vnow / kPeakDecim, std::memory_order_relaxed);
        uiPower.store (powerAmt, std::memory_order_relaxed);
        uiSpeed.store (speedDef (curItem).uiFrac, std::memory_order_relaxed);
    }

    // UI readout (written by the audio thread)
    std::array<std::atomic<float>, kPeakRing> peakRing {};
    std::atomic<float>   uiPhase { 0.0f }, uiPower { 0.0f }, uiSpeed { 0.5f };
    std::atomic<int64_t> uiCycleStartPeak { 0 }, uiNowPeak { 0 }, uiCycleLen { 88200 };
    std::atomic<int>     uiCycleLenPeaks { 1 };

private:
    struct Head
    {
        bool active = false, stretch = false, exact = false, preroll = true;
        Map map = Map::linear;
        int64_t O = 0, S = 0, R = 1;
        double rate = 0.5, q = 1.0;
        int64_t inStart = 0, inLen = 1, outStart = INT64_MAX, outLen = 1;
    };

    static float sanitise (float x) { return std::isfinite (x) ? std::clamp (x, -64.0f, 64.0f) : 0.0f; }

    //==========================================================================
    // Grid boundaries are found when the input is written (each input sample knows its host ppq), so
    // a boundary is known `latency` samples before it is played: the new head can start early. This
    // also gets host loop jumps, tempo changes and transport starts exactly right.
    void noteInputTimeline (bool playing, double hostPpq, double bps, double align)
    {
        const int64_t key = playing ? (int64_t) std::floor ((hostPpq - align) / cycleBeats + 1e-9) : kNoKey;
        const bool jump = playing && lastPlaying && std::abs (hostPpq - (lastPpq + bps)) > 0.5 * bps + 1e-9;
        if (key != kNoKey && (key != lastKey || jump))
        {
            if (bqCount == kBQ) { bqHead = (bqHead + 1) & (kBQ - 1); --bqCount; }   // drop the oldest (cannot happen in practice)
            bq[(size_t) ((bqHead + bqCount) & (kBQ - 1))] = writeIdx;
            ++bqCount;
        }
        lastKey = key; lastPpq = hostPpq; lastPlaying = playing;
        playRing[(size_t) (writeIdx & playMask)] = playing ? 1 : 0;
    }

    bool playingAt (int64_t v) const { return v >= 0 && playRing[(size_t) (v & playMask)] != 0; }

    void handleEvents (int64_t vnow, int X, int64_t Lnow)
    {
        while (bqCount > 0 && bq[(size_t) bqHead] < vnow) { bqHead = (bqHead + 1) & (kBQ - 1); --bqCount; }   // missed (latency change)

        auto restartNow = [&]
        {
            pending = false;
            C = vnow; L = Lnow; curItem = p.speed; nextSub = 1;
            fadeAllOut (vnow, X);
            spawn (vnow, vnow, C, L, curItem, 0, X);
        };
        auto nextBoundary = [&] (bool& fromQueue) -> int64_t
        {
            fromQueue = bqCount > 0;
            if (fromQueue) return bq[(size_t) bqHead];
            return playingAt (vnow) ? -1 : C + L;   // free-running while stopped
        };

        bool fromQ = false;
        if (forceRestart)
        {
            restartNow();
            forceRestart = false;
            if (bqCount > 0 && bq[(size_t) bqHead] == vnow) { bqHead = (bqHead + 1) & (kBQ - 1); --bqCount; }
        }
        else
        {
            const int64_t nb = nextBoundary (fromQ);
            if (nb == vnow)
            {
                if (pending && pendO == vnow) commit (pendO, pendL, pendItem);
                else restartNow();
                if (fromQ) { bqHead = (bqHead + 1) & (kBQ - 1); --bqCount; }
            }
            else if (pending && vnow > pendO)
                commit (pendO, pendL, pendItem);
        }

        // heads inside the cycle (Double, Repeat)
        const SpeedDef& d = speedDef (curItem);
        if (d.nSub > 1 && nextSub < d.nSub)
        {
            const int64_t subLen = L / d.nSub;
            const int64_t subO = C + (int64_t) nextSub * subLen;
            const int Xs = (int) std::max<int64_t> (8, std::min<int64_t> (X, subLen / 2));
            if (vnow >= subO - Xs)
            {
                fadeAllOut (vnow, (int) std::max<int64_t> (1, subO - vnow));
                spawn (vnow, subO, C, L, curItem, nextSub, Xs);
                ++nextSub;
            }
        }

        // start the next cycle's head early, so the boundary itself is at full level
        if (! pending)
        {
            const int64_t nb = nextBoundary (fromQ);
            if (nb > vnow)
            {
                const SpeedDef& nd = speedDef (p.speed);
                const int64_t Xc = std::max<int64_t> (8, std::min<int64_t> ({ (int64_t) X, Lnow / nd.nSub / 2, L / d.nSub / 2 }));
                if (nb - vnow <= Xc)
                {
                    pending = true;
                    pendO = nb; pendL = Lnow; pendItem = p.speed;
                    fadeAllOut (vnow, (int) (nb - vnow));
                    spawn (vnow, pendO, pendO, pendL, pendItem, 0, (int) Xc);
                }
            }
        }
    }

    void commit (int64_t O, int64_t len, int item)
    {
        pending = false;
        C = O; L = len; curItem = item; nextSub = 1;
    }

    void fadeAllOut (int64_t start, int len)
    {
        for (auto& h : heads)
            if (h.active && (h.outStart == INT64_MAX || h.outStart + h.outLen > start + len))
            {
                // continue from the current fade-out gain if one is running
                const float g = fadeOutGain (h, start);
                if (g <= 0.0f) { h.active = false; continue; }
                // place the new cosine fade so it starts at gain g
                const double u0 = std::acos (std::clamp ((double) g, 0.0, 1.0)) / (0.5 * kPi);   // 0..1
                h.outLen = std::max<int64_t> (1, (int64_t) std::llround ((double) len / std::max (1e-3, 1.0 - u0)));
                h.outStart = start - (int64_t) std::llround (u0 * (double) h.outLen);
            }
    }

    static float fadeOutGain (const Head& h, int64_t t)
    {
        if (h.outStart == INT64_MAX || t < h.outStart) return 1.0f;
        const double u = (double) (t - h.outStart) / (double) h.outLen;
        return u >= 1.0 ? 0.0f : (float) std::cos (0.5 * kPi * u);
    }

    void spawn (int64_t now, int64_t O, int64_t cycC, int64_t cycL, int item, int /*sub*/, int X)
    {
        const SpeedDef& d = speedDef (item);
        int slot = -1;
        for (int i = 0; i < kHeads; ++i) if (! heads[(size_t) i].active) { slot = i; break; }
        if (slot < 0)
        {
            float best = 2.0f;
            for (int i = 0; i < kHeads; ++i)
            {
                const float g = fadeOutGain (heads[(size_t) i], now);
                if (g < best) { best = g; slot = i; }
            }
        }
        auto& h = heads[(size_t) slot];
        h = Head();
        h.active = true;
        h.map = d.map;
        h.O = O;
        h.S = d.src == 0 ? O : (d.src == 1 ? cycC - cycL : cycC);
        h.rate = d.rate;
        h.R = std::max<int64_t> (16, (int64_t) std::llround (std::clamp (p.ramp, 0.05f, 1.0f) * (double) cycL / d.nSub));
        h.q = std::pow (2.0, 2.0 * std::clamp (p.curve, -1.0f, 1.0f));
        h.preroll = d.map != Map::tapeStart;
        h.stretch = p.mode != modeTape && d.stretch && d.map == Map::linear;
        h.exact = d.map == Map::linear && std::abs (std::abs (d.rate) - 1.0) < 1e-12;
        if (O > now) { h.inStart = now; h.inLen = O - now; }
        else         { h.inStart = now; h.inLen = X; }
        if (! h.preroll) { h.inStart = std::max (now, O); h.inLen = 1; }

        if (h.stretch)
        {
            const Core core = p.mode == modeGranular ? Core::granular : (p.mode == modeSpectral ? Core::spectral : Core::wsola);
            voices[(size_t) slot].start (now, h.O, h.S, h.rate, core, p.grainMs, p.transient, p.texture, 0x1234567u + 2654435761u * (uint32_t) (seedCounter++));
        }
    }

    float tickHead (int hi, int64_t t, float& l, float& r)
    {
        auto& h = heads[(size_t) hi];
        float gin = 1.0f;
        if (t < h.inStart) gin = 0.0f;
        else if (t < h.inStart + h.inLen) gin = (float) std::sin (0.5 * kPi * (double) (t - h.inStart) / (double) h.inLen);
        const float gout = fadeOutGain (h, t);
        if (h.outStart != INT64_MAX && t >= h.outStart + h.outLen) { h.active = false; voices[(size_t) hi].active = false; l = r = 0.0f; return 0.0f; }

        if (h.stretch)
        {
            voices[(size_t) hi].tick (l, r);
            return gin * gout;
        }

        const int64_t tau = t - h.O;
        double pos = 0.0;
        float shape = 1.0f;
        if (h.map == Map::linear)
            pos = tau < 0 ? (double) (h.S + tau) : (double) h.S + h.rate * (double) tau;
        else if (h.map == Map::tapeStop)
        {
            if (tau < 0) pos = (double) (h.S + tau);
            else
            {
                const double x = std::min (1.0, (double) tau / (double) h.R);
                const double v = 1.0 - std::pow (x, h.q);
                pos = (double) h.S + (double) h.R * (x - std::pow (x, h.q + 1.0) / (h.q + 1.0));
                shape = brakeGain (v);
            }
        }
        else   // tape start
        {
            if (tau < 0) { l = r = 0.0f; return 0.0f; }
            const double x = std::min (1.0, (double) tau / (double) h.R);
            const double v = 1.0 - std::pow (1.0 - x, h.q);
            pos = (double) h.S + (double) tau - (double) h.R * std::pow (1.0 - x, h.q + 1.0) / (h.q + 1.0);
            shape = brakeGain (v);
        }
        if (shape <= 0.0f) { l = r = 0.0f; return 0.0f; }

        const double hiLim = (double) (writeIdx - SincTable::kHalf - 1), loLim = (double) (writeIdx - hist.capacity() + SincTable::kHalf + 64);
        pos = std::clamp (pos, loLim, hiLim);
        if (h.exact || tau < 0) { const int64_t ip = (int64_t) std::floor (pos); l = hist.l (ip); r = hist.r (ip); }
        else hist.readSinc (pos, std::abs (h.rate) > 1.05 ? tabHalf : tabNormal, l, r);
        return gin * gout * shape;
    }

    static float brakeGain (double v)
    {
        const double g = std::clamp (v / 0.2, 0.0, 1.0);
        return (float) (g * g * (3.0 - 2.0 * g));
    }

    void designFilters (bool force)
    {
        splitHzS += 16.0f * aSmooth * (p.splitHz - splitHzS);
        if (force) splitHzS = p.splitHz;
        if (force || std::abs (splitHzS - splitDesigned) > 0.001f * splitDesigned)
        {
            crossL.design (sr, splitHzS); crossR.design (sr, splitHzS);
            splitDesigned = splitHzS;
        }
        if (force) { lcS = p.lowCutHz; hcS = p.highCutHz; }
        if (force || std::abs (lcS - lcDesigned) > 0.001f * lcDesigned || std::abs (hcS - hcDesigned) > 0.001f * hcDesigned)
        {
            for (auto& f : wetLC) f.design (sr, lcS, false);
            for (auto& f : wetHC) f.design (sr, hcS, true);
            lcDesigned = lcS; hcDesigned = hcS;
        }
    }

    // Tape wow (slow) + flutter (fast, random) as a short modulated delay on the wet signal
    void applyWobble (float& l, float& r)
    {
        wobS += aSlow * (p.wobble - wobS);
        const size_t wi = (size_t) (wobIdx & wobMask);
        wobL[wi] = l; wobR[wi] = r;
        ++wobIdx;
        if (wobS < 1e-4f) return;

        wowPh += 2.0 * kPi * 0.55 / sr;
        if (wowPh > 2.0 * kPi) wowPh -= 2.0 * kPi;
        if (--flutCount <= 0) { flutTarget = rng.uni(); flutCount = (int) (sr / 14.0); }
        flut += (float) (2.0 * kPi * 7.0 / sr) * (flutTarget - flut);
        const double d = (double) wobS * ((0.5 + 0.5 * std::sin (wowPh)) * 0.0035 * sr + (double) flut * 0.0004 * sr) + 2.0;
        const double rp = (double) (wobIdx - 1) - d;
        const int64_t i0 = (int64_t) std::floor (rp);
        const float f = (float) (rp - (double) i0);
        auto at = [&] (const std::vector<float>& b, int64_t k) { return b[(size_t) (k & wobMask)]; };
        auto herm = [] (float y0, float y1, float y2, float y3, float x)
        {
            const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
            return ((c3 * x + c2) * x + c1) * x + y1;
        };
        const float ml = herm (at (wobL, i0 - 1), at (wobL, i0), at (wobL, i0 + 1), at (wobL, i0 + 2), f);
        const float mr = herm (at (wobR, i0 - 1), at (wobR, i0), at (wobR, i0 + 1), at (wobR, i0 + 2), f);
        const float a = std::min (1.0f, wobS * 20.0f);   // fade the modulated path in from zero
        l = l + a * (ml - l);
        r = r + a * (mr - r);
    }

    //==========================================================================
    double sr = 44100.0;
    Params p;
    bool firstParams = true, forceRestart = true;
    int latency = 4, fixedLat = 4000;
    int64_t maxCycle = 1 << 20;
    double cycleBeats = 4.0;

    History hist, other;
    OnsetList onsets;
    OnsetDetector detector;
    StretchCtx ctx;
    std::array<StretchVoice, kHeads> voices;
    std::array<Head, kHeads> heads;
    SincTable tabNormal, tabHalf;
    Rng rng;
    uint32_t seedCounter = 1;

    int64_t writeIdx = 0;
    int64_t C = 0, L = 44100, pendO = 0, pendL = 44100;
    int curItem = 0, pendItem = 0, nextSub = 1;
    bool pending = false;

    // input-side timeline: upcoming grid boundaries and the transport state of recent input samples
    static constexpr int64_t kNoKey = INT64_MIN;
    static constexpr int kBQ = 1024;
    std::array<int64_t, kBQ> bq {};
    int bqHead = 0, bqCount = 0;
    int64_t lastKey = kNoKey;
    double lastPpq = 0.0;
    bool lastPlaying = false;
    std::vector<uint8_t> playRing;
    int64_t playMask = 0;

    float powerAmt = 1.0f, mixS = 1.0f, outS = 1.0f, aSmooth = 0.001f, aSlow = 0.001f;
    float wF = 1.0f, wLo = 0.0f, wHi = 0.0f;
    float hcAmt = 0.0f;
    float splitHzS = 250.0f, splitDesigned = -1.0f, lcS = 20.0f, hcS = 20000.0f, lcDesigned = -1.0f, hcDesigned = -1.0f;
    LR4 crossL, crossR;
    std::array<Biquad, 2> wetLC, wetHC;
    DcBlock dcL, dcR;

    std::vector<float> wobL, wobR;
    int64_t wobIdx = 0, wobMask = 0;
    float wobS = 0.0f, flut = 0.0f, flutTarget = 0.0f;
    int flutCount = 0;
    double wowPh = 0.0;

    float peakAcc = 0.0f;
};

} // namespace syrup
