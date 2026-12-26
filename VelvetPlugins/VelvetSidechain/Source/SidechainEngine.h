#pragma once

// Velvet Tide (formerly Velvet Sidechain) – DSP engine
//
// Two processing modes:
//   SHAPE    : a drawable gain curve (volume shaper) restarted by the host tempo,
//              MIDI notes or audio transients (own input or external sidechain).
//              A fixed 5 ms lookahead lets the dip begin *before* the trigger
//              ("pre-smoothing"), so kick transients punch through click-free.
//              Optional 3-band split (Linkwitz-Riley 24 dB/oct) with a depth per band.
//   SPECTRAL : Trackspacer-style frequency-dependent ducking. The sidechain spectrum
//              is measured in 32 log-spaced bands and the opposite curve is applied
//              to the main signal via a 75%-overlap STFT.

#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>

namespace sc
{

constexpr int kTableSize = 1024;
constexpr int kMaxPoints = 48;
constexpr int kNumBands  = 32;
constexpr int kWaveBins  = 220;
constexpr int kMaxCh     = 2;

//==============================================================================
// Curve
struct CurvePoint { float x = 0.0f, y = 1.0f, tension = 0.0f; };

// Segment shape: tension -1..1. Negative = fast start (classic sidechain release),
// positive = slow start (swell). 0 = linear.
inline float segmentShape (float u, float tension)
{
    const float k = tension * 9.0f;
    if (std::abs (k) < 1.0e-3f) return u;
    return (std::exp (k * u) - 1.0f) / (std::exp (k) - 1.0f);
}

inline float evalCurve (const std::vector<CurvePoint>& pts, float x)
{
    if (pts.empty()) return 1.0f;
    if (x <= pts.front().x) return pts.front().y;
    for (size_t i = 0; i + 1 < pts.size(); ++i)
    {
        const auto& a = pts[i];
        const auto& b = pts[i + 1];
        if (x <= b.x)
        {
            const float w = b.x - a.x;
            const float u = w > 1.0e-6f ? (x - a.x) / w : 1.0f;
            return a.y + (b.y - a.y) * segmentShape (u, a.tension);
        }
    }
    return pts.back().y;
}

inline void renderCurve (const std::vector<CurvePoint>& pts, float* table)
{
    for (int i = 0; i < kTableSize; ++i)
        table[i] = juce::jlimit (0.0f, 1.0f, evalCurve (pts, (float) i / (float) (kTableSize - 1)));
}

struct CurvePreset { const char* name; std::vector<CurvePoint> points; };

inline const std::vector<CurvePreset>& curvePresets()
{
    static const std::vector<CurvePreset> presets {
        { "Classic", { { 0.0f, 0.0f, -0.45f }, { 0.55f, 1.0f, 0.0f }, { 1.0f, 1.0f, 0.0f } } },
        { "Hard",    { { 0.0f, 0.0f, 0.0f }, { 0.14f, 0.0f, -0.35f }, { 0.42f, 1.0f, 0.0f }, { 1.0f, 1.0f, 0.0f } } },
        { "Soft",    { { 0.0f, 0.25f, -0.3f }, { 0.75f, 1.0f, 0.0f }, { 1.0f, 1.0f, 0.0f } } },
        { "Snap",    { { 0.0f, 0.0f, -0.7f }, { 0.28f, 1.0f, 0.0f }, { 1.0f, 1.0f, 0.0f } } },
        { "Long",    { { 0.0f, 0.0f, -0.3f }, { 0.92f, 1.0f, 0.0f }, { 1.0f, 1.0f, 0.0f } } },
        { "Pump",    { { 0.0f, 0.0f, 0.35f }, { 0.97f, 1.0f, 0.0f }, { 1.0f, 1.0f, 0.0f } } },
        { "Half",    { { 0.0f, 0.5f, -0.4f }, { 0.5f, 1.0f, 0.0f }, { 1.0f, 1.0f, 0.0f } } },
        { "Gate",    { { 0.0f, 0.0f, 0.0f }, { 0.3f, 0.0f, 0.0f }, { 0.33f, 1.0f, 0.0f }, { 1.0f, 1.0f, 0.0f } } },
        { "Bounce",  { { 0.0f, 0.0f, -0.5f }, { 0.3f, 1.0f, 0.0f }, { 0.5f, 0.45f, -0.5f }, { 0.8f, 1.0f, 0.0f }, { 1.0f, 1.0f, 0.0f } } },
        { "Trance",  { { 0.0f, 1.0f, 0.0f }, { 0.17f, 1.0f, 0.0f }, { 0.2f, 0.0f, 0.0f }, { 0.25f, 0.0f, 0.0f }, { 0.28f, 1.0f, 0.0f },
                       { 0.42f, 1.0f, 0.0f }, { 0.45f, 0.0f, 0.0f }, { 0.5f, 0.0f, 0.0f }, { 0.53f, 1.0f, 0.0f },
                       { 0.67f, 1.0f, 0.0f }, { 0.7f, 0.0f, 0.0f }, { 0.75f, 0.0f, 0.0f }, { 0.78f, 1.0f, 0.0f },
                       { 0.92f, 1.0f, 0.0f }, { 0.95f, 0.0f, 0.0f }, { 1.0f, 0.0f, 0.0f } } },
        { "Swing",   { { 0.0f, 0.0f, -0.5f }, { 0.4f, 1.0f, 0.0f }, { 0.62f, 1.0f, 0.0f }, { 0.66f, 0.35f, -0.5f }, { 0.9f, 1.0f, 0.0f }, { 1.0f, 1.0f, 0.0f } } },
        { "Wave",    { { 0.0f, 0.0f, 0.5f }, { 0.25f, 0.5f, -0.5f }, { 0.5f, 1.0f, 0.5f }, { 0.75f, 0.5f, -0.5f }, { 1.0f, 0.0f, 0.0f } } },
        // 1.1.0 (appended so saved curve indices stay valid)
        // 808: fully out for the kick's first hit, then a fast return so the 808 tail comes back quickly.
        { "808",     { { 0.0f, 0.0f, 0.0f }, { 0.06f, 0.0f, -0.55f }, { 0.5f, 1.0f, 0.0f }, { 1.0f, 1.0f, 0.0f } } },
        // House: classic four-on-the-floor dip, back by the middle of the beat.
        { "House",   { { 0.0f, 0.05f, -0.25f }, { 0.6f, 1.0f, 0.0f }, { 1.0f, 1.0f, 0.0f } } },
        // Offbeat: slow swell that peaks exactly on the off-beat (house bass / organ stabs).
        { "Offbeat", { { 0.0f, 0.0f, 0.25f }, { 0.5f, 1.0f, 0.0f }, { 1.0f, 1.0f, 0.0f } } },
    };
    return presets;
}

//==============================================================================
// Rates (in quarter-note beats)
// 2.0 appends 2 Bars, 4 Bars, 1/32, 1/16T and 1/16. (saved indices stay valid)
constexpr int kNumRates = 14;
inline const std::array<double, kNumRates>& rateBeats()
{
    static const std::array<double, kNumRates> r { 4.0, 2.0, 1.0, 0.5, 0.25, 2.0 / 3.0, 1.0 / 3.0, 1.5, 0.75,
                                                   8.0, 16.0, 0.125, 1.0 / 6.0, 0.375 };
    return r;
}

//==============================================================================
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    float z1[kMaxCh] {}, z2[kMaxCh] {};

    void reset() { for (int c = 0; c < kMaxCh; ++c) z1[c] = z2[c] = 0.0f; }

    void set (bool highpass, double f, double q, double sr)
    {
        f = juce::jlimit (5.0, sr * 0.49, f);
        const double w = juce::MathConstants<double>::twoPi * f / sr;
        const double cw = std::cos (w), alpha = std::sin (w) / (2.0 * q);
        const double a0 = 1.0 + alpha;
        double nb0, nb1, nb2;
        if (highpass) { nb0 = (1.0 + cw) * 0.5; nb1 = -(1.0 + cw); nb2 = nb0; }
        else          { nb0 = (1.0 - cw) * 0.5; nb1 = 1.0 - cw;    nb2 = nb0; }
        b0 = (float) (nb0 / a0); b1 = (float) (nb1 / a0); b2 = (float) (nb2 / a0);
        a1 = (float) (-2.0 * cw / a0); a2 = (float) ((1.0 - alpha) / a0);
    }

    inline float process (float x, int c)
    {
        const float y = b0 * x + z1[c];
        z1[c] = b1 * x - a1 * y + z2[c];
        z2[c] = b2 * x - a2 * y;
        return y;
    }
};

// Linkwitz-Riley 4th order = two Butterworth biquads.
struct LR4
{
    Biquad s1, s2;
    void set (bool hp, double f, double sr) { s1.set (hp, f, juce::MathConstants<double>::sqrt2 * 0.5, sr); s2 = s1; s2.reset(); }
    void reset() { s1.reset(); s2.reset(); }
    inline float process (float x, int c) { return s2.process (s1.process (x, c), c); }
};

//==============================================================================
struct Params
{
    int   mode = 0;          // 0 Shape, 1 Spectral
    int   trigger = 0;       // 0 Sync, 1 MIDI, 2 Audio
    int   rate = 2;          // index into rateBeats()
    float depth = 1.0f;      // 0..1
    float offset = 0.0f;     // phase shift, fraction of a cycle (-0.5..0.5)
    float attackMs = 1.5f;   // pre-smoothing before each trigger (<= lookahead)
    float smoothMs = 0.5f;   // one-pole smoothing of the gain
    int   source = 0;        // audio trigger source: 0 sidechain, 1 own input
    float threshDb = -24.0f;
    float holdMs = 60.0f;    // minimum time between audio triggers
    float scLowHz = 20.0f;   // detector / spectral sidechain filters
    float scHighHz = 20000.0f;
    bool  multiband = false;
    float lowXHz = 150.0f, highXHz = 2500.0f;
    float bandDepth[3] { 1.0f, 1.0f, 1.0f };
    float specAmount = 0.6f;     // 0..1
    float specRangeDb = 15.0f;   // maximum cut
    float specAttackMs = 8.0f, specReleaseMs = 140.0f;
    float mix = 1.0f, outDb = 0.0f;

    // 2.0
    float swing = 0.0f;          // 0..0.5: every second cycle starts later (0.333 = triplet feel)
    float nudgeMs = 0.0f;        // MIDI / audio: move the curve start (-5..+20 ms)
    float velSens = 0.0f;        // MIDI: 0 = every note ducks fully, 1 = depth follows velocity
    float specSensDb = 0.0f;     // spectral: shifts how loud the sidechain must be to duck
    bool  scListen = false;      // hear the (filtered) trigger signal
};

struct BlockInfo
{
    bool   playing = false;
    double bpm = 120.0;
    double ppq = 0.0;        // ppq at the first sample of the block (host timeline)
};

//==============================================================================
class Engine
{
public:
    static int lookaheadFor (double sr)    { return juce::roundToInt (0.005 * sr); }
    static int fftOrderFor (double sr)     { return sr <= 50000.0 ? 10 : (sr <= 100000.0 ? 11 : 12); }
    // Sync needs no look-ahead (the curve is known in advance): zero latency. MIDI / Audio: 5 ms. Spectral: one FFT frame.
    static int latencyFor (int mode, int trigger, double sr) { return mode == 1 ? (1 << fftOrderFor (sr)) : (trigger == 0 ? 0 : lookaheadFor (sr)); }
    static int latencyFor (int mode, double sr) { return latencyFor (mode, 1, sr); }

    // ---- shared with the UI (lock-free) ----
    std::atomic<float> meterGain { 1.0f };      // current full-band gain (shape)
    std::atomic<float> meterPhase { 0.0f };     // 0..1 position in the curve, <0 = idle
    std::atomic<float> meterDetDb { -100.0f };  // detector level
    std::atomic<int>   triggerCount { 0 };
    std::atomic<float> scActivity { 0.0f };     // sidechain peak, slow decay
    std::array<std::atomic<float>, kWaveBins> waveIn {}, waveOut {};
    std::array<std::atomic<float>, kNumBands> bandLevelDb {}, bandGrDb {};

    Engine()
    {
        for (auto& a : waveIn) a.store (0.0f);
        for (auto& a : waveOut) a.store (0.0f);
        for (auto& a : bandLevelDb) a.store (-100.0f);
        for (auto& a : bandGrDb) a.store (0.0f);
        std::vector<CurvePoint> def = curvePresets()[0].points;
        renderCurve (def, table.data());
    }

    void setCurveTable (const float* t) { std::copy (t, t + kTableSize, table.begin()); }
    const float* getCurveTable() const { return table.data(); }

    void prepare (double sampleRate, int mode, int trigger = 1)
    {
        sr = sampleRate;
        currentMode = mode;
        currentZeroLat = mode == 0 && trigger == 0;
        filtersReady = false;
        look = lookaheadFor (sr);

        fftOrder = fftOrderFor (sr);
        N = 1 << fftOrder;
        hop = N / 4;
        fft = std::make_unique<juce::dsp::FFT> (fftOrder);
        window.assign ((size_t) N, 0.0f);
        for (int i = 0; i < N; ++i)
            window[(size_t) i] = std::sqrt (0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) N));
        for (int c = 0; c < 3; ++c) inRing[c].assign ((size_t) N, 0.0f);
        for (int c = 0; c < 2; ++c) ola[c].assign ((size_t) N, 0.0f);
        fftBuf.assign ((size_t) (2 * N), 0.0f);
        scBuf.assign ((size_t) (2 * N), 0.0f);
        binGain.assign ((size_t) (N / 2 + 1), 1.0f);
        buildBandMap();

        const int maxDelay = juce::jmax (look, N) + 8;
        for (int c = 0; c < 2; ++c) delay[c].assign ((size_t) maxDelay, 0.0f);

        reset();
    }

    // Switch Shape / Spectral or the latency path without allocating (audio thread safe); the output fades back in.
    void setMode (int mode, int trigger)
    {
        currentMode = mode;
        currentZeroLat = mode == 0 && trigger == 0;
        reset();
        outGainSmooth = 0.0f;
    }
    int getTrigger() const { return currentZeroLat ? 0 : 1; }

    void reset()
    {
        for (auto& d : delay) std::fill (d.begin(), d.end(), 0.0f);
        delayPos = 0;
        for (auto& r : inRing) std::fill (r.begin(), r.end(), 0.0f);
        for (auto& o : ola) std::fill (o.begin(), o.end(), 0.0f);
        ringPos = 0; hopCount = 0; olaPos = 0;
        for (auto& b : bandSmooth) b = -100.0f;
        std::fill (binGain.begin(), binGain.end(), 1.0f);
        for (auto& f : xLow) f.reset();
        for (auto& f : xHigh) f.reset();
        apLow[0].reset(); apLow[1].reset();
        detHp.reset(); detLp.reset();
        detEnv = 0.0f; armed = true; sinceTrig = 1 << 30;
        curvePos = 0.0; curveActive = false; nextStartIn = -1;
        ySmooth = table[kTableSize - 1];
        freePpq = 0.0;
        outGainSmooth = juce::Decibels::decibelsToGain (params.outDb);
        lastBin = -1; binPeakIn = binPeakOut = 0.0f;
        activeDepth = pendingDepth = 1.0f;
        listenHp.reset(); listenLp.reset();
    }

    void setParams (const Params& p)
    {
        const bool filtersChanged = p.scLowHz != params.scLowHz || p.scHighHz != params.scHighHz
                                 || p.lowXHz != params.lowXHz || p.highXHz != params.highXHz || ! filtersReady;
        params = p;
        if (filtersChanged)
        {
            detHp.set (true, params.scLowHz, 0.7071, sr);
            detLp.set (false, params.scHighHz, 0.7071, sr);
            const double lo = juce::jlimit (30.0, 4000.0, (double) params.lowXHz);
            const double hi = juce::jlimit (lo * 1.5, 16000.0, (double) params.highXHz);
            xLow[0].set (false, lo, sr); xLow[1].set (true, lo, sr);
            xHigh[0].set (false, hi, sr); xHigh[1].set (true, hi, sr);
            apLow[0].set (false, hi, sr); apLow[1].set (true, hi, sr);
            listenHp.set (true, params.scLowHz, 0.7071, sr);
            listenLp.set (false, params.scHighHz, 0.7071, sr);
            filtersReady = true;
        }
    }

    int getMode() const { return currentMode; }

    // MIDI note-on sample offsets for this block (sorted), only used in MIDI trigger mode.
    // noteVel: velocity 0..1 of each note-on (may be null = full velocity).
    void process (float* const* main, int numCh, const float* const* side, int sideCh, int n,
                  const BlockInfo& info, const int* noteOns, int numNoteOns, const float* noteVel = nullptr)
    {
        numCh = juce::jmin (numCh, kMaxCh);

        // Sidechain activity (for the UI's "sidechain connected" indicator)
        float scPeak = 0.0f;
        for (int c = 0; c < sideCh; ++c)
            for (int i = 0; i < n; ++i) scPeak = juce::jmax (scPeak, std::abs (side[c][i]));
        scActivity.store (juce::jmax (scPeak, scActivity.load() * std::pow (0.5f, (float) n / (float) sr)));

        if (params.scListen)
        {
            // audition: the trigger signal after the sidechain filters (the external sidechain, or this track if none)
            const bool useSide = sideCh > 0 && (currentMode == 1 || params.source == 0);
            for (int i = 0; i < n; ++i)
            {
                float x = 0.0f;
                if (useSide) { for (int c = 0; c < sideCh; ++c) x += side[c][i]; x /= (float) sideCh; }
                else         { for (int c = 0; c < numCh; ++c) x += main[c][i]; x /= (float) juce::jmax (1, numCh); }
                x = listenLp.process (listenHp.process (x, 0), 0);
                for (int c = 0; c < numCh; ++c) main[c][i] = x;
            }
            meterGain.store (1.0f);
            return;
        }

        if (currentMode == 1) processSpectral (main, numCh, side, sideCh, n);
        else                  processShape (main, numCh, side, sideCh, n, info, noteOns, numNoteOns, noteVel);
    }

private:
    //==========================================================================
    // SHAPE MODE
    void processShape (float* const* main, int numCh, const float* const* side, int sideCh, int n,
                       const BlockInfo& info, const int* noteOns, int numNoteOns, const float* noteVel)
    {
        const auto& p = params;
        const double beats = rateBeats()[(size_t) juce::jlimit (0, kNumRates - 1, p.rate)];
        const bool zeroLat = currentZeroLat && p.trigger == 0;
        const int lookNow = zeroLat ? 0 : look;
        const double swing = juce::jlimit (0.0, 0.5, (double) p.swing);
        const int nudge = juce::roundToInt (juce::jlimit (-5.0f, 20.0f, p.nudgeMs) * 0.001f * (float) sr);
        const double bpm = juce::jlimit (20.0, 999.0, info.bpm > 0.0 ? info.bpm : 120.0);
        const double beatsPerSample = bpm / (60.0 * sr);
        const double cycleSamples = beats / beatsPerSample;
        const double attackS = juce::jlimit (0.0, (double) look, p.attackMs * 0.001 * sr);
        const float smoothCoef = p.smoothMs < 0.05f ? 1.0f : 1.0f - std::exp (-1.0f / (p.smoothMs * 0.001f * (float) sr));
        const float relCoef = std::exp (-1.0f / (0.025f * (float) sr));
        const float hold = p.holdMs * 0.001f * (float) sr;
        const int maxDelay = (int) delay[0].size();
        const float endValue = table[kTableSize - 1];
        const float startValue = table[0];
        const float targetOut = juce::Decibels::decibelsToGain (p.outDb);
        const float outCoef = 1.0f - std::exp (-1.0f / (0.02f * (float) sr));

        const bool useSide = p.source == 0 && sideCh > 0;
        const float* const* detSrc = useSide ? side : main;
        const int detCh = useSide ? sideCh : numCh;

        // Host timeline for the *output* (delayed) sample 0 of this block
        const double ppqStart = (info.playing ? info.ppq : freePpq) - lookNow * beatsPerSample;
        if (! info.playing) freePpq += n * beatsPerSample;

        float det = -100.0f;
        int noteIdx = 0;
        float lastGain = 1.0f;

        for (int i = 0; i < n; ++i)
        {
            // ---- detector timeline (undelayed) ----
            bool trig = false;
            float trigVel = 0.0f;
            if (p.trigger == 1)
            {
                while (noteIdx < numNoteOns && noteOns[noteIdx] <= i)
                {
                    if (noteOns[noteIdx] == i) { trig = true; trigVel = std::max (trigVel, noteVel != nullptr ? noteVel[noteIdx] : 1.0f); }
                    ++noteIdx;
                }
            }
            else if (p.trigger == 2)
            {
                float x = 0.0f;
                for (int c = 0; c < detCh; ++c) x += detSrc[c][i];
                x /= (float) juce::jmax (1, detCh);
                x = detLp.process (detHp.process (x, 0), 0);
                const float a = std::abs (x);
                detEnv = a > detEnv ? a : detEnv * relCoef;
                const float envDb = juce::Decibels::gainToDecibels (detEnv, -100.0f);
                det = juce::jmax (det, envDb);
                ++sinceTrig;
                if (! armed && envDb < p.threshDb - 4.0f) armed = true;
                if (armed && envDb > p.threshDb && (float) sinceTrig >= hold)
                {
                    trig = true; armed = false; sinceTrig = 0;
                }
            }
            if (trig && p.trigger != 0 && nextStartIn < 0)   // a start already waiting in the look-ahead wins (chords, flams)
            {
                nextStartIn = juce::jmax (0, look + nudge);   // the curve starts when this sample leaves the delay line
                pendingDepth = p.trigger == 1 ? 1.0f - p.velSens * (1.0f - juce::jlimit (0.0f, 1.0f, trigVel)) : 1.0f;
                triggerCount.fetch_add (1, std::memory_order_relaxed);
            }

            // ---- delay line ----
            float dry[kMaxCh];
            const int rd = (delayPos - lookNow + maxDelay) % maxDelay;
            for (int c = 0; c < numCh; ++c)
            {
                delay[c][(size_t) delayPos] = main[c][i];
                dry[c] = delay[c][(size_t) rd];
            }
            delayPos = (delayPos + 1) % maxDelay;

            // ---- gain curve, output timeline ----
            float y, phase;
            if (p.trigger == 0)
            {
                const double ppq = ppqStart + i * beatsPerSample;
                double P = ppq / beats - (double) p.offset;
                double ph, toNext;
                if (swing <= 1.0e-4)
                {
                    ph = P - std::floor (P);
                    toNext = (1.0 - ph) * cycleSamples;
                }
                else
                {
                    // pairs of cycles: the first lasts 1+swing, the second 1-swing
                    double pair = std::fmod (P, 2.0);
                    if (pair < 0.0) pair += 2.0;
                    if (pair < 1.0 + swing) { ph = pair / (1.0 + swing); toNext = (1.0 + swing - pair) * cycleSamples; }
                    else                    { ph = (pair - 1.0 - swing) / (1.0 - swing); toNext = (2.0 - pair) * cycleSamples; }
                }
                phase = (float) ph;
                y = lookup ((float) ph);
                if (attackS > 0.5 && toNext < attackS)
                {
                    const float w = (float) (1.0 - toNext / attackS);
                    y += (startValue - y) * w;
                }
            }
            else
            {
                if (nextStartIn == 0) { curvePos = 0.0; curveActive = true; nextStartIn = -1; activeDepth = pendingDepth; }
                if (curveActive)
                {
                    const double ph = curvePos / cycleSamples;
                    if (ph >= 1.0) { curveActive = false; y = endValue; phase = -1.0f; }
                    else { y = lookup ((float) ph); phase = (float) ph; curvePos += 1.0; }
                }
                else { y = endValue; phase = -1.0f; }

                if (nextStartIn > 0)
                {
                    if (attackS > 0.5 && nextStartIn <= attackS)
                    {
                        const float w = (float) (1.0 - nextStartIn / attackS);
                        y += (startValue - y) * w;
                    }
                    --nextStartIn;
                }
            }

            ySmooth += (y - ySmooth) * smoothCoef;
            const float shaped = ySmooth;
            outGainSmooth += (targetOut - outGainSmooth) * outCoef;

            float peakIn = 0.0f, peakOut = 0.0f;
            if (! p.multiband)
            {
                const float dep = p.trigger == 1 ? p.depth * activeDepth : p.depth;
                const float g = 1.0f - dep * (1.0f - shaped);
                lastGain = g;
                for (int c = 0; c < numCh; ++c)
                {
                    const float wet = dry[c] * g;
                    const float o = (dry[c] + (wet - dry[c]) * p.mix) * outGainSmooth;
                    main[c][i] = o;
                    peakIn = juce::jmax (peakIn, std::abs (dry[c]));
                    peakOut = juce::jmax (peakOut, std::abs (o));
                }
            }
            else
            {
                float gb[3];
                const float dep = p.trigger == 1 ? p.depth * activeDepth : p.depth;
                for (int b = 0; b < 3; ++b) gb[b] = 1.0f - dep * p.bandDepth[b] * (1.0f - shaped);
                lastGain = gb[0];
                for (int c = 0; c < numCh; ++c)
                {
                    const float x = dry[c];
                    float low  = xLow[0].process (x, c);
                    const float rest = xLow[1].process (x, c);
                    const float mid  = xHigh[0].process (rest, c);
                    const float high = xHigh[1].process (rest, c);
                    low = apLow[0].process (low, c) + apLow[1].process (low, c);   // phase-match the low band
                    const float wet = low * gb[0] + mid * gb[1] + high * gb[2];
                    const float drySum = low + mid + high;
                    const float o = (drySum + (wet - drySum) * p.mix) * outGainSmooth;
                    main[c][i] = o;
                    peakIn = juce::jmax (peakIn, std::abs (x));
                    peakOut = juce::jmax (peakOut, std::abs (o));
                }
            }

            // ---- waveform history indexed by curve position ----
            if (phase >= 0.0f)
            {
                const int bin = juce::jlimit (0, kWaveBins - 1, (int) (phase * kWaveBins));
                if (bin != lastBin)
                {
                    if (lastBin >= 0) { waveIn[(size_t) lastBin].store (binPeakIn); waveOut[(size_t) lastBin].store (binPeakOut); }
                    lastBin = bin; binPeakIn = 0.0f; binPeakOut = 0.0f;
                }
                binPeakIn = juce::jmax (binPeakIn, peakIn);
                binPeakOut = juce::jmax (binPeakOut, peakOut);
            }
            meterPhaseLocal = phase;
        }

        meterGain.store (lastGain);
        meterPhase.store (meterPhaseLocal);
        meterDetDb.store (p.trigger == 2 ? det : -100.0f);
    }

    inline float lookup (float ph) const
    {
        const float pos = juce::jlimit (0.0f, 1.0f, ph) * (float) (kTableSize - 1);
        const int i0 = juce::jmin ((int) pos, kTableSize - 2);
        const float f = pos - (float) i0;
        return table[(size_t) i0] + (table[(size_t) i0 + 1] - table[(size_t) i0]) * f;
    }

    //==========================================================================
    // SPECTRAL MODE
    void buildBandMap()
    {
        const int bins = N / 2 + 1;
        binBand.assign ((size_t) bins, 0.0f);
        const double logSpan = std::log (1000.0);
        for (int k = 0; k < bins; ++k)
        {
            const double f = juce::jmax (1.0, (double) k * sr / (double) N);
            const double pos = (double) kNumBands * std::log (f / 20.0) / logSpan - 0.5;   // band-centre coordinates
            binBand[(size_t) k] = (float) juce::jlimit (0.0, (double) kNumBands - 1.0, pos);
        }
        for (int b = 0; b < kNumBands; ++b)
        {
            const double lo = 20.0 * std::pow (1000.0, (double) b / kNumBands);
            const double hi = 20.0 * std::pow (1000.0, (double) (b + 1) / kNumBands);
            bandCentreHz[(size_t) b] = (float) std::sqrt (lo * hi);
            bandLoBin[(size_t) b] = juce::jlimit (1, bins - 1, (int) std::ceil (lo * N / sr));
            bandHiBin[(size_t) b] = juce::jlimit (1, bins - 1, (int) std::floor (hi * N / sr));
            bandNearBin[(size_t) b] = juce::jlimit (1, bins - 1, juce::roundToInt (bandCentreHz[(size_t) b] * N / sr));
        }
    }

    void processSpectral (float* const* main, int numCh, const float* const* side, int sideCh, int n)
    {
        const auto& p = params;
        const int maxDelay = (int) delay[0].size();
        const float targetOut = juce::Decibels::decibelsToGain (p.outDb);
        const float outCoef = 1.0f - std::exp (-1.0f / (0.02f * (float) sr));

        for (int i = 0; i < n; ++i)
        {
            // input rings: 0,1 = main, 2 = sidechain mono
            for (int c = 0; c < numCh; ++c) inRing[c][(size_t) ringPos] = main[c][i];
            float s = 0.0f;
            for (int c = 0; c < sideCh; ++c) s += side[c][i];
            inRing[2][(size_t) ringPos] = sideCh > 0 ? s / (float) sideCh : 0.0f;
            ringPos = (ringPos + 1) % N;

            // dry path delayed by N to match the STFT
            float dry[kMaxCh];
            const int rd = (delayPos - N + maxDelay) % maxDelay;
            for (int c = 0; c < numCh; ++c)
            {
                dry[c] = delay[c][(size_t) rd];
                delay[c][(size_t) delayPos] = main[c][i];
            }
            delayPos = (delayPos + 1) % maxDelay;

            outGainSmooth += (targetOut - outGainSmooth) * outCoef;
            for (int c = 0; c < numCh; ++c)
            {
                const float wet = ola[c][(size_t) olaPos];
                ola[c][(size_t) olaPos] = 0.0f;
                main[c][i] = (dry[c] + (wet - dry[c]) * p.mix) * outGainSmooth;
            }
            olaPos = (olaPos + 1) % N;

            if (++hopCount >= hop)
            {
                hopCount = 0;
                analyseSidechain (sideCh > 0);
                for (int c = 0; c < numCh; ++c) processFrame (c);
            }
        }
    }

    void analyseSidechain (bool haveSide)
    {
        const auto& p = params;
        const int bins = N / 2 + 1;
        for (int j = 0; j < N; ++j)
            scBuf[(size_t) j] = inRing[2][(size_t) ((ringPos + j) % N)] * window[(size_t) j];
        std::fill (scBuf.begin() + N, scBuf.end(), 0.0f);
        fft->performRealOnlyForwardTransform (scBuf.data(), true);

        const float norm = 8.0f / ((float) N * (float) N);   // -> sine amplitude² (see notes)
        const float frameSec = (float) hop / (float) sr;
        const float aAtt = 1.0f - std::exp (-frameSec / juce::jmax (0.0005f, p.specAttackMs * 0.001f));
        const float aRel = 1.0f - std::exp (-frameSec / juce::jmax (0.001f, p.specReleaseMs * 0.001f));

        std::array<float, kNumBands> gr {};
        for (int b = 0; b < kNumBands; ++b)
        {
            double e = 0.0;
            int lo = bandLoBin[(size_t) b], hi = bandHiBin[(size_t) b];
            if (hi < lo) { lo = hi = bandNearBin[(size_t) b]; }
            for (int k = lo; k <= hi; ++k)
            {
                const float re = scBuf[(size_t) (2 * k)], im = scBuf[(size_t) (2 * k + 1)];
                e += (double) (re * re + im * im);
            }
            const float lvl = haveSide ? (float) (10.0 * std::log10 (e * norm + 1.0e-12)) : -120.0f;
            float& sm = bandSmooth[(size_t) b];
            sm += (lvl - sm) * (lvl > sm ? aAtt : aRel);

            // sidechain filters: ignore bands outside the window (soft edges)
            const float fc = bandCentreHz[(size_t) b];
            float w = 1.0f;
            if (fc < p.scLowHz)  w *= juce::jlimit (0.0f, 1.0f, 1.0f - std::log2 (p.scLowHz / fc) * 3.0f);
            if (fc > p.scHighHz) w *= juce::jlimit (0.0f, 1.0f, 1.0f - std::log2 (fc / p.scHighHz) * 3.0f);

            const float x = juce::jlimit (0.0f, 1.0f, (sm + 60.0f + p.specSensDb) / 48.0f);
            gr[(size_t) b] = -p.specRangeDb * juce::jlimit (0.0f, 1.0f, p.specAmount * 1.25f * x) * w;
            bandLevelDb[(size_t) b].store (sm);
        }

        // gentle smoothing across bands
        std::array<float, kNumBands> grs {};
        for (int b = 0; b < kNumBands; ++b)
        {
            const float l = gr[(size_t) juce::jmax (0, b - 1)], r = gr[(size_t) juce::jmin (kNumBands - 1, b + 1)];
            grs[(size_t) b] = 0.25f * l + 0.5f * gr[(size_t) b] + 0.25f * r;
            bandGrDb[(size_t) b].store (grs[(size_t) b]);
        }

        for (int k = 0; k < bins; ++k)
        {
            const float pos = binBand[(size_t) k];
            const int b0 = juce::jmin ((int) pos, kNumBands - 2);
            const float f = pos - (float) b0;
            const float db = grs[(size_t) b0] + (grs[(size_t) b0 + 1] - grs[(size_t) b0]) * f;
            binGain[(size_t) k] = juce::Decibels::decibelsToGain (db);
        }
    }

    void processFrame (int c)
    {
        for (int j = 0; j < N; ++j)
            fftBuf[(size_t) j] = inRing[c][(size_t) ((ringPos + j) % N)] * window[(size_t) j];
        std::fill (fftBuf.begin() + N, fftBuf.end(), 0.0f);
        fft->performRealOnlyForwardTransform (fftBuf.data());

        // full spectrum layout: bins 0..N-1 interleaved; mirror gains for conjugate symmetry
        for (int k = 0; k <= N / 2; ++k)
        {
            const float g = binGain[(size_t) k];
            fftBuf[(size_t) (2 * k)] *= g; fftBuf[(size_t) (2 * k + 1)] *= g;
            if (k > 0 && k < N / 2)
            {
                const int m = N - k;
                fftBuf[(size_t) (2 * m)] *= g; fftBuf[(size_t) (2 * m + 1)] *= g;
            }
        }
        fft->performRealOnlyInverseTransform (fftBuf.data());

        // sqrt-Hann analysis * synthesis = Hann; Hann at 75% overlap sums to 2
        for (int j = 0; j < N; ++j)
            ola[c][(size_t) ((olaPos + j) % N)] += fftBuf[(size_t) j] * window[(size_t) j] * 0.5f;
    }

    //==========================================================================
    double sr = 48000.0;
    int currentMode = 0, look = 240;
    bool currentZeroLat = false;
    float activeDepth = 1.0f, pendingDepth = 1.0f;
    Biquad listenHp, listenLp;
    Params params;
    bool filtersReady = false;
    std::array<float, kTableSize> table {};

    // shape
    std::vector<float> delay[2];
    int delayPos = 0;
    LR4 xLow[2], xHigh[2], apLow[2];
    Biquad detHp, detLp;
    float detEnv = 0.0f;
    bool armed = true;
    int sinceTrig = 1 << 30;
    double curvePos = 0.0;
    bool curveActive = false;
    int nextStartIn = -1;
    float ySmooth = 1.0f, outGainSmooth = 1.0f;
    double freePpq = 0.0;
    int lastBin = -1;
    float binPeakIn = 0.0f, binPeakOut = 0.0f, meterPhaseLocal = -1.0f;

    // spectral
    int fftOrder = 10, N = 1024, hop = 256;
    std::unique_ptr<juce::dsp::FFT> fft;
    std::vector<float> window, inRing[3], ola[2], fftBuf, scBuf, binGain, binBand;
    int ringPos = 0, hopCount = 0, olaPos = 0;
    std::array<float, kNumBands> bandSmooth {}, bandCentreHz {};
    std::array<int, kNumBands> bandLoBin {}, bandHiBin {}, bandNearBin {};
};

} // namespace sc
