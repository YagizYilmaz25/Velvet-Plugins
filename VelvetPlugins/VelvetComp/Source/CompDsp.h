#pragma once

// Velvet Clasp (formerly Velvet Comp) – compressor engine (no JUCE dependency, header only).
//
// Feed-forward design; the static curve and the time constants run in the dB domain after the gain
// computer (Giannoulis, Massberg & Reiss, JAES 2012), with a smooth decoupled peak detector.
// Six characters (Bus, FET and Clean sound as in 1.x):
//   Bus    – VCA bus compressor: peak detector, subtle symmetric console colour.
//   FET    – fast FET limiter style: very short attacks possible, release slows with deeper gain
//            reduction, asymmetric (2nd harmonic) colour that grows with gain reduction. "ALL" gives the
//            all-buttons curve: hard ratio, over-compression above threshold, more grit.
//   Opto   – optical leveler: RMS detector, attack never faster than 10 ms, wide soft knee, gentle
//            even-harmonic colour. 2.0: two-stage release with memory, like the T4 light cell (about half
//            of the reduction recovers in ~60 ms, the rest slowly; long compression = slower tail).
//   Clean  – transparent RMS compressor, no colour.
//   VariMu – tube variable-mu: very soft knee, the ratio rises with the amount of reduction (gentle at
//            first, limiting when pushed), dual release (fast after short peaks, slow on sustained
//            level), warm tube colour.
//   Master – transparent mastering compressor: peak detector, release chosen from the crest factor
//            (peak / RMS): short peaks recover fast, dense passages slowly, so it glues without pumping.
// Extras: look-ahead (0..10 ms), hold, range (maximum reduction), side-chain high-pass, low-pass and bell,
// side-chain listen, external side-chain, stereo link, auto release.

#include <algorithm>
#include <array>
#include <cmath>

namespace vcomp
{

enum Mode { bus = 0, fet = 1, opto = 2, clean = 3, varimu = 4, master = 5, numModes };

constexpr int kMaxDelay = 8192;   // 10 ms look-ahead at 768 kHz (192 kHz x 4 oversampling)

struct Settings
{
    int   mode        = bus;
    float threshold   = -18.0f;  // dB
    float ratio       = 4.0f;
    float kneeDb      = 6.0f;
    float attackMs    = 10.0f;
    float releaseMs   = 200.0f;
    bool  autoRelease = false;
    bool  allButtons  = false;   // FET only
    float scHpfHz     = 20.0f;   // <= 21 Hz = off
    float link        = 1.0f;    // 0..1
    float color       = 0.3f;    // 0..1
    float makeupDb    = 0.0f;    // includes auto gain

    // 2.0
    float scLpfHz     = 20000.0f; // >= 19.9 kHz = off
    float lookaheadMs = 0.0f;
    float holdMs      = 0.0f;
    float rangeDb     = 60.0f;    // maximum gain reduction
    bool  scListen    = false;    // output = side-chain signal (after its filters)
    float scBellHz    = 3000.0f;  // side-chain EQ bell (de-essing, focusing on a region)
    float scBellDb    = 0.0f;
};

inline float dbToGain (float db) { return std::pow (10.0f, db * 0.05f); }

// Effective knee for a mode (the opto cell and the tube are always soft)
inline float effectiveKnee (const Settings& s)
{
    if (s.mode == opto)   return s.kneeDb + 6.0f;
    if (s.mode == varimu) return std::max (s.kneeDb, 10.0f);
    if (s.mode == fet && s.allButtons) return std::max (s.kneeDb, 4.0f);
    return s.kneeDb;
}

inline float effectiveRatio (const Settings& s)
{
    if (s.mode == fet && s.allButtons) return 20.0f;
    return std::max (1.0f, s.ratio);
}

// Static curve: output level (dB) minus input level (dB). Always <= 0.
inline float gainComputerDb (float x, const Settings& s)
{
    const float T = s.threshold, W = effectiveKnee (s);
    float R = effectiveRatio (s);
    const float over = x - T;

    // variable-mu: the ratio grows with level (about x2 at 12 dB over, up to 20:1)
    if (s.mode == varimu && over > 0.0f)
        R = std::min (20.0f, R * (1.0f + over / 12.0f));

    float y;
    if (W > 0.0f && 2.0f * std::abs (over) <= W)
        y = x + (1.0f / R - 1.0f) * (over + 0.5f * W) * (over + 0.5f * W) / (2.0f * W);
    else if (2.0f * over < -W)
        y = x;
    else
        y = T + over / R;

    // All buttons: past the knee the curve bends back down (over-compression, the "dip")
    if (s.mode == fet && s.allButtons && over > 6.0f)
        y -= std::min (0.15f * (over - 6.0f), 3.0f);

    return std::min (0.0f, y - x);
}

// Deterministic auto gain: makes up about half of the reduction the curve would apply at 0 dBFS
inline float autoMakeupDb (const Settings& s)
{
    return std::clamp (-0.5f * gainComputerDb (0.0f, s), 0.0f, 24.0f);
}

//==============================================================================
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void setHighpass (double fs, double f, double q = 0.7071)
    {
        const double w = 2.0 * 3.14159265358979 * f / fs;
        const double cw = std::cos (w), sw = std::sin (w), alpha = sw / (2.0 * q);
        const double a0 = 1.0 + alpha;
        b0 = (float) ((1.0 + cw) * 0.5 / a0);
        b1 = (float) (-(1.0 + cw) / a0);
        b2 = b0;
        a1 = (float) (-2.0 * cw / a0);
        a2 = (float) ((1.0 - alpha) / a0);
    }
    void setPeak (double fs, double f, double gainDb, double q = 1.0)
    {
        f = std::min (f, 0.45 * fs);
        const double A = std::pow (10.0, gainDb / 40.0);
        const double w = 2.0 * 3.14159265358979 * f / fs;
        const double cw = std::cos (w), alpha = std::sin (w) / (2.0 * q);
        const double a0 = 1.0 + alpha / A;
        b0 = (float) ((1.0 + alpha * A) / a0);
        b1 = (float) (-2.0 * cw / a0);
        b2 = (float) ((1.0 - alpha * A) / a0);
        a1 = b1;
        a2 = (float) ((1.0 - alpha / A) / a0);
    }
    void setLowpass (double fs, double f, double q = 0.7071)
    {
        f = std::min (f, 0.45 * fs);
        const double w = 2.0 * 3.14159265358979 * f / fs;
        const double cw = std::cos (w), sw = std::sin (w), alpha = sw / (2.0 * q);
        const double a0 = 1.0 + alpha;
        b0 = (float) ((1.0 - cw) * 0.5 / a0);
        b1 = (float) ((1.0 - cw) / a0);
        b2 = b0;
        a1 = (float) (-2.0 * cw / a0);
        a2 = (float) ((1.0 - alpha) / a0);
    }
    float process (float x)
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void reset() { z1 = z2 = 0.0f; }
};

// Colour stage: tanh shaper with an optional bias (even harmonics), unity small-signal gain,
// followed by a DC blocker. Works on a headroom-scaled signal so quiet material stays clean.
struct Shaper
{
    float x1 = 0.0f, y1 = 0.0f, dcR = 0.9995f;

    void prepare (double fs) { dcR = (float) std::exp (-2.0 * 3.14159265358979 * 8.0 / fs); x1 = y1 = 0.0f; }

    float process (float x, float k, float bias)
    {
        if (k < 1.0e-4f) return x;
        constexpr float hr = 0.5f;                 // +6 dB headroom before the curve bites
        const float tb = std::tanh (k * bias);
        const float norm = 1.0f / (k * (1.0f - tb * tb));
        const float v = (std::tanh (k * (x * hr + bias)) - tb) * norm / hr;
        const float y = v - x1 + dcR * y1;         // DC blocker (bias makes a small offset)
        x1 = v; y1 = y;
        return y;
    }
};

//==============================================================================
class Engine
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        for (auto& c : ch)
        {
            c = Channel();
            c.shaper.prepare (fs);
        }
        lastHpf = lastLpf = lastBellHz = -1.0f;
        rmsCoef   = coef (5.0f);
        optoRms   = coef (10.0f);
        memCoef   = coef (1500.0f);
        crestPkC  = coef (300.0f);
        crestRmsC = coef (300.0f);
        colorS = -1.0f;
        writePos = 0;
        delaySamples = 0;
    }

    void reset()
    {
        for (auto& c : ch)
        {
            c.hpf.reset(); c.lpf.reset(); c.bell.reset(); c.ms = 0; c.r = c.pk = c.rFast = c.rSlow = c.oFast = c.oSlow = 0; c.mem = 0;
            c.hold = 0; c.crestPk = c.crestMs = 0;
            c.shaper.x1 = c.shaper.y1 = 0;
            c.delay.fill (0.0f);
        }
        writePos = 0;
    }

    // look-ahead in samples at this engine's rate (the caller reports latency)
    static int lookaheadSamples (float ms, double rate) { return std::clamp ((int) std::lround (ms * 0.001 * rate), 0, kMaxDelay - 1); }

    void setSettings (const Settings& s)
    {
        set = s;
        if (std::abs (s.scHpfHz - lastHpf) > 0.01f)
        {
            lastHpf = s.scHpfHz;
            for (auto& c : ch) c.hpf.setHighpass (fs, std::max (20.0f, s.scHpfHz));
        }
        if (std::abs (s.scLpfHz - lastLpf) > 0.01f)
        {
            lastLpf = s.scLpfHz;
            for (auto& c : ch) c.lpf.setLowpass (fs, std::min (20000.0f, s.scLpfHz));
        }
        if (std::abs (s.scBellHz - lastBellHz) > 0.01f || std::abs (s.scBellDb - lastBellDb) > 0.001f)
        {
            lastBellHz = s.scBellHz; lastBellDb = s.scBellDb;
            for (auto& c : ch) c.bell.setPeak (fs, s.scBellHz, s.scBellDb, 1.0);
        }
        delaySamples = lookaheadSamples (s.lookaheadMs, fs);
        holdSamples = (int) std::lround (std::clamp (s.holdMs, 0.0f, 500.0f) * 0.001 * fs);
        if (colorS < 0.0f) colorS = s.color;
    }

    int latency() const { return delaySamples; }

    // In-place stereo (or mono if r == nullptr). scL/scR: detector input (null = own input).
    // dryL/dryR (may be null): receive the input delayed like the output (for parallel mixing).
    // grOut receives the largest gain reduction (dB, >= 0).
    // mask: which channels are compressed (bit 0 = first, bit 1 = second); the others only pass the delay
    // (used for mid-only / side-only compression on an M/S signal).
    void process (float* l, float* r, int n, float& grOut,
                  const float* scL = nullptr, const float* scR = nullptr,
                  float* dryL = nullptr, float* dryR = nullptr, int mask = 3)
    {
        const bool stereo = r != nullptr;
        const int  mode = set.mode;
        const bool hpfOn = set.scHpfHz > 21.0f;
        const bool lpfOn = set.scLpfHz < 19900.0f;
        const bool bellOn = std::abs (set.scBellDb) > 0.05f;
        const bool extSc = scL != nullptr;

        float atkMs = std::max (0.02f, set.attackMs);
        if (mode == opto) atkMs = std::max (10.0f, atkMs);
        if (mode == fet && set.allButtons) atkMs *= 1.6f;   // all buttons: attack is a little slower
        const float aCoef = coef (atkMs);
        const float relMs = std::max (5.0f, set.releaseMs);

        // auto release (and the tube's dual release): fast stage ~ 1/3 of the knob (40..150 ms),
        // slow stage 1.2 s (tube: 2.5 s), slow stage charges only on sustained compression
        const bool dual = set.autoRelease || mode == varimu;
        const float aSlow = coef (std::max (atkMs * 6.0f, 60.0f));
        const float rFastC = coef (std::clamp (relMs * 0.33f, 40.0f, 150.0f));
        const float rSlowC = coef (mode == varimu ? 2.5f * relMs + 800.0f : 1200.0f);

        // opto two-stage release: ~60 ms (scaled by the knob around its 300 ms centre) and a slow tail
        const float optoScale = relMs / 300.0f;
        const float oFastC = coef (60.0f * optoScale);

        const bool rmsDet = mode == clean || mode == opto;
        const float rmsC = mode == opto ? optoRms : rmsCoef;
        const float range = std::clamp (set.rangeDb, 0.0f, 60.0f);

        // colour amount per mode
        float bias = 0.0f, kBase = 0.0f, kPerGr = 0.0f;
        switch (mode)
        {
            case bus:    kBase = 2.2f; bias = 0.0f;  break;
            case fet:    kBase = 2.0f; bias = 0.22f; kPerGr = 0.06f; break;
            case opto:   kBase = 1.6f; bias = 0.12f; break;
            case varimu: kBase = 1.8f; bias = 0.16f; kPerGr = 0.05f; break;
            default:     kBase = 0.0f; break;   // clean, master
        }
        if (mode == fet && set.allButtons) { kBase *= 1.5f; kPerGr *= 1.6f; }

        const float colorStep = 1.0f / (float) (0.03 * fs);
        const float linkAmt = std::clamp (set.link, 0.0f, 1.0f);
        const int D = delaySamples;
        float grMax = 0.0f;

        for (int i = 0; i < n; ++i)
        {
            colorS += std::clamp (set.color - colorS, -colorStep, colorStep);

            const float in[2] = { l[i], stereo ? r[i] : l[i] };
            const float scIn[2] = { extSc ? scL[i] : in[0], extSc ? (scR != nullptr ? scR[i] : scL[i]) : in[1] };
            float lvl[2];
            float listen[2] = { 0.0f, 0.0f };
            for (int c = 0; c < (stereo ? 2 : 1); ++c)
            {
                float sc = scIn[c];
                if (hpfOn) sc = ch[c].hpf.process (sc);
                if (lpfOn) sc = ch[c].lpf.process (sc);
                if (bellOn) sc = ch[c].bell.process (sc);
                listen[c] = sc;
                float p = sc * sc;
                if (rmsDet) { ch[c].ms += (p - ch[c].ms) * (1.0f - rmsC); p = ch[c].ms; }
                lvl[c] = 10.0f * std::log10 (p + 1.0e-12f);
                if (mode == master)
                {
                    ch[c].crestPk = std::max (p, crestPkC * ch[c].crestPk);
                    ch[c].crestMs += (p - ch[c].crestMs) * (1.0f - crestRmsC);
                }
            }
            if (! stereo) lvl[1] = lvl[0];
            if (stereo && mask != 3) { if (! (mask & 1)) lvl[0] = lvl[1]; if (! (mask & 2)) lvl[1] = lvl[0]; }

            const float linked = std::max (lvl[0], lvl[1]);

            // look-ahead delay of the audio (detector above works on the undelayed signal)
            const int rd = (writePos - D + kMaxDelay) & (kMaxDelay - 1);
            float delayed[2];
            for (int c = 0; c < (stereo ? 2 : 1); ++c)
            {
                ch[c].delay[(size_t) writePos] = set.scListen ? listen[c] : in[c];
                delayed[c] = ch[c].delay[(size_t) rd];
            }
            writePos = (writePos + 1) & (kMaxDelay - 1);

            for (int c = 0; c < (stereo ? 2 : 1); ++c)
            {
                auto& st = ch[c];
                const float det = linkAmt * linked + (1.0f - linkAmt) * lvl[c];
                const float target = std::min (range, -gainComputerDb (det, set));   // reduction in dB (>= 0)

                // hold: keep the peak reduction for a while before any release
                bool holding = false;
                if (holdSamples > 0)
                {
                    if (target >= st.pk) st.hold = holdSamples;
                    else if (st.hold > 0) { --st.hold; holding = true; }
                }

                if (holding)
                {
                    // nothing releases while holding
                }
                else if (dual)
                {
                    // fast stage follows every hit; slow stage only charges on sustained compression
                    st.rFast = std::max (target, rFastC * st.rFast + (1.0f - rFastC) * target);
                    st.rSlow = target > st.rSlow ? aSlow * st.rSlow + (1.0f - aSlow) * target
                                                 : rSlowC * st.rSlow + (1.0f - rSlowC) * target;
                    st.pk = std::max (st.rFast, st.rSlow);
                }
                else if (mode == opto)
                {
                    // two-stage light-cell release: half recovers fast, half slowly (slower after long compression)
                    const float oSlowC = coef ((800.0f + 2500.0f * st.mem) * optoScale);
                    st.oFast = std::max (target, oFastC * st.oFast + (1.0f - oFastC) * target);
                    st.oSlow = std::max (target, oSlowC * st.oSlow + (1.0f - oSlowC) * target);
                    st.pk = 0.5f * (st.oFast + st.oSlow);
                    st.pk = std::max (st.pk, target);
                    st.rFast = st.rSlow = st.pk;
                }
                else
                {
                    float rc;
                    if (mode == fet)         rc = coef (relMs * (0.7f + 0.06f * std::min (st.r, 15.0f)));   // deeper GR, slower recovery
                    else if (mode == master)
                    {
                        // crest factor: transient material (high peak/RMS) releases up to 4x faster
                        const float crestDb = 10.0f * std::log10 ((st.crestPk + 1.0e-12f) / (st.crestMs + 1.0e-12f));
                        const float t = std::clamp ((crestDb - 6.0f) / 12.0f, 0.0f, 1.0f);   // 6 dB = dense, 18 dB = spiky
                        rc = coef (relMs * (1.0f - 0.75f * t));
                    }
                    else                     rc = relCoefCache (relMs);
                    st.pk = std::max (target, rc * st.pk + (1.0f - rc) * target);
                    st.rFast = st.rSlow = st.pk;
                }
                st.r = aCoef * st.r + (1.0f - aCoef) * st.pk;

                if (mode == opto)
                    st.mem += (std::min (1.0f, st.r / 10.0f) - st.mem) * (1.0f - memCoef);

                if ((mask & (1 << c)) != 0) grMax = std::max (grMax, st.r);

                float y = delayed[c];
                if (dryL != nullptr) (c == 0 ? dryL : dryR)[i] = delayed[c];

                if (! set.scListen && (mask & (1 << c)) != 0)
                {
                    y *= dbToGainFast (-st.r);
                    if (kBase > 0.0f && colorS > 0.001f)
                    {
                        const float k = colorS * (kBase + kPerGr * st.r);
                        y = st.shaper.process (y, k, bias);
                    }
                }

                if (c == 0) l[i] = y; else r[i] = y;
            }
        }
        grOut = grMax;
    }

    const Settings& settings() const { return set; }

private:
    struct Channel
    {
        Biquad hpf, lpf, bell;
        Shaper shaper;
        float ms = 0.0f, r = 0.0f, pk = 0.0f, rFast = 0.0f, rSlow = 0.0f, mem = 0.0f;
        float oFast = 0.0f, oSlow = 0.0f, crestPk = 0.0f, crestMs = 0.0f;
        int hold = 0;
        std::array<float, kMaxDelay> delay {};
    };

    float coef (float ms) const { return (float) std::exp (-1.0 / (std::max (0.001, (double) ms) * 0.001 * fs)); }
    float relCoefCache (float ms)
    {
        if (std::abs (ms - cachedRelMs) > 1.0e-6f) { cachedRelMs = ms; cachedRel = coef (ms); }
        return cachedRel;
    }
    static float dbToGainFast (float db) { return std::exp (db * 0.11512925f); }

    double fs = 44100.0;
    Settings set;
    Channel ch[2];
    float lastHpf = -1.0f, lastLpf = -1.0f, lastBellHz = -1.0f, lastBellDb = 0.0f, rmsCoef = 0, optoRms = 0, memCoef = 0, crestPkC = 0, crestRmsC = 0;
    float cachedRelMs = -1.0f, cachedRel = 0.0f;
    float colorS = -1.0f;
    int writePos = 0, delaySamples = 0, holdSamples = 0;
};

} // namespace vcomp
