#pragma once

// Velvet Yakamoz (formerly Velvet Synth) – "space" effects at the host rate, after the chorus and before the output gain:
//   HPF    : Juno-style 12 dB high-pass that thins the low end (20 Hz = off)
//   ECHO   : the Velvet Delay engine (tape character, ping-pong, tempo-synced)
//   REVERB : the Velvet Reverb engine (plate / room / hall / chamber, 1980s colour)
// Both sends run only while their mix is above zero (plus their tail), so old patches cost nothing extra.

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
#include "../../VelvetReverb/Source/ReverbEngine.h"
#include "../../VelvetDelay/Source/DelayEngine.h"

namespace vsynth
{

struct SpaceParams
{
    float hpfHz = 20.0f;
    int   echoDiv = 2;        // index into echoDivisions()
    float echoFeedback = 0.35f;
    float echoMix = 0.0f;     // 0..1
    float echoTone = 0.5f;    // 0 dark .. 1 bright
    int   verbType = 0;       // 0 Plate, 1 Room, 2 Hall, 3 Chamber
    float verbDecay = 2.5f;   // seconds
    float verbMix = 0.0f;     // 0..1
};

// Echo divisions shown in the UI, as indices into dl::divisionBeats()
//  1/16, 1/8T, 1/8, 1/8., 1/4, 1/4., 1/2
inline const std::array<int, 7>& echoDivisions() { static const std::array<int, 7> d { 3, 4, 6, 8, 9, 11, 12 }; return d; }
// Reverb types shown in the UI, as Velvet Reverb modes (0 Room, 1 Chamber, 2 Hall, 3 Plate)
inline const std::array<int, 4>& verbModes() { static const std::array<int, 4> m { 3, 0, 2, 1 }; return m; }

class SpaceFx
{
public:
    void prepare (double sampleRate, int maxBlock)
    {
        sr = (float) sampleRate;
        reverb.prepare (sampleRate);
        delay.prepare (sampleRate);
        const auto n = (size_t) std::max (1, maxBlock);
        for (auto* b : { &sendL, &sendR, &wetL, &wetR }) b->assign (n, 0.0f);
        hpState = {};
        echoTail = verbTail = 0;
        fbPhase = hpPhase = 0;
        echoMixSm = verbMixSm = 0.0f;
        hpfSm = 20.0f;
        lastVerbType = -1;
        lastDecay = -1.0f;
        lastEchoTone = -1.0f;
        lastEchoDiv = -1;
        typeGain = 1.0f;
        applyParams (params, true);
    }

    void setParams (const SpaceParams& p) { params = p; applyParams (p, false, false); }

    void process (float* L, float* R, int n, double bpm)
    {
        if ((size_t) n > sendL.size())
            for (auto* b : { &sendL, &sendR, &wetL, &wetR }) b->assign ((size_t) n, 0.0f);

        processHpf (L, R, n);

        const bool echoActive = params.echoMix > 0.0005f || echoMixSm > 0.0005f || echoTail > 0;
        const bool verbActive = params.verbMix > 0.0005f || verbMixSm > 0.0005f || verbTail > 0;
        if (! echoActive && ! verbActive) return;

        // both sends take the same dry signal (parallel, like an aux send on a desk)
        std::copy (L, L + n, sendL.begin());
        std::copy (R, R + n, sendR.begin());

        if (echoActive)
        {
            std::copy (sendL.begin(), sendL.begin() + n, wetL.begin());
            std::copy (sendR.begin(), sendR.begin() + n, wetR.begin());
            dl::BlockInfo info; info.bpm = bpm > 1.0 ? bpm : 120.0;
            // feedback is glided in 32-sample steps: a sudden jump inside a full echo loop ticks
            const float fbTarget = std::clamp (params.echoFeedback, 0.0f, 0.9f);
            const float fbCoef = 1.0f - std::exp (-32.0f / (0.05f * sr));
            // (the 32-sample grid runs on across blocks, so the result does not depend on the host block size)
            for (int start = 0; start < n; )
            {
                if (fbPhase == 0 && std::abs (fbTarget - echoFbSm) > 1.0e-4f)
                {
                    echoFbSm += fbCoef * (fbTarget - echoFbSm);
                    if (std::abs (fbTarget - echoFbSm) <= 1.0e-4f) echoFbSm = fbTarget;
                    setEcho (params, echoFbSm);
                }
                const int len = std::min (32 - fbPhase, n - start);
                delay.process (wetL.data() + start, wetR.data() + start, len, info);
                start += len;
                fbPhase = (fbPhase + len) & 31;
            }
            const float coef = 1.0f - std::exp (-1.0f / (0.03f * sr));
            for (int i = 0; i < n; ++i)
            {
                echoMixSm += coef * (params.echoMix - echoMixSm);
                const float m = echoMixSm * echoMixSm * 1.6f;           // perceptual send curve
                L[i] += wetL[(size_t) i] * m;
                R[i] += wetR[(size_t) i] * m;
                // the reverb also gets the echoes (they smear into the room, as on the records)
                sendL[(size_t) i] += wetL[(size_t) i] * m * 0.6f;
                sendR[(size_t) i] += wetR[(size_t) i] * m * 0.6f;
            }
            echoTail = params.echoMix > 0.0005f ? (int) (sr * 8.0f) : std::max (0, echoTail - n);
        }

        if (verbActive)
        {
            if (std::clamp (params.verbType, 0, 3) != lastVerbType && typeGain <= 0.0005f)
            {
                applyParams (params, true);      // tank is silent now: switch the room type
                typeGain = 0.0f;
            }
            reverb.process (sendL.data(), sendR.data(), wetL.data(), wetR.data(), n);
            const float coef = 1.0f - std::exp (-1.0f / (0.03f * sr));
            const float typeCoef = 1.0f - std::exp (-1.0f / (0.012f * sr));
            const float typeTarget = std::clamp (params.verbType, 0, 3) != lastVerbType ? 0.0f : 1.0f;
            for (int i = 0; i < n; ++i)
            {
                verbMixSm += coef * (params.verbMix - verbMixSm);
                typeGain += typeCoef * (typeTarget - typeGain);
                if (typeTarget < 0.5f && typeGain < 0.0005f) typeGain = 0.0f;
                const float m = verbMixSm * verbMixSm * 1.6f * typeGain;
                L[i] += wetL[(size_t) i] * m;
                R[i] += wetR[(size_t) i] * m;
            }
            verbTail = params.verbMix > 0.0005f ? (int) (sr * (params.verbDecay * 1.6f + 0.5f)) : std::max (0, verbTail - n);
        }
    }

    double tailSeconds() const { return std::max (8.0, (double) params.verbDecay * 1.6 + 0.5); }

private:
    // allowTypeChange = false keeps the current room type until the wet signal has faded out (see process)
    void applyParams (const SpaceParams& p, bool force, bool allowTypeChange = true)
    {
        const int type = (allowTypeChange || lastVerbType < 0) ? std::clamp (p.verbType, 0, 3) : lastVerbType;
        if (force || type != lastVerbType || std::abs (p.verbDecay - lastDecay) > 1.0e-4f)
        {
            velvet::Params rp;
            rp.mode = verbModes()[(size_t) type];
            rp.color = 2;                                    // 1980s
            rp.decaySec = std::max (0.2f, p.verbDecay);
            rp.size = rp.mode == 0 ? 0.4f : (rp.mode == 3 ? 0.6f : (rp.mode == 1 ? 0.55f : 0.75f));
            rp.predelayMs = rp.mode == 2 ? 25.0f : 12.0f;
            rp.diffusion = 0.82f;
            rp.earlyLate = rp.mode == 0 ? 0.55f : 0.8f;
            rp.modDepth = 0.45f; rp.modRate = 0.5f;
            rp.bassMult = 0.85f; rp.bassXHz = 300.0f;
            rp.hiDampHz = 7500.0f;
            rp.lowCutHz = 200.0f; rp.highCutHz = 11000.0f;
            rp.width = 1.0f;
            rp.duck = 0.0f;
            reverb.setParams (rp);
            lastVerbType = type; lastDecay = p.verbDecay;
        }

        const int div = std::clamp (p.echoDiv, 0, (int) echoDivisions().size() - 1);
        if (force) echoFbSm = std::clamp (p.echoFeedback, 0.0f, 0.9f);
        if (force || div != lastEchoDiv || std::abs (p.echoTone - lastEchoTone) > 0.0f)
            setEcho (p, echoFbSm);
    }

    void setEcho (const SpaceParams& p, float feedback)
    {
        const int div = std::clamp (p.echoDiv, 0, (int) echoDivisions().size() - 1);
        {
            dl::Params dp;
            dp.mode = 1;                 // tape
            dp.stereo = 1;               // ping-pong
            dp.sync = true;
            dp.divL = dp.divR = echoDivisions()[(size_t) div];
            dp.link = true;
            dp.feedback = std::clamp (feedback, 0.0f, 0.9f);
            dp.lowCutHz = 250.0f;
            dp.highCutHz = 2500.0f * std::pow (4.0f, std::clamp (p.echoTone, 0.0f, 1.0f));   // 2.5 .. 10 kHz
            dp.drive = 0.15f; dp.mod = 0.2f;
            dp.duck = 0.0f; dp.width = 1.0f; dp.mix = 1.0f; dp.outDb = 0.0f;
            delay.setParams (dp);
            lastEchoDiv = div; lastEchoTone = p.echoTone;
        }
    }

    void processHpf (float* L, float* R, int n)
    {
        const float target = std::clamp (params.hpfHz, 20.0f, 2000.0f);
        if (target <= 20.5f && hpfSm <= 20.5f) { hpState = {}; hpPhase = (hpPhase + n) & 15; return; }

        const float smooth16 = 1.0f - std::exp (-16.0f / (0.02f * sr));
        float* ch[2] = { L, R };
        // TPT state-variable high-pass, 12 dB/oct, Q 0.6 (soft knee like the Juno's)
        for (int i = 0; i < n; ++i)
        {
            if (hpPhase == 0)
            {
                hpfSm += smooth16 * (target - hpfSm);
                const float g = std::tan (3.14159265f * std::min (hpfSm, 0.45f * sr) / sr);
                const float k = 1.0f / 0.6f;
                cg = g; ck = k; ca1 = 1.0f / (1.0f + g * (g + k));
            }
            for (int c = 0; c < 2; ++c)
            {
                auto& s = hpState[(size_t) c];
                const float x = ch[c][i];
                const float v3 = x - s[1];
                const float v1 = ca1 * s[0] + cg * ca1 * v3;
                const float v2 = s[1] + cg * v1;
                s[0] = 2.0f * v1 - s[0];
                s[1] = 2.0f * v2 - s[1];
                ch[c][i] = x - ck * v1 - v2;
            }
            hpPhase = (hpPhase + 1) & 15;
        }
    }

    SpaceParams params;
    velvet::ReverbEngine reverb;
    dl::Engine delay;
    std::vector<float> sendL, sendR, wetL, wetR;
    std::array<std::array<float, 2>, 2> hpState {};
    float sr = 48000.0f;
    float echoMixSm = 0.0f, verbMixSm = 0.0f, hpfSm = 20.0f, typeGain = 1.0f, echoFbSm = 0.35f;
    float cg = 0.0f, ck = 1.0f, ca1 = 1.0f;
    int echoTail = 0, verbTail = 0, fbPhase = 0, hpPhase = 0;
    int lastVerbType = -1, lastEchoDiv = -1;
    float lastDecay = -1.0f, lastEchoTone = -1.0f;
};

} // namespace vsynth
