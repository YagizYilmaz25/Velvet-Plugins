#pragma once

// Velvet Magma (formerly Velvet 808) - monophonic 808 bass engine.
// Pure C++17 (no JUCE) so the whole signal chain can be tested on its own (see ../Tests).
//
// Signal flow (mono voice):
//   additive oscillator (wave + harmonics + octave layer, band-limited) + click
//   -> 4x linear-phase oversampling -> shaper with 1st-order ADAA -> drive mix
//   -> optional split ("keep sub clean": the LR4 low band stays clean) -> downsample
//   -> DC block -> clean sub blend -> tone low-pass -> low cut -> glue compressor -> output gain
//   -> stereo width (side made only above ~400 Hz, the sub stays mono) -> clipper with ceiling (ADAA)

#include <cmath>
#include <cstdint>
#include <algorithm>
#include <array>
#include <vector>

namespace v808
{

constexpr double kTwoPi = 6.283185307179586;
constexpr double kPi    = 3.141592653589793;

enum class GlideMode  { Legato = 0, Always = 1, Off = 2 };
enum class GlideCurve { Linear = 0, Exponential = 1, SCurve = 2 };
enum class DriveType  { Soft = 0, Tape = 1, Hard = 2, Fold = 3, Tube = 4, Diode = 5, Rectify = 6 };
enum class Wave       { Sine = 0, Warm = 1, Square = 2, Saw = 3, Circuit = 4 };

constexpr int kNumDriveTypes = 7;
constexpr int kNumWaves = 5;
constexpr int kMaxHarmonics = 40;

struct Params
{
    // --- 1.x parameters
    float tune = 0.0f;          // semitones
    float fine = 0.0f;          // cents
    float glideMs = 120.0f;
    GlideMode glideMode = GlideMode::Legato;
    float bendRange = 12.0f;    // semitones
    float punch = 6.0f;         // semitones the pitch starts above the note
    float punchMs = 45.0f;      // pitch-drop time constant
    float click = 0.12f;        // 0..1
    float attackMs = 1.0f;
    float decayMs = 3000.0f;    // time to fall 60 dB towards sustain
    float sustain = 0.0f;       // 0..1
    float releaseMs = 250.0f;
    float drop = 0.0f;          // semitones the pitch falls over the decay ("tail drop")
    float velocity = 0.3f;      // velocity -> level, 0..1
    // --- 2.0 parameters (their defaults give the 1.x sound)
    Wave wave = Wave::Sine;
    float harmonics = 0.0f;     // 0..1: partials 2..5 (-12/-18/-20/-24 dB at full)
    float octave = 0.0f;        // 0..1: octave-up copy of the wave (-6 dB at full)
    float sigh = 0.0f;          // semitones of the slow second pitch stage
    float sighMs = 250.0f;      // time the sigh takes (about 95 %)
    GlideCurve glideCurve = GlideCurve::Linear;
    bool glideConstantRate = false; // false: glide time per slide, true: glide time per octave
    float velPunch = 0.0f;      // 0..1: soft notes get less punch
};

struct FxParams
{
    DriveType driveType = DriveType::Soft;
    float drive = 0.25f;        // 0..1
    float toneHz = 12000.0f;
    float sub = 0.3f;           // 0..1 clean sub blend
    float outputDb = 0.0f;
    // 2.0
    bool keepSubClean = false;  // split mode
    float xoverHz = 100.0f;
    float driveMix = 1.0f;      // 0..1
    float velDrive = 0.0f;      // 0..1
    float width = 0.0f;         // 0..1
    float glue = 0.0f;          // 0..1
    float clip = 0.0f;          // 0..1 -> 0..+12 dB into the clipper
    float ceilingDb = -0.3f;
    int lowCut = 0;             // 0 off, 1: 20 Hz, 2: 25 Hz, 3: 30 Hz
};

//==============================================================================
// Shapers. Each type has a pre-gain (u = x * pre) and a curve f(u) with antiderivative F(u).
namespace shaper
{
    constexpr double kTapeBias = 0.35;

    inline double logCosh (double x)
    {
        const double a = std::abs (x);
        return a + std::log1p (std::exp (-2.0 * a)) - 0.6931471805599453;
    }

    inline double pre (DriveType t, double g)
    {
        if (t == DriveType::Fold) return (1.0 + (g - 1.0) * 0.2) * 1.5707963267948966;
        return g;
    }

    inline double f (DriveType t, double u)
    {
        switch (t)
        {
            case DriveType::Tape:    return std::tanh (u + kTapeBias) - std::tanh (kTapeBias);
            case DriveType::Hard:    return std::clamp (u, -1.0, 1.0);
            case DriveType::Fold:    return std::sin (u);
            case DriveType::Tube:    return u >= 0.0 ? std::tanh (u) : std::tanh (0.55 * u) / 0.55 * 0.8;
            case DriveType::Diode:   return u >= 0.0 ? 1.0 - std::exp (-u) : (std::exp (0.6 * u) - 1.0) / 0.6;
            case DriveType::Rectify: { const double t0 = std::tanh (u); return 0.6 * t0 + 0.8 * std::abs (t0); }
            case DriveType::Soft:
            default:                 return std::tanh (u);
        }
    }

    inline double F (DriveType t, double u)
    {
        switch (t)
        {
            case DriveType::Tape:    return logCosh (u + kTapeBias) - u * std::tanh (kTapeBias);
            case DriveType::Hard:    return std::abs (u) <= 1.0 ? 0.5 * u * u : std::abs (u) - 0.5;
            case DriveType::Fold:    return -std::cos (u);
            case DriveType::Tube:    return u >= 0.0 ? logCosh (u) : 0.8 / (0.55 * 0.55) * logCosh (0.55 * u);
            case DriveType::Diode:   return u >= 0.0 ? u + std::exp (-u) - 1.0
                                                     : (std::exp (0.6 * u) - 1.0) / 0.36 - u / 0.6;
            case DriveType::Rectify: { const double lc = logCosh (u); return 0.6 * lc + 0.8 * (u >= 0.0 ? lc : -lc); }
            case DriveType::Soft:
            default:                 return logCosh (u);
        }
    }
}

// Plain (non-ADAA) shaper, as in 1.x: used by the UI curve and the make-up table.
inline float shape (DriveType type, float x, float g)
{
    return (float) shaper::f (type, (double) x * shaper::pre (type, g));
}

// Input gain for a drive amount 0..1 (0 .. 36 dB, more of the range in the musical lower half)
inline float driveGain (float drive) { return std::pow (10.0f, (36.0f * std::pow (std::max (0.0f, drive), 0.7f)) / 20.0f); }

// RMS make-up so that the distorted sine is as loud as the clean one (amplitude 'amp')
inline float makeupGain (DriveType type, float drive, float amp)
{
    const float g = driveGain (drive);
    double clean = 0.0, dist = 0.0, mean = 0.0;
    constexpr int n = 256;
    std::array<float, n> y {};
    for (int i = 0; i < n; ++i)
    {
        const float x = amp * (float) std::sin (kTwoPi * (i + 0.5) / n);
        y[(size_t) i] = shape (type, x, g);
        mean += y[(size_t) i];
        clean += (double) x * x;
    }
    mean /= n;
    for (int i = 0; i < n; ++i)
        dist += (y[(size_t) i] - mean) * (y[(size_t) i] - mean);
    if (dist < 1e-12) return 1.0f;
    return (float) std::sqrt (clean / dist);
}

// Make-up gain table (per type, 129 drive steps), built once.
class MakeupTable
{
public:
    static const MakeupTable& get() { static const MakeupTable t; return t; }
    float lookup (DriveType type, float drive) const
    {
        const float pos = std::clamp (drive, 0.0f, 1.0f) * (float) (kSteps - 1);
        const int i = std::min (kSteps - 2, (int) pos);
        const float fr = pos - (float) i;
        const auto& row = table[(size_t) type];
        return row[(size_t) i] + (row[(size_t) i + 1] - row[(size_t) i]) * fr;
    }
private:
    static constexpr int kSteps = 129;
    MakeupTable()
    {
        for (int t = 0; t < kNumDriveTypes; ++t)
            for (int i = 0; i < kSteps; ++i)
                table[(size_t) t][(size_t) i] = makeupGain ((DriveType) t, (float) i / (float) (kSteps - 1), 0.5f);
    }
    std::array<std::array<float, kSteps>, kNumDriveTypes> table {};
};

// First-order antiderivative anti-aliasing (ADAA) around one shaper type.
struct AdaaShaper
{
    DriveType type = DriveType::Soft;
    double uPrev = 0.0, fPrev = 0.0;

    void reset (DriveType t) { type = t; uPrev = 0.0; fPrev = shaper::F (t, 0.0); }

    // start from the previous input sample (for the crossfade between two types)
    void takeOver (DriveType t, double xPrev, double g)
    {
        type = t;
        uPrev = xPrev * shaper::pre (t, g);
        fPrev = shaper::F (t, uPrev);
    }

    double process (double x, double g)
    {
        const double u = x * shaper::pre (type, g);
        const double Fu = shaper::F (type, u);
        const double du = u - uPrev;
        const double y = std::abs (du) > 1.0e-6 ? (Fu - fPrev) / du
                                                : shaper::f (type, 0.5 * (u + uPrev));
        uPrev = u;
        fPrev = Fu;
        return y;
    }
};

//==============================================================================
// Linear-phase half-band FIR (Kaiser window). Taps: the centre c (even) = 0.5 and the odd offsets.
class Halfband
{
public:
    void design (int centre, double beta)
    {
        c = centre;
        odd.assign ((size_t) c, 0.0f);    // tap n = 2j+1 (j = 0..c-1)
        double sum = 0.0;
        std::vector<double> h ((size_t) c);
        for (int j = 0; j < c; ++j)
        {
            const int n = 2 * j + 1;
            const double k = (double) (n - c);
            const double sinc = std::sin (kPi * k * 0.5) / (kPi * k * 0.5);
            const double r = k / (double) c;
            const double w = besselI0 (beta * std::sqrt (std::max (0.0, 1.0 - r * r))) / besselI0 (beta);
            h[(size_t) j] = 0.5 * sinc * w;
            sum += h[(size_t) j];
        }
        for (int j = 0; j < c; ++j)
            odd[(size_t) j] = (float) (h[(size_t) j] * 0.5 / sum);   // odd taps sum to 0.5 (DC gain 1)
        upHist.assign ((size_t) (2 * c), 0.0f);
        dnHist.assign ((size_t) (2 * (2 * c + 1)), 0.0f);
        reset();
    }

    void reset()
    {
        std::fill (upHist.begin(), upHist.end(), 0.0f);
        std::fill (dnHist.begin(), dnHist.end(), 0.0f);
        upPos = dnPos = 0;
    }

    // one input sample -> two output samples (at twice the rate); latency c/2 input samples
    void up (float x, float& y0, float& y1)
    {
        upPos = (upPos == 0 ? c : upPos) - 1;
        upHist[(size_t) upPos] = upHist[(size_t) (upPos + c)] = x;
        const float* hx = upHist.data() + upPos;     // hx[i] = x[m - i], i = 0..c-1
        y0 = hx[c / 2];                              // the centre-tap branch is a pure delay
        float acc = 0.0f;
        for (int j = 0; j < c; ++j) acc += odd[(size_t) j] * hx[j];
        y1 = 2.0f * acc;
    }

    // two input samples (x0 then x1) -> one output sample; latency c input samples
    float down (float x0, float x1)
    {
        push (x0);
        const float* hx = dnHist.data() + dnPos;      // hx[i] = x[2m - i], i = 0..2c
        float acc = 0.5f * hx[c];
        for (int j = 0; j < c; ++j) acc += odd[(size_t) j] * hx[2 * j + 1];
        push (x1);
        return acc;
    }

    const std::vector<float>& oddTaps() const { return odd; }

private:
    void push (float x)
    {
        const int len = 2 * c + 1;
        dnPos = (dnPos == 0 ? len : dnPos) - 1;
        dnHist[(size_t) dnPos] = dnHist[(size_t) (dnPos + len)] = x;
    }

    static double besselI0 (double x)
    {
        double sum = 1.0, term = 1.0;
        for (int k = 1; k < 80; ++k)
        {
            term *= (x / (2.0 * k)) * (x / (2.0 * k));
            sum += term;
            if (term < 1.0e-15 * sum) break;
        }
        return sum;
    }

    int c = 0;
    std::vector<float> odd, upHist, dnHist;
    int upPos = 0, dnPos = 0;
};

// 4x up/down sampler for one channel. Latency (base-rate samples) = c1 + c2 / 2.
class Oversampler4x
{
public:
    static constexpr int kC1 = 32, kC2 = 12;
    static constexpr int latency() { return kC1 + kC2 / 2; }

    Oversampler4x() { s1u.design (kC1, 8.6); s1d.design (kC1, 8.6); s2u.design (kC2, 8.6); s2d.design (kC2, 8.6); }
    void reset() { s1u.reset(); s1d.reset(); s2u.reset(); s2d.reset(); }

    void up (float x, float* y4)
    {
        float a, b;
        s1u.up (x, a, b);
        s2u.up (a, y4[0], y4[1]);
        s2u.up (b, y4[2], y4[3]);
    }

    float down (const float* x4)
    {
        const float a = s2d.down (x4[0], x4[1]);
        const float b = s2d.down (x4[2], x4[3]);
        return s1d.down (a, b);
    }

private:
    Halfband s1u, s1d, s2u, s2d;
};

//==============================================================================
// Topology-preserving state-variable filter (double precision: stable at low cutoffs and at 768 kHz).
struct Svf
{
    double g = 0.0, k = 1.4142135623730951, a1 = 1.0, a2 = 0.0, a3 = 0.0, ic1 = 0.0, ic2 = 0.0;
    void set (double hz, double q, double sr)
    {
        hz = std::clamp (hz, 1.0, 0.49 * sr);
        g = std::tan (kPi * hz / sr);
        k = 1.0 / q;
        a1 = 1.0 / (1.0 + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
    void reset() { ic1 = ic2 = 0.0; }
    inline void tick (double v0, double& lp, double& bp)
    {
        const double v3 = v0 - ic2;
        const double v1 = a1 * ic1 + a2 * v3;
        const double v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0 * v1 - ic1;
        ic2 = 2.0 * v2 - ic2;
        lp = v2; bp = v1;
    }
    inline double lowpass (double x)  { double lp, bp; tick (x, lp, bp); return lp; }
    inline double highpass (double x) { double lp, bp; tick (x, lp, bp); return x - k * bp - lp; }
    inline double allpass (double x)  { double lp, bp; tick (x, lp, bp); return x - 2.0 * k * bp; }
};

// One-pole DC blocker (as in 1.x)
struct DcBlocker
{
    float a = 0.0f, x1 = 0.0f, y1 = 0.0f;
    void prepare (double sr, float hz = 5.0f) { a = (float) std::exp (-kTwoPi * hz / sr); x1 = y1 = 0.0f; }
    float process (float x) { const float y = x - x1 + a * y1; x1 = x; y1 = y; return y; }
};

// 2-pole low-pass of the 1.x tone control (kept for the identical response)
struct SvfLowpass
{
    double sr = 44100.0;
    float g = 0.0f, k = 1.41421356f, ic1 = 0.0f, ic2 = 0.0f;
    void prepare (double s) { sr = s; ic1 = ic2 = 0.0f; }
    void setCutoff (float hz)
    {
        hz = std::clamp (hz, 20.0f, (float) (0.45 * sr));
        g = (float) std::tan (kPi * hz / sr);
    }
    float process (float v0)
    {
        const float a1 = 1.0f / (1.0f + g * (g + k));
        const float a2 = g * a1;
        const float a3 = g * a2;
        const float v3 = v0 - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        return v2;
    }
};

// Soft clipper with a ceiling: linear up to 90 % of the ceiling, then a tanh knee; 1st-order ADAA.
struct Clipper
{
    static constexpr double kKnee = 0.9;
    double vPrev = 0.0, fPrev = 0.0;
    void reset() { vPrev = 0.0; fPrev = 0.0; }

    static double f (double v)
    {
        const double a = std::abs (v);
        if (a <= kKnee) return v;
        const double r = 1.0 - kKnee;
        const double y = kKnee + r * std::tanh ((a - kKnee) / r);
        return v < 0.0 ? -y : y;
    }
    static double F (double v)
    {
        const double a = std::abs (v);
        if (a <= kKnee) return 0.5 * v * v;
        const double r = 1.0 - kKnee;
        return 0.5 * kKnee * kKnee + kKnee * (a - kKnee) + r * r * shaper::logCosh ((a - kKnee) / r);
    }

    float process (float x, float ceiling)
    {
        const double v = (double) x / ceiling;
        const double Fv = F (v);
        const double dv = v - vPrev;
        const double y = std::abs (dv) > 1.0e-7 ? (Fv - fPrev) / dv : f (0.5 * (v + vPrev));
        vPrev = v; fPrev = Fv;
        return (float) (y * ceiling);
    }
};

inline float dbToGain (float db) { return std::pow (10.0f, db * 0.05f); }

//==============================================================================
class Voice
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        smoothCoef = (float) (1.0 - std::exp (-1.0 / (0.010 * sr)));
        buildTable();
        harmCur = harmTarget;
        reset();
    }

    void reset()
    {
        numHeld = 0;
        stage = Stage::Idle;
        level = 0.0f;
        phase = 0.0;
        pitch = target = glideStart = 36.0f;
        glideLen = 0.0f; glidePos = 0.0f;
        punchEnv = 0.0f;
        clickEnv = 0.0f;
        dropEnv = 0.0f;
        sighEnv = 0.0f;
        circEnv = 0.0f; circStrike = 0.0f;
        sustainPedal = false;
        noise = 0x12345678u;
        clickHp = clickPrev = 0.0f;
        ghostLeft = 0;
        lastGain = 0.0f;
        noteVel = 1.0f;
    }

    void setParams (const Params& p)
    {
        const bool tableChange = p.wave != prm.wave || std::abs (p.harmonics - prm.harmonics) > 0.0f
                              || std::abs (p.octave - prm.octave) > 0.0f || ! tableBuilt;
        prm = p;
        if (tableChange) buildTable();
    }
    void setPitchBend (float norm) { bend = std::clamp (norm, -1.0f, 1.0f); } // -1..1

    void noteOn (int note, float vel01)
    {
        const bool wasHeld = numHeld > 0;
        removeHeld (note);
        if (numHeld < (int) held.size())
            held[(size_t) numHeld++] = { note, vel01 };

        const bool audible = stage != Stage::Idle && level > 1.0e-4f;
        const bool legato = wasHeld && stage != Stage::Release && stage != Stage::Idle;

        switch (prm.glideMode)
        {
            case GlideMode::Legato:
                if (legato) { glideTo ((float) note); return; }   // slide, no retrigger (trap slide)
                jumpTo ((float) note);
                break;
            case GlideMode::Always:
                if (audible) glideTo ((float) note); else jumpTo ((float) note);
                break;
            case GlideMode::Off:
            default:
                jumpTo ((float) note);
                break;
        }

        trigger (vel01, audible);
    }

    void noteOff (int note)
    {
        if (numHeld == 0) return;
        const bool wasTop = held[(size_t) numHeld - 1].note == note;
        removeHeld (note);

        if (! wasTop) return;

        if (numHeld > 0)
        {
            // go back to the previous held key (no retrigger)
            const float prev = (float) held[(size_t) numHeld - 1].note;
            if (prm.glideMode == GlideMode::Off) jumpTo (prev); else glideTo (prev);
            return;
        }

        if (! sustainPedal)
            release();
    }

    void setSustainPedal (bool down)
    {
        sustainPedal = down;
        if (! down && numHeld == 0 && stage != Stage::Idle && stage != Stage::Release)
            release();
    }

    void allNotesOff()
    {
        numHeld = 0;
        sustainPedal = false;
        if (stage != Stage::Idle) release();
    }

    // Renders the full oscillator (osc), the clean fundamental only (fund) and the click (clk).
    void render (float* osc, float* fund, float* clk, int n, float amp)
    {
        const double inv = 1.0 / sr;
        const float punchCoef  = (float) std::exp (-1.0 / (std::max (1.0f, prm.punchMs) * 0.001 * sr));
        const float clickCoef  = (float) std::exp (-1.0 / (0.0025 * sr));
        const float decayCoef  = (float) std::exp (-6.9078 / (std::max (5.0f, prm.decayMs) * 0.001 * sr));
        const float relCoef    = (float) std::exp (-6.9078 / (std::max (5.0f, prm.releaseMs) * 0.001 * sr));
        const float dropCoef   = (float) std::exp (-1.0 / (std::max (50.0f, prm.decayMs) * 0.3 * 0.001 * sr));
        const float sighCoef   = (float) std::exp (-3.0 / (std::max (10.0f, prm.sighMs) * 0.001 * sr));
        const float circCoef   = (float) std::exp (-1.0 / (0.120 * sr));
        const float strikeCoef = (float) std::exp (-1.0 / (0.0025 * sr));
        const float attackStep = (float) (1.0 / (std::max (0.3f, prm.attackMs) * 0.001 * sr));
        const float tuneOffset = prm.tune + prm.fine * 0.01f;
        const float bendSemi   = bend * prm.bendRange;
        const float sus        = std::clamp (prm.sustain, 0.0f, 1.0f);
        const bool circuit     = prm.wave == Wave::Circuit;

        // is the harmonic table still moving towards its target? (smooth wave/harmonics changes)
        bool moving = false;
        for (int k = 0; k < kMaxHarmonics; ++k)
            if (std::abs (harmCur[(size_t) k] - harmTarget[(size_t) k]) > 1.0e-6f) { moving = true; break; }
        if (! moving) harmCur = harmTarget;

        for (int i = 0; i < n; ++i)
        {
            if (moving)
                for (int k = 1; k < kMaxHarmonics; ++k)
                    harmCur[(size_t) k] += (harmTarget[(size_t) k] - harmCur[(size_t) k]) * smoothCoef;

            // envelope
            switch (stage)
            {
                case Stage::Attack:
                    level += attackStep;
                    if (level >= 1.0f) { level = 1.0f; stage = Stage::Decay; }
                    break;
                case Stage::Decay:
                    level = sus + (level - sus) * decayCoef;
                    if (sus <= 0.0f && level < 1.0e-5f) { level = 0.0f; stage = Stage::Idle; }
                    break;
                case Stage::Release:
                    level *= relCoef;
                    if (level < 1.0e-5f) { level = 0.0f; stage = Stage::Idle; }
                    break;
                case Stage::Idle:
                default:
                    break;
            }

            // glide
            if (glideLen > 0.0f)
            {
                glidePos += 1.0f;
                const float u = glidePos / glideLen;
                if (u >= 1.0f) { pitch = target; glideLen = 0.0f; }
                else           pitch = glideStart + (target - glideStart) * glideShape (u);
            }

            punchEnv *= punchCoef;
            dropEnv  *= dropCoef;
            sighEnv  *= sighCoef;
            circEnv  *= circCoef;
            circStrike *= strikeCoef;

            float semis = pitch + tuneOffset + bendSemi + punchAmt * punchEnv - prm.drop * (1.0f - dropEnv)
                        + prm.sigh * sighEnv;
            if (circuit) semis += 12.0f * circStrike + 0.45f * circEnv;
            const double hz = std::clamp (440.0 * std::exp2 ((semis - 69.0) / 12.0), 5.0, 0.45 * sr);
            curHz = (float) hz;

            float ghost = 0.0f, ghostFund = 0.0f;
            if (ghostLeft > 0)
            {
                ghostPhase += ghostInc;
                if (ghostPhase >= 1.0) ghostPhase -= 1.0;
                const float f = (float) ghostLeft / (float) ghostTotal;     // 1 -> 0
                const float fade = 0.5f - 0.5f * std::cos (3.14159265f * f);
                float gf = 0.0f;
                const float gs = oscSample (ghostPhase, ghostHz, ghostCirc, gf);
                ghost = ghostGain * fade * gs;
                ghostFund = ghostGain * fade * gf;
                --ghostLeft;
            }

            if (stage == Stage::Idle)
            {
                osc[i] = ghost;
                fund[i] = ghostFund;
                clk[i] = 0.0f;
                lastGain = 0.0f;
                continue;
            }

            phase += hz * inv;
            if (phase >= 1.0) phase -= 1.0;

            const float g = amp * velGain * level;
            lastGain = g;
            float f1 = 0.0f;
            const float s = oscSample (phase, curHz, circuit ? circEnv : 0.0f, f1);
            osc[i] = g * s + ghost;
            fund[i] = g * f1 + ghostFund;

            // click: high-passed noise + a short 1.8 kHz blip
            if (clickEnv > 1.0e-5f)
            {
                noise = noise * 1664525u + 1013904223u;
                const float wn = (float) (int32_t) noise * (1.0f / 2147483648.0f);
                clickHp = 0.6f * (clickHp + wn - clickPrev);
                clickPrev = wn;
                clickPhase += 1800.0 * inv;
                if (clickPhase >= 1.0) clickPhase -= 1.0;
                clk[i] = amp * clickAmt * clickEnv * (0.7f * clickHp + 0.8f * (float) std::sin (kTwoPi * clickPhase));
                clickEnv *= clickCoef;
            }
            else
            {
                clk[i] = 0.0f;
            }
        }
    }

    bool isActive() const { return stage != Stage::Idle; }
    float getLevel() const { return stage == Stage::Idle ? 0.0f : level * velGain; }
    float getPitch() const { return pitch; }              // MIDI note (glide position)
    float getHz() const { return curHz; }
    float getNoteVelocity() const { return noteVel; }
    int   getHeldNote() const { return numHeld > 0 ? held[(size_t) numHeld - 1].note : -1; }
    bool  isGliding() const { return glideLen > 0.0f; }

    // the waveform's harmonic amplitudes (index 0 = fundamental = 1), before the harmonics/octave knobs
    static std::array<float, kMaxHarmonics> waveTable (Wave w)
    {
        std::array<float, kMaxHarmonics> a {};
        a[0] = 1.0f;
        const auto sigma = [] (int k) { const double x = kPi * k / (kMaxHarmonics + 1); return (float) (std::sin (x) / x); };
        for (int k = 2; k <= kMaxHarmonics; ++k)
        {
            float v = 0.0f;
            switch (w)
            {
                case Wave::Warm:
                    if (k % 2 == 1) v = (float) ((((k - 1) / 2) % 2 == 0 ? 1.0 : -1.0) / std::pow ((double) k, 2.4));
                    else if (k == 2) v = 0.15f;
                    else if (k == 4) v = 0.03f;
                    break;
                case Wave::Square: if (k % 2 == 1) v = sigma (k) / (float) k; break;
                case Wave::Saw:    v = sigma (k) / (float) k; break;
                case Wave::Sine:
                case Wave::Circuit:
                default: break;
            }
            a[(size_t) k - 1] = v;
        }
        return a;
    }

    // the full harmonic table for a set of parameters (wave + harmonics + octave layer)
    static std::array<float, kMaxHarmonics> harmonicTable (const Params& p)
    {
        auto a = waveTable (p.wave);
        const auto base = a;
        const float h = std::clamp (p.harmonics, 0.0f, 1.0f);
        const float partial[4] = { 0.2512f, 0.1259f, 0.1000f, 0.0631f };   // -12, -18, -20, -24 dB
        for (int k = 0; k < 4; ++k) a[(size_t) k + 1] += h * partial[k];
        const float o = std::clamp (p.octave, 0.0f, 1.0f);
        for (int k = 1; 2 * k <= kMaxHarmonics; ++k) a[(size_t) (2 * k - 1)] += 0.5f * o * base[(size_t) k - 1];
        return a;
    }

private:
    enum class Stage { Idle, Attack, Decay, Release };
    struct Held { int note; float vel; };

    void buildTable()
    {
        harmTarget = harmonicTable (prm);
        tableBuilt = true;
    }

    // Additive, band-limited oscillator (sine recurrence). Returns the full wave; f1 = the fundamental.
    float oscSample (double ph, float hz, float circ, float& f1) const
    {
        const double th = kTwoPi * ph;
        const double s1 = std::sin (th);
        f1 = (float) s1;
        const int kMax = std::min (kMaxHarmonics, (int) (0.45 * sr / std::max (1.0f, hz)));
        if (kMax < 2) return (float) s1;

        const double c2 = 2.0 * std::cos (th);
        const double fadeEnd = 0.45 * sr, fadeLen = 0.07 * sr;
        double sPrev = 0.0, sCur = s1, sum = s1;
        for (int k = 2; k <= kMax; ++k)
        {
            const double sNext = c2 * sCur - sPrev;
            sPrev = sCur; sCur = sNext;
            double a = harmCur[(size_t) k - 1];
            if (circ > 0.0f) { if (k == 2) a += 0.2 * circ; else if (k == 3) a += 0.1 * circ; }
            if (std::abs (a) < 1.0e-12) continue;
            const double fk = (double) k * hz;
            const double w = fk > fadeEnd - fadeLen ? std::clamp ((fadeEnd - fk) / fadeLen, 0.0, 1.0) : 1.0;
            sum += a * w * sCur;
        }
        return (float) sum;
    }

    float glideShape (float u) const
    {
        switch (prm.glideCurve)
        {
            case GlideCurve::Exponential: return (1.0f - std::exp (-4.6f * u)) / (1.0f - std::exp (-4.6f));
            case GlideCurve::SCurve:      return u * u * (3.0f - 2.0f * u);
            case GlideCurve::Linear:
            default:                      return u;
        }
    }

    void removeHeld (int note)
    {
        int w = 0;
        for (int r = 0; r < numHeld; ++r)
            if (held[(size_t) r].note != note) held[(size_t) w++] = held[(size_t) r];
        numHeld = w;
    }

    void glideTo (float note)
    {
        target = note;
        float ms = std::max (0.0f, prm.glideMs);
        if (prm.glideConstantRate) ms *= std::abs (target - pitch) / 12.0f;    // glide time per octave
        const float samples = (float) (ms * 0.001 * sr);
        glideStart = pitch;
        glidePos = 0.0f;
        glideLen = samples < 1.0f ? 0.0f : samples;
        if (glideLen <= 0.0f) pitch = target;
    }

    void jumpTo (float note)
    {
        pitch = target = note;
        glideLen = 0.0f;
    }

    void trigger (float vel01, bool audible)
    {
        const float v = std::clamp (vel01, 0.0f, 1.0f);
        const float sens = std::clamp (prm.velocity, 0.0f, 1.0f);
        velGain = 1.0f - sens * (1.0f - v);
        noteVel = v;
        if (audible)
        {
            // the ringing note fades out over 5 ms while the new one starts cleanly (no click on retrigger)
            ghostPhase = phase;
            ghostHz = curHz;
            ghostInc = (double) curHz / sr;
            ghostGain = lastGain;
            ghostCirc = prm.wave == Wave::Circuit ? circEnv : 0.0f;
            ghostTotal = std::max (1, (int) (0.005 * sr));
            ghostLeft = ghostTotal;
        }
        phase = 0.0;          // start at a zero crossing: no click
        level = 0.0f;
        stage = Stage::Attack;
        punchEnv = 1.0f;
        punchAmt = prm.punch * (1.0f - std::clamp (prm.velPunch, 0.0f, 1.0f) * (1.0f - v));
        dropEnv = 1.0f;
        sighEnv = 1.0f;
        circEnv = 1.0f;
        circStrike = 1.0f;
        clickEnv = 1.0f;
        clickPhase = 0.0;
        clickAmt = std::clamp (prm.click, 0.0f, 1.0f) * velGain;
    }

    void release()
    {
        if (stage != Stage::Idle) stage = Stage::Release;
    }

    double sr = 44100.0;
    Params prm;
    bool tableBuilt = false;
    std::array<float, kMaxHarmonics> harmTarget {}, harmCur {};
    float smoothCoef = 0.002f;
    std::array<Held, 16> held {};
    int numHeld = 0;
    Stage stage = Stage::Idle;
    float level = 0.0f, velGain = 1.0f, noteVel = 1.0f;
    double phase = 0.0, clickPhase = 0.0;
    float pitch = 36.0f, target = 36.0f, glideStart = 36.0f, glideLen = 0.0f, glidePos = 0.0f;
    float punchEnv = 0.0f, punchAmt = 0.0f, clickEnv = 0.0f, clickAmt = 0.0f, dropEnv = 0.0f, sighEnv = 0.0f;
    float circEnv = 0.0f, circStrike = 0.0f;
    float bend = 0.0f, curHz = 0.0f, lastGain = 0.0f;
    double ghostPhase = 0.0, ghostInc = 0.0;
    float ghostGain = 0.0f, ghostHz = 0.0f, ghostCirc = 0.0f;
    int ghostLeft = 0, ghostTotal = 1;
    bool sustainPedal = false;
    uint32_t noise = 0x12345678u;
    float clickHp = 0.0f, clickPrev = 0.0f;
};

//==============================================================================
// The complete instrument: voice + drive + mix bus.
class Engine
{
public:
    static constexpr float kOscAmp = 0.5f;   // sine peak before drive (-6 dBFS)
    static constexpr int kChunk = 64;
    static constexpr int latencySamples() { return Oversampler4x::latency(); }

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        osr = sr * 4.0;
        voice.prepare (sr);
        osBody.reset(); osSub.reset();
        tone.prepare (sr);
        k10ms = (float) (1.0 - std::exp (-1.0 / (0.010 * sr)));
        k20ms = (float) (1.0 - std::exp (-1.0 / (0.020 * sr)));
        k30ms = (float) (1.0 - std::exp (-1.0 / (0.030 * sr)));
        xfStep = (float) (1.0 / (0.020 * osr));
        lfoInc = 0.31 / sr;
        sleeping = false; quietSamples = 0;
        widthDelay.assign ((size_t) std::ceil (0.03 * sr) + 4, 0.0f);
        (void) MakeupTable::get();
        resetFilters();
        snapSmoothers();
    }

    void reset()
    {
        voice.reset();
        sleeping = false; quietSamples = 0;
        osBody.reset(); osSub.reset();
        resetFilters();
        snapSmoothers();
    }

    void setVoiceParams (const Params& p) { voice.setParams (p); }
    void setFxParams (const FxParams& p) { fx = p; }
    Voice& getVoice() { return voice; }
    const Voice& getVoice() const { return voice; }

    float getGainReductionDb() const { return grDb; }

    void render (float* outL, float* outR, int n)
    {
        int pos = 0;
        while (pos < n)
        {
            const int m = std::min (kChunk, n - pos);
            if (sleeping && ! voice.isActive())
            {
                // nothing playing and every tail has died away: output silence without running the chain
                std::fill (outL + pos, outL + pos + m, 0.0f);
                std::fill (outR + pos, outR + pos + m, 0.0f);
                lfo += lfoInc * m; lfo -= std::floor (lfo);
                wPos = (wPos + m) % (int) widthDelay.size();
                grDb = 0.0f;
            }
            else
            {
                sleeping = false;
                renderChunk (outL + pos, outR + pos, m);
                // go to sleep once the voice is idle and the output has been below -160 dBFS for 1 s
                float pk = 0.0f;
                for (int i = 0; i < m; ++i) pk = std::max ({ pk, std::abs (outL[pos + i]), std::abs (outR[pos + i]) });
                quietSamples = (! voice.isActive() && pk < 1.0e-8f) ? quietSamples + m : 0;
                if (quietSamples > (int) sr)
                {
                    sleeping = true;
                    quietSamples = 0;
                    osBody.reset(); osSub.reset();
                    const double keepLfo = lfo; const int keepPos = wPos;
                    resetFilters();
                    lfo = keepLfo; wPos = keepPos;
                }
            }
            pos += m;
        }
    }

    bool isSleeping() const { return sleeping; }

private:
    void snapSmoothers()
    {
        driveS = effectiveDrive();
        mixS = fx.driveMix;
        subS = fx.sub;
        outS = dbToGain (fx.outputDb);
        mbS = fx.keepSubClean ? 1.0f : 0.0f;
        xoverS = std::clamp (fx.xoverHz, 40.0f, 200.0f);
        widthS = fx.width;
        glueS = fx.glue;
        clipS = dbToGain (12.0f * fx.clip);
        ceilS = dbToGain (std::clamp (fx.ceilingDb, -24.0f, 0.0f));
        lcS = fx.lowCut > 0 ? 1.0f : 0.0f;
        lastLcIdx = fx.lowCut > 0 ? fx.lowCut : 1;
        lcHz = lowCutHz (lastLcIdx);
        toneHz = fx.toneHz;
        tone.setCutoff (toneHz);
        slotA.reset (fx.driveType);
        slotB.reset (fx.driveType);
        xf = 1.0f;
        activeType = fx.driveType;
    }

    void resetFilters()
    {
        for (auto* s : { &lrLoA, &lrLoB, &lrHiA, &lrHiB, &apSub, &lc1, &lc2, &wHp1, &wHp2 }) s->reset();
        clipL.reset(); clipR.reset();
        env = 0.0f; grDb = 0.0f;
        std::fill (widthDelay.begin(), widthDelay.end(), 0.0f);
        wPos = 0; lfo = 0.0;
        lastXover = -1.0f; lastLc = -1.0f;
        wHp1.set (400.0, 0.5411961, sr);
        wHp2.set (400.0, 1.3065630, sr);
        dc.prepare (sr, 5.0f);
        tone.prepare (sr);
        tone.setCutoff (toneHz);
        lastIn = 0.0; lastG = 1.0;
    }

    static float lowCutHz (int idx) { return idx == 3 ? 30.0f : (idx == 2 ? 25.0f : 20.0f); }

    float effectiveDrive() const
    {
        const float vd = std::clamp (fx.velDrive, 0.0f, 1.0f);
        return std::clamp (fx.drive, 0.0f, 1.0f) * (1.0f - vd * (1.0f - voice.getNoteVelocity()));
    }

    void renderChunk (float* outL, float* outR, int m)
    {
        float body[kChunk], sub[kChunk], clk[kChunk];
        voice.render (body, sub, clk, m, kOscAmp);
        for (int i = 0; i < m; ++i) body[i] += clk[i];

        // drive type switch: crossfade from the old shaper to the new one over 20 ms
        if (fx.driveType != activeType)
        {
            slotA = slotB;
            slotB.takeOver (fx.driveType, lastIn, lastG);
            activeType = fx.driveType;
            xf = 0.0f;
        }

        const float driveT = effectiveDrive();
        const float xoverT = std::clamp (fx.xoverHz, 40.0f, 200.0f);
        const float mbT = fx.keepSubClean ? 1.0f : 0.0f;
        const float mixT = std::clamp (fx.driveMix, 0.0f, 1.0f);
        const auto& mkTable = MakeupTable::get();

        float down[kChunk], subDown[kChunk];
        for (int i = 0; i < m; ++i)
        {
            driveS += (driveT - driveS) * k20ms;
            mixS   += (mixT - mixS) * k20ms;
            mbS    += (mbT - mbS) * k20ms;
            xoverS += (xoverT - xoverS) * k20ms;
            if (! fx.keepSubClean && mbS < 1.0e-5f) mbS = 0.0f;

            const float d = driveS;
            const double g = driveGain (d);
            const double mkB = mkTable.lookup (slotB.type, d);
            const double mkA = xf < 1.0f ? mkTable.lookup (slotA.type, d) : 1.0;
            const double mx = std::min (1.0f, d * 8.0f) * mixS;
            const bool split = mbS > 0.0f;
            if (split && std::abs (xoverS - lastXover) > 0.01f)
            {
                lastXover = xoverS;
                for (auto* s : { &lrLoA, &lrLoB, &lrHiA, &lrHiB, &apSub }) s->set (xoverS, 0.7071067811865476, osr);
            }

            float bu[4], su[4];
            osBody.up (body[i], bu);
            osSub.up (sub[i], su);
            for (int j = 0; j < 4; ++j)
            {
                const double x = bu[j];
                double y = slotB.process (x, g) * mkB;
                if (xf < 1.0f)
                {
                    const double yOld = slotA.process (x, g) * mkA;
                    y = yOld + (y - yOld) * xf;
                    xf = std::min (1.0f, xf + xfStep);
                }
                double out = x + (y - x) * mx;
                double s = su[j];
                if (split)
                {
                    const double lo = lrLoB.lowpass (lrLoA.lowpass (x));       // clean low band
                    const double hi = lrHiB.highpass (lrHiA.highpass (out));   // driven high band
                    out += (lo + hi - out) * mbS;
                    s += (apSub.allpass (s) - s) * mbS;                       // same phase as the split body
                }
                lastIn = x;
                bu[j] = (float) out;
                su[j] = (float) s;
            }
            lastG = g;
            down[i] = osBody.down (bu);
            subDown[i] = osSub.down (su);
        }
        if (mbS <= 0.0f) { for (auto* s : { &lrLoA, &lrLoB, &lrHiA, &lrHiB, &apSub }) s->reset(); lastXover = -1.0f; }

        // ---- base-rate mix bus
        const float toneT = fx.toneHz;
        const float lcT = fx.lowCut > 0 ? 1.0f : 0.0f;
        if (fx.lowCut > 0) lastLcIdx = fx.lowCut;
        const float lcHzT = lowCutHz (lastLcIdx);
        const float glueT = std::clamp (fx.glue, 0.0f, 1.0f);
        const float widthT = std::clamp (fx.width, 0.0f, 1.0f);
        const float clipT = dbToGain (12.0f * std::clamp (fx.clip, 0.0f, 1.0f));
        const float ceilT = dbToGain (std::clamp (fx.ceilingDb, -24.0f, 0.0f));
        const float outT = dbToGain (fx.outputDb);
        const float atk = (float) std::exp (-1.0 / (0.015 * sr)), rel = (float) std::exp (-1.0 / (0.100 * sr));
        const int dlen = (int) widthDelay.size();

        for (int i = 0; i < m; ++i)
        {
            subS   += (fx.sub - subS) * k30ms;
            outS   += (outT - outS) * k30ms;
            glueS  += (glueT - glueS) * k20ms;
            widthS += (widthT - widthS) * k20ms;
            clipS  += (clipT - clipS) * k20ms;
            ceilS  += (ceilT - ceilS) * k20ms;
            lcS    += (lcT - lcS) * k20ms;
            lcHz   += (lcHzT - lcHz) * k20ms;

            const float dd = dc.process (down[i]);
            const float s = subS;
            float y = (dd + s * subDown[i]) / (1.0f + 0.5f * s);

            // tone (1.x response; time-based smoothing, coefficients only recomputed while moving)
            if (std::abs (toneHz - toneT) > 0.0f)
            {
                toneHz = std::abs (toneT - toneHz) > 0.05f ? toneHz + (toneT - toneHz) * k10ms : toneT;
                tone.setCutoff (toneHz);
            }
            if (toneHz < 19000.0f) y = tone.process (y);
            else
            {
                const float lp = tone.process (y);   // keep the filter state warm
                const float b = std::clamp ((toneHz - 19000.0f) / 1000.0f, 0.0f, 1.0f);
                y = lp + (y - lp) * b;
            }

            // low cut (24 dB/oct Butterworth)
            if (lcT > 0.0f || lcS > 1.0e-5f)
            {
                if (std::abs (lcHz - lastLc) > 0.001f)
                {
                    lastLc = lcHz;
                    lc1.set (lcHz, 0.5411961, sr);
                    lc2.set (lcHz, 1.3065630, sr);
                }
                const float h = (float) lc2.highpass (lc1.highpass (y));
                y += (h - y) * lcS;
            }
            else if (lcS > 0.0f || lastLc >= 0.0f) { lc1.reset(); lc2.reset(); lcS = 0.0f; lastLc = -1.0f; }

            // glue compressor (feed-forward, soft knee; 15 ms attack keeps the punch)
            {
                const float a = std::abs (y);
                env = a > env ? a + (env - a) * atk : a + (env - a) * rel;
                if (glueS > 1.0e-4f)
                {
                    const float thr = -4.0f - 16.0f * glueS;
                    const float ratio = 1.5f + 2.5f * glueS;
                    const float slope = 1.0f - 1.0f / ratio;
                    const float over = 20.0f * std::log10 (env + 1.0e-9f) - thr;
                    constexpr float knee = 6.0f;
                    float red = 0.0f;
                    if (over > knee * 0.5f) red = over * slope;
                    else if (over > -knee * 0.5f) { const float t = over + knee * 0.5f; red = slope * t * t / (2.0f * knee); }
                    const float makeup = 0.5f * std::max (0.0f, -6.0f - thr) * slope;
                    grDb = red;
                    y *= dbToGain (makeup - red);
                }
                else grDb = 0.0f;
            }

            y *= outS;

            // stereo width: the side signal is made only from the band above ~400 Hz
            float side = 0.0f;
            {
                const float hp = (float) wHp2.highpass (wHp1.highpass (y));
                widthDelay[(size_t) wPos] = hp;
                lfo += lfoInc; if (lfo >= 1.0) lfo -= 1.0;
                if (widthS > 1.0e-5f)
                {
                    const double dSamp = (7.0 + 2.5 * std::sin (kTwoPi * lfo)) * 0.001 * sr;
                    double rp = (double) wPos - dSamp;
                    if (rp < 0.0) rp += dlen;
                    const int i0 = (int) rp;
                    const float fr = (float) (rp - i0);
                    const float a0 = widthDelay[(size_t) i0], a1 = widthDelay[(size_t) ((i0 + 1) % dlen)];
                    side = widthS * 0.9f * (a0 + (a1 - a0) * fr);
                }
                wPos = (wPos + 1) % dlen;
            }

            // clipper with ceiling
            outL[i] = clipL.process ((y + side) * clipS, ceilS);
            outR[i] = clipR.process ((y - side) * clipS, ceilS);
        }
    }

    double sr = 48000.0, osr = 192000.0;
    FxParams fx;
    Voice voice;
    Oversampler4x osBody, osSub;
    AdaaShaper slotA, slotB;
    DriveType activeType = DriveType::Soft;
    float xf = 1.0f, xfStep = 0.0001f;
    double lastIn = 0.0, lastG = 1.0;
    Svf lrLoA, lrLoB, lrHiA, lrHiB, apSub, lc1, lc2, wHp1, wHp2;
    DcBlocker dc;
    SvfLowpass tone;
    Clipper clipL, clipR;
    std::vector<float> widthDelay;
    int wPos = 0, lastLcIdx = 1;
    double lfo = 0.0, lfoInc = 0.31 / 48000.0;
    bool sleeping = false;
    int quietSamples = 0;
    float toneHz = 12000.0f, lastXover = -1.0f, lastLc = -1.0f;
    float driveS = 0.25f, mixS = 1.0f, subS = 0.3f, outS = 1.0f, mbS = 0.0f, xoverS = 100.0f;
    float widthS = 0.0f, glueS = 0.0f, clipS = 1.0f, ceilS = 1.0f, lcS = 0.0f, lcHz = 20.0f;
    float env = 0.0f, grDb = 0.0f;
    float k10ms = 0.002f, k20ms = 0.001f, k30ms = 0.0007f;
};

inline const char* noteName (int midi)
{
    static const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return names[((midi % 12) + 12) % 12];
}

} // namespace v808
