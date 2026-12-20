#pragma once

// Velvet Amp – extra stompboxes
//   COMP      : Dyna/Ross-style sustainer with a blend knob (parallel compression), before the drives
//   GERMANIUM : germanium-transistor overdrive with germanium diodes (soft, warm, lots of 2nd harmonic), 4x oversampled
//   VIBE      : four-stage photocell phaser with the lamp's lazy, lopsided sweep (chorus or vibrato)
//   TREMOLO   : amplitude tremolo with a soft (sine) to hard (square-ish) shape, in the stereo FX loop
// Every pedal fades in and out over ~12 ms when its footswitch is pressed, so nothing clicks.

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <cmath>
#include <memory>
#include <vector>
#include "DriveEngine.h"

namespace xp
{

// footswitch crossfade shared by all pedals
struct Fade
{
    float v = 0.0f, step = 0.001f;
    void prepare (double sr) { step = 1.0f / (0.012f * (float) sr); }
    inline float next (bool on) { v = on ? juce::jmin (1.0f, v + step) : juce::jmax (0.0f, v - step); return v; }
    bool silent (bool on) const { return ! on && v <= 0.0f; }
};

//==============================================================================
struct CompParams { float sustain = 0.4f, tone = 0.5f, blend = 0.6f, levelDb = 0.0f; };

class Compressor
{
public:
    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        fade.prepare (sampleRate);
        reset();
    }
    void reset() { env = 0.0f; gr = 1.0f; tone.reset(); fade.v = 0.0f; }
    void setParams (const CompParams& p) { P = p; }

    void process (float* x, int n, bool on)
    {
        if (fade.silent (on)) return;
        const float thrDb = -16.0f - 22.0f * P.sustain;           // more SUSTAIN: lower threshold ...
        const float ratio = 3.0f + 9.0f * P.sustain;              // ... and a higher ratio
        const float makeup = juce::Decibels::decibelsToGain (-thrDb * (1.0f - 1.0f / ratio) * 0.55f + P.levelDb);
        const float atk = std::exp (-1.0f / (0.006f * sr)), rel = std::exp (-1.0f / (0.22f * sr));
        const float grAtk = std::exp (-1.0f / (0.003f * sr)), grRel = std::exp (-1.0f / (0.08f * sr));
        tone.set (dv::SVF::HighShelf, 2400.0f, 0.7f, (P.tone - 0.5f) * 12.0f, sr);
        for (int i = 0; i < n; ++i)
        {
            const float dry = x[i];
            const float a = dry * dry;
            env = a > env ? a + (env - a) * atk : a + (env - a) * rel;   // mean-square detector
            const float lv = 10.0f * std::log10 (env + 1.0e-12f);
            // soft knee, 8 dB wide
            const float over = lv - thrDb;
            float cut = 0.0f;
            if (over > 4.0f) cut = over * (1.0f - 1.0f / ratio);
            else if (over > -4.0f) cut = (1.0f - 1.0f / ratio) * (over + 4.0f) * (over + 4.0f) / 16.0f;
            const float g = juce::Decibels::decibelsToGain (-cut);
            gr = g < gr ? g + (gr - g) * grAtk : g + (gr - g) * grRel;
            const float wet = tone.process (dry * gr * makeup);
            const float mixed = dry * (1.0f - P.blend) * juce::Decibels::decibelsToGain (P.levelDb) + wet * P.blend;
            const float f = fade.next (on);
            x[i] = dry + (mixed - dry) * f;
        }
        uiGainReduction = gr;
    }

    float uiGainReduction = 1.0f;

private:
    CompParams P;
    float sr = 48000.0f, env = 0.0f, gr = 1.0f;
    dv::SVF tone;
    Fade fade;
};

//==============================================================================
struct GermParams { float drive = 0.5f, tone = 0.5f, levelDb = 0.0f; };

class GermaniumOD
{
public:
    void prepare (double sampleRate, int maxBlock)
    {
        sr = (float) sampleRate;
        os = std::make_unique<juce::dsp::Oversampling<float>> (1, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
        os->initProcessing ((size_t) maxBlock);
        fo = sr * 4.0f;
        dry.assign ((size_t) maxBlock, 0.0f);
        fade.prepare (sampleRate);
        reset();
    }
    void reset()
    {
        if (os) os->reset();
        for (auto* f : { &inHp, &couple, &dc }) f->reset();
        for (auto* f : { &lowCut, &midHump, &toneLp, &aaLp }) f->reset();
        fade.v = 0.0f;
    }
    void setParams (const GermParams& p) { P = p; }

    void process (float* x, int n, bool on)
    {
        if (fade.silent (on)) return;
        std::copy (x, x + n, dry.begin());
        inHp.set (55.0f, fo); couple.set (25.0f, fo); dc.set (10.0f, fo);
        lowCut.set (dv::SVF::LowShelf, 220.0f, 0.7f, -4.0f, fo);
        midHump.set (dv::SVF::Bell, 850.0f, 0.7f, 3.0f + 2.0f * P.drive, fo);
        toneLp.set (dv::SVF::LP, 1300.0f * std::pow (7.0f, P.tone), 0.65f, 0.0f, fo);
        aaLp.set (dv::SVF::LP, 9000.0f, 0.6f, 0.0f, fo);
        const float g1 = 2.0f + P.drive * P.drive * 38.0f;
        const float level = juce::Decibels::decibelsToGain (P.levelDb) * 0.55f;

        float* chans[1] = { x };
        juce::dsp::AudioBlock<float> block (chans, 1, (size_t) n);
        auto up = os->processSamplesUp (block);
        float* u = up.getChannelPointer (0);
        const int no = (int) up.getNumSamples();
        for (int i = 0; i < no; ++i)
        {
            float v = midHump.process (lowCut.process (inHp.hp (u[i])));
            // germanium transistor stage: low supply, biased off centre -> rounded, lopsided clipping
            v = v * g1 + 0.18f;
            v = (v >= 0.0f ? dv::fastTanh (v) : 0.75f * dv::fastTanh (v / 0.75f)) - 0.178f;
            v = couple.hp (v) * 3.2f;
            // germanium diodes to ground: low, soft knee (about 0.3 V), slightly unequal pair
            v = v >= 0.0f ? 0.32f * dv::fastTanh (v / 0.32f) : 0.29f * dv::fastTanh (v / 0.29f);
            v = aaLp.process (toneLp.process (v));
            u[i] = dc.hp (v) * level * 1.8f;
        }
        os->processSamplesDown (block);
        for (int i = 0; i < n; ++i)
        {
            const float f = fade.next (on);
            x[i] = dry[(size_t) i] + (x[i] - dry[(size_t) i]) * f;
        }
    }

private:
    GermParams P;
    float sr = 48000.0f, fo = 192000.0f;
    std::unique_ptr<juce::dsp::Oversampling<float>> os;
    dv::OnePole inHp, couple, dc;
    dv::SVF lowCut, midHump, toneLp, aaLp;
    std::vector<float> dry;
    Fade fade;
};

//==============================================================================
struct VibeParams { int mode = 0; float speedHz = 2.0f, intensity = 0.6f; };   // mode 0 chorus, 1 vibrato

class Vibe
{
public:
    void prepare (double sampleRate) { sr = (float) sampleRate; fade.prepare (sampleRate); reset(); }
    void reset() { for (auto& z : ap) z = 0.0f; phase = 0.0f; lamp = 0.0f; fade.v = 0.0f; }
    void setParams (const VibeParams& p) { P = p; }

    void process (float* x, int n, bool on)
    {
        if (fade.silent (on)) return;
        static constexpr float base[4] = { 95.0f, 420.0f, 1250.0f, 3600.0f };   // the four stages sit far apart, as in the original
        const float inc = P.speedHz / sr;
        const float lampUp = 1.0f - std::exp (-1.0f / (0.004f * sr)), lampDown = 1.0f - std::exp (-1.0f / (0.035f * sr));
        const float span = 0.4f + 3.2f * P.intensity;
        const float pi = juce::MathConstants<float>::pi;
        for (int i = 0; i < n; ++i)
        {
            phase += inc; if (phase >= 1.0f) phase -= 1.0f;
            // the bulb is driven by the LFO, lights up quickly and fades slowly -> the vibe's lopsided throb
            const float drive = std::pow (0.5f + 0.5f * std::sin (juce::MathConstants<float>::twoPi * phase), 1.6f);
            lamp += (drive - lamp) * (drive > lamp ? lampUp : lampDown);
            const float mul = 1.0f + span * lamp;   // brighter lamp: lower LDR resistance, higher stage frequencies
            float v = x[i];
            for (int s = 0; s < 4; ++s)
            {
                const float t = std::tan (pi * juce::jmin (0.45f * sr, base[s] * mul) / sr);
                const float a = (t - 1.0f) / (t + 1.0f);
                const float y = a * v + ap[(size_t) s];
                ap[(size_t) s] = v - a * y;
                v = y;
            }
            const float throb = 1.0f - 0.12f * P.intensity * lamp;
            const float wet = (P.mode == 0 ? 0.5f * (x[i] + v) * 1.15f : v) * throb;
            const float f = fade.next (on);
            x[i] += (wet - x[i]) * f;
        }
    }

private:
    VibeParams P;
    float sr = 48000.0f, phase = 0.0f, lamp = 0.0f;
    std::array<float, 4> ap {};
    Fade fade;
};

//==============================================================================
struct TremParams { float speedHz = 5.0f, depth = 0.5f, shape = 0.0f; };   // shape 0 soft .. 1 hard

class Tremolo
{
public:
    void prepare (double sampleRate) { sr = (float) sampleRate; fade.prepare (sampleRate); reset(); }
    void reset() { phase = 0.0f; g = 1.0f; fade.v = 0.0f; }
    void setParams (const TremParams& p) { P = p; }

    void process (float* L, float* R, int n, bool on)
    {
        if (fade.silent (on)) { phase = 0.0f; return; }
        const float inc = P.speedHz / sr;
        const float k = 1.0f + 14.0f * P.shape * P.shape;
        const float norm = dv::fastTanh (k);
        const float smooth = 1.0f - std::exp (-1.0f / (0.0015f * sr));   // keeps the hard shape from clicking
        for (int i = 0; i < n; ++i)
        {
            phase += inc; if (phase >= 1.0f) phase -= 1.0f;
            const float lfo = dv::fastTanh (k * std::sin (juce::MathConstants<float>::twoPi * phase)) / norm;   // -1..1
            const float f = fade.next (on);
            const float target = 1.0f - P.depth * f * (0.5f - 0.5f * lfo);
            g += (target - g) * smooth;
            L[i] *= g; R[i] *= g;
        }
    }

private:
    TremParams P;
    float sr = 48000.0f, phase = 0.0f, g = 1.0f;
    Fade fade;
};

} // namespace xp
