#pragma once

// Velvet Kolaj (formerly Velvet Sampler) – DSP engine
//
//  * Playback through a 16-tap Kaiser-windowed sinc interpolator with anti-aliasing:
//    when a sample is pitched up, a lower-cutoff kernel is used so no aliasing folds back.
//  * Modes: CLASSIC (one sample across the keyboard, repitched from the root key),
//           SLICE   (auto-detected transients or equal grid, one slice per key from MIDI 60),
//           ONE-SHOT (plays to the end, ignores note-off – drums).
//  * Loops: forward (equal-power crossfade before the loop end) or ping-pong.
//  * Per voice: amp ADSR, multimode SVF filter (LP12/LP24/BP/HP) with its own ADSR,
//    key tracking, velocity; global LFO (pitch/cutoff/volume/pan).
//  * 32-voice polyphony; stolen voices fade out in 4 ms (no clicks); Mono / Legato with glide.
//  * 2.0: tempo sync to the host (Repitch = turntable, Stretch = granular time-stretch that keeps the
//    pitch), per-slice tune / gain / reverse, choke, velocity -> sample start, vintage sampler
//    character (12-bit 26 kHz, 8-bit 22 kHz, tape) with anti-aliased drive, click-free sample swap.

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>
#include <cstring>

namespace smp
{

constexpr int kMaxVoices = 32;
constexpr int kPool = 48;
constexpr int kTaps = 16;
constexpr int kPhases = 512;
constexpr int kMaxSlices = 64;
constexpr int kUiHeads = 8;

//==============================================================================
// Immutable once built; shared with the audio thread through a reference-counted pointer.
struct SampleData : juce::ReferenceCountedObject
{
    using Ptr = juce::ReferenceCountedObjectPtr<SampleData>;
    juce::AudioBuffer<float> fwd, rev;     // padded by kTaps on both sides
    int numFrames = 0, numChannels = 0;
    double sampleRate = 44100.0;
    juce::String name, path;
    std::vector<std::pair<int, float>> onsets;    // candidate transients (frame, strength 0..1)
    std::vector<float> overviewMin, overviewMax;  // for the waveform display
    double detectedHz = 0.0;
    double detectedBpm = 0.0;                     // 0 = not a loop / unknown

    static constexpr int pad = kTaps;

    const float* channel (int c, bool reversed) const
    {
        const auto& b = reversed ? rev : fwd;
        return b.getReadPointer (juce::jmin (c, numChannels - 1)) + pad;
    }
};

//==============================================================================
// Polyphase windowed-sinc tables for several cutoffs (1.0 = Nyquist of the source).
class SincBank
{
public:
    static constexpr int kCutoffs = 8;
    SincBank()
    {
        const float cuts[kCutoffs] = { 0.98f, 0.82f, 0.68f, 0.56f, 0.46f, 0.37f, 0.29f, 0.22f };
        for (int t = 0; t < kCutoffs; ++t)
        {
            cutoff[t] = cuts[t];
            tables[t].resize ((size_t) ((kPhases + 1) * kTaps));
            for (int ph = 0; ph <= kPhases; ++ph)
            {
                const double frac = (double) ph / kPhases;
                double sum = 0.0;
                for (int k = 0; k < kTaps; ++k)
                {
                    const double x = (double) (k - kTaps / 2 + 1) - frac;          // taps at -7..8 around the read point
                    const double s = cuts[t] * sinc (cuts[t] * x);
                    const double w = kaiser (x / (kTaps / 2.0), 7.0);
                    tables[t][(size_t) (ph * kTaps + k)] = (float) (s * w);
                    sum += s * w;
                }
                for (int k = 0; k < kTaps; ++k) tables[t][(size_t) (ph * kTaps + k)] /= (float) sum;   // unity DC gain
            }
        }
    }

    // ratio = source frames advanced per output sample
    int tableFor (double ratio) const
    {
        const double needed = ratio > 1.0 ? 0.98 / ratio : 0.98;
        for (int t = 0; t < kCutoffs; ++t) if (cutoff[t] <= needed + 1.0e-6) return t;
        return kCutoffs - 1;
    }

    // p: pointer to frame 0 of the (padded) channel; pos: fractional frame index
    inline float read (int table, const float* p, double pos) const
    {
        const int i = (int) std::floor (pos);
        const double frac = pos - (double) i;
        const double fp = frac * kPhases;
        const int ph = (int) fp;
        const float mu = (float) (fp - ph);
        const float* c0 = tables[table].data() + ph * kTaps;
        const float* c1 = c0 + kTaps;
        const float* s = p + i - kTaps / 2 + 1;
        float a = 0.0f, b = 0.0f;
        for (int k = 0; k < kTaps; ++k) { a += c0[k] * s[k]; b += c1[k] * s[k]; }
        return a + (b - a) * mu;
    }

private:
    static double sinc (double x) { return std::abs (x) < 1.0e-9 ? 1.0 : std::sin (juce::MathConstants<double>::pi * x) / (juce::MathConstants<double>::pi * x); }
    static double bessel0 (double x) { double s = 1, t = 1; for (int k = 1; k < 30; ++k) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; } return s; }
    static double kaiser (double x, double beta) { if (std::abs (x) > 1.0) return 0.0; return bessel0 (beta * std::sqrt (1.0 - x * x)) / bessel0 (beta); }
    float cutoff[kCutoffs] {};
    std::vector<float> tables[kCutoffs];
};

//==============================================================================
struct ADSR
{
    enum Stage { Idle, Attack, Decay, Sustain, Release };
    Stage stage = Idle;
    float level = 0.0f;
    float aInc = 0, dCoef = 0, rCoef = 0, sus = 1;

    void set (float a, float d, float s, float r, float sr)
    {
        aInc = 1.0f / juce::jmax (1.0f, a * sr);
        dCoef = std::exp (-4.6f / juce::jmax (1.0f, d * sr));
        rCoef = std::exp (-4.6f / juce::jmax (1.0f, r * sr));
        sus = s;
    }
    void noteOn (bool retriggerFromZero) { if (retriggerFromZero) level = 0.0f; stage = Attack; }
    void noteOff() { if (stage != Idle) stage = Release; }
    inline float tick()
    {
        switch (stage)
        {
            case Attack:  level += aInc; if (level >= 1.0f) { level = 1.0f; stage = Decay; } break;
            case Decay:   level = sus + (level - sus) * dCoef; if (std::abs (level - sus) < 1.0e-4f) { level = sus; stage = Sustain; } break;
            case Sustain: level = sus; break;
            case Release: level *= rCoef; if (level < 1.0e-5f) { level = 0.0f; stage = Idle; } break;
            case Idle: break;
        }
        return level;
    }
};

struct Params
{
    int   mode = 0;              // 0 Classic, 1 Slice, 2 One-Shot
    int   root = 60;
    float transpose = 0, fine = 0, bendRange = 2;
    float start = 0, end = 1;    // normalised
    int   loopMode = 0;          // 0 Off, 1 Forward, 2 Ping-Pong
    float loopStart = 0.25f, loopEnd = 1.0f, xfadeMs = 30.0f;
    bool  reverse = false;
    int   voiceMode = 0;         // 0 Poly, 1 Mono, 2 Legato
    float glideMs = 60.0f;
    float velAmp = 0.7f;
    float a = 0.002f, d = 0.3f, s = 1.0f, r = 0.25f;
    int   filterType = 0;        // 0 Off, 1 LP12, 2 LP24, 3 BP, 4 HP
    float cutoff = 20000, reso = 0.1f, fenv = 0, keytrack = 0, fvel = 0;
    float fa = 0.005f, fd = 0.4f, fs = 0.0f, fr = 0.3f;
    float lfoRate = 4.0f; int lfoShape = 0, lfoDest = 0; float lfoAmt = 0.0f;
    float gainDb = 0.0f;
    // 2.0
    int   warp = 0;              // 0 Off, 1 Repitch (speed follows tempo, pitch too), 2 Stretch (tempo, pitch kept)
    float srcBpm = 120.0f, hostBpm = 120.0f;
    int   stretchMode = 1;       // 0 Drums (short grains), 1 Balanced, 2 Smooth (long grains)
    bool  choke = false;         // Slice / One-Shot: a new note cuts the ones still sounding
    int   character = 0;         // 0 Clean, 1 Vintage 12-bit, 2 Vintage 8-bit, 3 Tape
    float drive = 0.0f;          // 0..1
    float velStart = 0.0f;       // 0..1: soft notes start later in the sample
};

struct SVF
{
    float g = 0, k = 1.4f, a1 = 0, a2 = 0, a3 = 0;
    float ic1[2][2] {}, ic2[2][2] {};
    void set (float hz, float q, float sr)
    {
        g = std::tan (juce::MathConstants<float>::pi * juce::jlimit (16.0f, sr * 0.49f, hz) / sr);
        k = 1.0f / q; a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    void reset() { std::memset (ic1, 0, sizeof (ic1)); std::memset (ic2, 0, sizeof (ic2)); }
    inline float tick (float x, int stage, int c, int type)
    {
        float& s1 = ic1[stage][c]; float& s2 = ic2[stage][c];
        const float v3 = x - s2;
        const float v1 = a1 * s1 + a2 * v3;
        const float v2 = s2 + a2 * s1 + a3 * v3;
        s1 = 2.0f * v1 - s1; s2 = 2.0f * v2 - s2;
        if (type == 3) return v1 * k;                     // band-pass (unity peak)
        if (type == 4) return x - k * v1 - v2;            // high-pass
        return v2;                                         // low-pass
    }
};

//==============================================================================
// Vintage sampler character + drive (stereo, after the voices).
//  Vintage 12-bit: 26.04 kHz sample-and-hold (its aliasing is part of the sound), 12-bit steps, ~11 kHz output filter.
//  Vintage 8-bit : 22.05 kHz, 8-bit steps, ~8 kHz filter.   Tape: soft saturation, rounded top, tightened lows.
//  Drive: tanh with first-order antiderivative anti-aliasing.
class Character
{
public:
    void prepare (float sampleRate) { sr = sampleRate; reset(); }
    void reset() { ph = 0.0; hold[0] = hold[1] = 0.0f; for (auto& z : z1) z = 0; for (auto& z : z2) z = 0; for (auto& z : hp) z = 0; for (auto& x : xPrev) x = 0; lastType = -1; }

    inline void process (float& l, float& r, int type, float drive)
    {
        if (type != lastType) { setup (type); lastType = type; }
        float x[2] = { l, r };
        if (drive > 0.001f || type == 3)
        {
            const float g = 1.0f + drive * 7.0f + (type == 3 ? 0.8f : 0.0f);
            const float comp = 1.0f / std::sqrt (g);
            for (int c = 0; c < 2; ++c) x[c] = adaaTanh (x[c] * g, c) * comp;
        }
        if (type == 1 || type == 2)
        {
            ph += rateHz / sr;
            if (ph >= 1.0)
            {
                ph -= 1.0;
                for (int c = 0; c < 2; ++c) hold[c] = std::round (juce::jlimit (-1.0f, 1.0f, x[c]) * steps) / steps;
            }
            x[0] = hold[0]; x[1] = hold[1];
        }
        if (type != 0)
            for (int c = 0; c < 2; ++c)
            {
                // 2-pole output filter (two one-poles) and a gentle low cut
                z1[c] += lpK * (x[c] - z1[c]); z2[c] += lpK * (z1[c] - z2[c]); x[c] = z2[c];
                hp[c] += hpK * (x[c] - hp[c]); x[c] -= hp[c];
            }
        l = x[0]; r = x[1];
    }

private:
    void setup (int type)
    {
        const float lpHz = type == 1 ? 11000.0f : (type == 2 ? 8000.0f : 15000.0f);
        lpK = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * juce::jmin (lpHz, 0.45f * sr) / sr);
        hpK = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * (type == 3 ? 28.0f : 18.0f) / sr);
        rateHz = type == 1 ? 26040.0 : 22050.0;
        steps = type == 1 ? 2048.0f : 128.0f;
    }
    inline float adaaTanh (float x, int c)
    {
        const float x1 = xPrev[c]; xPrev[c] = x;
        const float d = x - x1;
        if (std::abs (d) < 1.0e-4f) return std::tanh (0.5f * (x + x1));
        return (logCosh (x) - logCosh (x1)) / d;
    }
    static float logCosh (float x) { const float a = std::abs (x); return a + std::log1p (std::exp (-2.0f * a)) - 0.69314718f; }

    float sr = 48000.0f, lpK = 0.5f, hpK = 0.01f, steps = 2048.0f;
    double ph = 0.0, rateHz = 26040.0;
    float hold[2] {}, z1[2] {}, z2[2] {}, hp[2] {}, xPrev[2] {};
    int lastType = -1;
};

struct Grain { double pos = 0.0; float phase = 0.0f; };

struct Voice
{
    bool active = false, released = false, fading = false, usePrev = false, rev = false;
    double tpos = 0.0;            // Stretch: position on the sample's own timeline
    Grain grain[2];
    float sliceGain = 1.0f, sliceSemis = 0.0f;
    int note = 60;
    float vel = 1.0f;
    double pos = 0.0;
    int dir = 1;
    double regionStart = 0, regionEnd = 0;  // in frames of the (possibly reversed) buffer
    float pitchSemis = 0.0f, targetSemis = 0.0f;
    float fadeGain = 1.0f, fadeInc = 0.0f;
    int64_t age = 0;
    ADSR amp, flt;
    SVF filter, filter2;
    int coefCounter = 0;
};

//==============================================================================
class Engine
{
public:
    // ---- UI feedback ----
    std::array<std::atomic<float>, kUiHeads> uiHeads {};   // normalised positions in the forward file, <0 = none
    std::atomic<float> uiAmpLevel { 0.0f }, uiFltLevel { 0.0f };
    std::atomic<int> uiVoices { 0 };
    std::array<std::atomic<uint32_t>, 4> uiNotes {};       // 128-bit mask of held notes
    std::array<std::atomic<int>, kMaxSlices + 1> slicePos {};
    std::atomic<int> sliceCount { 0 };                     // number of slices (boundaries = count + 1)
    std::array<std::atomic<float>, kMaxSlices> sliceSemis {}, sliceGainDb {};   // per-slice tune / level
    std::array<std::atomic<bool>, kMaxSlices> sliceRev {};

    Engine()
    {
        for (auto& h : uiHeads) h.store (-1.0f);
        for (auto& n : uiNotes) n.store (0);
        for (auto& s : slicePos) s.store (0);
        for (auto& x : sliceSemis) x.store (0.0f);
        for (auto& x : sliceGainDb) x.store (0.0f);
        for (auto& x : sliceRev) x.store (false);
    }

    void prepare (double sampleRate)
    {
        sr = (float) sampleRate; allNotesOff (true); lfoPhase = 0.0f;
        prevSample = nullptr;
        for (auto& c : chars) c.prepare (sr);
        charFade = 1.0f; prevChar = -1;
    }

    // The new sample takes over at once; notes still sounding from the old one fade out (8 ms) instead of clicking.
    void setSample (SampleData::Ptr s)
    {
        bool anyActive = false;
        for (auto& v : voices)
            if (v.active)
            {
                if (v.usePrev) { v.active = false; continue; }   // a second swap within the fade: drop the oldest
                v.usePrev = true; anyActive = true;
                if (! v.fading) { v.fading = true; v.fadeInc = 1.0f / (0.008f * sr); }
            }
        prevSample = anyActive ? sample : nullptr;
        sample = std::move (s);
        heldCount = 0;
    }
    SampleData* getSample() const { return sample.get(); }

    void setParams (const Params& p) { params = p; }

    void allNotesOff (bool hard)
    {
        for (auto& v : voices)
        {
            if (! v.active) continue;
            if (hard) v.active = false;
            else startFade (v);
        }
        heldCount = 0;
        for (auto& n : uiNotes) n.store (0);
    }

    void handleMidi (const juce::MidiMessage& m)
    {
        if (m.isNoteOn()) noteOn (m.getNoteNumber(), m.getFloatVelocity());
        else if (m.isNoteOff()) noteOff (m.getNoteNumber());
        else if (m.isPitchWheel()) bend = (float) (m.getPitchWheelValue() - 8192) / 8192.0f;
        else if (m.isAllNotesOff() || m.isAllSoundOff()) allNotesOff (m.isAllSoundOff());
        else if (m.isSustainPedalOn()) sustainPedal = true;
        else if (m.isSustainPedalOff()) { sustainPedal = false; for (auto& v : voices) if (v.active && v.released && ! v.fading) { v.amp.noteOff(); v.flt.noteOff(); } }
    }

    void render (float* L, float* R, int start, int n)
    {
        const auto& p = params;
        if (prevSample != nullptr)
        {
            bool still = false;
            for (auto& v : voices) if (v.active && v.usePrev) still = true;
            if (! still) prevSample = nullptr;   // the message thread still holds a reference and frees it
        }
        if ((sample == nullptr || sample->numFrames < 8) && prevSample == nullptr && p.character == 0 && prevChar < 0) return;
        const float speed = p.warp > 0 ? juce::jlimit (0.25f, 4.0f, p.hostBpm / juce::jmax (20.0f, p.srcBpm)) : 1.0f;
        const float grainSec = p.stretchMode == 0 ? 0.035f : (p.stretchMode == 2 ? 0.11f : 0.065f);
        const float grainInc = 1.0f / juce::jmax (16.0f, grainSec * sr);
        if (p.character != curChar) { prevChar = curChar; curChar = p.character; charFade = 0.0f; chars[(size_t) juce::jlimit (0, 3, curChar)].reset(); }
        const float charStep = 1.0f / (0.02f * sr);
        const float lfoInc = p.lfoRate / sr;
        const float glideCoef = p.glideMs < 1.0f ? 1.0f : 1.0f - std::exp (-1.0f / (p.glideMs * 0.001f * sr));
        const float outGain = juce::Decibels::decibelsToGain (p.gainDb);
        const int type = p.filterType;
        const float q = 0.5f + p.reso * p.reso * 18.0f;

        for (int i = start; i < start + n; ++i)
        {
            // ---- global LFO ----
            lfoPhase += lfoInc;
            if (lfoPhase >= 1.0f) { lfoPhase -= 1.0f; shValue = rng.nextFloat() * 2.0f - 1.0f; }
            float lfo;
            switch (p.lfoShape)
            {
                case 1:  lfo = 4.0f * std::abs (lfoPhase - 0.5f) - 1.0f; break;
                case 2:  lfo = 2.0f * lfoPhase - 1.0f; break;
                case 3:  lfo = lfoPhase < 0.5f ? 1.0f : -1.0f; break;
                case 4:  lfo = shValue; break;
                default: lfo = std::sin (juce::MathConstants<float>::twoPi * lfoPhase); break;
            }
            const float la = p.lfoAmt;
            const float lfoPitch = p.lfoDest == 0 ? lfo * la * la * 12.0f : 0.0f;
            const float lfoCut   = p.lfoDest == 1 ? lfo * la * 4.0f : 0.0f;                  // octaves
            const float lfoVol   = p.lfoDest == 2 ? 1.0f - la * (0.5f - 0.5f * lfo) : 1.0f;
            const float lfoPan   = p.lfoDest == 3 ? lfo * la : 0.0f;

            float outL = 0.0f, outR = 0.0f;
            for (auto& v : voices)
            {
                if (! v.active) continue;
                const SampleData* vs = v.usePrev ? prevSample.get() : sample.get();
                if (vs == nullptr || vs->numFrames < 8) { v.active = false; continue; }
                const SampleData& S = *vs;
                const double srRatio = S.sampleRate / sr;
                const double xfade = juce::jmax (0.0, p.xfadeMs * 0.001 * S.sampleRate);

                v.pitchSemis += (v.targetSemis - v.pitchSemis) * glideCoef;
                const float semis = v.pitchSemis + v.sliceSemis + p.transpose + p.fine * 0.01f + bend * p.bendRange + lfoPitch;
                const double pitchRatio = std::exp2 (semis / 12.0f) * srRatio;
                const bool stretch = p.warp == 2;
                const double ratio = stretch ? pitchRatio : pitchRatio * (double) speed;   // read speed
                const int table = sinc.tableFor (ratio);
                const bool looping = p.mode == 0 && p.loopMode != 0;
                double ls = 0, le = 0;
                if (looping) loopBounds (S, v.rev, ls, le);
                double& here = stretch ? v.tpos : v.pos;      // where the voice is in the sample

                float sl, sr2;
                if (! stretch)
                {
                    // read (with loop crossfade)
                    readFrame (S, table, v.rev, v.pos, sl, sr2);
                    if (looping && p.loopMode == 1 && xfade > 1.0)
                    {
                        const double xf = juce::jmin (xfade, (le - ls) * 0.5, ls);
                        if (v.pos > le - xf && v.pos < le)
                        {
                            float tl, tr; readFrame (S, table, v.rev, v.pos - (le - ls), tl, tr);
                            const float w = (float) ((v.pos - (le - xf)) / xf);
                            const float ga = std::cos (w * juce::MathConstants<float>::halfPi), gb = std::sin (w * juce::MathConstants<float>::halfPi);
                            sl = sl * ga + tl * gb; sr2 = sr2 * ga + tr * gb;
                        }
                    }
                }
                else
                {
                    // granular time-stretch (WSOLA): two Hann grains, half a grain apart. A grain restarts near the
                    // timeline position, at the offset whose waveform best matches what the other grain is playing,
                    // so the overlap adds up in phase (no chorus / pitch smear).
                    sl = sr2 = 0.0f;
                    for (int gi = 0; gi < 2; ++gi)
                    {
                        auto& gr = v.grain[gi];
                        const float w = std::sin (juce::MathConstants<float>::pi * gr.phase);
                        float gl, grr; readFrame (S, table, v.rev, gr.pos, gl, grr);
                        sl += gl * w * w; sr2 += grr * w * w;
                        gr.pos += pitchRatio * v.dir;
                        gr.phase += grainInc;
                        if (gr.phase >= 1.0f)
                        {
                            gr.phase -= 1.0f;
                            gr.pos = bestRestart (S, v.rev, v.tpos, v.grain[1 - gi].pos, pitchRatio);
                        }
                    }
                }

                // edge fades (start offset and region end) – avoid clicks on non-zero samples
                float edge = 1.0f;
                const double fadeLen = 0.0015 * S.sampleRate;
                if (! looping || p.loopMode == 0)
                {
                    edge = (float) juce::jlimit (0.0, 1.0, (v.regionEnd - here) / fadeLen);
                    if (v.regionStart > 0.5) edge = juce::jmin (edge, (float) juce::jlimit (0.0, 1.0, (here - v.regionStart) / fadeLen + 0.02));
                }

                // advance
                here += (stretch ? srRatio * (double) speed : ratio) * v.dir;
                if (looping)
                {
                    if (p.loopMode == 1) { if (here >= le) here -= (le - ls); }
                    else
                    {
                        if (v.dir > 0 && here >= le) { here = le - (here - le); v.dir = -1; }
                        else if (v.dir < 0 && here <= ls && here < le) { here = ls + (ls - here); v.dir = 1; }
                    }
                }
                else if (here >= v.regionEnd) { v.active = false; continue; }

                // envelopes
                const float ae = v.amp.tick();
                const float fe = v.flt.tick();
                if (v.amp.stage == ADSR::Idle) { v.active = false; continue; }

                // filter
                if (type != 0)
                {
                    if (--v.coefCounter <= 0)
                    {
                        v.coefCounter = 16;
                        const float oct = p.fenv * fe * 8.0f + p.keytrack * (float) (v.note - 60) / 12.0f + p.fvel * (v.vel - 0.7f) * 3.0f + lfoCut;
                        v.filter.set (p.cutoff * std::exp2 (oct), q, sr);
                        if (type == 2) v.filter2.set (p.cutoff * std::exp2 (oct), 0.7071f, sr);
                    }
                    // resonance takes level from the input (as on analogue filters), so high resonance stays near unity
                    const float inG = 1.0f / std::sqrt (juce::jmax (1.0f, q * 0.7071f));
                    sl *= inG; sr2 *= inG;
                    if (type == 2) { sl = v.filter2.tick (sl, 0, 0, 1); sr2 = v.filter2.tick (sr2, 0, 1, 1); }   // Butterworth pre-stage
                    sl = v.filter.tick (sl, 0, 0, type);  sr2 = v.filter.tick (sr2, 0, 1, type);
                }

                // amp
                if (v.fading)
                {
                    v.fadeGain -= v.fadeInc;
                    if (v.fadeGain <= 0.0f) { v.active = false; continue; }
                }
                const float velGain = 1.0f - p.velAmp * (1.0f - v.vel);
                const float g = ae * velGain * v.fadeGain * edge * lfoVol * v.sliceGain;
                float gl = g, gr = g;
                if (lfoPan != 0.0f)
                {
                    const float a = (lfoPan + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
                    gl *= std::cos (a) * 1.41421356f; gr *= std::sin (a) * 1.41421356f;
                }
                outL += sl * gl; outR += sr2 * gr;
            }

            outL *= outGain; outR *= outGain;
            // vintage character / drive, crossfaded when the character changes
            if (curChar != 0 || prevChar > 0 || p.drive > 0.001f)
            {
                float al = outL, ar = outR;
                chars[(size_t) juce::jlimit (0, 3, curChar)].process (al, ar, curChar, p.drive);
                if (charFade < 1.0f)
                {
                    float bl = outL, br = outR;
                    if (prevChar >= 0) chars[(size_t) juce::jlimit (0, 3, prevChar)].process (bl, br, prevChar, p.drive);
                    charFade = juce::jmin (1.0f, charFade + charStep);
                    al = bl + (al - bl) * charFade; ar = br + (ar - br) * charFade;
                    if (charFade >= 1.0f) prevChar = -1;
                }
                outL = al; outR = ar;
            }
            L[i] += outL;
            if (R != nullptr) R[i] += outR;
        }

        publishUi();
    }

    // ---- helpers usable from the message thread for previews ----
    static void computeRegion (const SampleData& s, const Params& p, int sliceIndex, const int* slices, int sliceCount,
                               double& start, double& end, bool reversed)
    {
        const double N = (double) s.numFrames;
        if (p.mode == 1 && sliceCount > 0 && sliceIndex >= 0 && sliceIndex < sliceCount)
        {
            start = slices[sliceIndex]; end = slices[sliceIndex + 1];
        }
        else
        {
            start = juce::jlimit (0.0, N - 2.0, (double) p.start * N);
            end = juce::jlimit (start + 1.0, N, (double) p.end * N);
        }
        if (reversed) { const double a = N - end, b = N - start; start = a; end = b; }
    }

private:
    void loopBounds (const SampleData& s, bool reversed, double& ls, double& le) const
    {
        const double N = (double) s.numFrames;
        double a = juce::jlimit (0.0, N - 2.0, (double) params.loopStart * N);
        double b = juce::jlimit (a + 16.0, N, (double) params.loopEnd * N);
        // keep the loop inside the play region
        const double rs = juce::jlimit (0.0, N - 2.0, (double) params.start * N), re = juce::jlimit (rs + 1.0, N, (double) params.end * N);
        a = juce::jlimit (rs, re - 16.0, a); b = juce::jlimit (a + 16.0, re, b);
        if (reversed) { const double x = N - b, y = N - a; a = x; b = y; }
        ls = a; le = b;
    }

    inline void readFrame (const SampleData& s, int table, bool reversed, double pos, float& l, float& r) const
    {
        pos = juce::jlimit (-4.0, (double) s.numFrames + 4.0, pos);
        l = sinc.read (table, s.channel (0, reversed), pos);
        r = s.numChannels > 1 ? sinc.read (table, s.channel (1, reversed), pos) : l;
    }

    // WSOLA search: offset (within +-12 ms of the timeline) whose next frames correlate best with the
    // frames the other grain is about to play.
    static double bestRestart (const SampleData& S, bool rev, double tpos, double otherPos, double step)
    {
        const float* d = S.channel (0, rev);
        const int N = S.numFrames;
        const int range = (int) (0.012 * S.sampleRate), win = juce::jmax (32, (int) (0.006 * S.sampleRate));
        const int hop = juce::jmax (1, range / 96);
        auto at = [&] (double x) { const int i = (int) x; return i >= 0 && i < N ? d[i] : 0.0f; };
        double best = tpos, bestScore = -1.0e30;
        for (int off = -range; off <= range; off += hop)
        {
            const double c = tpos + off;
            if (c < 0.0 || c >= (double) N) continue;
            double xy = 0.0, xx = 1.0e-9;
            for (int j = 0; j < win; j += 2)
            {
                const float a = at (c + j * step), b = at (otherPos + j * step);
                xy += (double) a * b; xx += (double) a * a;
            }
            const double score = xy / std::sqrt (xx) - 0.002 * std::abs ((double) off) / range;   // tie -> nearest the timeline
            if (score > bestScore) { bestScore = score; best = c; }
        }
        // refine around the best coarse hop
        const double coarse = best;
        for (int off = -hop; off <= hop; ++off)
        {
            const double c = coarse + off;
            if (c < 0.0 || c >= (double) N) continue;
            double xy = 0.0, xx = 1.0e-9;
            for (int j = 0; j < win; j += 2) { const float a = at (c + j * step), b = at (otherPos + j * step); xy += (double) a * b; xx += (double) a * a; }
            const double score = xy / std::sqrt (xx);
            if (score > bestScore) { bestScore = score; best = c; }
        }
        return best;
    }

    void startFade (Voice& v)
    {
        v.fading = true;
        v.fadeInc = 1.0f / (0.004f * sr);
    }

    Voice* allocate()
    {
        int activeCount = 0;
        Voice* oldest = nullptr;
        for (auto& v : voices)
            if (v.active && ! v.fading)
            {
                ++activeCount;
                if (oldest == nullptr || (v.released && ! oldest->released) || (v.released == oldest->released && v.age < oldest->age)) oldest = &v;
            }
        if (activeCount >= kMaxVoices && oldest != nullptr) startFade (*oldest);
        for (auto& v : voices) if (! v.active) return &v;
        // pool exhausted: hard-steal the quietest fading voice
        for (auto& v : voices) if (v.fading) return &v;
        return &voices[0];
    }

    void startVoice (Voice& v, int note, float vel, bool retrigEnv, float fromSemis)
    {
        const auto& p = params;
        const auto* s = sample.get();
        const int count = sliceCount.load();
        int sl[kMaxSlices + 1];
        for (int i = 0; i <= count && i <= kMaxSlices; ++i) sl[i] = slicePos[(size_t) i].load();
        double a, b;
        const int sliceIndex = note - 60;
        if (p.mode == 1 && (sliceIndex < 0 || sliceIndex >= count)) return;   // no slice on this key
        const bool isSlice = p.mode == 1;
        const bool rev = p.reverse != (isSlice && sliceRev[(size_t) sliceIndex].load());
        computeRegion (*s, p, sliceIndex, sl, count, a, b, rev);
        // velocity -> start: soft notes skip into the sample (up to half the region / 250 ms)
        const double vOff = (double) (1.0f - vel) * p.velStart * juce::jmin (0.5 * (b - a), 0.25 * s->sampleRate);

        v.active = true; v.released = false; v.fading = false; v.fadeGain = 1.0f; v.usePrev = false; v.rev = rev;
        v.note = note; v.vel = vel; v.dir = 1;
        v.regionStart = a; v.regionEnd = b; v.pos = a + vOff; v.tpos = v.pos;
        v.grain[0] = { v.pos, 0.5f }; v.grain[1] = { v.pos, 0.0f };   // first grain at full level: the attack stays sharp
        v.sliceSemis = isSlice ? sliceSemis[(size_t) sliceIndex].load() : 0.0f;
        v.sliceGain = isSlice ? juce::Decibels::decibelsToGain (sliceGainDb[(size_t) sliceIndex].load()) : 1.0f;
        v.targetSemis = p.mode == 0 ? (float) (note - p.root) : 0.0f;
        v.pitchSemis = fromSemis > -900.0f ? fromSemis : v.targetSemis;
        v.age = ++ageCounter;
        v.amp.set (p.a, p.d, p.s, p.r, sr);
        v.flt.set (p.fa, p.fd, p.fs, p.fr, sr);
        v.amp.noteOn (retrigEnv); v.flt.noteOn (retrigEnv);
        v.filter.reset(); v.filter2.reset(); v.coefCounter = 0;
    }

    void noteOn (int note, float vel)
    {
        if (sample == nullptr) return;
        setNoteBit (note, true);
        const auto& p = params;
        if (p.voiceMode == 0 || p.mode != 0)
        {
            // poly (Slice and One-Shot are always poly; the same key retriggers itself; choke cuts everything)
            for (auto& v : voices) if (v.active && ! v.fading && (v.note == note || (p.choke && p.mode != 0))) startFade (v);
            if (auto* v = allocate()) startVoice (*v, note, vel, true, -999.0f);
            return;
        }
        // mono / legato
        pushHeld (note);
        Voice* cur = nullptr;
        for (auto& v : voices) if (v.active && ! v.fading && ! v.released) { cur = &v; break; }
        if (cur != nullptr && p.voiceMode == 2)
        {
            cur->targetSemis = (float) (note - p.root);   // legato: glide, keep sample + envelope running
            cur->note = note;
            return;
        }
        const float from = cur != nullptr ? cur->pitchSemis : (lastMonoSemis > -900.0f ? lastMonoSemis : -999.0f);
        if (cur != nullptr) startFade (*cur);
        if (auto* v = allocate()) { startVoice (*v, note, vel, true, from); lastMonoSemis = v->targetSemis; }
    }

    void noteOff (int note)
    {
        setNoteBit (note, false);
        const auto& p = params;
        if (p.voiceMode != 0 && p.mode == 0)
        {
            popHeld (note);
            if (heldCount > 0)
            {
                const int back = held[heldCount - 1];
                for (auto& v : voices) if (v.active && ! v.fading && ! v.released) { v.targetSemis = (float) (back - p.root); v.note = back; lastMonoSemis = v.targetSemis; }
                return;
            }
            for (auto& v : voices) if (v.active && ! v.fading && ! v.released) release (v);
            return;
        }
        if (p.mode == 2) return;   // one-shot ignores note-off
        for (auto& v : voices) if (v.active && ! v.fading && ! v.released && v.note == note) release (v);
    }

    void release (Voice& v)
    {
        v.released = true;
        if (! sustainPedal) { v.amp.noteOff(); v.flt.noteOff(); }
    }

    void pushHeld (int n) { popHeld (n); if (heldCount < 16) held[heldCount++] = n; }
    void popHeld (int n)
    {
        int j = 0;
        for (int i = 0; i < heldCount; ++i) if (held[i] != n) held[j++] = held[i];
        heldCount = j;
    }

    void setNoteBit (int note, bool on)
    {
        if (note < 0 || note > 127) return;
        auto& w = uiNotes[(size_t) (note >> 5)];
        const uint32_t bit = 1u << (note & 31);
        if (on) w.fetch_or (bit); else w.fetch_and (~bit);
    }

    void publishUi()
    {
        int h = 0, count = 0;
        Voice* newest = nullptr;
        const double N = sample != nullptr ? (double) sample->numFrames : 1.0;
        for (auto& v : voices)
        {
            if (! v.active) continue;
            ++count;
            if (newest == nullptr || v.age > newest->age) newest = &v;
            if (h < kUiHeads)
            {
                const double at = params.warp == 2 ? v.tpos : v.pos;
                const double fwd = v.rev ? N - at : at;
                uiHeads[(size_t) h++].store ((float) (fwd / N));
            }
        }
        for (; h < kUiHeads; ++h) uiHeads[(size_t) h].store (-1.0f);
        uiVoices.store (count);
        uiAmpLevel.store (newest != nullptr ? newest->amp.level : 0.0f);
        uiFltLevel.store (newest != nullptr ? newest->flt.level : 0.0f);
    }

    float sr = 48000.0f;
    Params params;
    SampleData::Ptr sample, prevSample;
    SincBank sinc;
    std::array<Character, 4> chars;
    int curChar = 0, prevChar = -1;
    float charFade = 1.0f;
    std::array<Voice, kPool> voices {};
    int64_t ageCounter = 0;
    float lfoPhase = 0.0f, shValue = 0.0f, bend = 0.0f, lastMonoSemis = -999.0f;
    bool sustainPedal = false;
    int held[16] {}, heldCount = 0;
    juce::Random rng { 77 };
};

//==============================================================================
// Analysis run on the message thread when a file is loaded.
namespace analysis
{
    inline void buildOverview (SampleData& s, int buckets = 2048)
    {
        s.overviewMin.assign ((size_t) buckets, 0.0f);
        s.overviewMax.assign ((size_t) buckets, 0.0f);
        for (int b = 0; b < buckets; ++b)
        {
            const int a = (int) ((int64_t) b * s.numFrames / buckets), e = juce::jmax (a + 1, (int) ((int64_t) (b + 1) * s.numFrames / buckets));
            float mn = 0, mx = 0;
            for (int c = 0; c < s.numChannels; ++c)
            {
                const float* d = s.channel (c, false);
                for (int i = a; i < e && i < s.numFrames; ++i) { mn = juce::jmin (mn, d[i]); mx = juce::jmax (mx, d[i]); }
            }
            s.overviewMin[(size_t) b] = mn; s.overviewMax[(size_t) b] = mx;
        }
    }

    // Transient candidates: rise of high-passed energy in 5.8 ms hops (log domain), normalised strengths.
    inline void findOnsets (SampleData& s)
    {
        const int hop = juce::jmax (64, (int) (s.sampleRate * 0.0058));
        const int frames = s.numFrames / hop;
        std::vector<float> e ((size_t) juce::jmax (1, frames), 0.0f);
        for (int f = 0; f < frames; ++f)
        {
            double acc = 0;
            for (int c = 0; c < s.numChannels; ++c)
            {
                const float* d = s.channel (c, false);
                for (int i = f * hop + 1; i < (f + 1) * hop; ++i) { const float hp = d[i] - d[i - 1] * 0.95f; acc += (double) hp * hp + 0.25 * d[i] * d[i]; }
            }
            e[(size_t) f] = (float) (10.0 * std::log10 (acc / hop + 1.0e-10));
        }
        std::vector<float> flux ((size_t) juce::jmax (1, frames), 0.0f);
        float mx = 1.0e-6f;
        for (int f = 2; f < frames; ++f)
        {
            float ref = e[(size_t) f - 1];
            for (int k = 2; k <= 4 && f - k >= 0; ++k) ref = juce::jmax (ref, e[(size_t) (f - k)] - 1.5f * (float) (k - 1));
            const float level = juce::jlimit (0.0f, 1.0f, (e[(size_t) f] + 60.0f) / 60.0f);   // ignore rises in near-silence
            flux[(size_t) f] = juce::jmax (0.0f, e[(size_t) f] - ref) * level;
            mx = juce::jmax (mx, flux[(size_t) f]);
        }
        s.onsets.clear();
        const int minGap = juce::jmax (1, (int) (0.045 * s.sampleRate / hop));
        int last = -minGap;
        for (int f = 1; f + 1 < frames; ++f)
        {
            const float v = flux[(size_t) f];
            if (v > 0.06f * mx && v >= flux[(size_t) f - 1] && v >= flux[(size_t) f + 1] && f - last >= minGap)
            {
                // refine to the sample where the hit actually starts
                const int a = juce::jmax (0, (f - 1) * hop), b = juce::jmin (s.numFrames, (f + 2) * hop);
                float peak = 1.0e-9f;
                for (int c = 0; c < s.numChannels; ++c) { const float* d = s.channel (c, false); for (int i = a; i < b; ++i) peak = juce::jmax (peak, std::abs (d[i])); }
                int pos = f * hop;
                for (int i = a; i < b; ++i)
                {
                    float m = 0.0f;
                    for (int c = 0; c < s.numChannels; ++c) m = juce::jmax (m, std::abs (s.channel (c, false)[i]));
                    if (m > 0.12f * peak) { pos = i; break; }
                }
                s.onsets.push_back ({ juce::jmax (0, pos - (int) (0.0005 * s.sampleRate)), v / mx });
                last = f;
            }
        }
    }

    // YIN pitch estimate on the loudest 100 ms region; returns Hz or 0.
    inline double detectPitch (const SampleData& s)
    {
        const int win = juce::jmin (s.numFrames, (int) (s.sampleRate * 0.1));
        if (win < 1024) return 0.0;
        // loudest window
        int best = 0; double bestE = -1;
        for (int a = 0; a + win <= s.numFrames; a += win / 2)
        {
            double e = 0; const float* d = s.channel (0, false);
            for (int i = a; i < a + win; i += 4) e += d[i] * d[i];
            if (e > bestE) { bestE = e; best = a; }
        }
        std::vector<float> x ((size_t) win);
        for (int i = 0; i < win; ++i)
        {
            float v = 0; for (int c = 0; c < s.numChannels; ++c) v += s.channel (c, false)[best + i];
            x[(size_t) i] = v;
        }
        const int maxLag = juce::jmin (win / 2, (int) (s.sampleRate / 40.0));
        const int minLag = (int) (s.sampleRate / 2000.0);
        const int W = win - maxLag;
        std::vector<double> d ((size_t) maxLag + 1, 0.0), cm ((size_t) maxLag + 1, 1.0);
        for (int tau = 1; tau <= maxLag; ++tau)
        {
            double acc = 0;
            for (int i = 0; i < W; ++i) { const double df = x[(size_t) i] - x[(size_t) (i + tau)]; acc += df * df; }
            d[(size_t) tau] = acc;
        }
        double run = 0;
        for (int tau = 1; tau <= maxLag; ++tau) { run += d[(size_t) tau]; cm[(size_t) tau] = run > 0 ? d[(size_t) tau] * tau / run : 1.0; }
        int tauEst = -1;
        for (int tau = minLag; tau < maxLag; ++tau)
            if (cm[(size_t) tau] < 0.12) { while (tau + 1 < maxLag && cm[(size_t) tau + 1] < cm[(size_t) tau]) ++tau; tauEst = tau; break; }
        if (tauEst < 0)
        {
            double mn = 1e9; for (int tau = minLag; tau < maxLag; ++tau) if (cm[(size_t) tau] < mn) { mn = cm[(size_t) tau]; tauEst = tau; }
            if (mn > 0.35) return 0.0;
        }
        // parabolic refinement
        double t = tauEst;
        if (tauEst > 1 && tauEst < maxLag)
        {
            const double a = cm[(size_t) tauEst - 1], b = cm[(size_t) tauEst], c = cm[(size_t) tauEst + 1];
            const double den = a - 2 * b + c;
            if (std::abs (den) > 1e-12) t += 0.5 * (a - c) / den;
        }
        return s.sampleRate / t;
    }

    // Tempo of a loop: the loop's length is a whole number of beats, so try 1..64 beats and keep the tempo
    // (70..180 BPM, or the doubled / halved one) whose 16th grid the transients fit best.
    inline double estimateBpm (const SampleData& s)
    {
        const double secs = s.numFrames / s.sampleRate;
        if (secs < 0.8 || s.onsets.size() < 3) return 0.0;
        double best = 0.0, bestScore = -1.0;
        for (int beats = 1; beats <= 128; ++beats)
        {
            const double bpm = beats * 60.0 / secs;
            if (bpm < 60.0 || bpm > 200.0) continue;
            const double step = secs / (beats * 4.0);   // 16th in seconds
            double score = 0.0, wsum = 0.0;
            for (const auto& [pos, strength] : s.onsets)
            {
                const double t = pos / s.sampleRate, q = t / step;
                const double err = std::abs (q - std::round (q));   // 0..0.5 of a 16th
                const bool onBeat = ((int) std::llround (q)) % 4 == 0;
                score += strength * (1.0 - 2.0 * err) * (onBeat ? 1.3 : 1.0);
                wsum += strength;
            }
            score /= juce::jmax (1.0e-9, wsum);
            score -= 0.002 * std::abs (bpm - 110.0) / 10.0;   // mild preference for common tempi
            if (score > bestScore) { bestScore = score; best = bpm; }
        }
        return bestScore > 0.55 ? best : 0.0;
    }

    // Builds a padded, analysed sample from decoded audio.
    inline SampleData::Ptr makeSample (const juce::AudioBuffer<float>& src, double sampleRate, const juce::String& name, const juce::String& path)
    {
        SampleData::Ptr s (new SampleData());
        const int ch = juce::jlimit (1, 2, src.getNumChannels());
        const int n = src.getNumSamples();
        s->numFrames = n; s->numChannels = ch; s->sampleRate = sampleRate; s->name = name; s->path = path;
        s->fwd.setSize (ch, n + 2 * SampleData::pad); s->fwd.clear();
        s->rev.setSize (ch, n + 2 * SampleData::pad); s->rev.clear();
        for (int c = 0; c < ch; ++c)
        {
            s->fwd.copyFrom (c, SampleData::pad, src, c, 0, n);
            float* r = s->rev.getWritePointer (c) + SampleData::pad;
            const float* f = src.getReadPointer (c);
            for (int i = 0; i < n; ++i) r[i] = f[n - 1 - i];
        }
        buildOverview (*s);
        findOnsets (*s);
        s->detectedHz = detectPitch (*s);
        s->detectedBpm = estimateBpm (*s);
        return s;
    }

    // Selects slice boundaries: mode 0 = auto (sensitivity 0..1), else equal divisions.
    inline int computeSlices (const SampleData& s, int divisions, float sensitivity, double startN, double endN, int* out)
    {
        const int a = (int) (startN * s.numFrames), b = juce::jmax (a + 2, (int) (endN * s.numFrames));
        int n = 0;
        out[n++] = a;
        if (divisions > 0)
        {
            for (int k = 1; k < divisions && n < kMaxSlices; ++k) out[n++] = a + (int) ((int64_t) (b - a) * k / divisions);
        }
        else
        {
            const float thr = 0.65f * (1.0f - sensitivity) * (1.0f - sensitivity);
            for (const auto& [pos, strength] : s.onsets)
                if (pos > a + 64 && pos < b - 64 && strength >= thr && n < kMaxSlices) out[n++] = pos;
        }
        out[n] = b;
        return n;   // slice count
    }
}

} // namespace smp
