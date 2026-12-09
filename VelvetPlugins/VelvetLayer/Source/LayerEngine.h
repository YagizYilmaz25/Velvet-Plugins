#pragma once

// Velvet Layer v2 – DSP engine
//
// Builds musical layers that stay locked to what you play:
//   HARMONY : a peak-locked phase-vocoder (one shared 2048-pt STFT, 4x overlap) creates clean,
//             phase-coherent copies of the input at fixed consonant intervals:
//               SUB (-12), OCTAVE (+12), AIR (+24), INTERVAL (+7 / +5 / -5 / +19) and a stereo
//               DOUBLE (+-cents, left/right). No randomness, no time smearing: every layer
//               follows the input note for note. Transients reset the phases so attacks stay crisp.
//   BLOOM   : a spectral pad that swells from the layered sound and sustains it. Partials are
//             resynthesised at their measured frequency (not bin centres, so no beating), and
//             FOLLOW clears partials that are no longer played when a new chord starts.
//             FREEZE holds the current pad.
//   TEXTURE : tape wobble, lo-fi, low/high cut     SPACE : FDN reverb (Hall/Plate/Room/Shimmer)
//   MOTION  : tempo-synced auto-pan and width
// The dry signal is delayed by the STFT length so the layers line up exactly (the plugin reports
// this as latency, which the host compensates).

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <cmath>
#include <complex>
#include <vector>

namespace ly
{

constexpr int kUiBands = 72;

struct Params
{
    bool  harmOn = true;  float sub = 0.0f, up = 0.6f, air = 0.0f, inter = 0.0f; int interval = 0; float dbl = 0.35f, detuneCents = 9.0f;
    bool  bloomOn = true; float bloom = 0.45f, bloomSec = 3.0f, follow = 0.6f; bool freeze = false;
    bool  spaceOn = true;  int spaceMode = 0; float decay = 5.0f, spaceAmt = 0.4f;
    bool  textureOn = true; float wobble = 0.1f, lofi = 0.0f, lowCutHz = 120, highCutHz = 12000;
    bool  motionOn = true; int panRate = 3; float panDepth = 0.15f, width = 1.15f;
    float layerDb = 0.0f, dry = 1.0f, outDb = 0.0f;
};

inline float intervalSemis (int i) { static const float s[4] = { 7.0f, 5.0f, -5.0f, 19.0f }; return s[juce::jlimit (0, 3, i)]; }

struct BlockInfo { double bpm = 120.0; double ppq = 0.0; bool playing = false; };

inline const std::array<double, 6>& panRateBeats() { static const std::array<double, 6> r { 0.25, 0.5, 1.0, 2.0, 4.0, 8.0 }; return r; }

//==============================================================================
struct SVF2
{
    float g = 0, k = 1.414f, a1 = 0, a2 = 0, a3 = 0, ic1[2] {}, ic2[2] {};
    void set (float hz, float sr) { g = std::tan (juce::MathConstants<float>::pi * juce::jlimit (10.0f, sr * 0.45f, hz) / sr); a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2; }
    void reset() { for (int c = 0; c < 2; ++c) ic1[c] = ic2[c] = 0.0f; }
    inline void tick (float x, int c, float& lp, float& hp)
    {
        const float v3 = x - ic2[c], v1 = a1 * ic1[c] + a2 * v3, v2 = ic2[c] + a2 * ic1[c] + a3 * v3;
        ic1[c] = 2.0f * v1 - ic1[c]; ic2[c] = 2.0f * v2 - ic2[c];
        lp = v2; hp = x - k * v1 - v2;
    }
};

// Pitch shifter: overlapping taps whose delay ramps at (1 - ratio) per sample, sin² windows,
// and each new tap phase-aligned (cross-correlation search) to the outgoing one so the
// overlap never cancels – clean, accurately pitched output.
struct PitchShifter
{
    std::vector<float> buf; int len = 1, wpos = 0;
    struct Tap { bool on = false; float d = 0.0f; int age = 0; } taps[2];
    int W = 2400, countdown = 0, searchMax = 480, corrLen = 256;
    float dmin = 4.0f;

    void prepare (int maxLen, float sr)
    {
        len = maxLen; buf.assign ((size_t) len, 0.0f);
        W = (int) (0.05f * sr); searchMax = (int) (0.012f * sr); corrLen = (int) (0.005f * sr);
        reset();
    }
    void reset() { std::fill (buf.begin(), buf.end(), 0.0f); wpos = 0; countdown = 0; taps[0].on = taps[1].on = false; }

    inline float process (float x, float ratio)
    {
        buf[(size_t) wpos] = x;
        if (--countdown <= 0) { startTap (ratio); countdown = W / 2; }
        float out = 0.0f;
        const float slope = 1.0f - ratio;
        for (auto& t : taps)
        {
            if (! t.on) continue;
            const float ph = (float) t.age / (float) W;
            const float g = std::sin (juce::MathConstants<float>::pi * ph);
            out += read (t.d) * g * g;
            t.d = juce::jmax (dmin, t.d + slope);
            if (++t.age >= W) t.on = false;
        }
        wpos = (wpos + 1) % len;
        return out;
    }

    inline float read (float d) const
    {
        float rp = (float) wpos - d; while (rp < 0.0f) rp += (float) len;
        int i = (int) rp; if (i >= len) i -= len;
        const float f = rp - (float) (int) rp;
        return buf[(size_t) i] + (buf[(size_t) ((i + 1) % len)] - buf[(size_t) i]) * f;
    }

private:
    void startTap (float ratio)
    {
        Tap* slot = ! taps[0].on ? &taps[0] : (! taps[1].on ? &taps[1] : (taps[0].age > taps[1].age ? &taps[0] : &taps[1]));
        const Tap* other = slot == &taps[0] ? &taps[1] : &taps[0];
        float base = dmin + (ratio > 1.0f ? (ratio - 1.0f) * (float) W : 0.0f);
        if (other->on)
        {
            // align: pick the extra delay (0..searchMax) whose recent past best matches the outgoing tap
            float best = -1.0e30f; int bestK = 0;
            for (int k = 0; k < searchMax; k += 2)
            {
                float c = 0.0f, e = 1.0e-9f;
                for (int j = 0; j < corrLen; j += 2)
                {
                    const float a = read (other->d + (float) j), b = read (base + (float) k + (float) j);
                    c += a * b; e += b * b;
                }
                const float score = c / std::sqrt (e);
                if (score > best) { best = score; bestK = k; }
            }
            base += (float) bestK;
        }
        slot->on = true; slot->age = 0; slot->d = juce::jmin (base, (float) (len - 8));
    }
};

//==============================================================================
class Reverb
{
public:
    void prepare (float sampleRate)
    {
        sr = sampleRate;
        for (int i = 0; i < 8; ++i) lines[i].assign ((size_t) (0.25f * sr) + 8, 0.0f);
        shifter.prepare ((int) (0.25f * sr), sr);
        reset();
    }
    void reset()
    {
        for (auto& l : lines) std::fill (l.begin(), l.end(), 0.0f);
        for (auto& p : pos) p = 0;
        for (auto& z : damp) z = 0.0f;
        shifter.reset(); modPh = 0.0f;
    }

    void setMode (int m, float decaySec)
    {
        static const float base[4][8] = {
            { 0.0297f, 0.0371f, 0.0411f, 0.0437f, 0.0503f, 0.0571f, 0.0631f, 0.0691f },   // hall
            { 0.0107f, 0.0131f, 0.0157f, 0.0173f, 0.0197f, 0.0223f, 0.0251f, 0.0277f },   // plate (dense)
            { 0.0071f, 0.0089f, 0.0109f, 0.0127f, 0.0149f, 0.0163f, 0.0181f, 0.0199f },   // room
            { 0.0337f, 0.0413f, 0.0467f, 0.0521f, 0.0587f, 0.0643f, 0.0719f, 0.0797f } }; // shimmer (hall-ish)
        mode = m;
        for (int i = 0; i < 8; ++i)
        {
            lens[i] = juce::jlimit (16, (int) lines[i].size() - 4, (int) (base[m][i] * sr));
            g[i] = std::pow (10.0f, -3.0f * (float) lens[i] / (sr * juce::jmax (0.1f, decaySec)));   // per-line RT60 gain
        }
        dampA = std::exp (-juce::MathConstants<float>::twoPi * (m == 1 ? 9000.0f : (m == 2 ? 5000.0f : 6500.0f)) / sr);
    }

    inline void process (float inL, float inR, float& outL, float& outR)
    {
        float x[8];
        modPh += 0.37f / sr; if (modPh >= 1.0f) modPh -= 1.0f;
        for (int i = 0; i < 8; ++i)
        {
            const float mod = (i % 2 == 0 ? 1.0f : -1.0f) * std::sin (juce::MathConstants<float>::twoPi * (modPh + 0.125f * (float) i)) * 0.0009f * sr;
            x[i] = readLine (i, (float) lens[i] + mod);
        }
        // Hadamard 8
        float h[8];
        for (int i = 0; i < 8; ++i) h[i] = x[i];
        for (int s = 1; s < 8; s <<= 1)
            for (int i = 0; i < 8; i += 2 * s)
                for (int j = i; j < i + s; ++j) { const float a = h[j], b = h[j + s]; h[j] = a + b; h[j + s] = a - b; }
        const float norm = 0.35355339f;
        float shim = 0.0f;
        if (mode == 3) shim = shifter.process (0.5f * (x[0] + x[1]) * g[0], 2.0f) * 0.3f;
        for (int i = 0; i < 8; ++i)
        {
            float v = h[i] * norm * g[i] * (mode == 3 && i < 2 ? 0.7f : 1.0f);   // shimmer: keep loop gain < 1
            damp[i] = v + (damp[i] - v) * dampA;
            v = damp[i];
            const float in = (i % 2 == 0 ? inL : inR) * 0.5f + (i < 2 ? shim : 0.0f);
            float w = v + in;
            if (std::abs (w) > 1.5f) w = (w > 0.0f ? 1.0f : -1.0f) * (1.5f + std::tanh (std::abs (w) - 1.5f));   // safety
            lines[i][(size_t) pos[i]] = w;
            pos[i] = (pos[i] + 1) % (int) lines[i].size();
        }
        outL = (x[0] + x[2] + x[4] + x[6]) * 0.5f;
        outR = (x[1] + x[3] + x[5] + x[7]) * 0.5f;
    }

private:
    inline float readLine (int i, float d) const
    {
        const auto& l = lines[i]; const int n = (int) l.size();
        float rp = (float) pos[i] - d; while (rp < 0.0f) rp += (float) n;
        int a = (int) rp; if (a >= n) a -= n;
        const float f = rp - (float) (int) rp;
        return l[(size_t) a] + (l[(size_t) ((a + 1) % n)] - l[(size_t) a]) * f;
    }
    float sr = 48000.0f;
    std::vector<float> lines[8];
    int pos[8] {}, lens[8] { 100, 100, 100, 100, 100, 100, 100, 100 }, mode = 0;
    float g[8] {}, damp[8] {}, dampA = 0.5f, modPh = 0.0f;
    PitchShifter shifter;
};

//==============================================================================
// Shared STFT analysis + peak-locked pitch-shifted resynthesis + bloom pad.
class SpectralLayers
{
public:
    static constexpr int kOrder = 11, N = 1 << kOrder, H = N / 4, B = N / 2 + 1, kMaxPeaks = 600;
    static constexpr int kLayers = 6;   // sub, oct, air, interval, double L, double R
    using C = std::complex<float>;

    struct Gains { float sub = 0, up = 0, air = 0, inter = 0, dbl = 0, bloom = 0; float interRatio = 1.5f, detRatio = 1.005f;
                   float bloomSec = 3.0f, follow = 0.6f; bool freeze = false; };

    // UI (normalised 0..1 per log band)
    std::array<std::atomic<float>, kUiBands> uiIn {}, uiLayer {}, uiBloom {};

    void prepare (float sampleRate)
    {
        sr = sampleRate;
        win.resize (N);
        for (int i = 0; i < N; ++i) win[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) N);
        inRing.assign (N, 0.0f); outL.assign (N, 0.0f); outR.assign (N, 0.0f);
        fbuf.assign (2 * N, 0.0f);
        zin.assign (N, {}); zout.assign (N, {});
        X.assign (B, {}); YL.assign (B, {}); YR.assign (B, {});
        mag.assign (B, 0.0f); phi.assign (B, 0.0f); prevPhi.assign (B, 0.0f); omega.assign (B, 0.0f); prevMag.assign (B, 0.0f);
        bm.assign (B, 0.0f); bOm.assign (B, 0.0f); bPhL.assign (B, 0.0f); bPhR.assign (B, 0.0f); bOffL.assign (B, 0.0f); bOffR.assign (B, 0.0f);
        omAcc.assign (B, 0.0f); wAcc.assign (B, 0.0f);
        // per-layer spectral shaping, evaluated at the destination bin
        gSub.assign (B, 1.0f); gAir.assign (B, 1.0f); gUp.assign (B, 1.0f);
        for (int k = 0; k < B; ++k)
        {
            const float f = juce::jmax (1.0f, (float) k * sr / (float) N);
            gSub[(size_t) k] = 1.0f / std::sqrt (1.0f + std::pow (f / 1400.0f, 4.0f));               // sub: warm, no fizz
            gAir[(size_t) k] = 1.0f / std::sqrt (1.0f + std::pow (2200.0f / f, 4.0f));               // air: shimmer only
            gUp[(size_t) k]  = 1.0f / std::sqrt (1.0f + std::pow (f / 14000.0f, 4.0f));              // octave: tame the top
        }
        for (int b = 0; b < kUiBands; ++b)
            bandHz[(size_t) b] = 40.0f * std::pow (16000.0f / 40.0f, (float) b / (float) (kUiBands - 1));
        for (auto& l : layers) l.n = 0;
        reset();
    }

    void reset()
    {
        std::fill (inRing.begin(), inRing.end(), 0.0f);
        std::fill (outL.begin(), outL.end(), 0.0f); std::fill (outR.begin(), outR.end(), 0.0f);
        std::fill (prevPhi.begin(), prevPhi.end(), 0.0f); std::fill (prevMag.begin(), prevMag.end(), 0.0f);
        std::fill (bm.begin(), bm.end(), 0.0f); std::fill (bOm.begin(), bOm.end(), 0.0f);
        for (auto& l : layers) l.n = 0;
        ringPos = 0; hopCount = 0; outPos = 0; onsetEnv = 0.0f; fluxAvg = 0.0f;
    }

    // one sample in (mono analysis signal), one stereo layer sample out (N samples later)
    inline void process (float x, float& yl, float& yr, const Gains& g)
    {
        inRing[(size_t) ringPos] = x;
        ringPos = (ringPos + 1) % N;
        yl = outL[(size_t) outPos]; yr = outR[(size_t) outPos];
        outL[(size_t) outPos] = 0.0f; outR[(size_t) outPos] = 0.0f;
        outPos = (outPos + 1) % N;
        if (++hopCount >= H) { hopCount = 0; frame (g); }
    }

private:
    struct LayerState { int n = 0; std::array<int, kMaxPeaks> bin {}; std::array<float, kMaxPeaks> psi {}, om {}; };

    void frame (const Gains& g)
    {
        const bool anyLayer = g.sub > 1.0e-4f || g.up > 1.0e-4f || g.air > 1.0e-4f || g.inter > 1.0e-4f || g.dbl > 1.0e-4f || g.bloom > 1.0e-4f;
        if (! anyLayer)
        {
            if (! idle) { for (auto& l : layers) l.n = 0; std::fill (bm.begin(), bm.end(), 0.0f); idle = true; }
            return;
        }
        idle = false;
        // ---- analysis ----
        for (int i = 0; i < N; ++i) fbuf[(size_t) i] = inRing[(size_t) ((ringPos + i) % N)] * win[(size_t) i];
        std::fill (fbuf.begin() + N, fbuf.end(), 0.0f);
        fft.performRealOnlyForwardTransform (fbuf.data(), true);
        const float hopPhase = juce::MathConstants<float>::twoPi * (float) H / (float) N;
        float maxMag = 0.0f, flux = 0.0f, total = 0.0f;
        for (int k = 0; k < B; ++k)
        {
            const C z (fbuf[(size_t) (2 * k)], fbuf[(size_t) (2 * k + 1)]);
            X[(size_t) k] = z;
            const float m = std::abs (z);
            mag[(size_t) k] = m;
            phi[(size_t) k] = std::arg (z);
            float d = phi[(size_t) k] - prevPhi[(size_t) k] - hopPhase * (float) k;
            d -= juce::MathConstants<float>::twoPi * std::round (d / juce::MathConstants<float>::twoPi);
            omega[(size_t) k] = (float) k + d / hopPhase;
            prevPhi[(size_t) k] = phi[(size_t) k];
            maxMag = juce::jmax (maxMag, m);
            flux += juce::jmax (0.0f, m - prevMag[(size_t) k] * 1.15f);
            total += m;
            prevMag[(size_t) k] = m;
        }
        // onset detection (relative spectral flux against its own running average)
        const float fr = total > 1.0e-6f ? flux / total : 0.0f;
        const bool onset = fr > 0.12f && fr > fluxAvg * 2.2f && total > 1.0e-3f;
        fluxAvg = fluxAvg * 0.9f + fr * 0.1f;
        if (onset) onsetEnv = 1.0f;
        onsetEnv *= std::exp (-(float) H / (0.35f * sr));

        // ---- peaks + regions of influence ----
        npk = 0;
        const float thr = juce::jmax (maxMag * 1.0e-4f, 1.0e-6f);
        for (int k = 2; k < B - 2 && npk < kMaxPeaks; ++k)
        {
            const float m = mag[(size_t) k];
            if (m > thr && m > mag[(size_t) k - 1] && m >= mag[(size_t) k + 1] && m > mag[(size_t) k - 2] && m >= mag[(size_t) k + 2])
                pk[(size_t) npk++] = k;
        }
        for (int i = 0; i < npk; ++i)
        {
            int lo = i == 0 ? 1 : rEnd[(size_t) i - 1] + 1;
            int hi = B - 2;
            if (i + 1 < npk)
            {
                hi = pk[(size_t) i];
                for (int k = pk[(size_t) i]; k < pk[(size_t) i + 1]; ++k) if (mag[(size_t) k] < mag[(size_t) hi]) hi = k;
                if (hi == pk[(size_t) i]) hi = (pk[(size_t) i] + pk[(size_t) i + 1]) / 2;
            }
            rStart[(size_t) i] = lo; rEnd[(size_t) i] = hi;
        }

        // ---- layers ----
        std::fill (YL.begin(), YL.end(), C());
        std::fill (YR.begin(), YR.end(), C());
        std::fill (omAcc.begin(), omAcc.end(), 0.0f);
        std::fill (wAcc.begin(), wAcc.end(), 0.0f);
        const bool reset = onset;
        if (g.sub > 1.0e-4f)   shift (layers[0], 0.5f, reset, gSub.data(), g.sub * 1.15f, g.sub * 1.15f);
        if (g.up > 1.0e-4f)    shift (layers[1], 2.0f, reset, gUp.data(), g.up * 0.95f, g.up * 0.95f);
        if (g.air > 1.0e-4f)   shift (layers[2], 4.0f, reset, gAir.data(), g.air * 0.9f, g.air * 0.9f);
        if (g.inter > 1.0e-4f) shift (layers[3], g.interRatio, reset, gUp.data(), g.inter * 0.9f, g.inter * 0.9f);
        if (g.dbl > 1.0e-4f)
        {
            shift (layers[4], g.detRatio, reset, nullptr, g.dbl * 1.1f, 0.0f);
            shift (layers[5], 1.0f / g.detRatio, reset, nullptr, 0.0f, g.dbl * 1.1f);
        }

        // ---- bloom ----
        if (g.bloom > 1.0e-4f || ! bloomIdle)
        {
            bloomIdle = g.bloom <= 1.0e-4f;
            const float atk = 1.0f - std::exp (-(float) H / (0.22f * sr));
            const float rel = 1.0f - std::exp (-(float) H / (juce::jmax (0.2f, g.bloomSec) * sr));
            const float clear = g.follow * onsetEnv * 0.22f;
            for (int k = 1; k < B - 1; ++k)
            {
                // source: the dry spectrum plus the harmony layers
                const float lm = 0.5f * (std::abs (YL[(size_t) k]) + std::abs (YR[(size_t) k]));
                const float src = mag[(size_t) k] * 0.75f + lm * 0.6f;
                // frequency of what sits in this bin (input partial or shifted layer partial)
                const float wIn = mag[(size_t) k] * 0.75f;
                const float w = wIn + wAcc[(size_t) k];
                if (! g.freeze)
                {
                    float& b = bm[(size_t) k];
                    b += (src - b) * (src > b ? atk : rel);
                    if (clear > 0.0f && src < 0.3f * b) b *= 1.0f - clear;   // follow: drop notes that stopped
                    if (w > 1.0e-7f && src > 0.25f * b)
                    {
                        const float f = (omega[(size_t) k] * wIn + omAcc[(size_t) k]) / w;
                        bOm[(size_t) k] += (juce::jlimit ((float) k - 1.5f, (float) k + 1.5f, f) - bOm[(size_t) k]) * 0.5f;
                    }
                    else if (bOm[(size_t) k] == 0.0f) bOm[(size_t) k] = (float) k;
                }
                // slow, independent drift per side: a living, wide pad without detuned beating
                bOffL[(size_t) k] = bOffL[(size_t) k] * 0.97f + (rng.nextFloat() - 0.5f) * 0.05f;
                bOffR[(size_t) k] = bOffR[(size_t) k] * 0.97f + (rng.nextFloat() - 0.5f) * 0.05f;
                bPhL[(size_t) k] = wrap (bPhL[(size_t) k] + hopPhase * bOm[(size_t) k] + bOffL[(size_t) k]);
                bPhR[(size_t) k] = wrap (bPhR[(size_t) k] + hopPhase * bOm[(size_t) k] + bOffR[(size_t) k]);
                const float a = bm[(size_t) k] * g.bloom;
                if (a > 1.0e-9f)
                {
                    YL[(size_t) k] += std::polar (a, bPhL[(size_t) k]);
                    YR[(size_t) k] += std::polar (a, bPhR[(size_t) k]);
                }
            }
        }

        // ---- resynthesis: L and R share one complex inverse FFT (L in the real part, R in the imaginary) ----
        synthStereo();
        publishUi (g);
    }

    void shift (LayerState& st, float r, bool resetPhase, const float* gain, float gl, float gr)
    {
        const float hopPhase = juce::MathConstants<float>::twoPi * (float) H / (float) N;
        LayerState next; next.n = 0;
        int j = 0;   // walking index into the previous peaks (both lists sorted by bin)
        for (int i = 0; i < npk; ++i)
        {
            const int p = pk[(size_t) i];
            const float om = juce::jlimit ((float) p - 1.0f, (float) p + 1.0f, omega[(size_t) p]);
            const float omOut = r * om;
            const int s = (int) std::lround (omOut - (float) p);
            float psi = phi[(size_t) p];
            if (! resetPhase && st.n > 0)
            {
                while (j + 1 < st.n && std::abs (st.bin[(size_t) j + 1] - p) <= std::abs (st.bin[(size_t) j] - p)) ++j;
                const int tol = juce::jmax (2, p / 40);
                if (std::abs (st.bin[(size_t) j] - p) <= tol)
                    psi = st.psi[(size_t) j] + hopPhase * 0.5f * (omOut + st.om[(size_t) j]);
            }
            psi = wrap (psi);
            const C rot = std::polar (1.0f, psi - phi[(size_t) p]);
            for (int k = rStart[(size_t) i]; k <= rEnd[(size_t) i]; ++k)
            {
                const int d = k + s;
                if (d < 1 || d >= B - 1) continue;
                const float gg = gain != nullptr ? gain[d] : 1.0f;
                const C z = X[(size_t) k] * rot * gg;
                if (gl != 0.0f) YL[(size_t) d] += z * gl;
                if (gr != 0.0f) YR[(size_t) d] += z * gr;
                const float a = std::abs (z) * (gl + gr) * 0.5f;
                omAcc[(size_t) d] += omOut * a; wAcc[(size_t) d] += a;
            }
            if (next.n < kMaxPeaks) { next.bin[(size_t) next.n] = p; next.psi[(size_t) next.n] = psi; next.om[(size_t) next.n] = omOut; ++next.n; }
        }
        st = next;
    }

    void synthStereo()
    {
        using JC = juce::dsp::Complex<float>;
        const C I (0.0f, 1.0f);
        for (int k = 0; k < B; ++k)
        {
            C l = YL[(size_t) k], r = YR[(size_t) k];
            if (k == 0 || k == B - 1) { l = C (l.real(), 0.0f); r = C (r.real(), 0.0f); }
            const C z = l + I * r;
            zin[(size_t) k] = JC (z.real(), z.imag());
            if (k > 0 && k < B - 1)
            {
                const C zc = std::conj (l) + I * std::conj (r);
                zin[(size_t) (N - k)] = JC (zc.real(), zc.imag());
            }
        }
        fft.perform (zin.data(), zout.data(), true);
        const float norm = 1.0f / 1.5f;   // Hann analysis x Hann synthesis at 4x overlap
        for (int i = 0; i < N; ++i)
        {
            const float w = win[(size_t) i] * norm;
            const int o = (outPos + i) % N;
            outL[(size_t) o] += zout[(size_t) i].real() * w;
            outR[(size_t) o] += zout[(size_t) i].imag() * w;
        }
    }

    void publishUi (const Gains& g)
    {
        if (++uiTick % 2) return;
        auto toUi = [] (float m) { const float db = juce::Decibels::gainToDecibels (m / (float) N * 4.0f, -90.0f); return juce::jlimit (0.0f, 1.0f, (db + 78.0f) / 72.0f); };
        for (int b = 0; b < kUiBands; ++b)
        {
            const int k0 = juce::jlimit (1, B - 2, (int) (bandHz[(size_t) b] * 0.94f * (float) N / sr));
            const int k1 = juce::jlimit (k0, B - 2, (int) (bandHz[(size_t) b] * 1.06f * (float) N / sr));
            float mi = 0, ml = 0, mb = 0;
            for (int k = k0; k <= k1; ++k)
            {
                mi = juce::jmax (mi, mag[(size_t) k]);
                ml = juce::jmax (ml, wAcc[(size_t) k]);
                mb = juce::jmax (mb, bm[(size_t) k] * g.bloom);
            }
            uiIn[(size_t) b].store (toUi (mi));
            uiLayer[(size_t) b].store (toUi (ml));
            uiBloom[(size_t) b].store (toUi (mb));
        }
    }

    static inline float wrap (float a) { return a - juce::MathConstants<float>::twoPi * std::floor ((a + juce::MathConstants<float>::pi) / juce::MathConstants<float>::twoPi); }

    float sr = 48000.0f;
    juce::dsp::FFT fft { kOrder };
    std::vector<float> win, inRing, outL, outR, fbuf;
    std::vector<C> X, YL, YR;
    std::vector<juce::dsp::Complex<float>> zin, zout;
    std::vector<float> mag, phi, prevPhi, omega, prevMag, bm, bOm, bPhL, bPhR, bOffL, bOffR, omAcc, wAcc, gSub, gAir, gUp;
    std::array<int, kMaxPeaks> pk {}, rStart {}, rEnd {};
    int npk = 0;
    std::array<LayerState, kLayers> layers;
    std::array<float, kUiBands> bandHz {};
    int ringPos = 0, hopCount = 0, outPos = 0, uiTick = 0;
    float onsetEnv = 0.0f, fluxAvg = 0.0f;
    bool bloomIdle = true, idle = false;
    juce::Random rng { 7 };
};

//==============================================================================
class Engine
{
public:
    static constexpr double kCaptureSeconds = 34.0;
    static constexpr int kLatency = SpectralLayers::N;

    // ---- UI feedback ----
    std::atomic<float> uiInLevel { 0 }, uiOutLevel { 0 }, uiBrightness { 0.5f }, uiPanPos { 0 };
    SpectralLayers& spectral() { return spec; }

    // ---- capture rings (read by the message thread) ----
    std::vector<float> capWet[2], capFull[2];
    std::atomic<int64_t> capWritten { 0 };
    int capLen = 1;

    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        spec.prepare (sr);
        for (auto& d : dryDelay) d.assign ((size_t) kLatency, 0.0f);
        wobLen = (int) (0.03 * sampleRate);
        for (auto& w : wob) w.assign ((size_t) wobLen, 0.0f);
        reverb.prepare (sr);
        capLen = (int) (kCaptureSeconds * sampleRate);
        for (int c = 0; c < 2; ++c) { capWet[c].assign ((size_t) capLen, 0.0f); capFull[c].assign ((size_t) capLen, 0.0f); }
        reset();
    }

    void reset()
    {
        spec.reset();
        for (auto& d : dryDelay) std::fill (d.begin(), d.end(), 0.0f);
        for (auto& w : wob) std::fill (w.begin(), w.end(), 0.0f);
        reverb.reset(); hp.reset(); lp.reset();
        dryPos = 0; wobPos = 0; wobPh = 0; wob2Ph = 0; holdCount = 0;
        hold[0] = hold[1] = 0.0f; brightLp = 0.0f; brightE = brightT = 1.0e-6f;
        lastMode = -1; lastDecay = -1.0f;
        for (auto& s : smooth) s = 0.0f;
    }

    void setParams (const Params& p)
    {
        params = p;
        if (p.spaceMode != lastMode || std::abs (p.decay - lastDecay) > 1.0e-3f) { reverb.setMode (p.spaceMode, p.decay); lastMode = p.spaceMode; lastDecay = p.decay; }
        hp.set (p.lowCutHz, sr); lp.set (p.highCutHz, sr);
    }

    void process (float* L, float* R, int n, const BlockInfo& info)
    {
        const auto& p = params;
        const bool stereo = R != nullptr;
        // smoothed layer gains (per block, ~30 ms) so knob moves never step
        const float tgt[6] = { p.harmOn ? p.sub : 0.0f, p.harmOn ? p.up : 0.0f, p.harmOn ? p.air : 0.0f,
                               p.harmOn ? p.inter : 0.0f, p.harmOn ? p.dbl : 0.0f, p.bloomOn ? p.bloom : 0.0f };
        const float k = 1.0f - std::exp (-(float) n / (0.03f * sr));
        for (int i = 0; i < 6; ++i) smooth[i] += (tgt[i] - smooth[i]) * k;
        SpectralLayers::Gains g;
        g.sub = smooth[0]; g.up = smooth[1]; g.air = smooth[2]; g.inter = smooth[3]; g.dbl = smooth[4]; g.bloom = smooth[5];
        g.interRatio = std::exp2 (intervalSemis (p.interval) / 12.0f);
        g.detRatio = std::exp2 (p.detuneCents / 1200.0f);
        g.bloomSec = p.bloomSec; g.follow = p.follow; g.freeze = p.freeze;

        const float layerGain = juce::Decibels::decibelsToGain (p.layerDb);
        const float outGain = juce::Decibels::decibelsToGain (p.outDb);
        const float wobDepth = p.textureOn ? p.wobble * 0.004f * sr : 0.0f;
        const int holdN = p.textureOn ? 1 + (int) (p.lofi * p.lofi * 7.0f) : 1;
        const float bits = p.textureOn ? 16.0f - 10.0f * p.lofi : 16.0f;
        const float qStep = std::pow (2.0f, 1.0f - bits);
        const float drive = 1.0f + (p.textureOn ? p.lofi * 3.0f : 0.0f);
        const double panBeats = panRateBeats()[(size_t) juce::jlimit (0, 5, p.panRate)];
        const double bps = juce::jlimit (20.0, 999.0, info.bpm) / (60.0 * sr);
        double ppq = info.playing ? info.ppq : freePpq;
        float pkIn = 0, pkOut = 0;
        const float brightA = std::exp (-juce::MathConstants<float>::twoPi * 2500.0f / sr);

        for (int i = 0; i < n; ++i)
        {
            const float inL = L[i], inR = stereo ? R[i] : L[i];
            pkIn = juce::jmax (pkIn, std::abs (inL), std::abs (inR));
            const float mono = 0.5f * (inL + inR);
            brightLp = mono + (brightLp - mono) * brightA;
            const float hi = mono - brightLp;
            brightE = brightE * 0.99995f + hi * hi;
            brightT = brightT * 0.99995f + mono * mono;

            // dry, delayed to line up with the layers
            const float dL = dryDelay[0][(size_t) dryPos], dR = dryDelay[1][(size_t) dryPos];
            dryDelay[0][(size_t) dryPos] = inL; dryDelay[1][(size_t) dryPos] = inR;
            dryPos = (dryPos + 1) % kLatency;

            // ---- harmony + bloom ----
            float x[2];
            spec.process (mono, x[0], x[1], g);

            // ---- texture ----
            if (p.textureOn)
            {
                wobPh += 0.6f / sr; if (wobPh >= 1.0f) wobPh -= 1.0f;
                wob2Ph += 0.6f * 9.7f / sr; if (wob2Ph >= 1.0f) wob2Ph -= 1.0f;
                const float m = (std::sin (juce::MathConstants<float>::twoPi * wobPh) * 0.8f + std::sin (juce::MathConstants<float>::twoPi * wob2Ph) * 0.2f) * 0.5f + 0.5f;
                for (int c = 0; c < 2; ++c)
                {
                    wob[c][(size_t) wobPos] = x[c];
                    if (wobDepth > 0.5f) x[c] = readWob (c, 2.0f + m * wobDepth);
                }
                wobPos = (wobPos + 1) % wobLen;
                if (p.lofi > 0.001f)
                {
                    if (++holdCount >= holdN) { holdCount = 0; hold[0] = x[0]; hold[1] = x[1]; }
                    for (int c = 0; c < 2; ++c)
                    {
                        float y = std::round (hold[c] / qStep) * qStep;
                        y = std::tanh (y * drive) / std::tanh (drive);
                        x[c] = x[c] + (y - x[c]) * juce::jmin (1.0f, p.lofi * 1.5f);
                    }
                }
                for (int c = 0; c < 2; ++c)
                {
                    float l1, h1, l2, h2;
                    if (p.lowCutHz > 20.5f) { hp.tick (x[c], c, l1, h1); x[c] = h1; }
                    if (p.highCutHz < 19900.0f) { lp.tick (x[c], c, l2, h2); x[c] = l2; }
                }
            }

            // ---- space ----
            if (p.spaceOn)
            {
                float rl, rr;
                reverb.process (x[0], x[1], rl, rr);
                x[0] = x[0] * (1.0f - 0.5f * p.spaceAmt) + rl * p.spaceAmt * 0.9f;
                x[1] = x[1] * (1.0f - 0.5f * p.spaceAmt) + rr * p.spaceAmt * 0.9f;
            }

            // ---- motion ----
            float panPos = 0.0f;
            if (p.motionOn)
            {
                const double ph = (ppq + i * bps) / panBeats;
                panPos = (float) std::sin (juce::MathConstants<double>::twoPi * (ph - std::floor (ph))) * p.panDepth;
                const float ang = (panPos + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
                x[0] *= std::cos (ang) * 1.41421356f; x[1] *= std::sin (ang) * 1.41421356f;
                const float mid = 0.5f * (x[0] + x[1]), side = 0.5f * (x[0] - x[1]) * p.width;
                x[0] = mid + side; x[1] = mid - side;
            }

            const float wl = x[0] * layerGain, wr = x[1] * layerGain;
            const float oL = (dL * p.dry + wl) * outGain, oR = (dR * p.dry + wr) * outGain;
            pkOut = juce::jmax (pkOut, std::abs (oL), std::abs (oR));
            L[i] = oL; if (stereo) R[i] = oR;

            const int64_t cw = capWritten.load (std::memory_order_relaxed);
            const int ci = (int) (cw % capLen);
            capWet[0][(size_t) ci] = wl * outGain; capWet[1][(size_t) ci] = wr * outGain;
            capFull[0][(size_t) ci] = oL; capFull[1][(size_t) ci] = oR;
            capWritten.store (cw + 1, std::memory_order_release);
            uiPanLocal = panPos;
        }
        if (! info.playing) freePpq += n * bps;

        uiInLevel.store (pkIn); uiOutLevel.store (pkOut);
        uiBrightness.store (juce::jlimit (0.0f, 1.0f, std::sqrt (brightE / (brightT + 1.0e-9f)) * 2.2f));
        uiPanPos.store (uiPanLocal);
    }

private:
    inline float readWob (int c, float d) const
    {
        float rp = (float) wobPos - d; while (rp < 0.0f) rp += (float) wobLen;
        int i = (int) rp; if (i >= wobLen) i -= wobLen;
        const float f = rp - (float) (int) rp;
        return wob[c][(size_t) i] + (wob[c][(size_t) ((i + 1) % wobLen)] - wob[c][(size_t) i]) * f;
    }

    float sr = 48000.0f;
    Params params;
    SpectralLayers spec;
    std::vector<float> dryDelay[2];
    int dryPos = 0;
    double freePpq = 0.0;
    std::vector<float> wob[2];
    int wobLen = 1, wobPos = 0, holdCount = 0;
    float wobPh = 0.0f, wob2Ph = 0.0f, hold[2] {};
    float smooth[6] {};
    SVF2 hp, lp;
    Reverb reverb;
    int lastMode = -1; float lastDecay = -1.0f;
    float brightLp = 0.0f, brightE = 1.0e-6f, brightT = 1.0e-6f, uiPanLocal = 0.0f;
};

} // namespace ly
