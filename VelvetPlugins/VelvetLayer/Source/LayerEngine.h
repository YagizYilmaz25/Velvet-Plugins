#pragma once

// Velvet Layer – DSP engine
//
// Turns the incoming melody into a textured background layer:
//   PITCH   : crossfaded-ramp pitch shifter (octave + semitones, stereo detune)
//   GRAIN   : granular cloud over an 8 s buffer – size, density, spray, jitter (cents + octave/fifth
//             leaps), reverse probability, random pan; SPEED 1x / 1/2 / 1/4 / Freeze stretches time
//   TEXTURE : tape wobble, lo-fi (sample-hold + bit reduction + drive), low/high cut
//   SPACE   : 8-line modulated FDN reverb – Hall / Plate / Room / Shimmer (+12 st in the feedback)
//   MOTION  : tempo-synced auto-pan and stereo width
// The layer is mixed with the dry signal. Captures of the last bars are kept in ring buffers.

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>

namespace ly
{

constexpr int kMaxGrains = 64;
constexpr int kUiGrains = 48;

struct Params
{
    bool  pitchOn = true;  int octave = 1; float semis = 0, detuneCents = 6;
    bool  grainOn = true;  float sizeMs = 120, density = 14, sprayMs = 180, jitter = 0.2f, reverse = 0.2f; int speed = 1;   // 0 1x,1 1/2,2 1/4,3 Freeze
    bool  spaceOn = true;  int spaceMode = 0; float decay = 6.0f, spaceAmt = 0.5f;
    bool  textureOn = true; float wobble = 0.25f, lofi = 0.0f, lowCutHz = 200, highCutHz = 9000;
    bool  motionOn = true; int panRate = 2; float panDepth = 0.3f, width = 1.2f;
    float layerDb = 0.0f, dry = 1.0f, outDb = 0.0f;
};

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
struct Grain
{
    bool active = false;
    double pos = 0.0;      // read position (absolute ring index, fractional)
    float inc = 1.0f;      // +ratio or -ratio (reverse)
    int age = 0, length = 1;
    float panL = 1.0f, panR = 1.0f;
    float uiX = 0.0f, uiY = 0.0f;
};

class Engine
{
public:
    static constexpr double kGrainSeconds = 8.0;
    static constexpr double kCaptureSeconds = 34.0;

    // ---- UI feedback ----
    struct UiGrain { std::atomic<float> x { 0 }, y { 0 }, life { -1 }, pan { 0 }; };
    std::array<UiGrain, kUiGrains> uiGrains;
    std::atomic<float> uiInLevel { 0 }, uiOutLevel { 0 }, uiBrightness { 0.5f }, uiPanPos { 0 };

    // ---- capture rings (read by the message thread) ----
    std::vector<float> capWet[2], capFull[2];
    std::atomic<int64_t> capWritten { 0 };
    int capLen = 1;

    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        gLen = (int) (kGrainSeconds * sampleRate);
        for (auto& b : gbuf) b.assign ((size_t) gLen, 0.0f);
        for (auto& p : pitch) p.prepare ((int) (0.5 * sampleRate), sr);
        wobLen = (int) (0.03 * sampleRate);
        for (auto& w : wob) w.assign ((size_t) wobLen, 0.0f);
        reverb.prepare (sr);
        capLen = (int) (kCaptureSeconds * sampleRate);
        for (int c = 0; c < 2; ++c) { capWet[c].assign ((size_t) capLen, 0.0f); capFull[c].assign ((size_t) capLen, 0.0f); }
        reset();
    }

    void reset()
    {
        for (auto& b : gbuf) std::fill (b.begin(), b.end(), 0.0f);
        for (auto& p : pitch) p.reset();
        for (auto& w : wob) std::fill (w.begin(), w.end(), 0.0f);
        for (auto& gr : grains) gr.active = false;
        reverb.reset(); hp.reset(); lp.reset();
        gw = 0; srcPos = 0.0; spawnCountdown = 0.0f; wobPos = 0; wobPh = 0; wob2Ph = 0; holdCount = 0;
        hold[0] = hold[1] = 0.0f; brightLp = 0.0f; brightE = brightT = 1.0e-6f;
        lastMode = -1; lastDecay = -1.0f;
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
        const float pitchRatio = std::exp2 (((float) p.octave * 12.0f + p.semis) / 12.0f);
        const float detR = std::exp2 (p.detuneCents / 1200.0f);
        const float speeds[4] = { 1.0f, 0.5f, 0.25f, 0.0f };
        const float speed = speeds[juce::jlimit (0, 3, p.speed)];
        const bool freeze = p.grainOn && p.speed == 3;
        const int sizeS = juce::jmax (64, (int) (p.sizeMs * 0.001f * sr));
        const float spray = p.sprayMs * 0.001f * sr;
        const float interval = sr / juce::jmax (0.5f, p.density);
        const float overlap = juce::jmax (1.0f, p.density * p.sizeMs * 0.001f);
        const float grainNorm = 1.0f / std::sqrt (overlap) * 1.15f;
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

            // brightness analysis (share of energy above ~2.5 kHz)
            const float mono = 0.5f * (inL + inR);
            brightLp = mono + (brightLp - mono) * brightA;
            const float hi = mono - brightLp;
            brightE = brightE * 0.99995f + hi * hi;
            brightT = brightT * 0.99995f + mono * mono;

            // ---- pitch ----
            float a = inL, b = inR;
            if (p.pitchOn && (std::abs (pitchRatio - 1.0f) > 1.0e-4f || p.detuneCents > 0.01f))
            {
                a = pitch[0].process (inL, pitchRatio / detR);
                b = pitch[1].process (inR, pitchRatio * detR);
            }

            // ---- granular ----
            float gl = a, gr2 = b;
            if (p.grainOn)
            {
                if (! freeze) { gbuf[0][(size_t) gw] = a; gbuf[1][(size_t) gw] = b; gw = (gw + 1) % gLen; }
                // source position: follows the write head at `speed`, re-syncs when it lags too far
                srcPos += speed;
                const double lag = std::fmod ((double) gw - srcPos + 2.0 * gLen, (double) gLen);
                if (! freeze && (lag > (double) gLen * 0.5 || lag < sizeS + spray + 8)) srcPos = gw - sizeS - spray - 16.0;
                if (--spawnCountdown <= 0.0f)
                {
                    spawnCountdown = interval * (0.7f + 0.6f * rng.nextFloat());
                    spawn (sizeS, spray, p);
                }
                gl = 0.0f; gr2 = 0.0f;
                for (auto& g : grains)
                {
                    if (! g.active) continue;
                    const float ph = (float) g.age / (float) g.length;
                    const float w = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * ph);
                    const float sl = readRing (0, g.pos), sr2 = readRing (1, g.pos);
                    gl += sl * w * g.panL; gr2 += sr2 * w * g.panR;
                    g.pos += g.inc;
                    if (++g.age >= g.length) g.active = false;
                }
                gl *= grainNorm; gr2 *= grainNorm;
            }

            // ---- texture ----
            float x[2] = { gl, gr2 };
            if (p.textureOn)
            {
                wobPh += 0.6f / sr; if (wobPh >= 1.0f) wobPh -= 1.0f;
                wob2Ph += 0.6f * 9.7f / sr; if (wob2Ph >= 1.0f) wob2Ph -= 1.0f;   // own phase: no jump on wrap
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
                x[0] = x[0] * (1.0f - 0.6f * p.spaceAmt) + rl * p.spaceAmt * 0.9f;
                x[1] = x[1] * (1.0f - 0.6f * p.spaceAmt) + rr * p.spaceAmt * 0.9f;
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
            const float oL = (inL * p.dry + wl) * outGain, oR = (inR * p.dry + wr) * outGain;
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
        publishGrains();
    }

private:
    void spawn (int sizeS, float spray, const Params& p)
    {
        Grain* slot = nullptr;
        for (auto& g : grains) if (! g.active) { slot = &g; break; }
        if (slot == nullptr) return;
        auto& g = *slot;
        float cents = (rng.nextFloat() * 2.0f - 1.0f) * p.jitter * 40.0f;
        if (rng.nextFloat() < p.jitter * 0.35f)
        {
            const float r = rng.nextFloat();
            cents += r < 0.45f ? 1200.0f : (r < 0.75f ? 700.0f : -1200.0f);   // octave / fifth leaps
        }
        const float ratio = std::exp2 (cents / 1200.0f);
        const bool rev = rng.nextFloat() < p.reverse;
        const double back = (double) rng.nextFloat() * spray;
        // keep every read inside the written part of the ring
        const double reach = (double) sizeS * juce::jmax (1.0f, ratio) + 8.0;
        double start = srcPos - back - (rev ? 0.0 : reach);
        if (rev) start = srcPos - back - 4.0;
        g.active = true; g.age = 0; g.length = sizeS;
        g.pos = start; g.inc = rev ? -ratio : ratio;
        const float pan = (rng.nextFloat() * 2.0f - 1.0f) * 0.8f;
        const float ang = (pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
        g.panL = std::cos (ang) * 1.41421356f; g.panR = std::sin (ang) * 1.41421356f;
        g.uiX = rng.nextFloat(); g.uiY = juce::jlimit (0.0f, 1.0f, 0.5f + cents / 2400.0f);
    }

    void publishGrains()
    {
        int k = 0;
        for (auto& g : grains)
        {
            if (k >= kUiGrains) break;
            if (! g.active) continue;
            auto& u = uiGrains[(size_t) k++];
            u.x.store (g.uiX); u.y.store (g.uiY);
            u.life.store ((float) g.age / (float) g.length);
            u.pan.store (g.panR - g.panL);
        }
        for (; k < kUiGrains; ++k) uiGrains[(size_t) k].life.store (-1.0f);
    }

    inline float readRing (int c, double pos) const
    {
        double rp = std::fmod (pos, (double) gLen); if (rp < 0.0) rp += gLen;
        int i = (int) rp; if (i >= gLen) i -= gLen;
        const float f = (float) (rp - (double) (int) rp);
        const auto& b = gbuf[c];
        return b[(size_t) i] + (b[(size_t) ((i + 1) % gLen)] - b[(size_t) i]) * f;
    }

    inline float readWob (int c, float d) const
    {
        float rp = (float) wobPos - d; while (rp < 0.0f) rp += (float) wobLen;
        int i = (int) rp; if (i >= wobLen) i -= wobLen;
        const float f = rp - (float) (int) rp;
        return wob[c][(size_t) i] + (wob[c][(size_t) ((i + 1) % wobLen)] - wob[c][(size_t) i]) * f;
    }

    float sr = 48000.0f;
    Params params;
    std::vector<float> gbuf[2];
    int gLen = 1, gw = 0;
    double srcPos = 0.0, freePpq = 0.0;
    float spawnCountdown = 0.0f;
    std::array<Grain, kMaxGrains> grains {};
    PitchShifter pitch[2];
    std::vector<float> wob[2];
    int wobLen = 1, wobPos = 0, holdCount = 0;
    float wobPh = 0.0f, wob2Ph = 0.0f, hold[2] {};
    SVF2 hp, lp;
    Reverb reverb;
    int lastMode = -1; float lastDecay = -1.0f;
    float brightLp = 0.0f, brightE = 1.0e-6f, brightT = 1.0e-6f, uiPanLocal = 0.0f;
    juce::Random rng { 2027 };
};

} // namespace ly
