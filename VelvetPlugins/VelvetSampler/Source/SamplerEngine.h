#pragma once

// Velvet Sampler – DSP engine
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

struct Voice
{
    bool active = false, released = false, fading = false;
    int note = 60;
    float vel = 1.0f;
    double pos = 0.0;
    int dir = 1;
    double regionStart = 0, regionEnd = 0;  // in frames of the (possibly reversed) buffer
    float pitchSemis = 0.0f, targetSemis = 0.0f;
    float fadeGain = 1.0f, fadeInc = 0.0f;
    int64_t age = 0;
    ADSR amp, flt;
    SVF filter;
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

    Engine()
    {
        for (auto& h : uiHeads) h.store (-1.0f);
        for (auto& n : uiNotes) n.store (0);
        for (auto& s : slicePos) s.store (0);
    }

    void prepare (double sampleRate) { sr = (float) sampleRate; allNotesOff (true); lfoPhase = 0.0f; }

    void setSample (SampleData::Ptr s) { sample = std::move (s); allNotesOff (true); }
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
        if (sample == nullptr || sample->numFrames < 8) return;
        const auto& p = params;
        const auto* s = sample.get();
        const float srRatio = (float) (s->sampleRate / sr);
        const float lfoInc = p.lfoRate / sr;
        const float glideCoef = p.glideMs < 1.0f ? 1.0f : 1.0f - std::exp (-1.0f / (p.glideMs * 0.001f * sr));
        const float outGain = juce::Decibels::decibelsToGain (p.gainDb);
        const int type = p.filterType;
        const float q = 0.5f + p.reso * p.reso * 18.0f;
        const double xfade = juce::jmax (0.0, p.xfadeMs * 0.001 * s->sampleRate);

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

                v.pitchSemis += (v.targetSemis - v.pitchSemis) * glideCoef;
                const float semis = v.pitchSemis + p.transpose + p.fine * 0.01f + bend * p.bendRange + lfoPitch;
                const double ratio = std::exp2 (semis / 12.0f) * srRatio;
                const int table = sinc.tableFor (ratio);

                // read (with loop crossfade)
                float sl, sr2;
                readFrame (*s, table, v.pos, sl, sr2);
                const bool looping = p.mode == 0 && p.loopMode != 0;
                double ls = 0, le = 0;
                if (looping) loopBounds (*s, ls, le);
                if (looping && p.loopMode == 1 && xfade > 1.0)
                {
                    const double xf = juce::jmin (xfade, (le - ls) * 0.5, ls);
                    if (v.pos > le - xf && v.pos < le)
                    {
                        float tl, tr; readFrame (*s, table, v.pos - (le - ls), tl, tr);
                        const float w = (float) ((v.pos - (le - xf)) / xf);
                        const float ga = std::cos (w * juce::MathConstants<float>::halfPi), gb = std::sin (w * juce::MathConstants<float>::halfPi);
                        sl = sl * ga + tl * gb; sr2 = sr2 * ga + tr * gb;
                    }
                }

                // edge fades (start offset and region end) – avoid clicks on non-zero samples
                float edge = 1.0f;
                const double fadeLen = 0.0015 * s->sampleRate;
                if (! looping || p.loopMode == 0)
                {
                    edge = (float) juce::jlimit (0.0, 1.0, (v.regionEnd - v.pos) / fadeLen);
                    if (v.regionStart > 0.5) edge = juce::jmin (edge, (float) juce::jlimit (0.0, 1.0, (v.pos - v.regionStart) / fadeLen + 0.02));
                }

                // advance
                v.pos += ratio * v.dir;
                if (looping)
                {
                    if (p.loopMode == 1) { if (v.pos >= le) v.pos -= (le - ls); }
                    else
                    {
                        if (v.dir > 0 && v.pos >= le) { v.pos = le - (v.pos - le); v.dir = -1; }
                        else if (v.dir < 0 && v.pos <= ls && v.pos < le) { v.pos = ls + (ls - v.pos); v.dir = 1; }
                    }
                }
                else if (v.pos >= v.regionEnd) { v.active = false; continue; }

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
                    }
                    sl = v.filter.tick (sl, 0, 0, type);  sr2 = v.filter.tick (sr2, 0, 1, type);
                    if (type == 2) { sl = v.filter.tick (sl, 1, 0, 1); sr2 = v.filter.tick (sr2, 1, 1, 1); }
                }

                // amp
                if (v.fading)
                {
                    v.fadeGain -= v.fadeInc;
                    if (v.fadeGain <= 0.0f) { v.active = false; continue; }
                }
                const float velGain = 1.0f - p.velAmp * (1.0f - v.vel);
                const float g = ae * velGain * v.fadeGain * edge * lfoVol;
                float gl = g, gr = g;
                if (lfoPan != 0.0f)
                {
                    const float a = (lfoPan + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
                    gl *= std::cos (a) * 1.41421356f; gr *= std::sin (a) * 1.41421356f;
                }
                outL += sl * gl; outR += sr2 * gr;
            }

            L[i] += outL * outGain;
            if (R != nullptr) R[i] += outR * outGain;
        }

        publishUi();
    }

    // ---- helpers usable from the message thread for previews ----
    static void computeRegion (const SampleData& s, const Params& p, int sliceIndex, const int* slices, int sliceCount,
                               double& start, double& end)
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
        if (p.reverse) { const double a = N - end, b = N - start; start = a; end = b; }
    }

private:
    void loopBounds (const SampleData& s, double& ls, double& le) const
    {
        const double N = (double) s.numFrames;
        double a = juce::jlimit (0.0, N - 2.0, (double) params.loopStart * N);
        double b = juce::jlimit (a + 16.0, N, (double) params.loopEnd * N);
        // keep the loop inside the play region
        const double rs = juce::jlimit (0.0, N - 2.0, (double) params.start * N), re = juce::jlimit (rs + 1.0, N, (double) params.end * N);
        a = juce::jlimit (rs, re - 16.0, a); b = juce::jlimit (a + 16.0, re, b);
        if (params.reverse) { const double x = N - b, y = N - a; a = x; b = y; }
        ls = a; le = b;
    }

    inline void readFrame (const SampleData& s, int table, double pos, float& l, float& r) const
    {
        pos = juce::jlimit (-4.0, (double) s.numFrames + 4.0, pos);
        l = sinc.read (table, s.channel (0, params.reverse), pos);
        r = s.numChannels > 1 ? sinc.read (table, s.channel (1, params.reverse), pos) : l;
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
        computeRegion (*s, p, sliceIndex, sl, count, a, b);

        v.active = true; v.released = false; v.fading = false; v.fadeGain = 1.0f;
        v.note = note; v.vel = vel; v.dir = 1;
        v.regionStart = a; v.regionEnd = b; v.pos = a;
        v.targetSemis = p.mode == 0 ? (float) (note - p.root) : 0.0f;
        v.pitchSemis = fromSemis > -900.0f ? fromSemis : v.targetSemis;
        v.age = ++ageCounter;
        v.amp.set (p.a, p.d, p.s, p.r, sr);
        v.flt.set (p.fa, p.fd, p.fs, p.fr, sr);
        v.amp.noteOn (retrigEnv); v.flt.noteOn (retrigEnv);
        v.filter.reset(); v.coefCounter = 0;
    }

    void noteOn (int note, float vel)
    {
        if (sample == nullptr) return;
        setNoteBit (note, true);
        const auto& p = params;
        if (p.voiceMode == 0 || p.mode != 0)
        {
            // poly (Slice and One-Shot are always poly; the same key retriggers itself)
            for (auto& v : voices) if (v.active && ! v.fading && v.note == note) startFade (v);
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
                const double fwd = params.reverse ? N - v.pos : v.pos;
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
    SampleData::Ptr sample;
    SincBank sinc;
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
