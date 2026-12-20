#pragma once

// Velvet 808 – monophonic 808 bass voice (sine + pitch punch + click), glide, distortion shapers.
// Pure C++ (no JUCE), so it can be tested on its own. Oversampling is done by the processor.

#include <cmath>
#include <cstdint>
#include <algorithm>
#include <array>

namespace v808
{

constexpr double kTwoPi = 6.283185307179586;

enum class GlideMode { Legato = 0, Always = 1, Off = 2 };
enum class DriveType { Soft = 0, Tape = 1, Hard = 2, Fold = 3, Tube = 4 };

struct Params
{
    float tune = 0.0f;          // semitones
    float fine = 0.0f;          // cents
    float glideMs = 120.0f;
    GlideMode glideMode = GlideMode::Legato;
    float bendRange = 12.0f;    // semitones
    float punch = 7.0f;         // semitones the pitch starts above the note
    float punchMs = 45.0f;      // pitch-drop time constant
    float click = 0.15f;        // 0..1
    float attackMs = 1.0f;
    float decayMs = 3000.0f;    // time to fall 60 dB towards sustain
    float sustain = 0.0f;       // 0..1
    float releaseMs = 300.0f;
    float drop = 0.0f;          // semitones the pitch falls over the decay (808 "tail drop")
    float velocity = 0.3f;      // velocity sensitivity 0..1
};

//==============================================================================
// Distortion shapers. 'g' is the input gain (1 .. ~40). Output is roughly within -1..1.
inline float shape (DriveType type, float x, float g)
{
    const float u = x * g;
    switch (type)
    {
        case DriveType::Tape:
        {
            // asymmetric soft saturation -> even harmonics (DC removed later)
            constexpr float b = 0.35f;
            return std::tanh (u + b) - std::tanh (b);
        }
        case DriveType::Hard:
            return std::clamp (u, -1.0f, 1.0f);
        case DriveType::Fold:
        {
            // sine wavefolder: bright, metallic "bite" (gentler gain, so the fundamental survives)
            return std::sin (x * (1.0f + (g - 1.0f) * 0.2f) * 1.5707963f);
        }
        case DriveType::Tube:
            return u >= 0.0f ? std::tanh (u) : std::tanh (0.55f * u) / 0.55f * 0.8f;
        case DriveType::Soft:
        default:
            return std::tanh (u);
    }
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

//==============================================================================
class Voice
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        reset();
    }

    void reset()
    {
        numHeld = 0;
        stage = Stage::Idle;
        level = 0.0f;
        phase = 0.0;
        pitch = target = 36.0f;
        glideStep = 0.0f;
        punchEnv = 0.0f;
        clickEnv = 0.0f;
        dropEnv = 0.0f;
        sustainPedal = false;
        noise = 0x12345678u;
        clickHp = clickPrev = 0.0f;
        ghostLeft = 0;
        lastGain = 0.0f;
    }

    void setParams (const Params& p) { prm = p; }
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

    // Renders clean (sine) and click into separate buffers (both are overwritten)
    void render (float* sine, float* clk, int n, float amp)
    {
        const double inv = 1.0 / sr;
        const float punchCoef  = (float) std::exp (-1.0 / (std::max (1.0f, prm.punchMs) * 0.001 * sr));
        const float clickCoef  = (float) std::exp (-1.0 / (0.0025 * sr));
        const float decayCoef  = (float) std::exp (-6.9078 / (std::max (5.0f, prm.decayMs) * 0.001 * sr));
        const float relCoef    = (float) std::exp (-6.9078 / (std::max (5.0f, prm.releaseMs) * 0.001 * sr));
        const float dropCoef   = (float) std::exp (-1.0 / (std::max (50.0f, prm.decayMs) * 0.3 * 0.001 * sr));
        const float attackStep = (float) (1.0 / (std::max (0.3f, prm.attackMs) * 0.001 * sr));
        const float tuneOffset = prm.tune + prm.fine * 0.01f;
        const float bendSemi   = bend * prm.bendRange;
        const float sus        = std::clamp (prm.sustain, 0.0f, 1.0f);

        for (int i = 0; i < n; ++i)
        {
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

            // glide (constant time, linear in semitones)
            if (pitch != target)
            {
                if (std::abs (target - pitch) <= std::abs (glideStep) || glideStep == 0.0f) pitch = target;
                else pitch += glideStep;
            }

            punchEnv *= punchCoef;
            dropEnv  *= dropCoef;

            const float semis = pitch + tuneOffset + bendSemi + prm.punch * punchEnv - prm.drop * (1.0f - dropEnv);
            const double hz = std::clamp (440.0 * std::pow (2.0, (semis - 69.0) / 12.0), 5.0, 0.45 * sr);
            curHz = (float) hz;

            float ghost = 0.0f;
            if (ghostLeft > 0)
            {
                ghostPhase += ghostInc;
                if (ghostPhase >= 1.0) ghostPhase -= 1.0;
                const float f = (float) ghostLeft / (float) ghostTotal;     // 1 -> 0
                const float fade = 0.5f - 0.5f * std::cos (3.14159265f * f);
                ghost = ghostGain * fade * (float) std::sin (kTwoPi * ghostPhase);
                --ghostLeft;
            }

            if (stage == Stage::Idle)
            {
                sine[i] = ghost;
                clk[i] = 0.0f;
                lastGain = 0.0f;
                continue;
            }

            phase += hz * inv;
            if (phase >= 1.0) phase -= 1.0;

            const float g = amp * velGain * shapeLevel (level);
            lastGain = g;
            sine[i] = g * (float) std::sin (kTwoPi * phase) + ghost;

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
    float getLevel() const { return stage == Stage::Idle ? 0.0f : shapeLevel (level) * velGain; }
    float getPitch() const { return pitch; }              // MIDI note (glide position)
    float getHz() const { return curHz; }
    int   getHeldNote() const { return numHeld > 0 ? held[(size_t) numHeld - 1].note : -1; }

private:
    enum class Stage { Idle, Attack, Decay, Release };
    struct Held { int note; float vel; };

    // perceptual curve: envelope level is exponential already, keep linear
    static float shapeLevel (float l) { return l; }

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
        const float samples = (float) (std::max (0.0f, prm.glideMs) * 0.001 * sr);
        glideStep = samples < 1.0f ? 0.0f : (target - pitch) / samples;
        if (glideStep == 0.0f) pitch = target;
    }

    void jumpTo (float note)
    {
        pitch = target = note;
        glideStep = 0.0f;
    }

    void trigger (float vel01, bool audible)
    {
        const float sens = std::clamp (prm.velocity, 0.0f, 1.0f);
        velGain = 1.0f - sens * (1.0f - std::clamp (vel01, 0.0f, 1.0f));
        if (audible)
        {
            // the ringing note fades out over 5 ms while the new one starts cleanly (no click on retrigger)
            ghostPhase = phase;
            ghostInc = (double) curHz / sr;
            ghostGain = lastGain;
            ghostTotal = std::max (1, (int) (0.005 * sr));
            ghostLeft = ghostTotal;
        }
        phase = 0.0;          // start at a zero crossing: no click
        level = 0.0f;
        stage = Stage::Attack;
        punchEnv = 1.0f;
        dropEnv = 1.0f;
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
    std::array<Held, 16> held {};
    int numHeld = 0;
    Stage stage = Stage::Idle;
    float level = 0.0f, velGain = 1.0f;
    double phase = 0.0, clickPhase = 0.0;
    float pitch = 36.0f, target = 36.0f, glideStep = 0.0f;
    float punchEnv = 0.0f, clickEnv = 0.0f, clickAmt = 0.0f, dropEnv = 0.0f;
    float bend = 0.0f, curHz = 0.0f, lastGain = 0.0f;
    double ghostPhase = 0.0, ghostInc = 0.0;
    float ghostGain = 0.0f;
    int ghostLeft = 0, ghostTotal = 1;
    bool sustainPedal = false;
    uint32_t noise = 0x12345678u;
    float clickHp = 0.0f, clickPrev = 0.0f;
};

//==============================================================================
// Topology-preserving one-pole high-pass (DC blocker) and 2-pole state-variable low-pass
struct DcBlocker
{
    float a = 0.0f, x1 = 0.0f, y1 = 0.0f;
    void prepare (double sr, float hz = 5.0f) { a = (float) std::exp (-kTwoPi * hz / sr); x1 = y1 = 0.0f; }
    float process (float x) { const float y = x - x1 + a * y1; x1 = x; y1 = y; return y; }
};

struct SvfLowpass
{
    double sr = 44100.0;
    float g = 0.0f, k = 1.41421356f, ic1 = 0.0f, ic2 = 0.0f;
    void prepare (double s) { sr = s; ic1 = ic2 = 0.0f; }
    void setCutoff (float hz)
    {
        hz = std::clamp (hz, 20.0f, (float) (0.45 * sr));
        g = (float) std::tan (3.141592653589793 * hz / sr);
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

inline const char* noteName (int midi)
{
    static const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return names[((midi % 12) + 12) % 12];
}

} // namespace v808
