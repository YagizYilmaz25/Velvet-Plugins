#pragma once

// Velvet AmpRig – acoustic guitar amps and the pickup / body stage.
//
// AcousticBody: designs a minimum-phase correction IR that turns an under-saddle piezo (or a magnetic pickup) into
// something closer to a microphone in front of the guitar. A piezo hears the string pressure at the bridge, not what
// the body radiates: the body modes below ~250 Hz (Helmholtz air resonance, first top-plate mode) are weak, there is a
// narrow nasal peak around 1-2 kHz ("quack"), a glassy 3-5 kHz edge, and the air of the strings above ~8 kHz is
// missing. The mid/high part of a radiated body response decays like exponentially decaying noise, so a short, soft
// noise tail is added for the woody "room in the box". The Body amount mixes the dry pickup and the corrected
// signal inside the one IR (so there is no comb filtering between two paths) and the result is loudness matched.
//
// Amp: three solid-state / tube-preamp acoustic amps. Very high headroom, active Baxandall-style tone controls,
// an optional optical-style compressor (SAG), AIR shelf (PRESENCE), a 120 Hz body-resonance band (DEPTH; turning it
// down acts like the anti-boom / feedback notch of stage acoustic amps). The clipper runs 4x oversampled and with
// first-order antiderivative anti-aliasing (ADAA) on top, so even the pushed tube model stays free of aliasing.

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <cmath>
#include <complex>
#include <vector>
#include "DriveEngine.h"

namespace ac
{

//==============================================================================
// pickup / body correction
inline juce::StringArray pickupNames() { return { "Off", "Piezo: Dreadnought", "Piezo: Small Body", "Piezo: Jumbo", "Piezo: Nylon", "Magnetic to Acoustic" }; }

struct BodyFeature { float hz, db, q; };
struct BodySpec
{
    float hpHz;                 // low end of the body (below the air resonance the guitar radiates little)
    BodyFeature f[10];
    float lpHz;                 // top roll-off of the radiated sound (nylon strings have less top)
    float tailMs, tailDb;       // decaying noise tail (woody "box" sound)
    int seed;
};

inline const BodySpec& bodySpec (int type)   // 1..5
{
    static const BodySpec s[5] = {
        // DREADNOUGHT: big low end, air resonance ~100 Hz, top mode ~200 Hz, the classic strummed sound
        { 52.0f, { { 100, 7.0f, 3.0f }, { 200, 4.5f, 2.6f }, { 400, 1.0f, 1.6f }, { 250, 1.5f, 0.7f }, { 1350, -5.5f, 1.3f }, { 3900, -3.5f, 1.0f },
                   { 6500, 1.0f, 1.0f }, { 11000, 3.5f, 0.6f }, { 700, -1.0f, 1.2f }, { 2400, 0.5f, 1.4f } }, 17000.0f, 28.0f, -30.0f, 7 },
        // SMALL BODY (concert / parlour): higher air resonance, less boom, focused mids, good for fingerstyle
        { 72.0f, { { 125, 5.0f, 3.0f }, { 240, 4.0f, 2.4f }, { 480, 1.5f, 1.6f }, { 300, 1.0f, 0.8f }, { 1300, -5.0f, 1.3f }, { 3700, -3.0f, 1.0f },
                   { 5600, 1.5f, 1.0f }, { 11000, 3.0f, 0.6f }, { 800, 0.5f, 1.2f }, { 2600, 1.0f, 1.4f } }, 17000.0f, 22.0f, -31.0f, 13 },
        // JUMBO: the biggest box, deepest air resonance, a lot of bloom and a shimmering top
        { 46.0f, { { 92, 8.0f, 3.2f }, { 185, 4.5f, 2.6f }, { 370, 1.0f, 1.6f }, { 230, 2.0f, 0.7f }, { 1400, -5.5f, 1.3f }, { 4000, -3.5f, 1.0f },
                   { 7000, 1.5f, 1.0f }, { 12000, 4.0f, 0.6f }, { 650, -1.5f, 1.2f }, { 2500, 0.5f, 1.4f } }, 17500.0f, 32.0f, -29.0f, 19 },
        // NYLON (classical): soft strings, round mids, little top above ~9 kHz, a softer pick-up edge to tame
        { 55.0f, { { 98, 6.0f, 3.0f }, { 205, 4.0f, 2.4f }, { 410, 1.5f, 1.6f }, { 260, 1.5f, 0.7f }, { 1150, -4.5f, 1.2f }, { 3500, -5.0f, 0.9f },
                   { 5000, 0.5f, 1.0f }, { 9500, 1.0f, 0.7f }, { 650, 1.0f, 1.0f }, { 2200, -0.5f, 1.4f } }, 10500.0f, 26.0f, -31.0f, 29 },
        // MAGNETIC TO ACOUSTIC: an electric guitar pickup is a low-pass with a resonance around 3-5 kHz and thick
        // low mids. Thin the 200-500 Hz region, add the body modes, lift everything above ~2-4 kHz (the published
        // pickup-to-microphone EQ rises from about 2 kHz to 4 kHz and stays up).
        { 62.0f, { { 105, 5.5f, 3.0f }, { 210, 3.0f, 2.4f }, { 330, -4.0f, 0.9f }, { 700, -2.5f, 1.0f }, { 1500, -1.5f, 1.2f }, { 3600, 4.0f, 0.6f },
                   { 7000, 6.0f, 0.6f }, { 11500, 6.0f, 0.7f }, { 4300, -2.0f, 2.0f }, { 2200, 1.5f, 1.0f } }, 18000.0f, 24.0f, -31.0f, 37 },
    };
    return s[juce::jlimit (1, 5, type) - 1];
}

inline float bellDb (float f, float f0, float db, float q)
{
    const float x = std::log2 (f / f0);
    const float bw = 1.0f / (q * 1.1f);
    return db / (1.0f + (x / (0.5f * bw)) * (x / (0.5f * bw)));
}

// type 0 = off (unit impulse), 1..5 = pickupNames()[type]; amount 0..1
inline juce::AudioBuffer<float> designBody (int type, float amount, double sampleRate)
{
    const int irLen = juce::nextPowerOfTwo ((int) (0.085 * sampleRate));
    juce::AudioBuffer<float> out (1, irLen);
    out.clear();
    amount = juce::jlimit (0.0f, 1.0f, amount);
    if (type <= 0 || amount <= 0.001f) { out.setSample (0, 0, 1.0f); return out; }

    const auto& S = bodySpec (type);
    const int order = 15, N = 1 << order;
    std::vector<std::complex<float>> spec ((size_t) N), tmp ((size_t) N);
    std::vector<float> logMag ((size_t) N);
    for (int k = 0; k <= N / 2; ++k)
    {
        const float f = juce::jmax (1.0f, (float) k * (float) sampleRate / (float) N);
        float db = 0.0f;
        for (const auto& F : S.f) db += bellDb (f, F.hz, F.db, F.q);
        db += -10.0f * std::log10 (1.0f + std::pow (S.hpHz / f, 4.0f));                 // 24 dB/oct below the body
        db += -10.0f * std::log10 (1.0f + std::pow (f / S.lpHz, 4.0f));
        db = juce::jlimit (-100.0f, 24.0f, db);
        logMag[(size_t) k] = db * 0.11512925f;
        if (k > 0 && k < N / 2) logMag[(size_t) (N - k)] = logMag[(size_t) k];
    }
    // real cepstrum -> minimum phase
    juce::dsp::FFT fft (order);
    for (int i = 0; i < N; ++i) spec[(size_t) i] = { logMag[(size_t) i], 0.0f };
    fft.perform (reinterpret_cast<juce::dsp::Complex<float>*> (spec.data()), reinterpret_cast<juce::dsp::Complex<float>*> (tmp.data()), true);
    for (int i = 0; i < N; ++i)
    {
        const float w = (i == 0 || i == N / 2) ? 1.0f : (i < N / 2 ? 2.0f : 0.0f);
        spec[(size_t) i] = { tmp[(size_t) i].real() * w, 0.0f };
    }
    fft.perform (reinterpret_cast<juce::dsp::Complex<float>*> (spec.data()), reinterpret_cast<juce::dsp::Complex<float>*> (tmp.data()), false);
    for (int i = 0; i < N; ++i) spec[(size_t) i] = std::exp (tmp[(size_t) i]);
    fft.perform (reinterpret_cast<juce::dsp::Complex<float>*> (spec.data()), reinterpret_cast<juce::dsp::Complex<float>*> (tmp.data()), true);

    std::vector<float> body ((size_t) irLen);
    const int fade = irLen / 4;
    for (int i = 0; i < irLen; ++i)
    {
        float v = tmp[(size_t) i].real();
        if (i > irLen - fade) v *= 0.5f + 0.5f * std::cos (juce::MathConstants<float>::pi * (float) (i - (irLen - fade)) / (float) fade);
        body[(size_t) i] = v;
    }
    // woody tail: decaying noise, softened (one-pole low-pass ~3.5 kHz), starting after ~1.5 ms
    {
        juce::Random rng (S.seed);
        double peakE = 0.0; for (int i = 0; i < 64 && i < irLen; ++i) peakE += (double) body[(size_t) i] * body[(size_t) i];
        const float g = juce::Decibels::decibelsToGain (S.tailDb) * (float) std::sqrt (peakE / 64.0);
        const float tau = S.tailMs * 0.001f * (float) sampleRate;
        const float a = std::exp (-juce::MathConstants<float>::twoPi * 3500.0f / (float) sampleRate);
        const int start = (int) (0.0015 * sampleRate);
        float lp = 0.0f;
        for (int i = start; i < irLen; ++i)
        {
            lp = (1.0f - a) * (rng.nextFloat() * 2.0f - 1.0f) + a * lp;
            const float env = std::exp (-(float) (i - start) / tau) * juce::jmin (1.0f, (float) (i - start) / (0.002f * (float) sampleRate));
            body[(size_t) i] += 3.0f * lp * env * g;
        }
    }
    // loudness match of the corrected path against the dry pickup: equal power over 100 Hz .. 8 kHz with a pink
    // (1/f) weight, which is roughly how a strummed guitar spreads its energy
    {
        std::vector<std::complex<float>> b ((size_t) N), B ((size_t) N);
        for (int i = 0; i < N; ++i) b[(size_t) i] = { i < irLen ? body[(size_t) i] : 0.0f, 0.0f };
        fft.perform (reinterpret_cast<juce::dsp::Complex<float>*> (b.data()), reinterpret_cast<juce::dsp::Complex<float>*> (B.data()), false);
        double e = 0.0, w = 0.0;
        for (int k = 1; k < N / 2; ++k)
        {
            const double f = (double) k * sampleRate / N;
            if (f < 100.0 || f > 8000.0) continue;
            const double wt = 1.0 / f;
            e += wt * std::norm (B[(size_t) k]); w += wt;
        }
        const float gain = e > 1e-20 ? (float) std::sqrt (w / e) : 1.0f;
        for (auto& v : body) v *= gain;
    }
    // Body amount: the dry pickup and the corrected sound mixed in one IR (both start at sample 0, so no comb)
    for (int i = 0; i < irLen; ++i) out.setSample (0, i, amount * body[(size_t) i] + (i == 0 ? 1.0f - amount : 0.0f));
    return out;
}

//==============================================================================
// acoustic amps
inline juce::StringArray modelNames() { return { "Acoustic Clear", "Acoustic Wood", "Acoustic Tube" }; }

struct Params
{
    int model = 0;   // 0 clear, 1 wood, 2 tube
    float gain = 5, bass = 5, mid = 5, treble = 5, presence = 5, master = 5, depth = 5, sag = 0.5f;
    bool bright = false;
};

struct Voicing
{
    float headroom;          // clipper ceiling (lower = breaks up earlier)
    float asym;              // tube preamp: offset into the clipper (even harmonics)
    float preMinDb, preMaxDb;
    float midHz;             // mid control centre
    BodyFeature v[3];        // fixed voicing EQ
    float lpHz;
    float compBase;          // compressor amount added to SAG (tube preamps squash a little by themselves)
    float trimDb;            // output level so the three models sit at about the level of the electric amps
};

inline const Voicing& voicing (int m)
{
    static const Voicing v[3] = {
        // CLEAR: transparent, flat, enormous headroom
        { 2.2f, 0.0f, -6.0f, 18.0f, 750.0f, { { 3200, 0.0f, 1.0f }, { 250, 0.0f, 1.0f }, { 8000, 0.0f, 1.0f } }, 20000.0f, 0.0f, 3.0f },
        // WOOD: warm, a little low-mid weight, rounder and softer top (a 'wood cabinet' character)
        { 1.6f, 0.0f, -6.0f, 18.0f, 600.0f, { { 230, 2.0f, 0.8f }, { 6500, -2.5f, 0.7f }, { 1800, -1.0f, 1.0f } }, 15000.0f, 0.05f, -0.5f },
        // TUBE: tube preamp acoustic amp: even harmonics, slight forward upper mids, breaks up gently when pushed
        { 0.75f, 0.22f, -4.0f, 22.0f, 1000.0f, { { 3300, 1.5f, 0.9f }, { 160, 1.0f, 1.0f }, { 9000, -1.5f, 0.8f } }, 13500.0f, 0.15f, -2.0f },
    };
    return v[juce::jlimit (0, 2, m)];
}

class Amp
{
public:
    void prepare (double sampleRate)
    {
        fs = (float) sampleRate;
        os = std::make_unique<juce::dsp::Oversampling<float>> (1, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
        os->initProcessing ((size_t) kSlice);
        reset();
        lastKey.fill (-1.0e9f);
    }

    void reset()
    {
        for (auto* f : { &hp, &bassF, &midF, &trebF, &airF, &brightF, &depthF, &v0, &v1, &v2, &lp }) f->reset();
        if (os) os->reset();
        x1 = 0.0; F1 = 0.0; env = 0.0f; dc = 0.0f; dcIn = 0.0f; cur = target; first = true;
    }

    void setParams (const Params& p) { target = p; }
    float latencySamples() const { return os != nullptr ? os->getLatencyInSamples() : 0.0f; }

    void process (float* x, int n)
    {
        for (int s0 = 0; s0 < n; s0 += kSlice)
        {
            const int m = juce::jmin (kSlice, n - s0);
            smooth();
            updateCoefs();
            const auto& V = voicing (cur.model);
            const float pre = juce::Decibels::decibelsToGain (V.preMinDb + (V.preMaxDb - V.preMinDb) * cur.gain / 10.0f);
            const float H = V.headroom, asym = V.asym, off = asym != 0.0f ? clipAD (asym) : 0.0f;
            const float post = juce::Decibels::decibelsToGain ((cur.master - 5.0f) * 2.4f + V.trimDb);
            // compressor (feed-forward, soft knee): SAG 0..100 % -> 1:1 .. 5:1 at -26 dB
            const float amt = juce::jlimit (0.0f, 1.0f, cur.sag + V.compBase);
            const float ratio = 1.0f + 4.0f * amt, thrDb = -26.0f;
            const float atk = std::exp (-1.0f / (0.004f * fs)), rel = std::exp (-1.0f / (0.150f * fs));
            // ---- preamp clipper: 4x oversampled, with ADAA (asymmetric for the tube model) ----
            float* io = x + s0;
            for (int i = 0; i < m; ++i) io[i] = hp.process (io[i]) * pre;
            {
                float* chans[1] = { io };
                juce::dsp::AudioBlock<float> blk (chans, 1, (size_t) m);
                auto up = os->processSamplesUp (blk);
                float* u4 = up.getChannelPointer (0);
                const int n4 = (int) up.getNumSamples();
                for (int i = 0; i < n4; ++i)
                {
                    const double u = (double) (u4[i] / H + asym);
                    const double Fu = logCosh (u);
                    const double du = u - x1;
                    const float y = std::abs (du) > 1.0e-6 ? (float) ((Fu - F1) / du) : (float) std::tanh (0.5 * (u + x1));
                    x1 = u; F1 = Fu;
                    u4[i] = (y - off) * H;
                }
                os->processSamplesDown (blk);
            }
            for (int i = 0; i < m; ++i)
            {
                float y = io[i];
                // dc blocker (the tube offset leaves a small DC)
                const float d = y - dcIn + 0.9995f * dc; dcIn = y; dc = d; y = d;
                // ---- compressor ----
                if (amt > 0.001f)
                {
                    const float a = std::abs (y);
                    env = a > env ? a + (env - a) * atk : a + (env - a) * rel;
                    const float lvl = juce::Decibels::gainToDecibels (env + 1.0e-9f);
                    const float over = lvl - thrDb, knee = 6.0f;
                    float red = 0.0f;
                    if (over > knee * 0.5f) red = over * (1.0f - 1.0f / ratio);
                    else if (over > -knee * 0.5f) { const float t = over + knee * 0.5f; red = (1.0f - 1.0f / ratio) * t * t / (2.0f * knee); }
                    y *= juce::Decibels::decibelsToGain (-red + red * 0.45f);   // auto make-up for about half the reduction
                }
                // ---- voicing and active tone controls ----
                y = v2.process (v1.process (v0.process (y)));
                y = bassF.process (y); y = midF.process (y); y = trebF.process (y);
                y = airF.process (y); y = depthF.process (y);
                if (cur.bright) y = brightF.process (y);
                y = lp.process (y);
                // power stage: clean, soft ceiling well above the normal level
                const float o = y * post;
                x[s0 + i] = std::abs (o) < 1.5f ? o : std::copysign (1.5f + 0.5f * std::tanh ((std::abs (o) - 1.5f) / 0.5f), o);
            }
        }
    }

private:
    static constexpr int kSlice = 32;
    static double logCosh (double u)
    {
        const double a = std::abs (u);
        return a + std::log1p (std::exp (-2.0 * a)) - 0.6931471805599453;
    }
    static float clipAD (float u) { return std::tanh (u); }

    void smooth()
    {
        if (first) { cur = target; first = false; return; }
        const float k = 0.25f;   // per 32-sample slice: ~3 ms at 48 kHz
        auto sm = [k] (float& c, float t) { c += (t - c) * k; if (std::abs (t - c) < 1.0e-4f) c = t; };
        sm (cur.gain, target.gain); sm (cur.bass, target.bass); sm (cur.mid, target.mid); sm (cur.treble, target.treble);
        sm (cur.presence, target.presence); sm (cur.master, target.master); sm (cur.depth, target.depth); sm (cur.sag, target.sag);
        cur.model = target.model; cur.bright = target.bright;
    }

    void updateCoefs()
    {
        const std::array<float, 8> key { (float) cur.model, cur.bass, cur.mid, cur.treble, cur.presence, cur.depth, cur.bright ? 1.0f : 0.0f, fs };
        if (key == lastKey) return;
        lastKey = key;
        const auto& V = voicing (cur.model);
        hp.set (dv::SVF::HP, 40.0f, 0.7071f, 0.0f, fs);
        bassF.set (dv::SVF::LowShelf, 100.0f, 0.7f, (cur.bass - 5.0f) * 2.4f, fs);
        midF.set (dv::SVF::Bell, V.midHz, 0.9f, (cur.mid - 5.0f) * 2.0f, fs);
        trebF.set (dv::SVF::HighShelf, 4500.0f, 0.7f, (cur.treble - 5.0f) * 2.4f, fs);
        airF.set (dv::SVF::HighShelf, 11000.0f, 0.7f, (cur.presence - 5.0f) * 1.6f, fs);
        depthF.set (dv::SVF::Bell, 120.0f, 1.4f, (cur.depth - 5.0f) * 1.8f, fs);
        brightF.set (dv::SVF::HighShelf, 2800.0f, 0.7f, 3.0f, fs);
        v0.set (dv::SVF::Bell, V.v[0].hz, V.v[0].q, V.v[0].db, fs);
        v1.set (dv::SVF::Bell, V.v[1].hz, V.v[1].q, V.v[1].db, fs);
        v2.set (dv::SVF::Bell, V.v[2].hz, V.v[2].q, V.v[2].db, fs);
        lp.set (dv::SVF::LP, juce::jmin (V.lpHz, 0.45f * fs), 0.7071f, 0.0f, fs);
    }

    float fs = 48000.0f;
    std::unique_ptr<juce::dsp::Oversampling<float>> os;
    Params target, cur;
    bool first = true;
    dv::SVF hp, bassF, midF, trebF, airF, brightF, depthF, v0, v1, v2, lp;
    double x1 = 0.0, F1 = 0.0;
    float env = 0.0f, dc = 0.0f, dcIn = 0.0f;
    std::array<float, 8> lastKey {};
};

} // namespace ac
