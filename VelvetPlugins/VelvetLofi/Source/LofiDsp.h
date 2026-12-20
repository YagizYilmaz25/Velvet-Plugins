#pragma once

// Velvet Lofi – DSP
//
// Signal path (per channel):
//   input -> CRUSH (sample-rate reduction with a sample & hold, bit depth; "Sampler" mode filters
//            before and after like an old 12-bit sampler, "Raw" keeps all the aliasing)
//         -> TAPE (asymmetric tape saturation with anti-aliasing (ADAA), AGE = high-frequency loss
//            and head bump, WOW + FLUTTER = a modulated delay line, like an uneven tape speed)
//         -> VINYL (crackle, hiss, rumble; optional "follow" ducks the noise when the input is quiet)
//         -> LOW CUT / HIGH CUT -> WIDTH -> MIX with the (equally delayed) dry signal -> OUTPUT
//
// The wow/flutter delay has a fixed centre (kBaseDelayMs), so the plugin always reports the same
// latency and the dry path is delayed by the same amount: no comb filtering at any MIX setting.
// Module switches crossfade (no clicks). No allocation on the audio thread.

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

namespace vlofi
{

constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 2.0f * kPi;

constexpr float kBaseDelayMs  = 7.0f;   // centre of the tape delay = reported latency
constexpr float kMaxWowMs     = 5.0f;   // wow depth at 100 %
constexpr float kMaxFlutterMs = 0.14f;  // flutter depth at 100 %

inline float clampf (float x, float lo, float hi) { return std::min (hi, std::max (lo, x)); }
inline float dbToGain (float db) { return std::pow (10.0f, db * 0.05f); }

//==============================================================================
struct Rng
{
    uint32_t s = 1;
    explicit Rng (uint32_t seed = 1) : s (seed != 0 ? seed : 1) {}
    inline uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    inline float uni() { return (float) (next() >> 8) * (1.0f / 16777216.0f); }   // [0, 1)
    inline float bip() { return uni() * 2.0f - 1.0f; }                           // [-1, 1)
};

// Simper / Zavalishin TPT state-variable filter
struct Svf
{
    float a1 = 0, a2 = 0, a3 = 0, k = 1.41421356f, ic1 = 0, ic2 = 0;
    float lpOut = 0, bpOut = 0, hpOut = 0;

    void set (float hz, float q, float fs)
    {
        const float fc = clampf (hz, 5.0f, 0.49f * fs);
        const float g = std::tan (kPi * fc / fs);
        k = 1.0f / std::max (0.05f, q);
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
    void reset() { ic1 = ic2 = 0.0f; lpOut = bpOut = hpOut = 0.0f; }

    inline void tick (float v0)
    {
        const float v3 = v0 - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        lpOut = v2; bpOut = v1; hpOut = v0 - k * v1 - v2;
    }
    inline float lp (float x) { tick (x); return lpOut; }
    inline float hp (float x) { tick (x); return hpOut; }
    // peak of +gain at the centre frequency (bell made from the normalised band-pass)
    inline float bell (float x, float gainLin) { tick (x); return x + (gainLin - 1.0f) * k * bpOut; }
};

struct OnePole
{
    float a = 0.0f, z = 0.0f;
    void set (float hz, float fs) { a = std::exp (-kTwoPi * clampf (hz, 0.01f, 0.45f * fs) / fs); }
    inline float lp (float x) { z = x + (z - x) * a; return z; }
    void reset() { z = 0.0f; }
};

// Linear ramp to a target (per-sample smoothing of knob values)
struct Ramp
{
    float cur = 0.0f, target = 0.0f, step = 0.0f;
    int left = 0, len = 1;
    void prepare (float fs, float seconds) { len = std::max (1, (int) (fs * seconds)); }
    void snap (float v) { cur = target = v; left = 0; step = 0.0f; }
    void setTarget (float v)
    {
        if (std::abs (v - target) < 1.0e-9f) return;
        target = v;
        left = len;
        step = (target - cur) / (float) len;
    }
    inline float next()
    {
        if (left > 0) { cur += step; if (--left == 0) cur = target; }
        return cur;
    }
};

// Smooth random curve: a new random target every [minSec, maxSec], cosine-interpolated
struct RandomWalk
{
    Rng rng;
    float from = 0.0f, to = 0.0f, phase = 1.0f, inc = 0.01f;
    float minSec = 1.0f, maxSec = 2.0f, fs = 44100.0f;

    void prepare (float sampleRate, float mn, float mx, uint32_t seed)
    {
        fs = sampleRate; minSec = mn; maxSec = mx; rng = Rng (seed);
        from = to = 0.0f; phase = 1.0f;
    }
    inline float next()
    {
        phase += inc;
        if (phase >= 1.0f)
        {
            phase -= 1.0f;
            from = to;
            to = rng.bip();
            inc = 1.0f / (fs * (minSec + (maxSec - minSec) * rng.uni()));
        }
        const float w = 0.5f - 0.5f * std::cos (kPi * phase);
        return from + (to - from) * w;
    }
};

//==============================================================================
// Uneven tape speed: returns the delay deviation in milliseconds
struct TapeTransport
{
    float fs = 44100.0f, wowPh = 0.0f, flutPh = 0.0f, flut2Ph = 0.0f;
    RandomWalk wowDrift, wowRate, flutNoise;

    void prepare (float sampleRate)
    {
        fs = sampleRate;
        wowPh = 0.0f; flutPh = 0.25f; flut2Ph = 0.6f;
        wowDrift.prepare (fs, 0.9f, 2.4f, 0x1234567u);
        wowRate.prepare  (fs, 2.0f, 5.0f, 0x2345671u);
        flutNoise.prepare (fs, 0.035f, 0.09f, 0x3456712u);
    }

    // wow, flutter: 0..1 (already curved). rateScale stretches the wow speed.
    inline float next (float wow, float flutter)
    {
        // wow: a slow sine (about 0.55 Hz, its speed wanders) plus a slower random drift
        const float wr = 0.55f * (1.0f + 0.25f * wowRate.next());
        wowPh += wr / fs;
        if (wowPh >= 1.0f) wowPh -= 1.0f;
        const float w = clampf (0.65f * std::sin (kTwoPi * wowPh) + 0.45f * wowDrift.next(), -1.0f, 1.0f);

        // flutter: capstan (about 7.3 Hz) + a faster component + noise
        flutPh += 7.3f / fs;   if (flutPh  >= 1.0f) flutPh  -= 1.0f;
        flut2Ph += 13.1f / fs; if (flut2Ph >= 1.0f) flut2Ph -= 1.0f;
        const float f = 0.55f * std::sin (kTwoPi * flutPh) + 0.2f * std::sin (kTwoPi * flut2Ph) + 0.25f * flutNoise.next();

        return wow * kMaxWowMs * w + flutter * kMaxFlutterMs * f;
    }
};

//==============================================================================
// Asymmetric tape-style saturation with first-order anti-derivative anti-aliasing
struct TapeSaturator
{
    float x1 = 0.0f;

    static inline float logCosh (float u)
    {
        const float a = std::abs (u);
        return a + std::log1p (std::exp (-2.0f * a)) - 0.69314718f;
    }
    void reset() { x1 = 0.0f; primed = false; }

    // f(x) = tanh(x + b) - tanh(b)
    // bias may change from sample to sample (knob moves), so both antiderivative values are
    // evaluated with the current bias: no spikes while SATURATION is turned
    inline float process (float x, float bias, float tb)
    {
        if (! primed) { primed = true; x1 = x; return std::tanh (x + bias) - tb; }

        const float dx = x - x1;
        float y;
        if (std::abs (dx) < 1.0e-3f)
            y = std::tanh (0.5f * (x + x1) + bias) - tb;
        else
            y = ((logCosh (x + bias) - tb * x) - (logCosh (x1 + bias) - tb * x1)) / dx;
        x1 = x;
        return y;
    }

    bool primed = false;
};

//==============================================================================
struct Params
{
    // modules (0/1 targets, crossfaded)
    bool tapeOn = true, vinylOn = true, crushOn = false;
    int  crushMode = 0;                  // 0 = Sampler (filtered), 1 = Raw (aliasing)
    // tape
    float saturation = 0.3f, wow = 0.25f, flutter = 0.2f, age = 0.3f;    // 0..1
    // vinyl
    float crackle = 0.25f, hiss = 0.15f, rumble = 0.1f, follow = 0.0f;  // 0..1
    // crush
    float bits = 12.0f, rateHz = 26000.0f;
    // tone / output
    float lowCutHz = 40.0f, highCutHz = 12000.0f, width = 1.0f, mix = 1.0f, outputDb = 0.0f;
};

struct Meters
{
    float inPeak = 0.0f, outPeak = 0.0f, cents = 0.0f;
    int clicks = 0;          // crackle events in this block
};

//==============================================================================
class Engine
{
public:
    static constexpr int kMaxCh = 2;

    void prepare (double sampleRate, int maxBlock)
    {
        fs = (float) sampleRate;
        (void) maxBlock;

        baseDelay = std::round (kBaseDelayMs * 0.001f * fs);
        const int need = (int) std::ceil ((kBaseDelayMs + kMaxWowMs + kMaxFlutterMs + 2.0f) * 0.001f * fs) + 8;
        int size = 1; while (size < need) size <<= 1;
        mask = size - 1;
        for (auto& b : wetBuf) b.assign ((size_t) size, 0.0f);
        for (auto& b : dryBuf) b.assign ((size_t) size, 0.0f);
        writePos = 0;

        transport.prepare (fs);
        for (int c = 0; c < kMaxCh; ++c)
        {
            sat[(size_t) c].reset();
            crushPre[(size_t) c].reset();  crushPre2[(size_t) c].reset();
            crushPost[(size_t) c].reset(); crushPost2[(size_t) c].reset();
            ageLp[(size_t) c].reset(); ageLp2[(size_t) c].reset(); bump[(size_t) c].reset();
            lowCut[(size_t) c].reset(); highCut[(size_t) c].reset();
            hissHp[(size_t) c].reset(); hissLp[(size_t) c].reset();
            clickHp[(size_t) c].reset();
            clickEnv[(size_t) c] = 0.0f;
            holdVal[(size_t) c] = 0.0f;
        }
        rumbleLp.reset(); rumbleLp2.reset(); rumbleHp.reset();
        turnPh = 0.0f;
        holdPhase = 1.0f;
        followEnv = 0.0f;
        prevDelayMs = 0.0f;
        noiseRng = Rng (0xC0FFEEu);
        clickRng = Rng (0xBADC0DEu);

        const float smooth = 0.03f;
        for (auto* r : { &rSat, &rWow, &rFlut, &rAge, &rCrackle, &rHiss, &rRumble, &rFollow, &rBits, &rRate,
                         &rLowCut, &rHighCut, &rWidth, &rMix, &rOut })
            r->prepare (fs, smooth);
        for (auto* r : { &eTape, &eVinyl, &eCrush, &eCrushRaw })
            r->prepare (fs, 0.02f);

        hissHpSet = false;
        firstBlock = true;
        filterCountdown = 0;
        scopeEvery = std::max (1, (int) std::round (fs / 11025.0f));
        scopeCount = 0;
    }

    int latencySamples() const { return (int) baseDelay; }

    void setParams (const Params& p)
    {
        params = p;
        auto curve = [] (float v, float e) { return std::pow (clampf (v, 0.0f, 1.0f), e); };

        rSat.setTarget (clampf (p.saturation, 0.0f, 1.0f));
        rWow.setTarget (curve (p.wow, 1.0f));
        rFlut.setTarget (curve (p.flutter, 1.0f));
        rAge.setTarget (clampf (p.age, 0.0f, 1.0f));
        rCrackle.setTarget (clampf (p.crackle, 0.0f, 1.0f));
        rHiss.setTarget (clampf (p.hiss, 0.0f, 1.0f));
        rRumble.setTarget (clampf (p.rumble, 0.0f, 1.0f));
        rFollow.setTarget (clampf (p.follow, 0.0f, 1.0f));
        rBits.setTarget (clampf (p.bits, 2.0f, 16.0f));
        rRate.setTarget (clampf (p.rateHz, 1000.0f, 48000.0f));
        rLowCut.setTarget (clampf (p.lowCutHz, 20.0f, 2000.0f));
        rHighCut.setTarget (clampf (p.highCutHz, 500.0f, 20000.0f));
        rWidth.setTarget (clampf (p.width, 0.0f, 1.5f));
        rMix.setTarget (clampf (p.mix, 0.0f, 1.0f));
        rOut.setTarget (dbToGain (clampf (p.outputDb, -36.0f, 18.0f)));
        eTape.setTarget (p.tapeOn ? 1.0f : 0.0f);
        eVinyl.setTarget (p.vinylOn ? 1.0f : 0.0f);
        eCrush.setTarget (p.crushOn ? 1.0f : 0.0f);
        eCrushRaw.setTarget (p.crushMode == 1 ? 1.0f : 0.0f);

        if (firstBlock)
        {
            for (auto* r : { &rSat, &rWow, &rFlut, &rAge, &rCrackle, &rHiss, &rRumble, &rFollow, &rBits, &rRate,
                             &rLowCut, &rHighCut, &rWidth, &rMix, &rOut, &eTape, &eVinyl, &eCrush, &eCrushRaw })
                r->snap (r->target);
            firstBlock = false;
        }
    }

    // In-place on L (and R if numCh == 2). Scope: optional callback-free buffer for the UI.
    void process (float* L, float* R, int numCh, int n, Meters& m)
    {
        const bool stereo = numCh > 1 && R != nullptr;
        m = Meters();
        float inPk = 0.0f, outPk = 0.0f;

        for (int i = 0; i < n; ++i)
        {
            // ---- per-sample smoothed values
            const float satAmt = rSat.next(), wow = rWow.next(), flut = rFlut.next(), age = rAge.next();
            const float crackle = rCrackle.next(), hiss = rHiss.next(), rumble = rRumble.next(), follow = rFollow.next();
            const float bits = rBits.next(), rate = rRate.next();
            const float lowCutHz = rLowCut.next(), highCutHz = rHighCut.next(), width = rWidth.next();
            const float mix = rMix.next(), outGain = rOut.next();
            const float eT = eTape.next(), eV = eVinyl.next(), eC = eCrush.next(), raw = eCrushRaw.next();

            // ---- filter coefficients (every 16 samples)
            if (--filterCountdown <= 0)
            {
                filterCountdown = 16;
                updateFilters (age, rate, lowCutHz, highCutHz);
            }

            float x[kMaxCh] = { L[i], stereo ? R[i] : L[i] };
            inPk = std::max (inPk, std::max (std::abs (x[0]), std::abs (x[1])));

            // dry path: delayed by the fixed latency
            for (int c = 0; c < kMaxCh; ++c)
                dryBuf[(size_t) c][(size_t) writePos] = x[c];

            // ---- noise follow envelope (from the input)
            {
                const float a = std::max (std::abs (x[0]), std::abs (x[1]));
                const float coef = a > followEnv ? attackCoef : releaseCoef;
                followEnv = a + (followEnv - a) * coef;
            }

            // ---- CRUSH: sample & hold + bit depth
            const bool crushActive = eC > 0.0005f;
            bool takeSample = false;
            if (crushActive)
            {
                holdPhase += rate / fs;
                if (holdPhase >= 1.0f) { holdPhase -= std::floor (holdPhase); takeSample = true; }
            }
            const float levels = std::pow (2.0f, bits - 1.0f);
            const bool quantise = bits < 15.95f;

            // ---- TAPE: saturation settings
            const float drive = dbToGain (22.0f * satAmt) * 0.6f;
            const float bias = 0.22f * satAmt;
            const float tb = std::tanh (bias);
            const float sech2 = 1.0f - tb * tb;
            // gain compensation: keeps the level near the input for typical music levels
            const float comp = 1.0f / (drive * sech2 * (1.0f - 0.38f * satAmt));
            const float bumpGain = 1.0f + 0.5f * age;   // about +3.5 dB head bump at AGE 100 %

            for (int c = 0; c < kMaxCh; ++c)
            {
                const size_t ci = (size_t) c;
                float s = x[c];

                if (crushActive)
                {
                    // Sampler: 4th-order filter before and after (some aliasing still passes, like the old boxes)
                    const float pre = crushPre2[ci].lp (crushPre[ci].lp (s));
                    const float in = pre + (s - pre) * raw;
                    if (takeSample || rate >= 0.999f * fs) holdVal[ci] = in;
                    float h = holdVal[ci];
                    if (quantise) h = std::floor (h * levels + 0.5f) / levels;
                    const float post = crushPost2[ci].lp (crushPost[ci].lp (h));
                    const float crushed = post + (h - post) * raw;
                    s = eC >= 1.0f ? crushed : s + eC * (crushed - s);
                }

                if (eT > 0.0005f)
                {
                    const float y = sat[ci].process (s * drive, bias, tb) * comp;
                    float t = y;
                    t = ageLp2[ci].lp (ageLp[ci].lp (t));
                    t = bump[ci].bell (t, bumpGain);
                    s += eT * (t - s);
                }
                else
                {
                    sat[ci].reset();
                    // keep the filters warm so switching on is smooth
                    ageLp2[ci].lp (ageLp[ci].lp (s));
                    bump[ci].bell (s, bumpGain);
                }

                wetBuf[ci][(size_t) writePos] = s;
            }

            // ---- WOW / FLUTTER: read the wet line at a moving delay
            const float devMs = transport.next (wow, flut) * eT;
            // the ADAA stage delays by half a sample: read half a sample earlier while TAPE is on
            float d = baseDelay + devMs * 0.001f * fs - 0.5f * eT;
            d = clampf (d, 2.0f, (float) mask - 4.0f);
            if (i == n - 1)
            {
                const float dd = (devMs - prevDelayMs) * 0.001f * fs;   // samples of delay change per sample
                m.cents = 1200.0f * std::log2 (std::max (0.5f, 1.0f - dd));
            }
            prevDelayMs = devMs;

            float wet[kMaxCh], dry[kMaxCh];
            for (int c = 0; c < kMaxCh; ++c)
            {
                wet[c] = readHermite (wetBuf[(size_t) c], d);
                dry[c] = dryBuf[(size_t) c][(size_t) ((writePos - (int) baseDelay) & mask)];
            }
            writePos = (writePos + 1) & mask;

            // ---- VINYL noise
            if (eV > 0.0005f)
            {
                const float envDb = 20.0f * std::log10 (followEnv + 1.0e-9f);
                const float gate = clampf ((envDb + 54.0f) / 30.0f, 0.0f, 1.0f);   // -54 dB .. -24 dB -> 0..1
                const float nGain = eV * ((1.0f - follow) + follow * gate);

                // hiss: band-limited white noise, -66 .. -30 dBFS RMS
                const float hissAmp = hiss > 0.0f ? dbToGain (-66.0f + 36.0f * hiss) * 1.73f : 0.0f;
                // rumble: very low noise, mostly mono
                const float rumbleAmp = rumble > 0.0f ? dbToGain (-58.0f + 30.0f * rumble) * 50.0f : 0.0f;
                turnPh += 0.5556f / fs;   // 33 1/3 rpm
                if (turnPh >= 1.0f) turnPh -= 1.0f;
                const float turn = 0.75f + 0.25f * std::sin (kTwoPi * turnPh);
                const float rmb = rumbleHp.hp (rumbleLp2.lp (rumbleLp.lp (noiseRng.bip()))) * rumbleAmp * turn;

                // crackle: random clicks, many small and a few big ones
                const float rateHz = 70.0f * crackle * crackle;
                if (rateHz > 0.0f && clickRng.uni() < rateHz / fs)
                {
                    const float u = clickRng.uni();
                    const float amp = (0.03f + 0.32f * u * u * u) * std::sqrt (crackle);
                    const bool pop = clickRng.uni() < 0.06f;
                    const float pan = clickRng.uni();
                    clickEnv[0] = std::max (clickEnv[0], amp * (pop ? 1.6f : 1.0f) * std::sqrt (1.0f - pan) * 1.41f);
                    clickEnv[1] = std::max (clickEnv[1], amp * (pop ? 1.6f : 1.0f) * std::sqrt (pan) * 1.41f);
                    clickDecay = std::exp (-1.0f / ((pop ? 0.0018f : 0.00025f + 0.0004f * clickRng.uni()) * fs));
                    ++m.clicks;
                }

                for (int c = 0; c < kMaxCh; ++c)
                {
                    const size_t ci = (size_t) c;
                    const float h = hissLp[ci].lp (hissHp[ci].hp (noiseRng.bip())) * hissAmp;
                    float clk = 0.0f;
                    if (clickEnv[ci] > 1.0e-5f)
                    {
                        clk = clickHp[ci].hp (clickEnv[ci] * noiseRng.bip());
                        clickEnv[ci] *= clickDecay;
                    }
                    else
                        clickHp[ci].hp (0.0f);
                    wet[c] += nGain * (h + clk + rmb * (c == 0 ? 1.0f : 0.92f));
                }
            }

            // ---- TONE: low cut / high cut
            // LOW CUT at 20 Hz and HIGH CUT at 20 kHz are fully off (blended in over the last steps)
            const float wLow  = clampf ((lowCutHz - 20.0f) / 10.0f, 0.0f, 1.0f);
            const float wHigh = clampf ((20000.0f - highCutHz) / 2000.0f, 0.0f, 1.0f);
            for (int c = 0; c < kMaxCh; ++c)
            {
                const float hp = lowCut[(size_t) c].hp (wet[c]);
                const float a = wet[c] + wLow * (hp - wet[c]);
                const float lp = highCut[(size_t) c].lp (a);
                wet[c] = a + wHigh * (lp - a);
            }

            // ---- WIDTH
            if (stereo)
            {
                const float mid = 0.5f * (wet[0] + wet[1]);
                const float side = 0.5f * (wet[0] - wet[1]) * width;
                wet[0] = mid + side;
                wet[1] = mid - side;
            }

            // ---- MIX + OUTPUT
            const float o0 = (dry[0] + mix * (wet[0] - dry[0])) * outGain;
            const float o1 = (dry[1] + mix * (wet[1] - dry[1])) * outGain;

            if (stereo) { L[i] = o0; R[i] = o1; }
            else        { L[i] = 0.5f * (o0 + o1); }

            outPk = std::max (outPk, std::max (std::abs (o0), std::abs (o1)));
            if (scopeTarget != nullptr)
                pushScope (0.5f * (o0 + o1));
        }

        m.inPeak = inPk;
        m.outPeak = outPk;
    }

    // Optional scope for the UI (written on the audio thread, read by the UI; lock-free ring)
    struct Scope
    {
        static constexpr int kSize = 2048;
        std::array<std::atomic<float>, kSize> data {};
        std::atomic<int> write { 0 };
    };
    void setScope (Scope* s) { scopeTarget = s; }

private:
    void pushScope (float v)
    {
        // decimate to roughly 11 kHz so the display shows ~0.19 s
        if (++scopeCount < scopeEvery) return;
        scopeCount = 0;
        const int w = scopeTarget->write.load (std::memory_order_relaxed);
        scopeTarget->data[(size_t) w].store (v, std::memory_order_relaxed);
        scopeTarget->write.store ((w + 1) & (Scope::kSize - 1), std::memory_order_release);
    }

    void updateFilters (float age, float rate, float lowCutHz, float highCutHz)
    {
        // tape age: high-frequency loss 20 kHz -> about 3.5 kHz, gentle slope
        const float ageHz = 20000.0f * std::pow (0.175f, age);
        // crusher filters follow the target rate (Nyquist of the reduced rate)
        const float nyq = 0.45f * std::min (rate, fs);
        for (int c = 0; c < kMaxCh; ++c)
        {
            const size_t ci = (size_t) c;
            ageLp[ci].set (ageHz, 0.5412f, fs);  ageLp2[ci].set (ageHz, 1.3066f, fs);
            bump[ci].set (85.0f, 0.9f, fs);
            crushPre[ci].set (nyq, 0.5412f, fs); crushPre2[ci].set (nyq, 1.3066f, fs);
            crushPost[ci].set (nyq, 0.5412f, fs); crushPost2[ci].set (nyq, 1.3066f, fs);
            lowCut[ci].set (lowCutHz, 0.7071f, fs);
            highCut[ci].set (highCutHz, 0.7071f, fs);
        }
        if (! hissHpSet)
        {
            for (int c = 0; c < kMaxCh; ++c)
            {
                hissHp[(size_t) c].set (1800.0f, 0.7071f, fs);
                hissLp[(size_t) c].set (std::min (9000.0f, 0.45f * fs), 0.7071f, fs);
                clickHp[(size_t) c].set (900.0f, 0.7071f, fs);
            }
            rumbleLp.set (60.0f, 0.7071f, fs);
            rumbleLp2.set (80.0f, 0.7071f, fs);
            rumbleHp.set (22.0f, 0.7071f, fs);
            attackCoef = std::exp (-1.0f / (0.005f * fs));
            releaseCoef = std::exp (-1.0f / (0.35f * fs));
            hissHpSet = true;
        }
    }

    inline float readHermite (const std::vector<float>& buf, float delay) const
    {
        const float pos = (float) writePos - delay;
        const float fl = std::floor (pos);
        const float t = pos - fl;
        const int i1 = (int) fl;
        const float xm1 = buf[(size_t) ((i1 - 1) & mask)];
        const float x0  = buf[(size_t) (i1 & mask)];
        const float x1  = buf[(size_t) ((i1 + 1) & mask)];
        const float x2  = buf[(size_t) ((i1 + 2) & mask)];
        const float c0 = x0;
        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * t + c2) * t + c1) * t + c0;
    }

    float fs = 44100.0f, baseDelay = 300.0f;
    int mask = 1023, writePos = 0;
    std::array<std::vector<float>, kMaxCh> wetBuf, dryBuf;

    TapeTransport transport;
    std::array<TapeSaturator, kMaxCh> sat;
    std::array<Svf, kMaxCh> crushPre, crushPre2, crushPost, crushPost2, ageLp, ageLp2, bump, lowCut, highCut,
                            hissHp, hissLp, clickHp;
    Svf rumbleLp, rumbleLp2, rumbleHp;
    std::array<float, kMaxCh> clickEnv {}, holdVal {};
    float clickDecay = 0.99f, holdPhase = 1.0f, followEnv = 0.0f, attackCoef = 0.0f, releaseCoef = 0.0f;
    float prevDelayMs = 0.0f, turnPh = 0.0f;
    Rng noiseRng { 0xC0FFEEu }, clickRng { 0xBADC0DEu };

    Ramp rSat, rWow, rFlut, rAge, rCrackle, rHiss, rRumble, rFollow, rBits, rRate, rLowCut, rHighCut, rWidth, rMix, rOut;
    Ramp eTape, eVinyl, eCrush, eCrushRaw;

    Params params;
    Scope* scopeTarget = nullptr;
    int scopeCount = 0, scopeEvery = 4, filterCountdown = 0;
    bool hissHpSet = false, firstBlock = true;
};

} // namespace vlofi
