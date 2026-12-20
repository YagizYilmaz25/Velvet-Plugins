#pragma once

// Velvet Comp – compressor engine (no JUCE dependency, header only).
//
// Feed-forward design with four characters:
//   Bus   – VCA bus compressor: peak detector, gain smoothed in dB, subtle symmetric console colour.
//   FET   – fast FET limiter style: very short attacks possible, release slows with deeper gain
//           reduction, asymmetric (2nd harmonic) colour that grows with gain reduction. "ALL" gives the
//           famous all-buttons-in curve: hard ratio, over-compression above threshold, more grit.
//   Opto  – optical leveler: RMS detector, attack never faster than 10 ms, release with memory
//           (long compression = slow recovery), wide soft knee, gentle even-harmonic colour.
//   Clean – transparent RMS compressor, no colour.
// Optional auto release (dual time constant), sidechain high-pass, stereo link, parallel mix.

#include <cmath>
#include <algorithm>

namespace vcomp
{

enum Mode { bus = 0, fet = 1, opto = 2, clean = 3 };

struct Settings
{
    int   mode       = bus;
    float threshold  = -18.0f;  // dB
    float ratio      = 4.0f;
    float kneeDb     = 6.0f;
    float attackMs   = 10.0f;
    float releaseMs  = 200.0f;
    bool  autoRelease = false;
    bool  allButtons = false;   // FET only
    float scHpfHz    = 20.0f;   // <= 21 Hz = off
    float link       = 1.0f;    // 0..1
    float color      = 0.3f;    // 0..1
    float makeupDb   = 0.0f;    // includes auto gain
};

inline float dbToGain (float db) { return std::pow (10.0f, db * 0.05f); }

// Effective knee for a mode (the opto cell is always soft)
inline float effectiveKnee (const Settings& s)
{
    if (s.mode == opto) return s.kneeDb + 6.0f;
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
    const float T = s.threshold, R = effectiveRatio (s), W = effectiveKnee (s);
    const float over = x - T;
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
        // DC blocker (bias makes a small offset)
        const float y = v - x1 + dcR * y1;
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
        lastHpf = -1.0f;
        rmsCoef  = coef (5.0f);
        optoRms  = coef (10.0f);
        memCoef  = coef (1500.0f);
        colorS = -1.0f;
    }

    void reset()
    {
        for (auto& c : ch)
        {
            c.hpf.reset(); c.ms = 0; c.r = c.pk = c.rFast = c.rSlow = 0; c.mem = 0;
            c.shaper.x1 = c.shaper.y1 = 0;
        }
    }

    void setSettings (const Settings& s)
    {
        set = s;
        if (std::abs (s.scHpfHz - lastHpf) > 0.01f)
        {
            lastHpf = s.scHpfHz;
            for (auto& c : ch) c.hpf.setHighpass (fs, std::max (20.0f, s.scHpfHz));
        }
        if (colorS < 0.0f) colorS = s.color;
    }

    // In-place stereo (or mono if r == nullptr). grOut receives the largest gain reduction (dB, >= 0).
    void process (float* l, float* r, int n, float& grOut)
    {
        const bool stereo = r != nullptr;
        const int  mode = set.mode;
        const bool hpfOn = set.scHpfHz > 21.0f;

        float atkMs = std::max (0.02f, set.attackMs);
        if (mode == opto) atkMs = std::max (10.0f, atkMs);
        if (mode == fet && set.allButtons) atkMs *= 1.6f;   // all buttons: attack is a little slower
        const float aCoef = coef (atkMs);
        const float relMs = std::max (5.0f, set.releaseMs);

        // auto release: fast stage ~ 1/3 of the knob (40..150 ms), slow stage 1.2 s
        const float aSlow = coef (std::max (atkMs * 6.0f, 60.0f));
        const float rFastC = coef (std::clamp (relMs * 0.33f, 40.0f, 150.0f));
        const float rSlowC = coef (1200.0f);

        const bool rmsDet = mode == clean || mode == opto;
        const float rmsC = mode == opto ? optoRms : rmsCoef;

        // colour amount per mode
        float bias = 0.0f, kBase = 0.0f, kPerGr = 0.0f;
        switch (mode)
        {
            case bus:  kBase = 2.2f; bias = 0.0f;  break;
            case fet:  kBase = 2.0f; bias = 0.22f; kPerGr = 0.06f; break;
            case opto: kBase = 1.6f; bias = 0.12f; break;
            default:   kBase = 0.0f; break;
        }
        if (mode == fet && set.allButtons) { kBase *= 1.5f; kPerGr *= 1.6f; }

        const float colorStep = 1.0f / (float) (0.03 * fs);
        const float linkAmt = std::clamp (set.link, 0.0f, 1.0f);
        float grMax = 0.0f;

        for (int i = 0; i < n; ++i)
        {
            // smoothed colour knob
            colorS += std::clamp (set.color - colorS, -colorStep, colorStep);

            const float in[2] = { l[i], stereo ? r[i] : l[i] };
            float lvl[2];
            for (int c = 0; c < (stereo ? 2 : 1); ++c)
            {
                float sc = in[c];
                if (hpfOn) sc = ch[c].hpf.process (sc);
                float p = sc * sc;
                if (rmsDet) { ch[c].ms += (p - ch[c].ms) * (1.0f - rmsC); p = ch[c].ms; }
                lvl[c] = 10.0f * std::log10 (p + 1.0e-12f);
            }
            if (! stereo) lvl[1] = lvl[0];

            const float linked = std::max (lvl[0], lvl[1]);

            for (int c = 0; c < (stereo ? 2 : 1); ++c)
            {
                auto& st = ch[c];
                const float det = linkAmt * linked + (1.0f - linkAmt) * lvl[c];
                const float target = -gainComputerDb (det, set);      // reduction in dB (>= 0)

                // Decoupled smooth detector: an instant-attack peak follower sets the release,
                // then the attack smooths it. Ripple on low notes stays small at any attack time.
                if (set.autoRelease)
                {
                    // fast stage follows every hit; slow stage only charges on sustained compression
                    st.rFast = std::max (target, rFastC * st.rFast + (1.0f - rFastC) * target);
                    st.rSlow = target > st.rSlow ? aSlow * st.rSlow + (1.0f - aSlow) * target
                                                 : rSlowC * st.rSlow + (1.0f - rSlowC) * target;
                    st.pk = std::max (st.rFast, st.rSlow);
                }
                else
                {
                    float rc;
                    if (mode == fet)       rc = coef (relMs * (0.7f + 0.06f * std::min (st.r, 15.0f)));  // deeper GR, slower recovery
                    else if (mode == opto) rc = coef (relMs * (1.0f + 3.0f * st.mem));                   // memory of the light cell
                    else                   rc = relCoefCache (relMs);
                    st.pk = std::max (target, rc * st.pk + (1.0f - rc) * target);
                    st.rFast = st.rSlow = st.pk;
                }
                st.r = aCoef * st.r + (1.0f - aCoef) * st.pk;

                if (mode == opto)
                    st.mem += (std::min (1.0f, st.r / 10.0f) - st.mem) * (1.0f - memCoef);

                grMax = std::max (grMax, st.r);

                float y = in[c] * dbToGainFast (-st.r);

                if (kBase > 0.0f && colorS > 0.001f)
                {
                    const float k = colorS * (kBase + kPerGr * st.r);
                    y = st.shaper.process (y, k, bias);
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
        Biquad hpf;
        Shaper shaper;
        float ms = 0.0f, r = 0.0f, pk = 0.0f, rFast = 0.0f, rSlow = 0.0f, mem = 0.0f;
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
    float lastHpf = -1.0f, rmsCoef = 0, optoRms = 0, memCoef = 0;
    float cachedRelMs = -1.0f, cachedRel = 0.0f;
    float colorS = -1.0f;
};

} // namespace vcomp
