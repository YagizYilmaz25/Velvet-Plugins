#pragma once

// Velvet Drive – speaker cabinet + microphone impulse responses, designed from acoustic features
// (cone resonance, closed/open back low end, cone break-up peaks and notches, high-frequency
// roll-off, mic presence, proximity effect, floor reflection) and turned into a minimum-phase IR
// with the real-cepstrum method. No third-party recordings are used.

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <cmath>
#include <complex>
#include <vector>

namespace dv
{

struct CabFeature { float hz, db, q; };
struct CabSpec
{
    const char* name;
    float resHz, resDb, resQ;
    int lowOrder;            // roll-off below resonance (2 = open back, 4 = closed)
    float hfHz; int hfOrder;
    CabFeature f[6];
    float rippleDb; int seed;
};

inline const CabSpec& cabSpec (int i)
{
    static const CabSpec c[11] = {
        { "1x12 Open",   108, 4.5f, 1.4f, 2, 5600, 4, { { 750, 1.0f, 0.8f }, { 1500, 1.5f, 1.0f }, { 2600, 2.5f, 1.6f }, { 4300, -7.0f, 3.0f }, { 350, -1.5f, 1.0f }, { 6800, -4.0f, 2.0f } }, 1.6f, 11 },
        { "2x12 Blue",    95, 5.0f, 1.6f, 3, 6400, 4, { { 900, 1.0f, 0.9f }, { 1800, 2.0f, 1.2f }, { 3200, 4.0f, 1.8f }, { 5300, -6.0f, 3.0f }, { 400, -0.5f, 1.0f }, { 2300, -1.5f, 3.0f } }, 1.8f, 23 },
        { "4x12 Green",   82, 6.0f, 1.8f, 4, 4800, 6, { { 1600, 2.5f, 0.8f }, { 3000, 1.5f, 1.8f }, { 4200, -8.0f, 3.0f }, { 600, 0.0f, 1.0f }, { 220, 2.0f, 1.2f }, { 2200, -1.0f, 4.0f } }, 1.5f, 37 },
        { "4x12 V-Type",  86, 6.5f, 2.0f, 4, 5600, 6, { { 2400, 4.0f, 1.6f }, { 4000, 2.5f, 2.2f }, { 5400, -7.0f, 3.0f }, { 520, -1.0f, 1.0f }, { 1300, 1.5f, 1.4f }, { 3200, -2.0f, 4.0f } }, 2.0f, 41 },
        // bass cabinets: lower resonance, sealed box, no tweeter (tops roll off early)
        { "8x10 Bass",    52, 4.0f, 1.3f, 4, 4200, 5, { { 110, 2.0f, 1.0f }, { 750, 1.5f, 0.9f }, { 1900, 3.0f, 1.4f }, { 3100, -6.0f, 2.5f }, { 380, -1.5f, 1.2f }, { 2500, 1.0f, 3.0f } }, 1.2f, 53 },
        { "1x15 Bass",    44, 5.0f, 1.5f, 4, 2900, 5, { { 85, 2.5f, 1.0f }, { 600, -1.5f, 0.9f }, { 1300, 2.0f, 1.3f }, { 2200, -6.0f, 2.5f }, { 260, 1.0f, 1.0f }, { 1700, 1.0f, 3.0f } }, 1.0f, 61 },
        // four 10-inch speakers in a tweed-covered box: quick, bright and springy, less low thump than a 4x12
        { "4x10 Tweed",  100, 4.0f, 1.4f, 3, 6300, 4, { { 1200, 2.0f, 1.0f }, { 2600, 3.0f, 1.4f }, { 4400, 2.0f, 2.0f }, { 5900, -6.5f, 3.0f }, { 380, -1.0f, 1.0f }, { 7600, -3.0f, 2.0f } }, 1.7f, 71 },
        // big 70s British 4x12 with high-power 12-inch speakers: deep and firm, very flat mids, smooth wide top
        // without the 2-3 kHz bite of the 4x12 V-Type, so a fuzz in front stays round
        { "4x12 Hi-Power", 78, 5.5f, 1.6f, 4, 5800, 5, { { 1100, 1.0f, 0.8f }, { 2500, 1.5f, 1.2f }, { 4600, -4.5f, 2.5f }, { 650, -0.5f, 1.0f }, { 160, 1.5f, 1.0f }, { 3400, 1.0f, 2.0f } }, 1.2f, 83 },
        // oversized closed-back 4x12 with V-type speakers (the classic modern-metal cab): 75-80 Hz cone resonance
        // in a big box, the speakers' 2-3 kHz presence peak, a slight dip around 1.3 kHz, steep fall above ~5.5 kHz,
        // a 5-6 kHz breakup notch. Tight, deep low end without boom, clear chug.
        { "4x12 Oversize V", 80, 6.0f, 1.9f, 4, 5500, 6, { { 2600, 4.5f, 1.4f }, { 1300, -2.0f, 1.6f }, { 5600, -7.5f, 3.2f }, { 420, -1.5f, 1.1f }, { 3800, 2.0f, 2.4f }, { 180, 1.0f, 1.2f } }, 1.6f, 97 },
        // full-range acoustic cabinets (8-inch woofer + dome tweeter): flat and wide, ported low end, a small
        // dip at the crossover; no guitar-speaker break-up. Best with the condenser mic; cab off = straight DI.
        { "Acoustic 1x8 + Tweeter", 78, 2.0f, 1.0f, 2, 17500, 3, { { 2800, -1.5f, 1.4f }, { 4800, 1.0f, 1.0f }, { 9500, 1.0f, 0.8f }, { 260, -2.5f, 0.9f }, { 600, 0.5f, 1.0f }, { 13500, -1.0f, 1.5f } }, 0.5f, 101 },
        { "Acoustic 2x8 Wide",      66, 2.5f, 1.0f, 3, 16500, 3, { { 2500, -1.0f, 1.4f }, { 5200, 1.5f, 1.0f }, { 10500, 0.8f, 0.8f }, { 260, -2.0f, 0.9f }, { 150, 1.0f, 1.0f }, { 12800, -1.5f, 1.5f } }, 0.6f, 113 },
    };
    return c[juce::jlimit (0, 10, i)];
}

inline juce::StringArray cabNames() { return { "1x12 Open", "2x12 Blue", "4x12 Green", "4x12 V-Type", "8x10 Bass", "1x15 Bass" }; }
inline juce::StringArray micNames() { return { "Dynamic", "Ribbon", "Condenser" }; }

// magnitude in dB of a 2nd-order peaking feature at frequency f
inline float bellDb (float f, float f0, float db, float q)
{
    const float x = std::log2 (f / f0);
    const float bw = 1.0f / (q * 1.1f);
    return db / (1.0f + (x / (0.5f * bw)) * (x / (0.5f * bw)));
}

// position: 0 = cone centre (bright) .. 1 = cone edge (dark); distance: 0 = touching the grille .. 1 = 30 cm
inline juce::AudioBuffer<float> designCab (int cab, int mic, float position, float distance, double sampleRate)
{
    const auto& S = cabSpec (cab);
    const int order = 14, N = 1 << order;   // 16384-point design grid
    const int irLen = juce::nextPowerOfTwo ((int) (0.05 * sampleRate));
    std::vector<std::complex<float>> spec ((size_t) N), tmp ((size_t) N);
    juce::Random rng (S.seed);
    // deterministic ripple: a sum of a few log-frequency sinusoids (cone irregularities)
    float rp[6], rf[6];
    for (int i = 0; i < 6; ++i) { rp[i] = rng.nextFloat() * 6.283f; rf[i] = 2.0f + rng.nextFloat() * 5.0f; }
    const float reflMs = 0.25f + distance * 1.6f, reflG = 0.12f + 0.25f * distance;

    std::vector<float> logMag ((size_t) N);
    for (int k = 0; k <= N / 2; ++k)
    {
        const float f = juce::jmax (1.0f, (float) k * (float) sampleRate / (float) N);
        float db = 0.0f;
        // low end: resonance and roll-off below it
        db += bellDb (f, S.resHz, S.resDb, S.resQ);
        const float lr = S.resHz * 0.85f / f;
        db += -10.0f * std::log10 (1.0f + std::pow (lr, 2.0f * (float) S.lowOrder));
        // high-frequency roll-off
        db += -10.0f * std::log10 (1.0f + std::pow (f / S.hfHz, 2.0f * (float) S.hfOrder));
        for (const auto& F : S.f) db += bellDb (f, F.hz, F.db, F.q);
        db += bellDb (f, 260.0f, 3.0f, 0.6f);   // cabinet body / low-mid weight
        // ripple above 1 kHz
        if (f > 900.0f)
        {
            const float lf = std::log2 (f / 900.0f), w = juce::jmin (1.0f, lf);
            float r = 0.0f; for (int i = 0; i < 6; ++i) r += std::sin (lf * rf[i] * 3.0f + rp[i]);
            db += r / 6.0f * S.rippleDb * 1.6f * w;
        }
        // mic position on the cone: centre is brighter, edge is darker and fatter in the low mids
        db += bellDb (f, 4200.0f, 4.0f - 12.0f * position, 0.5f);
        db += bellDb (f, 450.0f, 2.0f * position, 0.7f);
        // proximity effect (close) and floor reflection comb (far)
        db += 6.0f * (1.0f - distance) / (1.0f + std::pow (f / 160.0f, 2.0f));
        {
            const float ph = juce::MathConstants<float>::twoPi * f * reflMs * 0.001f;
            const float re = 1.0f + reflG * std::cos (ph), im = -reflG * std::sin (ph);
            db += 10.0f * std::log10 (re * re + im * im);
        }
        // microphone
        if (mic == 0) { db += bellDb (f, 5500.0f, 4.0f, 1.2f); db += -10.0f * std::log10 (1.0f + std::pow (f / 13000.0f, 4.0f)); db += -2.0f / (1.0f + std::pow (f / 90.0f, 2.0f)); }
        else if (mic == 1) { db += -10.0f * std::log10 (1.0f + std::pow (f / 6500.0f, 2.0f)) - 1.5f; db += bellDb (f, 180.0f, 1.5f, 0.7f); }
        else { db += bellDb (f, 10000.0f, 2.5f, 0.6f); db += -1.0f; }
        db = juce::jmax (db, -100.0f);
        logMag[(size_t) k] = db * 0.11512925f;   // ln(10)/20
        if (k > 0 && k < N / 2) logMag[(size_t) (N - k)] = logMag[(size_t) k];
    }

    // real cepstrum -> minimum phase
    juce::dsp::FFT fft (order);
    for (int i = 0; i < N; ++i) spec[(size_t) i] = { logMag[(size_t) i], 0.0f };
    fft.perform (reinterpret_cast<juce::dsp::Complex<float>*> (spec.data()), reinterpret_cast<juce::dsp::Complex<float>*> (tmp.data()), true);
    for (int i = 0; i < N; ++i)
    {
        float w = (i == 0 || i == N / 2) ? 1.0f : (i < N / 2 ? 2.0f : 0.0f);
        spec[(size_t) i] = { tmp[(size_t) i].real() * w, 0.0f };
    }
    fft.perform (reinterpret_cast<juce::dsp::Complex<float>*> (spec.data()), reinterpret_cast<juce::dsp::Complex<float>*> (tmp.data()), false);
    for (int i = 0; i < N; ++i) spec[(size_t) i] = std::exp (tmp[(size_t) i]);
    fft.perform (reinterpret_cast<juce::dsp::Complex<float>*> (spec.data()), reinterpret_cast<juce::dsp::Complex<float>*> (tmp.data()), true);

    juce::AudioBuffer<float> ir (1, irLen);
    const int fade = irLen / 4;
    for (int i = 0; i < irLen; ++i)
    {
        float v = tmp[(size_t) i].real();
        if (i > irLen - fade) v *= 0.5f + 0.5f * std::cos (juce::MathConstants<float>::pi * (float) (i - (irLen - fade)) / (float) fade);
        ir.setSample (0, i, v);
    }
    // loudness normalisation: unit energy between 200 Hz and 5 kHz (so cab changes don't jump in level)
    double e = 0.0; int cnt = 0;
    for (int k = 1; k < N / 2; ++k)
    {
        const double f = (double) k * sampleRate / N;
        if (f >= 200.0 && f <= 5000.0) { e += std::exp (2.0 * (double) logMag[(size_t) k]); ++cnt; }
    }
    ir.applyGain ((float) (1.0 / std::sqrt (e / juce::jmax (1, cnt))));
    return ir;
}

// Two microphones on the same speaker (e.g. a dynamic on the cap edge and a ribbon further off-centre), mixed like
// in a studio: the second mic sits a little further out on the cone. Both IRs are minimum phase, so they sum
// without comb filtering; the blend is level-matched (equal energy) so turning it doesn't change the volume.
inline juce::AudioBuffer<float> designCabBlend (int cab, int mic, float position, float distance, int mic2, float blend, double sampleRate)
{
    auto a = designCab (cab, mic, position, distance, sampleRate);
    blend = juce::jlimit (0.0f, 1.0f, blend);
    if (blend <= 0.001f) return a;
    auto b = designCab (cab, mic2, juce::jlimit (0.0f, 1.0f, position + 0.25f), distance, sampleRate);
    const int n = juce::jmin (a.getNumSamples(), b.getNumSamples());
    double ea = 0.0, eb = 0.0, em = 0.0;
    for (int i = 0; i < n; ++i) { ea += (double) a.getSample (0, i) * a.getSample (0, i); eb += (double) b.getSample (0, i) * b.getSample (0, i); }
    for (int i = 0; i < n; ++i) { const float v = (1.0f - blend) * a.getSample (0, i) + blend * b.getSample (0, i); a.setSample (0, i, v); em += (double) v * v; }
    const double want = (1.0 - blend) * ea + blend * eb;
    if (em > 1e-12) a.applyGain ((float) std::sqrt (want / em));
    return a;
}

} // namespace dv
