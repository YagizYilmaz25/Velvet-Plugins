#pragma once

// Velvet HalfTime – tempo-synced half-speed engine (plain C++17, no JUCE).
//
// Every loop cycle (synced to the host grid) the engine plays the first part of
// that cycle's input back slower so that it fills the whole cycle:
//   2x  -> first 1/2 of the cycle at half speed
//   1.5x-> first 2/3 at 2/3 speed
//   4x  -> first 1/4 at quarter speed
// Tape mode reads the input slower (pitch drops, like a tape machine).
// Keep Pitch mode time-stretches with WSOLA (waveform-similarity overlap-add),
// so the pitch is preserved; it needs a fixed latency that the plugin reports.
// Cycle restarts are crossfaded (Smooth). A Linkwitz-Riley crossover can limit
// the effect to the low or high band. The Power switch fades the effect in/out.

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

namespace ht
{

constexpr double kPi = 3.14159265358979323846;

struct Transport
{
    bool   playing  = false;
    double ppq      = 0.0;   // quarter notes at the start of the block
    double bpm      = 120.0;
    double barBeats = 4.0;   // quarter notes per bar
};

struct Params
{
    bool  power      = true;
    float fadeBeats  = 0.0f;    // power fade time in quarter notes
    int   loop       = 5;       // index into loopBars()
    int   speed      = 0;       // 0: 2x, 1: 1.5x, 2: 4x
    bool  keepPitch  = false;
    float smoothMs   = 8.0f;
    float grainMs    = 50.0f;   // Keep Pitch grain size (20..80)
    int   split      = 0;       // 0 full band, 1 low band only, 2 high band only
    float splitHz    = 250.0f;
    float lowCutHz   = 20.0f;
    float highCutHz  = 20000.0f;
    float mix        = 1.0f;
    float outDb      = 0.0f;
};

inline const std::array<double, 9>& loopBars()
{
    static const std::array<double, 9> l { 1.0 / 16.0, 1.0 / 12.0, 1.0 / 8.0, 1.0 / 4.0, 1.0 / 2.0, 1.0, 2.0, 4.0, 8.0 };
    return l;
}

inline double speedFactor (int idx)
{
    static const double s[3] = { 0.5, 2.0 / 3.0, 0.25 };
    return s[std::clamp (idx, 0, 2)];
}

//==============================================================================
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

    void design (double sr, double f, bool lowPass, double q = 0.70710678)
    {
        f = std::clamp (f, 10.0, 0.45 * sr);
        const double w = 2.0 * kPi * f / sr, cs = std::cos (w), alpha = std::sin (w) / (2.0 * q), a0 = 1.0 + alpha;
        if (lowPass) { b0 = (1 - cs) * 0.5; b1 = 1 - cs;    b2 = b0; }
        else         { b0 = (1 + cs) * 0.5; b1 = -(1 + cs); b2 = b0; }
        a1 = -2 * cs; a2 = 1 - alpha;
        b0 /= a0; b1 /= a0; b2 /= a0; a1 /= a0; a2 /= a0;
    }
    float process (float x)
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return (float) y;
    }
    void clear() { z1 = z2 = 0; }
};

// 4th-order Linkwitz-Riley band split (two cascaded Butterworth sections)
struct LR4
{
    Biquad lp1, lp2, hp1, hp2;
    void design (double sr, double f) { lp1.design (sr, f, true); lp2.design (sr, f, true); hp1.design (sr, f, false); hp2.design (sr, f, false); }
    void process (float x, float& low, float& high) { low = lp2.process (lp1.process (x)); high = hp2.process (hp1.process (x)); }
    void clear() { lp1.clear(); lp2.clear(); hp1.clear(); hp2.clear(); }
};

//==============================================================================
// Stereo history indexed by an absolute sample counter
class History
{
public:
    void setSize (int64_t minSamples)
    {
        int64_t n = 1;
        while (n < minSamples) n <<= 1;
        L.assign ((size_t) n, 0.0f);
        R.assign ((size_t) n, 0.0f);
        mask = n - 1;
    }
    void clear() { std::fill (L.begin(), L.end(), 0.0f); std::fill (R.begin(), R.end(), 0.0f); }
    int64_t capacity() const { return mask + 1; }

    void write (int64_t idx, float l, float r) { L[(size_t) (idx & mask)] = l; R[(size_t) (idx & mask)] = r; }
    float l (int64_t idx) const { return L[(size_t) (idx & mask)]; }
    float r (int64_t idx) const { return R[(size_t) (idx & mask)]; }

    void readFrac (double pos, float& outL, float& outR) const
    {
        const int64_t i = (int64_t) std::floor (pos);
        const float f = (float) (pos - (double) i);
        outL = hermite (l (i - 1), l (i), l (i + 1), l (i + 2), f);
        outR = hermite (r (i - 1), r (i), r (i + 1), r (i + 2), f);
    }

private:
    static float hermite (float y0, float y1, float y2, float y3, float f)
    {
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }

    std::vector<float> L, R;
    int64_t mask = 0;
};

//==============================================================================
// WSOLA time-stretcher reading from the shared history at a reduced rate
class Stretcher
{
public:
    void prepare (double sampleRate, int maxGrain, int maxSearch)
    {
        sr = sampleRate;
        search = maxSearch;
        int n = 1;
        while (n < 2 * maxGrain + 8) n <<= 1;
        accL.assign ((size_t) n, 0.0f);
        accR.assign ((size_t) n, 0.0f);
        accMask = n - 1;
        window.assign ((size_t) maxGrain, 0.0f);
    }

    // Source position this stretcher is playing at output time 'now' (for phase-aligned restarts)
    int64_t currentSource (int64_t now) const
    {
        return prevSrc < 0 ? -1 : prevSrc + (now - (nextGrain - Ha));
    }

    void start (int64_t cycleStart_, int64_t now, double speed_, int grain, int64_t alignSource = -1)
    {
        cycleStart = cycleStart_;
        speed = speed_;
        if (grain != G)
        {
            G = std::max (64, grain & ~1);
            for (int i = 0; i < G; ++i)   // periodic Hann: overlaps to exactly 1 at hop G/2
                window[(size_t) i] = (float) (0.5 - 0.5 * std::cos (2.0 * kPi * i / G));
        }
        Ha = G / 2;
        outIdx = now;
        nextGrain = now - Ha;   // a virtual grain before 'now' so the overlap-add is complete from the first sample
        prevSrc = alignSource >= 0 ? alignSource - 2 * Ha : -1;   // first grain continues the old waveform
        std::fill (accL.begin(), accL.end(), 0.0f);
        std::fill (accR.begin(), accR.end(), 0.0f);
        active = true;
    }

    void tick (const History& h, int64_t writeIdx, float& l, float& r)
    {
        while (nextGrain <= outIdx)
            synthesiseGrain (h, writeIdx);
        const size_t k = (size_t) (outIdx & accMask);
        l = accL[k]; r = accR[k];
        accL[k] = 0.0f; accR[k] = 0.0f;
        ++outIdx;
    }

    bool active = false;

private:
    void synthesiseGrain (const History& h, int64_t writeIdx)
    {
        const int64_t target = cycleStart + (int64_t) std::llround ((double) (nextGrain - cycleStart) * speed);
        int64_t best = target;

        if (prevSrc >= 0)
        {
            // Pick the offset whose waveform best continues the previous grain
            const int64_t natural = prevSrc + Ha;
            const int len = Ha;
            auto score = [&] (int64_t cand, int step)
            {
                double xy = 0, yy = 1e-12;
                for (int i = 0; i < len; i += step)
                {
                    const float a = h.l (natural + i) + h.r (natural + i);
                    const float b = h.l (cand + i) + h.r (cand + i);
                    xy += (double) a * b; yy += (double) b * b;
                }
                return xy / std::sqrt (yy);
            };

            double bestScore = -1e30;
            for (int d = -search; d <= search; d += 4)
            {
                const double s = score (target + d, 2);
                if (s > bestScore) { bestScore = s; best = target + d; }
            }
            const int64_t coarse = best;
            for (int d = -3; d <= 3; ++d)
            {
                const double s = score (coarse + d, 1);
                if (s > bestScore) { bestScore = s; best = coarse + d; }
            }
        }

        // Stay inside the written history
        best = std::min (best, writeIdx - 1 - G);
        best = std::max (best, writeIdx - h.capacity() + 8);

        for (int i = 0; i < G; ++i)
        {
            if (nextGrain + i < outIdx) continue;   // already played (virtual first grain)
            const float w = window[(size_t) i];
            const size_t k = (size_t) ((nextGrain + i) & accMask);
            accL[k] += h.l (best + i) * w;
            accR[k] += h.r (best + i) * w;
        }

        prevSrc = best;
        nextGrain += Ha;
    }

    double sr = 44100.0, speed = 0.5;
    int G = 0, Ha = 1, search = 256;
    int64_t cycleStart = 0, outIdx = 0, nextGrain = 0, prevSrc = -1;
    std::vector<float> accL, accR, window;
    int64_t accMask = 0;
};

//==============================================================================
class Engine
{
public:
    static constexpr int kPeakDecim = 128;
    static constexpr int kPeakRing  = 1 << 14;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        maxGrain  = (int) std::ceil (0.080 * sr);
        maxSearch = (int) std::ceil (0.010 * sr);
        stretchLatency = maxGrain + maxSearch + 8;

        const int64_t maxCycle = (int64_t) (20.0 * sr);   // longest loop we keep (8 bars down to ~96 BPM)
        hist.setSize (maxCycle + stretchLatency + 64);
        other.setSize (stretchLatency + 64);
        for (auto& s : stretchers) s.prepare (sr, maxGrain, maxSearch);
        for (auto& c : crossL) c.clear();
        for (auto& c : crossR) c.clear();
        for (auto& f : wetLC) f.clear();
        for (auto& f : wetHC) f.clear();

        writeIdx = 0;
        cycleStart = 0;
        lastCycleIndex = INT64_MIN;
        freeCount = 0;
        forceRestart = true;   // start the first cycle immediately
        cur = 0;
        fadePos = 1.0f;
        powerAmt = p.power ? 1.0f : 0.0f;
        firstParams = true;
        for (auto& v : peakRing) v.store (0.0f);
        peakAcc = 0.0f;
    }

    void setParams (const Params& np)
    {
        const bool modeChanged = ! firstParams && np.keepPitch != p.keepPitch;
        p = np;

        if (firstParams || splitHzDesigned != p.splitHz)
        {
            crossL[0].design (sr, p.splitHz); crossR[0].design (sr, p.splitHz);
            splitHzDesigned = p.splitHz;
        }
        if (firstParams || lcDesigned != p.lowCutHz || hcDesigned != p.highCutHz)
        {
            for (auto& f : wetLC) f.design (sr, p.lowCutHz, false);
            for (auto& f : wetHC) f.design (sr, p.highCutHz, true);
            lcDesigned = p.lowCutHz; hcDesigned = p.highCutHz;
        }

        latency = p.keepPitch ? stretchLatency : 4;
        if (modeChanged) forceRestart = true;
        if (firstParams) powerAmt = p.power ? 1.0f : 0.0f;
        firstParams = false;
    }

    int getLatency() const { return latency; }
    static int latencyFor (bool keepPitch, double sampleRate)
    {
        return keepPitch ? (int) std::ceil (0.080 * sampleRate) + (int) std::ceil (0.010 * sampleRate) + 8 : 4;
    }

    // In place. R may be null (mono).
    void process (float* L, float* R, int n, const Transport& t)
    {
        const double bps = std::max (1.0, t.bpm) / 60.0 / sr;                 // quarter notes per sample
        const double cycleBeats = loopBars()[(size_t) std::clamp (p.loop, 0, 8)] * std::max (0.25, t.barBeats);
        int64_t cycleLen = std::max<int64_t> (64, (int64_t) std::llround (cycleBeats / bps));
        cycleLen = std::min (cycleLen, hist.capacity() - latency - 64);
        const double speed = speedFactor (p.speed);
        const int smoothN = std::max (1, (int) (p.smoothMs * 0.001 * sr));
        const float fadeStep = 1.0f / (float) std::max (1.0, std::max ((double) p.fadeBeats / bps, 0.005 * sr));
        const float outGain = std::pow (10.0f, p.outDb / 20.0f);
        const float mix = std::clamp (p.mix, 0.0f, 1.0f);
        const int grain = std::clamp ((int) (p.grainMs * 0.001 * sr), 64, maxGrain);
        const double vppq0 = t.ppq - (double) latency * bps;

        for (int i = 0; i < n; ++i)
        {
            float inL = L[i], inR = R != nullptr ? R[i] : inL;

            // Band split
            float tl = inL, tr = inR, ol = 0.0f, orr = 0.0f;
            if (p.split != 0)
            {
                float lowL, highL, lowR, highR;
                crossL[0].process (inL, lowL, highL);
                crossR[0].process (inR, lowR, highR);
                if (p.split == 1) { tl = lowL;  tr = lowR;  ol = highL; orr = highR; }
                else              { tl = highL; tr = highR; ol = lowL;  orr = lowR; }
            }
            hist.write (writeIdx, tl, tr);
            other.write (writeIdx, ol, orr);

            const int64_t vnow = writeIdx - latency;

            // Cycle boundaries: host grid while playing, free-running otherwise
            bool boundary = forceRestart;
            if (t.playing)
            {
                const double vppq = vppq0 + (double) i * bps;
                const int64_t idx = (int64_t) std::floor (vppq / cycleBeats);
                if (idx != lastCycleIndex) { boundary = true; lastCycleIndex = idx; }
                freeCount = 0;
            }
            else
            {
                lastCycleIndex = INT64_MIN;
                if (vnow - cycleStart >= cycleLen) boundary = true;
            }
            if (boundary)
            {
                startCycle (vnow, speed, grain);
                forceRestart = false;
            }

            // Read heads (current + the one fading out)
            float wl = 0.0f, wr = 0.0f;
            {
                float a, b;
                readHead (cur, vnow, a, b);
                const float gIn = fadePos >= 1.0f ? 1.0f : (p.keepPitch ? fadePos : (float) std::sin (0.5 * kPi * fadePos));
                wl += a * gIn; wr += b * gIn;
                if (fadePos < 1.0f)
                {
                    readHead (1 - cur, vnow, a, b);
                    const float gOut = p.keepPitch ? 1.0f - fadePos : (float) std::cos (0.5 * kPi * fadePos);
                    wl += a * gOut; wr += b * gOut;
                    fadePos = std::min (1.0f, fadePos + 1.0f / (float) smoothN);
                    if (fadePos >= 1.0f) stretchers[(size_t) (1 - cur)].active = false;
                }
            }

            wl = wetHC[0].process (wetLC[0].process (wl));
            wr = wetHC[1].process (wetLC[1].process (wr));

            // Power fade
            powerAmt += std::clamp ((p.power ? 1.0f : 0.0f) - powerAmt, -fadeStep, fadeStep);
            const float w = mix * powerAmt;

            const float dl = hist.l (vnow), dr = hist.r (vnow);
            float outL = other.l (vnow) + dl * (1.0f - w) + wl * w;
            float outR = other.r (vnow) + dr * (1.0f - w) + wr * w;

            L[i] = outL * outGain;
            if (R != nullptr) R[i] = outR * outGain;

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
        uiPhase.store ((float) std::clamp ((double) (vnow - cycleStart) / (double) cycleLen, 0.0, 1.0), std::memory_order_relaxed);
        uiCycleStartPeak.store (cycleStart / kPeakDecim, std::memory_order_relaxed);
        uiCycleLenPeaks.store ((int) (cycleLen / kPeakDecim), std::memory_order_relaxed);
        uiNowPeak.store (vnow / kPeakDecim, std::memory_order_relaxed);
        uiPower.store (powerAmt, std::memory_order_relaxed);
        uiSpeed.store ((float) speed, std::memory_order_relaxed);
    }

    // UI readout (written by the audio thread)
    std::array<std::atomic<float>, kPeakRing> peakRing {};
    std::atomic<float>   uiPhase { 0.0f }, uiPower { 0.0f }, uiSpeed { 0.5f };
    std::atomic<int64_t> uiCycleStartPeak { 0 }, uiNowPeak { 0 };
    std::atomic<int>     uiCycleLenPeaks { 1 };

private:
    void startCycle (int64_t vnow, double speed, int grain)
    {
        cycleStart = vnow;
        cur = 1 - cur;
        fadePos = 0.0f;
        heads[(size_t) cur] = { vnow, speed };
        if (p.keepPitch)
        {
            const auto& old = stretchers[(size_t) (1 - cur)];
            const int64_t align = old.active ? old.currentSource (vnow) : -1;
            stretchers[(size_t) cur].start (vnow, vnow, speed, grain, align);
        }
    }

    void readHead (int h, int64_t vnow, float& l, float& r)
    {
        const auto& hd = heads[(size_t) h];
        if (p.keepPitch)
        {
            auto& s = stretchers[(size_t) h];
            if (! s.active) { l = r = 0.0f; return; }
            s.tick (hist, writeIdx, l, r);
        }
        else
        {
            const double pos = (double) hd.start + (double) (vnow - hd.start) * hd.speed;
            hist.readFrac (pos, l, r);
        }
    }

    struct Head { int64_t start = 0; double speed = 0.5; };

    double sr = 44100.0;
    Params p;
    bool firstParams = true, forceRestart = false;
    int latency = 4, stretchLatency = 0, maxGrain = 0, maxSearch = 0;

    History hist, other;
    std::array<Stretcher, 2> stretchers;
    std::array<Head, 2> heads;
    int cur = 0;
    float fadePos = 1.0f;

    int64_t writeIdx = 0, cycleStart = 0, lastCycleIndex = 0, freeCount = 0;
    float powerAmt = 1.0f;

    std::array<LR4, 1> crossL, crossR;
    std::array<Biquad, 2> wetLC, wetHC;
    float splitHzDesigned = -1, lcDesigned = -1, hcDesigned = -1;
    float peakAcc = 0.0f;
};

} // namespace ht
