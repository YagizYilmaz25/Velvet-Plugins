#pragma once

// Velvet Amp – "BassPick" bass amplifier model.
// Three voices built from bass-amp behaviour, not copied circuits:
//   Vintage – all-tube head: warm two-stage preamp, low-mid weight, sagging tube power stage
//   Modern  – clean, punchy solid-state / class-D head with a tight, extended low end
//   Grit    – bass overdrive: only the band above ~160 Hz is driven, the lows stay clean (LR4 split)
// Active tone stack (bass / mid with a 5-position frequency selector / treble / ultra-high),
// bright switch, DI blend and a power-stage sag control.

#include <juce_dsp/juce_dsp.h>
#include "DriveEngine.h"   // dv::SVF, dv::OnePole, dv::fastTanh
#include <cmath>
#include <vector>

namespace bp
{
inline juce::StringArray voiceNames() { return { "Vintage", "Modern", "Grit" }; }
inline juce::StringArray midFreqNames() { return { "220 Hz", "450 Hz", "800 Hz", "1.6 kHz", "3 kHz" }; }

struct Params
{
    int voice = 0;
    float gain = 5, bass = 5, mid = 5, treble = 5, presence = 5, master = 5;   // 0..10, 5 = flat for the EQ
    float sag = 0.3f;        // 0..1
    bool bright = false;
    int midFreq = 1;         // index into midFreqNames()
    float blend = 0.0f;      // 0 = all amp, 1 = all clean DI
};

class Engine
{
public:
    void prepare (double sampleRate, int maxBlock)
    {
        fs = (float) sampleRate;
        block = juce::jmax (16, maxBlock);
        os = std::make_unique<juce::dsp::Oversampling<float>> (1, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
        os->initProcessing ((size_t) block);
        di.assign ((size_t) block, 0.0f);
        low.assign ((size_t) block, 0.0f);
        reset();
        dirty = true;
    }

    void reset()
    {
        for (auto* f : { &sub, &preA, &preB, &bright, &xl1, &xl2, &xh1, &xh2, &gritLp, &gritMid, &vA, &vB, &vC,
                         &tBass, &tMid, &tTreble, &tPres, &diHp })
            f->reset();
        for (auto& f : osStage) f.reset();
        env = 0.0f; diEnv = 0.0f;
        if (os) os->reset();
    }

    void setParams (const Params& np)
    {
        if (np.voice != p.voice || np.gain != p.gain || np.bass != p.bass || np.mid != p.mid || np.treble != p.treble
            || np.presence != p.presence || np.master != p.master || np.sag != p.sag || np.bright != p.bright
            || np.midFreq != p.midFreq || np.blend != p.blend)
        { p = np; dirty = true; }
    }

    // latency of the oversampling filters, in samples at the host rate
    float latencySamples() const { return os ? os->getLatencyInSamples() : 0.0f; }

    // mono, in place; n <= maxBlock
    void process (float* x, int n)
    {
        if (dirty) update();
        // ---- input: subsonic filter, keep a DI copy for the blend ----
        for (int i = 0; i < n; ++i) { x[i] = sub.process (x[i]); di[(size_t) i] = x[i]; }

        // ---- voice-specific front end (base rate) ----
        if (p.voice == 2)
        {
            // Linkwitz-Riley 4th-order split at 160 Hz: lows bypass the drive
            for (int i = 0; i < n; ++i)
            {
                low[(size_t) i] = xl2.process (xl1.process (x[i]));
                x[i] = xh2.process (xh1.process (x[i]));
            }
        }
        for (int i = 0; i < n; ++i)
        {
            float v = preB.process (preA.process (x[i]));
            if (p.bright) v = bright.process (v);
            x[i] = v * drive;
        }

        // ---- nonlinear preamp at 4x ----
        {
            float* chans[1] = { x };
            juce::dsp::AudioBlock<float> blk (chans, 1, (size_t) n);
            auto up = os->processSamplesUp (blk);
            float* u = up.getChannelPointer (0);
            const int un = (int) up.getNumSamples();
            if (p.voice == 0)
            {
                for (int i = 0; i < un; ++i)
                {
                    // stage 1: biased triode-like curve (even harmonics), stage 2: gentler, symmetric
                    float v = std::tanh (u[i] + 0.22f) - bias1;
                    v = osStage[0].process (v) * 1.6f;                 // interstage coupling (HP 25 Hz at 4x)
                    v = std::tanh (v * stage2) / stage2Norm;
                    u[i] = osStage[1].process (v);                      // anti-harsh LP 9 kHz
                }
            }
            else if (p.voice == 1)
            {
                for (int i = 0; i < un; ++i)
                {
                    // smooth op-amp style knee: linear until close to the rail
                    const float v = u[i];
                    const float a = std::abs (v);
                    u[i] = v / std::pow (1.0f + std::pow (a, 3.0f), 1.0f / 3.0f);
                }
            }
            else
            {
                for (int i = 0; i < un; ++i)
                {
                    // asymmetric diode clipping
                    const float v = u[i];
                    u[i] = v >= 0.0f ? std::atan (v * 1.4f) * 0.64f : std::atan (v * 1.9f) * 0.52f;
                    u[i] = osStage[1].process (u[i]);
                }
            }
            os->processSamplesDown (blk);
        }

        // ---- post-preamp voicing + active tone stack (base rate) ----
        for (int i = 0; i < n; ++i)
        {
            float v = x[i] * postGain;
            if (p.voice == 2) v = gritMid.process (gritLp.process (v)) + low[(size_t) i] * gritLowGain;
            v = vC.process (vB.process (vA.process (v)));
            v = tPres.process (tTreble.process (tMid.process (tBass.process (v))));
            x[i] = v;
        }

        // ---- power stage: sag compression + soft clip ----
        const float atk = envAtk, rel = envRel;
        for (int i = 0; i < n; ++i)
        {
            float v = x[i] * powerIn;
            const float a = std::abs (v);
            env = a > env ? a + (env - a) * atk : a + (env - a) * rel;
            v *= 1.0f / (1.0f + sagAmt * env);
            if (p.voice == 1) v = v / std::pow (1.0f + std::pow (std::abs (v), 4.0f), 0.25f);   // clean, hard-ish ceiling
            else v = dv::fastTanh (v);
            x[i] = v * outGain;
        }

        // ---- DI blend (level-matched clean signal) ----
        if (p.blend > 0.001f)
        {
            for (int i = 0; i < n; ++i)
            {
                const float d = diHp.process (di[(size_t) i]);
                const float a = std::abs (d);
                diEnv = a > diEnv ? a : diEnv * 0.9995f;
                x[i] = x[i] * (1.0f - p.blend) + d * diGain * p.blend;
            }
        }
    }

private:
    void update()
    {
        dirty = false;
        const float g = juce::jlimit (0.0f, 10.0f, p.gain);
        sub.set (dv::SVF::HP, 28.0f, 0.707f, 0.0f, fs);
        diHp.set (dv::SVF::HP, 35.0f, 0.707f, 0.0f, fs);
        bright.set (dv::SVF::HighShelf, 4500.0f, 0.7f, 6.0f, fs);
        xl1.set (dv::SVF::LP, 160.0f, 0.7071f, 0.0f, fs); xl2.set (dv::SVF::LP, 160.0f, 0.7071f, 0.0f, fs);
        xh1.set (dv::SVF::HP, 160.0f, 0.7071f, 0.0f, fs); xh2.set (dv::SVF::HP, 160.0f, 0.7071f, 0.0f, fs);
        const float fsOs = fs * 4.0f;
        osStage[0].set (dv::SVF::HP, 25.0f, 0.707f, 0.0f, fsOs);
        switch (p.voice)
        {
            case 0:   // Vintage
                preA.set (dv::SVF::LowShelf, 90.0f, 0.7f, 2.5f, fs);
                preB.set (dv::SVF::LP, 7500.0f, 0.707f, 0.0f, fs);
                drive = juce::Decibels::decibelsToGain (-16.0f + g * 3.2f);
                stage2 = 1.0f + g * 0.25f; stage2Norm = std::tanh (stage2);
                bias1 = std::tanh (0.22f);
                osStage[1].set (dv::SVF::LP, 9000.0f, 0.707f, 0.0f, fsOs);
                postGain = juce::Decibels::decibelsToGain (6.0f - g * 1.4f);
                vA.set (dv::SVF::Bell, 140.0f, 0.8f, 2.0f, fs);      // low-mid weight
                vB.set (dv::SVF::Bell, 2400.0f, 0.9f, -2.0f, fs);
                vC.set (dv::SVF::LP, 6000.0f, 0.6f, 0.0f, fs);        // speaker-ish top
                sagAmt = 0.4f + p.sag * 3.0f;
                powerIn = juce::Decibels::decibelsToGain (-6.0f + (p.master - 5.0f) * 1.8f);
                outGain = juce::Decibels::decibelsToGain (-1.5f);
                break;
            case 1:   // Modern
                preA.set (dv::SVF::LowShelf, 45.0f, 0.7f, 2.0f, fs);
                preB.set (dv::SVF::LP, 16000.0f, 0.707f, 0.0f, fs);
                drive = juce::Decibels::decibelsToGain (-16.0f + g * 2.6f);
                osStage[1].set (dv::SVF::LP, 16000.0f, 0.707f, 0.0f, fsOs);
                postGain = juce::Decibels::decibelsToGain (14.0f - g * 2.2f);
                vA.set (dv::SVF::Bell, 70.0f, 0.9f, 1.5f, fs);        // tight sub punch
                vB.set (dv::SVF::Bell, 420.0f, 0.9f, -1.5f, fs);      // clear low-mids
                vC.set (dv::SVF::HighShelf, 5000.0f, 0.7f, 1.0f, fs); // growl / string definition
                sagAmt = p.sag * 1.2f;
                powerIn = juce::Decibels::decibelsToGain (-4.0f + (p.master - 5.0f) * 1.6f);
                outGain = juce::Decibels::decibelsToGain (5.0f);
                break;
            default:  // Grit
                preA.set (dv::SVF::Bell, 900.0f, 0.7f, 3.0f, fs);
                preB.set (dv::SVF::LP, 9000.0f, 0.707f, 0.0f, fs);
                drive = juce::Decibels::decibelsToGain (-4.0f + g * 4.0f);
                osStage[1].set (dv::SVF::LP, 7000.0f, 0.707f, 0.0f, fsOs);
                postGain = juce::Decibels::decibelsToGain (2.0f - g * 0.6f);
                gritLp.set (dv::SVF::LP, 4500.0f, 0.707f, 0.0f, fs);
                gritMid.set (dv::SVF::Bell, 1200.0f, 0.8f, 3.0f, fs);
                gritLowGain = 4.0f;
                vA.set (dv::SVF::Bell, 100.0f, 0.8f, 1.5f, fs);
                vB.set (dv::SVF::Bell, 2800.0f, 1.0f, -1.5f, fs);
                vC.set (dv::SVF::LP, 7500.0f, 0.6f, 0.0f, fs);
                sagAmt = 0.3f + p.sag * 2.0f;
                powerIn = juce::Decibels::decibelsToGain (-5.0f + (p.master - 5.0f) * 1.8f);
                outGain = juce::Decibels::decibelsToGain (-4.5f);
                break;
        }
        static const float midHz[5] = { 220.0f, 450.0f, 800.0f, 1600.0f, 3000.0f };
        tBass.set (dv::SVF::LowShelf, 70.0f, 0.7f, (p.bass - 5.0f) * 3.0f, fs);
        tMid.set (dv::SVF::Bell, midHz[juce::jlimit (0, 4, p.midFreq)], 0.8f, (p.mid - 5.0f) * 2.4f, fs);
        tTreble.set (dv::SVF::HighShelf, 3200.0f, 0.7f, (p.treble - 5.0f) * 3.0f, fs);
        tPres.set (dv::SVF::HighShelf, 8500.0f, 0.7f, (p.presence - 5.0f) * 2.0f, fs);
        envAtk = std::exp (-1.0f / (0.004f * fs));
        envRel = std::exp (-1.0f / (0.18f * fs));
        diGain = juce::Decibels::decibelsToGain (2.0f);
    }

    Params p;
    bool dirty = true;
    float fs = 48000.0f; int block = 512;
    std::unique_ptr<juce::dsp::Oversampling<float>> os;
    std::vector<float> di, low;
    dv::SVF sub, preA, preB, bright, xl1, xl2, xh1, xh2, gritLp, gritMid, vA, vB, vC, tBass, tMid, tTreble, tPres, diHp;
    dv::SVF osStage[2];
    float drive = 1, stage2 = 1, stage2Norm = 1, bias1 = 0, postGain = 1, gritLowGain = 1;
    float sagAmt = 0, powerIn = 1, outGain = 1, diGain = 1, env = 0, diEnv = 0, envAtk = 0, envRel = 0;
};
} // namespace bp
