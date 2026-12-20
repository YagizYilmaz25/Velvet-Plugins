#pragma once

// Velvet Synth – analog-style subtractive synth engine (no JUCE dependency, so it can be unit tested on its own).
//
// Everything in render() runs at the OVERSAMPLED rate (the processor up/down-samples around it):
//   4 band-limited oscillators per voice (PolyBLEP / PolyBLAMP) + noise
//   -> mixer with soft overdrive
//   -> 4-pole transistor-ladder low-pass, zero-delay-feedback, with input/stage saturation
//   -> VCA, analog-style RC envelopes
//   -> drive pedal stage (also oversampled)
// post() runs at the host rate: stereo BBD-style chorus, output gain and a soft safety limiter.
//
// Play modes:
//   POLY    8 voices, every voice has all 4 oscillators and its own filter + envelopes
//   MONO    1 voice, last-note priority, optional legato
//   UNISON  4 voices stacked on one note, detuned and spread in stereo
//   PARA    up to 4 notes share ONE filter and ONE pair of envelopes, one oscillator per note

#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <algorithm>
#include <vector>

namespace vsynth
{

constexpr float kPi    = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;

inline float clampf (float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }
inline float dbToGain (float db) { return std::pow (10.0f, db * 0.05f); }
inline float noteToHz (float note) { return 440.0f * std::exp2 ((note - 69.0f) / 12.0f); }

// Pade-style tanh, accurate to ~1e-3 in [-3, 3] and saturating cleanly outside.
inline float fastTanh (float x)
{
    if (x > 4.97f)  return 1.0f;
    if (x < -4.97f) return -1.0f;
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

// Small fast RNG (xorshift32)
struct Rng
{
    uint32_t s = 0x12345678u;
    explicit Rng (uint32_t seed = 0x12345678u) : s (seed ? seed : 1u) {}
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float uni()     { return (float) (next() >> 8) * (1.0f / 16777216.0f); }   // [0,1)
    float bi()      { return uni() * 2.0f - 1.0f; }                             // [-1,1)
};

//==============================================================================
enum class Wave { Triangle, Shark, Saw, Square, WidePulse, NarrowPulse, count };
enum class Mode { Poly, Mono, Unison, Para };
enum class LfoWave { Triangle, Square, Saw, Ramp, SampleHold, Smooth };
enum class ChorusMode { Off, One, Two, Both };

struct OscParams
{
    int   wave   = (int) Wave::Saw;
    int   range  = 3;          // 0 = LO, 1 = 32', 2 = 16', 3 = 8', 4 = 4', 5 = 2'
    float tune   = 0.0f;       // semitones (+/-)
    float level  = 0.0f;       // 0..1
};

struct Params
{
    int   mode = (int) Mode::Poly;
    float glideSec = 0.0f;
    bool  legato = false;      // glide / no envelope retrigger only when notes overlap
    float bendRange = 2.0f;    // semitones
    float masterTune = 0.0f;   // cents
    int   transpose = 0;       // semitones

    std::array<OscParams, 4> osc;
    float noise = 0.0f;
    bool  pinkNoise = false;
    float mixDrive = 0.0f;     // 0..1 mixer overdrive

    float cutoffHz = 2000.0f;
    float reso = 0.2f;         // 0..1 (self-oscillates near 0.95)
    float envAmount = 0.4f;    // -1..1  (+/- 6 octaves)
    float keyTrack = 0.5f;     // 0..1
    float velToFilter = 0.3f;  // 0..1

    float fA = 0.005f, fD = 0.4f, fS = 0.3f, fR = 0.3f;
    float aA = 0.003f, aD = 0.3f, aS = 0.8f, aR = 0.25f;
    float velToAmp = 0.5f;

    int   lfoWave = 0;
    float lfoRateHz = 5.0f;
    float lfoPitch = 0.0f;     // semitones of vibrato
    float lfoFilter = 0.0f;    // octaves
    float lfoPw = 0.0f;        // 0..1
    float lfoAmp = 0.0f;       // 0..1
    float wheelDepth = 1.0f;   // 0 = LFO always full, 1 = mod wheel scales LFO 0..full
    float atFilter = 0.0f;     // aftertouch -> filter (octaves, 0..3)

    float analog = 0.35f;      // drift / component tolerance
    float uniDetune = 0.2f;    // 0..1 -> 0..50 cents spread
    float width = 0.6f;        // stereo spread of unison / poly voices

    bool  distOn = false;
    float distDrive = 0.5f, distTone = 0.5f, distLevel = 0.5f;

    int   chorusMode = 0;
    float chorusMix = 0.5f;

    float volumeDb = -6.0f;
};

//==============================================================================
// Band-limited step (BLEP) and ramp (BLAMP) residual tables.
// A Kaiser-windowed sinc (cutoff 0.16 of the internal rate, about 28-30 kHz, 32 taps) is integrated once for the step residual
// and twice for the ramp residual. Applied with linear phase (every oscillator is delayed by kZ samples), this
// keeps aliasing far below -100 dB in the audible band at the 4x internal rate.
struct BlepTables
{
    static constexpr int kZ = 16;              // half length in samples
    static constexpr int kP = 256;             // table phases per sample
    static constexpr int kLen = 2 * kZ * kP + 1;
    std::vector<float> step, ramp;

    BlepTables()
    {
        const double fc = 0.16, beta = 9.0;
        auto bessel0 = [] (double x) { double s = 1, t = 1; for (int k = 1; k < 40; ++k) { t *= (x / (2.0 * k)) * (x / (2.0 * k)); s += t; } return s; };
        std::vector<double> h ((size_t) kLen);
        const double i0b = bessel0 (beta);
        for (int i = 0; i < kLen; ++i)
        {
            const double t = (double) (i - kZ * kP) / kP;                // samples
            const double x = 2.0 * fc * t;
            const double sinc = std::abs (x) < 1e-12 ? 1.0 : std::sin (3.14159265358979323846 * x) / (3.14159265358979323846 * x);
            const double r = t / kZ;
            const double win = std::abs (r) >= 1.0 ? 0.0 : bessel0 (beta * std::sqrt (1.0 - r * r)) / i0b;
            h[(size_t) i] = 2.0 * fc * sinc * win;
        }
        // integrate (trapezoid) -> band-limited step, normalised to end at exactly 1.
        // 'step' stores the continuous band-limited step itself (the naive jump is subtracted at lookup time,
        // on the correct side of the event); 'ramp' stores the band-limited ramp minus the naive ramp, which is
        // continuous and so safe to interpolate.
        std::vector<double> cum ((size_t) kLen, 0.0);
        for (int i = 1; i < kLen; ++i) cum[(size_t) i] = cum[(size_t) (i - 1)] + 0.5 * (h[(size_t) i] + h[(size_t) (i - 1)]) / kP;
        const double total = cum[(size_t) (kLen - 1)];
        step.resize ((size_t) kLen); ramp.resize ((size_t) kLen);
        double blr = 0.0, prevBl = 0.0;
        for (int i = 0; i < kLen; ++i)
        {
            const double t = (double) (i - kZ * kP) / kP;
            const double bl = cum[(size_t) i] / total;
            if (i > 0) blr += 0.5 * (bl + prevBl) / kP;
            prevBl = bl;
            step[(size_t) i] = (float) bl;
            ramp[(size_t) i] = (float) (blr - (t > 0.0 ? t : 0.0));
        }
        // remove the tiny numerical end offset so the ramp residual is exactly 0 at both ends
        const float endOff = ramp[(size_t) (kLen - 1)];
        for (int i = 0; i < kLen; ++i)
            ramp[(size_t) i] -= endOff * (float) i / (float) (kLen - 1);
    }

    static const BlepTables& get() { static const BlepTables t; return t; }

    static float lookup (const std::vector<float>& tab, float t)       // t in samples, -kZ..kZ
    {
        const float pos = (t + (float) kZ) * (float) kP;
        if (pos <= 0.0f || pos >= (float) (kLen - 1)) return 0.0f;
        const int i = (int) pos;
        const float f = pos - (float) i;
        return tab[(size_t) i] + f * (tab[(size_t) (i + 1)] - tab[(size_t) i]);
    }
};

//==============================================================================
class Oscillator
{
public:
    Oscillator() : tabs (&BlepTables::get()) {}

    void setPhase (float p) { phase = p - std::floor (p); }

    // dt = frequency / sampleRate (cycles per sample), pw = pulse width 0.05..0.95.
    // Output is delayed by BlepTables::kZ samples (the same for every oscillator, so it is just latency).
    float process (Wave w, float dt, float pw)
    {
        dt = clampf (dt, 1.0e-7f, 0.45f);
        const float prev = phase;
        phase += dt;
        const bool wrapped = phase >= 1.0f;
        if (wrapped) phase -= 1.0f;
        const float t = phase;
        float naive = 0.0f;

        switch (w)
        {
            case Wave::Saw:
                naive = 2.0f * t - 1.0f;
                if (wrapped) addStep (-2.0f, t / dt);
                break;

            case Wave::Square:
            case Wave::WidePulse:
            case Wave::NarrowPulse:
            {
                const float width = (w == Wave::Square) ? pw : (w == Wave::WidePulse ? pw * 0.62f : pw * 0.22f);
                const float d = clampf (width, 0.02f, 0.98f);
                naive = t < d ? 1.0f : -1.0f;
                if (wrapped)
                {
                    addStep (2.0f, t / dt);                                     // rise at phase 0
                    if (t >= d) addStep (-2.0f, (t - d) / dt);                  // and fall, in the same sample
                }
                else if (prev < d && t >= d)
                    addStep (-2.0f, (t - d) / dt);
                break;
            }

            case Wave::Triangle:
            case Wave::Shark:
            {
                // variable-slope triangle: rises for 'k' of the cycle, falls for the rest.
                // Triangle k = 0.5, Shark k = 0.84 (a bright half-saw, half-triangle shape)
                const float k = (w == Wave::Triangle) ? 0.5f : 0.84f;
                naive = t < k ? -1.0f + 2.0f * t / k : 1.0f - 2.0f * (t - k) / (1.0f - k);
                const float up = 2.0f / k * dt, down = -2.0f / (1.0f - k) * dt;  // slopes per sample
                if (wrapped)
                {
                    addRamp (up - down, t / dt);
                    if (t >= k) addRamp (down - up, (t - k) / dt);
                }
                else if (prev < k && t >= k)
                    addRamp (down - up, (t - k) / dt);
                break;
            }
            default: break;
        }

        // linear-phase output: naive delayed by kZ plus the accumulated residuals
        constexpr int Z = BlepTables::kZ;
        const float delayed = naiveRing[(size_t) ((n - Z) & kMask)];
        naiveRing[(size_t) (n & kMask)] = naive;
        const int outIdx = (n - Z) & kMask;
        const float y = delayed + acc[(size_t) outIdx];
        acc[(size_t) outIdx] = 0.0f;
        ++n;
        return y;
    }

private:
    static constexpr int kRing = 64;           // >= 2 * kZ + 2, power of two
    static constexpr int kMask = kRing - 1;

    // a discontinuity happened 'frac' samples before the current sample n
    void addStep (float amp, float frac)
    {
        constexpr int Z = BlepTables::kZ;
        frac = clampf (frac, 0.0f, 0.99999f);
        // sample m sees the event at relative time (m - n) + frac; the naive waveform already holds the jump
        // for m >= n, so the residual is the band-limited step minus 1 there and the step itself before.
        for (int j = -Z; j <= Z; ++j)
        {
            const float rel = (float) j + frac;
            float r = BlepTables::lookup (tabs->step, rel);
            if (j >= 0) r = (rel >= (float) Z) ? 0.0f : r - 1.0f;
            acc[(size_t) ((n + j) & kMask)] += amp * r;
        }
    }

    void addRamp (float amp, float frac)
    {
        constexpr int Z = BlepTables::kZ;
        frac = clampf (frac, 0.0f, 0.99999f);
        for (int j = -Z; j <= Z; ++j)
            acc[(size_t) ((n + j) & kMask)] += amp * BlepTables::lookup (tabs->ramp, (float) j + frac);
    }

    const BlepTables* tabs;
    float phase = 0.0f;
    int n = 0;
    std::array<float, kRing> naiveRing {};
    std::array<float, kRing> acc {};
};

//==============================================================================
// Analog-style envelope: RC charge curves. Attack aims above 1.0 (like a real 555/RC envelope) so it
// sounds punchy and hits the top in the set time; decay and release are exponential.
class Envelope
{
public:
    enum Stage { Idle, Attack, Decay, Sustain, Release };

    void setSampleRate (float sr) { fs = sr; }

    void set (float a, float d, float s, float r)
    {
        sustain = clampf (s, 0.0f, 1.0f);
        // attack: overshoot target 1.25, coefficient so 1.0 is reached in 'a' seconds
        attackCoef  = std::exp (-std::log (1.25f / 0.25f) / (std::max (a, 0.0005f) * fs));
        decayCoef   = std::exp (-4.6f / (std::max (d, 0.001f) * fs));     // ~99% in d seconds
        releaseCoef = std::exp (-4.6f / (std::max (r, 0.001f) * fs));
    }

    void gate (bool on, bool retrigger = true)
    {
        if (on)
        {
            if (retrigger || stage == Idle || stage == Release) stage = Attack;
        }
        else if (stage != Idle)
            stage = Release;
    }

    void kill() { stage = Idle; value = 0.0f; }

    float process()
    {
        switch (stage)
        {
            case Attack:
                value = 1.25f + (value - 1.25f) * attackCoef;
                if (value >= 1.0f) { value = 1.0f; stage = Decay; }
                break;
            case Decay:
                value = sustain + (value - sustain) * decayCoef;
                if (std::abs (value - sustain) < 1.0e-4f) { value = sustain; stage = Sustain; }
                break;
            case Sustain:
                value = sustain;
                break;
            case Release:
                value *= releaseCoef;
                if (value < 1.0e-5f) { value = 0.0f; stage = Idle; }
                break;
            case Idle: default:
                value = 0.0f;
                break;
        }
        return value;
    }

    bool  isActive() const { return stage != Idle; }
    Stage getStage() const { return stage; }
    float getValue() const { return value; }

private:
    float fs = 48000.0f;
    Stage stage = Idle;
    float value = 0.0f, sustain = 0.5f;
    float attackCoef = 0.99f, decayCoef = 0.999f, releaseCoef = 0.999f;
};

//==============================================================================
// 4-pole transistor ladder, zero-delay-feedback (TPT one-pole stages).
// The feedback loop, including the tanh of the input transistor pair, is solved per sample with Newton
// iterations, so self-oscillation stays in tune (within a cent across the keyboard) and level-stable,
// and loud signals compress into the resonance the way a real ladder does.
class LadderFilter
{
public:
    void setSampleRate (float sr) { fs = sr; }
    void reset() { s[0] = s[1] = s[2] = s[3] = 0.0f; uPrev = 0.0f; }

    // k: 0..4 (4 = self oscillation threshold)
    float process (float x, float cutoffHz, float k)
    {
        const float fc = clampf (cutoffHz, 8.0f, fs * 0.45f);
        const float g  = std::tan (kPi * fc / fs);
        const float G  = g / (1.0f + g);

        // Linear ZDF solution for the loop output estimate:
        //   y4 = G^4 * u + (G^3 * b0 + G^2 * b1 + G * b2 + b3) where bi = s_i / (1+g)
        const float inv = 1.0f / (1.0f + g);
        const float b0 = s[0] * inv, b1 = s[1] * inv, b2 = s[2] * inv, b3 = s[3] * inv;
        const float G2 = G * G, G4 = G2 * G2;
        const float S  = G2 * G * b0 + G2 * b1 + G * b2 + b3;

        // gain compensation keeps the bass from collapsing at high resonance (partial, like many ladder mods)
        const float comp = 1.0f + 0.45f * k;
        const float xin  = x * comp;

        // Solve the loop with the input transistor pair in it:  u = tanh (xin - k * (G^4 u + S))
        // Newton iterations from the previous sample's solution (converges in 2 steps at audio rates).
        const float a = xin - k * S, c = k * G4;
        float u = uPrev;
        for (int it = 0; it < 3; ++it)
        {
            const float th = fastTanh (a - c * u);
            const float f  = u - th;
            const float df = 1.0f + c * (1.0f - th * th);
            u -= f / df;
        }
        uPrev = u;

        // run the 4 stages with the saturated input
        float v = u;
        for (int i = 0; i < 4; ++i)
        {
            const float yv = (v - s[i]) * G;
            const float y  = yv + s[i];
            s[i] = y + yv;
            v = y;
        }
        return v;
    }

private:
    float fs = 96000.0f;
    float s[4] = { 0, 0, 0, 0 };
    float uPrev = 0.0f;
};

//==============================================================================
// Slow analog drift: band-limited random walk around 0, in -1..1
class Drift
{
public:
    void init (uint32_t seed, float sr, float rateHz) { rng = Rng (seed); fs = sr; coef = std::exp (-kTwoPi * rateHz / sr); }
    float process()
    {
        if (--countdown <= 0) { target = rng.bi(); countdown = (int) (fs * 0.05f); }
        a = target + (a - target) * coef;
        b = a + (b - a) * coef;
        return b;
    }
private:
    Rng rng;
    float fs = 48000.0f, coef = 0.999f, target = 0.0f, a = 0.0f, b = 0.0f;
    int countdown = 0;
};

//==============================================================================
struct Voice
{
    // per-oscillator current note (PARA mode drives each oscillator from a different key)
    std::array<float, 4> oscNote {};     // current (glided) MIDI note per oscillator
    std::array<float, 4> oscTarget {};   // target MIDI note per oscillator
    std::array<Oscillator, 4> osc;
    std::array<Drift, 4> drift;
    LadderFilter filter;
    Envelope fenv, aenv;
    float velocity = 0.8f;
    int   note = -1;                     // the key that owns the voice (-1 = free)
    bool  gateOn = false;
    uint64_t age = 0;                    // for voice stealing
    float detuneCents = 0.0f;            // unison offset / component tolerance
    float pan = 0.0f;                    // -1..1
    float cutoffTol = 1.0f;              // component tolerance on cutoff
    float dcL = 0.0f, dcR = 0.0f;        // DC blocker state
    float dcIn = 0.0f;
    std::array<float, 4> oscDt {};       // control-rate oscillator increments
    float keyOct = 0.0f, velAmp = 1.0f, panL = 0.7071f, panR = 0.7071f;

    bool active() const { return aenv.isActive(); }
};

//==============================================================================
// Drive pedal: pre-emphasis, asymmetric diode clipping, tone (tilt low-pass), level.
class DriveStage
{
public:
    void setSampleRate (float sr) { fs = sr; reset(); }
    void reset() { hp = lp = lp2 = 0.0f; }

    float process (float x, float drive, float tone, float level)
    {
        // pre-emphasis high-pass ~ 720 Hz on the clipped path keeps the low end tight
        const float hpC = std::exp (-kTwoPi * 720.0f / fs);
        hp = x + (hp - x) * hpC;                 // hp holds the low-passed signal
        const float bright = x - hp;
        const float pre = x * 0.35f + bright * 0.65f;

        const float gain = 1.0f + drive * drive * 120.0f;
        float y = pre * gain;
        // asymmetric soft diode pair
        y = y > 0.0f ? fastTanh (y) : fastTanh (y * 0.8f) * 1.08f;
        y = clampf (y, -1.0f, 1.0f);

        // tone: 2-pole low-pass sweeping 900 Hz .. 9 kHz
        const float fc = 900.0f * std::pow (10.0f, tone);
        const float c = std::exp (-kTwoPi * fc / fs);
        lp  = y   + (lp  - y)   * c;
        lp2 = lp  + (lp2 - lp)  * c;
        return lp2 * (0.25f + level * 1.2f);
    }

private:
    float fs = 96000.0f, hp = 0.0f, lp = 0.0f, lp2 = 0.0f;
};

//==============================================================================
// Bucket-brigade style stereo chorus: two modulated delay taps, band-limited (BBD clock lowpass) and
// gently compressed/saturated like an analog companded delay line.
class Chorus
{
public:
    void prepare (float sr)
    {
        fs = sr;
        buf.assign ((size_t) (sr * 0.05f) + 4, 0.0f);
        bufR.assign (buf.size(), 0.0f);
        w = 0;
        phase = 0.0f;
    }

    void process (float* L, float* R, int n, int mode, float mix)
    {
        if (mode == 0 || buf.empty()) return;

        // rate (Hz), depth (ms), centre delay (ms)
        float rate = 0.5f, depth = 1.9f, centre = 7.0f;
        if (mode == 2) { rate = 0.83f; depth = 2.4f; centre = 6.0f; }
        if (mode == 3) { rate = 1.0f;  depth = 1.2f; centre = 5.0f; }   // fast and shallow, both "buttons"

        const int size = (int) buf.size();
        const float lpC = std::exp (-kTwoPi * 9000.0f / fs);
        const float wet = clampf (mix, 0.0f, 1.0f);

        for (int i = 0; i < n; ++i)
        {
            const float inMono = 0.5f * (L[i] + R[i]);
            // input anti-alias (BBD clock) low-pass
            inLp = inMono + (inLp - inMono) * lpC;
            buf[(size_t) w] = fastTanh (inLp * 1.1f) / 1.1f;

            phase += rate / fs;
            if (phase >= 1.0f) phase -= 1.0f;
            const float tri = 4.0f * std::abs (phase - 0.5f) - 1.0f;          // -1..1
            float tri2 = 0.0f;
            if (mode == 3) { float p2 = phase * 1.63f; p2 -= std::floor (p2); tri2 = (4.0f * std::abs (p2 - 0.5f) - 1.0f) * 0.4f; }

            const float dL = (centre + depth * (tri + tri2)) * 0.001f * fs;
            const float dR = (centre - depth * (tri - tri2)) * 0.001f * fs;

            const float yL = read ((float) w - dL, size);
            const float yR = read ((float) w - dR, size);
            outLpL = yL + (outLpL - yL) * lpC;
            outLpR = yR + (outLpR - yR) * lpC;

            L[i] = L[i] * (1.0f - 0.5f * wet) + outLpL * wet * 0.9f;
            R[i] = R[i] * (1.0f - 0.5f * wet) + outLpR * wet * 0.9f;

            if (++w >= size) w = 0;
        }
    }

private:
    float read (float pos, int size) const
    {
        while (pos < 0.0f) pos += (float) size;
        const int i0 = (int) pos;
        const float f = pos - (float) i0;
        const int im1 = (i0 - 1 + size) % size, i1 = (i0 + 1) % size, i2 = (i0 + 2) % size;
        const float y0 = buf[(size_t) im1], y1 = buf[(size_t) (i0 % size)], y2 = buf[(size_t) i1], y3 = buf[(size_t) i2];
        // cubic Hermite
        const float c0 = y1, c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + c0;
    }

    float fs = 48000.0f;
    std::vector<float> buf, bufR;
    int w = 0;
    float phase = 0.0f, inLp = 0.0f, outLpL = 0.0f, outLpR = 0.0f;
};

//==============================================================================
class Engine
{
public:
    static constexpr int kMaxVoices = 8;

    // osRate = internal (oversampled) rate, hostRate = plugin rate
    void prepare (double hostRate, int oversampleFactor)
    {
        hostFs = (float) hostRate;
        os = std::max (1, oversampleFactor);
        fs = hostFs * (float) os;

        for (int v = 0; v < kMaxVoices; ++v)
        {
            auto& voice = voices[(size_t) v];
            voice.filter.setSampleRate (fs);
            voice.filter.reset();
            voice.fenv.setSampleRate (fs);
            voice.aenv.setSampleRate (fs);
            voice.fenv.kill();
            voice.aenv.kill();
            voice.note = -1;
            voice.gateOn = false;
            for (int o = 0; o < 4; ++o)
            {
                voice.drift[(size_t) o].init (0x9e3779b9u * (uint32_t) (v * 4 + o + 1), fs / (float) kCtrl, 0.35f + 0.1f * (float) o);
                voice.osc[(size_t) o].setPhase (rng.uni());
            }
            // fixed per-voice "component tolerance": a few cents and a few percent of cutoff
            tolerance[(size_t) v] = rng.bi();
            cutoffTolerance[(size_t) v] = rng.bi();
        }

        for (auto& d : distStage) d.setSampleRate (fs);
        chorus.prepare (hostFs);
        noteStackSize = 0;
        coefficientsValid = false;
        smoothedCutoff = params.cutoffHz;
        lfoPhase = 0.0f;
        updateCoefficients();
    }

    void setParams (const Params& p)
    {
        const Params old = params;
        params = p;
        if (old.mode != params.mode) allNotesOff (true);
        // envelope coefficients need exp(); only recompute them when an envelope or the voice layout changed
        if (! coefficientsValid
            || old.fA != p.fA || old.fD != p.fD || old.fS != p.fS || old.fR != p.fR
            || old.aA != p.aA || old.aD != p.aD || old.aS != p.aS || old.aR != p.aR
            || old.mode != p.mode || old.uniDetune != p.uniDetune || old.width != p.width)
        {
            updateCoefficients();
            coefficientsValid = true;
        }
    }

    const Params& getParams() const { return params; }

    //--------------------------------------------------------------------------
    void noteOn (int note, float velocity)
    {
        pushNote (note, velocity);
        const auto mode = (Mode) params.mode;

        if (mode == Mode::Poly)
        {
            auto& v = allocateVoice (note);
            const bool wasPlaying = v.active() && v.note >= 0;
            startVoice (v, note, velocity, wasPlaying);
        }
        else if (mode == Mode::Mono || mode == Mode::Unison)
        {
            const bool overlap = noteStackSize > 1;
            const int count = mode == Mode::Unison ? 4 : 1;
            for (int i = 0; i < count; ++i)
            {
                auto& v = voices[(size_t) i];
                const bool glide = params.glideSec > 0.0005f && (! params.legato || overlap) && v.active();
                setVoiceNote (v, (float) note, ! glide);
                v.note = note;
                v.velocity = velocity;
                v.gateOn = true;
                const bool retrig = ! (params.legato && overlap);
                v.fenv.gate (true, retrig);
                v.aenv.gate (true, retrig);
            }
            configureUnison();
        }
        else // Para
        {
            auto& v = voices[0];
            const bool overlap = noteStackSize > 1;
            assignParaNotes (overlap);
            v.note = note;
            v.velocity = velocity;
            v.gateOn = true;
            const bool retrig = ! (params.legato && overlap);
            v.fenv.gate (true, retrig);
            v.aenv.gate (true, retrig);
        }
    }

    void noteOff (int note)
    {
        removeNote (note);
        const auto mode = (Mode) params.mode;

        if (sustainDown) { sustained[(size_t) (note & 127)] = true; if (mode == Mode::Poly) return; }

        if (mode == Mode::Poly)
        {
            for (auto& v : voices)
                if (v.note == note && v.gateOn) releaseVoice (v);
        }
        else if (mode == Mode::Mono || mode == Mode::Unison)
        {
            if (noteStackSize > 0)
            {
                // fall back to the previous held key
                const int prev = noteStack[(size_t) (noteStackSize - 1)];
                const int count = mode == Mode::Unison ? 4 : 1;
                for (int i = 0; i < count; ++i)
                {
                    auto& v = voices[(size_t) i];
                    setVoiceNote (v, (float) prev, params.glideSec <= 0.0005f);
                    v.note = prev;
                }
            }
            else if (! sustainDown)
            {
                const int count = mode == Mode::Unison ? 4 : 1;
                for (int i = 0; i < count; ++i) releaseVoice (voices[(size_t) i]);
            }
        }
        else // Para
        {
            if (noteStackSize > 0) assignParaNotes (true);
            else if (! sustainDown) releaseVoice (voices[0]);
        }
    }

    void setSustain (bool down)
    {
        sustainDown = down;
        if (! down)
        {
            const auto mode = (Mode) params.mode;
            if (mode == Mode::Poly)
            {
                for (auto& v : voices)
                    if (v.gateOn && v.note >= 0 && sustained[(size_t) v.note] && ! isHeld (v.note))
                        releaseVoice (v);
            }
            else if (noteStackSize == 0)
            {
                const int count = mode == Mode::Unison ? 4 : 1;
                for (int i = 0; i < count; ++i) releaseVoice (voices[(size_t) i]);
            }
            sustained.fill (false);
        }
    }

    void pitchBend (float v)  { bend = clampf (v, -1.0f, 1.0f); }
    void modWheel (float v)   { wheel = clampf (v, 0.0f, 1.0f); }
    void setPressure (float v){ pressure = clampf (v, 0.0f, 1.0f); }

    void allNotesOff (bool hard = false)
    {
        noteStackSize = 0;
        sustained.fill (false);
        for (auto& v : voices)
        {
            if (hard) { v.aenv.kill(); v.fenv.kill(); v.note = -1; }
            else      releaseVoice (v);
            v.gateOn = false;
        }
    }

    //--------------------------------------------------------------------------
    // Render n OVERSAMPLED samples (overwrites L/R).
    // Pitch, glide and drift run at a control rate of 1/kCtrl of the internal rate (~24 kHz);
    // oscillators, filter, envelopes and amplitude run at the full internal rate.
    static constexpr int kCtrl = 8;

    void render (float* L, float* R, int n)
    {
        const auto mode = (Mode) params.mode;
        const int numVoices = mode == Mode::Poly ? kMaxVoices : (mode == Mode::Unison ? 4 : 1);

        const float glideCoef = params.glideSec > 0.0005f ? std::exp (-(float) kCtrl / (params.glideSec * 0.35f * fs)) : 0.0f;
        const float bendSemis = bend * params.bendRange;
        const float baseTune  = params.masterTune / 100.0f + (float) params.transpose;
        const float lfoDepth  = (1.0f - params.wheelDepth) + params.wheelDepth * wheel;
        const float cutoffSmooth = std::exp (-kTwoPi * 60.0f / fs);
        const float analog = params.analog;

        std::array<float, 4> oscGain {};
        std::array<Wave, 4> waves {};
        std::array<float, 4> rangeOffset {};
        float oscSum = 0.0f;
        for (int o = 0; o < 4; ++o)
        {
            oscGain[(size_t) o] = params.osc[(size_t) o].level;
            waves[(size_t) o]   = (Wave) params.osc[(size_t) o].wave;
            const int r = params.osc[(size_t) o].range;
            rangeOffset[(size_t) o] = (r == 0 ? -48.0f : (float) (r - 3) * 12.0f) + params.osc[(size_t) o].tune;
            oscSum += oscGain[(size_t) o];
        }
        oscSum += params.noise * 0.7f;
        const float mixNorm  = 1.0f / std::max (1.0f, 0.55f * oscSum + 0.45f);
        const float preDrive = 1.0f + params.mixDrive * 5.0f;
        const float driveNorm = (1.0f + 0.25f * params.mixDrive) / (0.6f + 0.4f * preDrive);
        const float k = 4.8f * std::pow (clampf (params.reso, 0.0f, 1.0f), 1.2f);   // oscillation starts around 0.86
        const float velFilt = params.velToFilter * 3.0f;
        const float envOct  = params.envAmount * 6.0f;

        int i = 0;
        while (i < n)
        {
            const int len = std::min (kCtrl, n - i);

            // ---- control rate: LFO for pitch, per-voice oscillator increments
            const float lfoCtl = lastLfo;
            const float lfoP = lfoCtl * params.lfoPitch * lfoDepth;
            for (int vi = 0; vi < numVoices; ++vi)
            {
                auto& v = voices[(size_t) vi];
                if (! v.active()) continue;
                const float tol = tolerance[(size_t) vi] * analog * 0.03f + v.detuneCents * 0.01f;
                for (int o = 0; o < 4; ++o)
                {
                    auto& cur = v.oscNote[(size_t) o];
                    const float tgt = v.oscTarget[(size_t) o];
                    cur = tgt + (cur - tgt) * glideCoef;
                    const float dr = v.drift[(size_t) o].process() * analog * 0.09f;     // up to ~ +/- 9 cents
                    const float note = cur + rangeOffset[(size_t) o] + baseTune + bendSemis + lfoP + dr + tol;
                    v.oscDt[(size_t) o] = noteToHz (note) / fs;
                }
                v.keyOct = (v.oscNote[0] - 60.0f) / 12.0f * params.keyTrack
                           + (v.velocity - 0.7f) * velFilt
                           + cutoffTolerance[(size_t) vi] * analog * 0.06f;
                v.velAmp = 1.0f - params.velToAmp * (1.0f - v.velocity);
                v.panL = std::sqrt (0.5f * (1.0f - v.pan));
                v.panR = std::sqrt (0.5f * (1.0f + v.pan));
            }

            // ---- audio rate
            for (int j = 0; j < len; ++j, ++i)
            {
                const float lfo  = nextLfo();
                const float lfoF = lfo * params.lfoFilter * lfoDepth;
                const float pw   = clampf (0.5f + 0.42f * params.lfoPw * lfoDepth * lfo, 0.06f, 0.94f);
                const float trem = 1.0f - params.lfoAmp * lfoDepth * (0.5f + 0.5f * lfo);

                smoothedCutoff = params.cutoffHz + (smoothedCutoff - params.cutoffHz) * cutoffSmooth;
                const float globalOct = std::log2 (std::max (smoothedCutoff, 10.0f) / 261.63f) + lfoF + pressure * params.atFilter;
                const float noiseS = params.noise > 0.0f ? nextNoise() : 0.0f;

                float outL = 0.0f, outR = 0.0f;

                for (int vi = 0; vi < numVoices; ++vi)
                {
                    auto& v = voices[(size_t) vi];
                    if (! v.active()) continue;

                    float mix = 0.0f;
                    for (int o = 0; o < 4; ++o)
                    {
                        // oscillators keep running even when muted so their phases stay free and natural
                        const float y = v.osc[(size_t) o].process (waves[(size_t) o], v.oscDt[(size_t) o], pw);
                        mix += oscGain[(size_t) o] * y;
                    }
                    mix += params.noise * noiseS;
                    mix *= mixNorm;

                    // mixer overdrive (the classic "feed the mixer hot" trick)
                    mix = fastTanh (mix * preDrive) * driveNorm;

                    // DC coupling (pulses with odd widths, asymmetric drive)
                    const float dcOut = mix - v.dcIn + 0.9995f * v.dcL;
                    v.dcIn = mix; v.dcL = dcOut;

                    const float fe = v.fenv.process();
                    const float oct = globalOct + v.keyOct + fe * envOct;
                    const float fc = 261.63f * std::exp2 (clampf (oct, -5.0f, 7.0f));
                    float y = v.filter.process (dcOut, fc, k);

                    const float ae = v.aenv.process();
                    y *= ae * v.velAmp * trem;

                    outL += y * v.panL;
                    outR += y * v.panR;

                    if (! v.aenv.isActive()) { v.note = -1; v.gateOn = false; }
                }

                // drive pedal (oversampled with the voices)
                if (params.distOn)
                {
                    outL = distStage[0].process (outL, params.distDrive, params.distTone, params.distLevel);
                    outR = distStage[1].process (outR, params.distDrive, params.distTone, params.distLevel);
                }

                L[i] = outL;
                R[i] = outR;
            }
        }
    }

    // Host-rate effects after decimation
    void post (float* L, float* R, int n)
    {
        postChorus (L, R, n);
        postOutput (L, R, n);
    }

    // the processor runs its echo / reverb between these two
    void postChorus (float* L, float* R, int n)
    {
        chorus.process (L, R, n, params.chorusMode, params.chorusMix);
    }

    void postOutput (float* L, float* R, int n)
    {
        const float gain = dbToGain (params.volumeDb);
        for (int i = 0; i < n; ++i)
        {
            // gentle safety limiter: transparent below -3 dBFS, round above
            L[i] = softLimit (L[i] * gain);
            R[i] = softLimit (R[i] * gain);
        }
    }

    // UI helpers
    float getNoteLevel (int note) const
    {
        float lvl = 0.0f;
        for (const auto& v : voices)
            if (v.note == note) lvl = std::max (lvl, v.aenv.getValue());
        if ((Mode) params.mode == Mode::Para && voices[0].active())
            for (int i = 0; i < noteStackSize; ++i)
                if (noteStack[(size_t) i] == note) lvl = std::max (lvl, voices[0].aenv.getValue());
        return lvl;
    }

    int activeVoiceCount() const
    {
        int c = 0;
        for (const auto& v : voices) if (v.active()) ++c;
        return c;
    }

    float getLfoValue() const { return lastLfo; }
    float getFilterEnv() const
    {
        float m = 0.0f;
        for (const auto& v : voices) m = std::max (m, v.fenv.getValue());
        return m;
    }
    float getAmpEnv() const
    {
        float m = 0.0f;
        for (const auto& v : voices) m = std::max (m, v.aenv.getValue());
        return m;
    }

private:
    static float softLimit (float x)
    {
        const float t = 0.7f;
        const float a = std::abs (x);
        if (a <= t) return x;
        const float over = (a - t) / (1.0f - t);
        const float y = t + (1.0f - t) * fastTanh (over);
        return x < 0.0f ? -y : y;
    }

    void updateCoefficients()
    {
        for (auto& v : voices)
        {
            v.fenv.set (params.fA, params.fD, params.fS, params.fR);
            v.aenv.set (params.aA, params.aD, params.aS, params.aR);
        }
        configureUnison();
    }

    void configureUnison()
    {
        const auto mode = (Mode) params.mode;
        for (int vi = 0; vi < kMaxVoices; ++vi)
        {
            auto& v = voices[(size_t) vi];
            if (mode == Mode::Unison)
            {
                static const float spread[4] = { -1.0f, 1.0f, -0.36f, 0.36f };
                v.detuneCents = spread[vi % 4] * params.uniDetune * 50.0f;
                v.pan = spread[vi % 4] * params.width;
            }
            else if (mode == Mode::Poly)
            {
                static const float pans[8] = { -0.5f, 0.5f, -0.2f, 0.2f, -0.7f, 0.7f, -0.35f, 0.35f };
                v.detuneCents = 0.0f;
                v.pan = pans[vi] * params.width * 0.6f;
            }
            else
            {
                v.detuneCents = 0.0f;
                v.pan = 0.0f;
            }
        }
    }

    float nextLfo()
    {
        const float dt = params.lfoRateHz / fs;
        lfoPhase += dt;
        bool wrapped = false;
        if (lfoPhase >= 1.0f) { lfoPhase -= 1.0f; wrapped = true; }

        float v = 0.0f;
        switch ((LfoWave) params.lfoWave)
        {
            case LfoWave::Triangle:   v = 4.0f * std::abs (lfoPhase - 0.5f) - 1.0f; break;
            case LfoWave::Square:     v = lfoPhase < 0.5f ? 1.0f : -1.0f; break;
            case LfoWave::Saw:        v = 1.0f - 2.0f * lfoPhase; break;
            case LfoWave::Ramp:       v = 2.0f * lfoPhase - 1.0f; break;
            case LfoWave::SampleHold: if (wrapped) shValue = rng.bi(); v = shValue; break;
            case LfoWave::Smooth:
                if (wrapped) { shPrev = shValue; shValue = rng.bi(); }
                { const float t = lfoPhase; const float s = t * t * (3.0f - 2.0f * t); v = shPrev + (shValue - shPrev) * s; }
                break;
        }
        // de-click square/ramp edges a little
        lfoSmooth = v + (lfoSmooth - v) * lfoSmoothCoef();
        lastLfo = lfoSmooth;
        return lfoSmooth;
    }

    float lfoSmoothCoef() const { return std::exp (-kTwoPi * 1500.0f / fs); }

    float nextNoise()
    {
        const float white = rng.bi();
        if (! params.pinkNoise) return white * 0.8f;
        // Paul Kellet's economy pink filter
        p0 = 0.99765f * p0 + white * 0.0990460f;
        p1 = 0.96300f * p1 + white * 0.2965164f;
        p2 = 0.57000f * p2 + white * 1.0526913f;
        return (p0 + p1 + p2 + white * 0.1848f) * 0.25f;
    }

    //--------------------------------------------------------------------------
    void setVoiceNote (Voice& v, float note, bool jump)
    {
        for (int o = 0; o < 4; ++o)
        {
            v.oscTarget[(size_t) o] = note;
            if (jump) v.oscNote[(size_t) o] = note;
        }
    }

    void startVoice (Voice& v, int note, float velocity, bool wasPlaying)
    {
        const bool glide = params.glideSec > 0.0005f && (! params.legato || (wasPlaying && noteStackSize > 1));
        setVoiceNote (v, (float) note, ! glide || lastPolyNote < 0);
        if (glide && lastPolyNote >= 0 && ! wasPlaying)
            for (auto& n : v.oscNote) n = (float) lastPolyNote;    // glide from the last played key
        v.note = note;
        v.velocity = velocity;
        v.gateOn = true;
        v.age = ++ageCounter;
        v.fenv.gate (true, true);
        v.aenv.gate (true, true);
        lastPolyNote = note;
    }

    void releaseVoice (Voice& v)
    {
        v.gateOn = false;
        v.fenv.gate (false);
        v.aenv.gate (false);
    }

    Voice& allocateVoice (int note)
    {
        // same key re-struck: reuse its voice
        for (auto& v : voices) if (v.note == note && v.active()) { return v; }
        // a free voice
        for (auto& v : voices) if (! v.active()) return v;
        // the oldest released voice
        Voice* best = nullptr;
        for (auto& v : voices)
            if (! v.gateOn && (best == nullptr || v.age < best->age)) best = &v;
        if (best != nullptr) return *best;
        // the oldest playing voice
        best = &voices[0];
        for (auto& v : voices) if (v.age < best->age) best = &v;
        return *best;
    }

    void assignParaNotes (bool allowGlide)
    {
        auto& v = voices[0];
        const int count = std::min (noteStackSize, 4);
        if (count <= 0) return;
        const bool glide = params.glideSec > 0.0005f && (! params.legato || allowGlide);
        // newest notes win; oscillators cycle through the held keys so every oscillator keeps sounding
        for (int o = 0; o < 4; ++o)
        {
            const int idx = noteStackSize - count + (o % count);
            const float n = (float) noteStack[(size_t) idx];
            v.oscTarget[(size_t) o] = n;
            if (! glide || ! v.active()) v.oscNote[(size_t) o] = n;
        }
    }

    void pushNote (int note, float vel)
    {
        removeNote (note);
        if (noteStackSize >= (int) noteStack.size())
        {
            for (int i = 1; i < noteStackSize; ++i) noteStack[(size_t) (i - 1)] = noteStack[(size_t) i];
            --noteStackSize;
        }
        noteStack[(size_t) noteStackSize++] = note;
        (void) vel;
    }

    void removeNote (int note)
    {
        int w = 0;
        for (int i = 0; i < noteStackSize; ++i)
            if (noteStack[(size_t) i] != note) noteStack[(size_t) w++] = noteStack[(size_t) i];
        noteStackSize = w;
    }

    bool isHeld (int note) const
    {
        for (int i = 0; i < noteStackSize; ++i) if (noteStack[(size_t) i] == note) return true;
        return false;
    }

    Params params;
    bool coefficientsValid = false;
    std::array<Voice, kMaxVoices> voices;
    std::array<float, kMaxVoices> tolerance {}, cutoffTolerance {};
    std::array<int, 32> noteStack {};
    int noteStackSize = 0;
    std::array<bool, 128> sustained {};
    bool sustainDown = false;
    int lastPolyNote = -1;
    uint64_t ageCounter = 0;

    std::array<DriveStage, 2> distStage;
    Chorus chorus;
    Rng rng { 0xC0FFEEu };

    float hostFs = 48000.0f, fs = 192000.0f;
    int os = 4;
    float bend = 0.0f, wheel = 0.0f, pressure = 0.0f;
    float smoothedCutoff = 2000.0f;
    float lfoPhase = 0.0f, shValue = 0.0f, shPrev = 0.0f, lfoSmooth = 0.0f, lastLfo = 0.0f;
    float p0 = 0.0f, p1 = 0.0f, p2 = 0.0f;
};

} // namespace vsynth
