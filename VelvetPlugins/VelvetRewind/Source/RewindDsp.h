#pragma once

// Velvet Rewind DSP (plain C++17, no JUCE dependency).
//
// The reverse swell is a convolution with a time-reversed reverb impulse response:
//   1. render the Velvet Reverb engine's impulse response (first 30 ms skipped, so the
//      swell ends on the dense part of the tail, not on sparse early taps)
//   2. measure its loudness envelope and divide it out (flat, dense reverb noise that
//      still carries the space's colour: size, diffusion, damping, colour mode)
//   3. reverse it and give it the swell curve u^p (SHAPE), with a 3 ms fade at the very end
//   4. optional forward reverb tail after the swell (TAIL)
//   5. fixed energy, so the level does not jump when LENGTH or SHAPE changes
//
// Pre-Verb mode delays the dry signal by the swell length (reported to the host as latency),
// so the swell rises INTO each note. Reverse mode has no latency: the swell rises after the
// note and cuts off (the classic hardware "reverse" reverb).

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include <atomic>

#include "../../VelvetReverb/Source/ReverbEngine.h"   // spaces 0-3 (1.x sound, frozen)
#include "../../VelvetReverb/Source/KubbeEngine.h"    // spaces 4-7 (Velvet Kubbe 2.0 algorithms)

namespace vrw
{

constexpr float kPi = 3.14159265358979f;

constexpr int kNumSpaces = 8;

struct IrSettings
{
    int   space      = 2;       // Room, Chamber, Hall, Plate (1.x), Vintage Plate, Cathedral, Shimmer, Ambience
    int   color      = 0;       // Modern, 1970s, 1980s, Lo-Fi
    float lengthSec  = 1.0f;    // swell length
    float shape      = 50.0f;   // 0..100
    float size       = 0.6f;    // 0..1
    float diffusion  = 0.8f;    // 0..1
    float motion     = 0.4f;    // 0..1 (reverb modulation depth)
    float dampHz     = 9000.0f; // in-loop high damping
    float tail       = 0.0f;    // 0..1 forward tail level

    bool operator== (const IrSettings& o) const
    {
        return space == o.space && color == o.color
            && std::abs (lengthSec - o.lengthSec) < 0.0005f
            && std::abs (shape - o.shape) < 0.05f
            && std::abs (size - o.size) < 0.0005f
            && std::abs (diffusion - o.diffusion) < 0.0005f
            && std::abs (motion - o.motion) < 0.0005f
            && std::abs (dampHz - o.dampHz) < 1.0f
            && std::abs (tail - o.tail) < 0.0005f;
    }
    bool operator!= (const IrSettings& o) const { return ! (*this == o); }
};

// Swell exponent: SHAPE 0 -> 0.5 (rises early, soft), 50 -> 2, 100 -> 8 (stays low, then explodes)
inline float shapeExponent (float shape)
{
    return 0.5f * std::pow (16.0f, std::clamp (shape, 0.0f, 100.0f) / 100.0f);
}

inline float tailDecaySec (float lengthSec)
{
    return std::clamp (0.6f + 0.8f * lengthSec, 0.6f, 4.0f);
}

constexpr float kSwellEnergy = 0.7f;    // sum of h^2 (per channel average): wet about 1.5 dB under the dry level

struct ImpulseResponse
{
    std::vector<float> left, right;
    int swellSamples = 0;   // the note lines up with this index
    bool aborted = false;   // the builder was asked to stop part way (result unusable)
};

// Optional cancel flag for long builds (checked every 512 samples)
using AbortFlag = const std::atomic<bool>*;
inline bool shouldAbort (AbortFlag a) { return a != nullptr && a->load (std::memory_order_relaxed); }

namespace detail
{
    // Impulse response of an engine. `amp` keeps nonlinear safety stages out of the way; the
    // result is scaled back to a unit impulse. Returns false when aborted.
    template <typename EngineT>
    inline bool render (EngineT& engine, std::vector<float>& L, std::vector<float>& R, int total,
                        AbortFlag abort, float amp = 1.0f)
    {
        L.assign ((size_t) total, 0.0f);
        R.assign ((size_t) total, 0.0f);
        std::vector<float> in ((size_t) std::min (total, 512), 0.0f);
        bool first = true;
        for (int pos = 0; pos < total; pos += 512)
        {
            if (shouldAbort (abort)) return false;
            const int n = std::min (512, total - pos);
            std::fill (in.begin(), in.end(), 0.0f);
            if (first) { in[0] = amp; first = false; }
            engine.process (in.data(), in.data(), L.data() + pos, R.data() + pos, n);
        }
        if (amp < 0.999f || amp > 1.001f)
        {
            const float g = 1.0f / amp;
            for (auto& v : L) v *= g;
            for (auto& v : R) v *= g;
        }
        return true;
    }

    inline velvet::Params engineParams (const IrSettings& s, float decaySec, float earlyLate);

    // Kubbe 2.0 parameters for the appended spaces
    inline kubbe::Params kubbeParams (const IrSettings& s, float decaySec, float earlyLate)
    {
        static constexpr int modeOf[4] = { 4, 5, 6, 7 };   // Vintage Plate, Cathedral, Shimmer, Ambience
        kubbe::Params p;
        p.mode       = modeOf[std::clamp (s.space - 4, 0, 3)];
        p.color      = std::clamp (s.color, 0, 3);
        p.decaySec   = decaySec;
        p.size       = std::clamp (s.size, 0.0f, 1.0f);
        p.predelayMs = 0.0f;
        p.diffusion  = std::clamp (s.diffusion, 0.0f, 1.0f);
        p.earlyLate  = earlyLate;
        p.modDepth   = std::clamp (s.motion, 0.0f, 1.0f);
        p.modRate    = 0.7f;
        p.bassMult   = 1.0f;
        p.bassXHz    = 250.0f;
        p.hiDampHz   = std::clamp (s.dampHz, 1000.0f, 18000.0f);
        p.lowCutHz   = 20.0f;
        p.highCutHz  = 20000.0f;
        p.width      = 1.0f;
        p.duck       = 0.0f;
        p.freeze     = false;
        p.highMult   = 0.5f;
        p.shimmer    = 0.6f;
        p.shimPitch  = 0;
        return p;
    }

    // Renders the space's impulse response with the right engine (1.x engine for spaces 0-3)
    inline bool renderSpace (const IrSettings& s, double sampleRate, float decaySec, float earlyLate,
                             std::vector<float>& L, std::vector<float>& R, int total, AbortFlag abort)
    {
        if (s.space < 4)
        {
            velvet::ReverbEngine engine;
            engine.prepare (sampleRate);
            engine.setParams (engineParams (s, decaySec, earlyLate));
            return render (engine, L, R, total, abort);
        }
        kubbe::Engine engine;
        engine.prepare (sampleRate);
        engine.setParams (kubbeParams (s, decaySec, earlyLate));
        return render (engine, L, R, total, abort, 0.125f);
    }

    // Short-time RMS envelope, interpolated back to sample rate and floored
    inline std::vector<float> envelope (const std::vector<float>& L, const std::vector<float>& R, int win)
    {
        const int n = (int) L.size();
        const int frames = std::max (1, (n + win - 1) / win);
        std::vector<float> rms ((size_t) frames, 0.0f);
        for (int f = 0; f < frames; ++f)
        {
            double acc = 0.0;
            const int a = f * win, b = std::min (n, a + win);
            for (int i = a; i < b; ++i)
                acc += 0.5 * ((double) L[(size_t) i] * L[(size_t) i] + (double) R[(size_t) i] * R[(size_t) i]);
            rms[(size_t) f] = (float) std::sqrt (acc / std::max (1, b - a));
        }
        // light smoothing across frames
        std::vector<float> sm (rms);
        for (int f = 0; f < frames; ++f)
        {
            const float a = rms[(size_t) std::max (0, f - 1)], b = rms[(size_t) f], c = rms[(size_t) std::min (frames - 1, f + 1)];
            sm[(size_t) f] = 0.25f * a + 0.5f * b + 0.25f * c;
        }
        float peak = 0.0f;
        for (auto v : sm) peak = std::max (peak, v);
        const float floorV = std::max (1.0e-9f, peak * 1.0e-4f);

        std::vector<float> env ((size_t) n, floorV);
        for (int i = 0; i < n; ++i)
        {
            const float pos = ((float) i - 0.5f * (float) win) / (float) win;
            const int f0 = std::clamp ((int) std::floor (pos), 0, frames - 1);
            const int f1 = std::min (frames - 1, f0 + 1);
            const float t = std::clamp (pos - (float) f0, 0.0f, 1.0f);
            env[(size_t) i] = std::max (floorV, sm[(size_t) f0] + t * (sm[(size_t) f1] - sm[(size_t) f0]));
        }
        return env;
    }

    inline double energy (const std::vector<float>& L, const std::vector<float>& R, int from, int to)
    {
        double e = 0.0;
        for (int i = from; i < to; ++i)
            e += 0.5 * ((double) L[(size_t) i] * L[(size_t) i] + (double) R[(size_t) i] * R[(size_t) i]);
        return e;
    }

    inline velvet::Params engineParams (const IrSettings& s, float decaySec, float earlyLate)
    {
        velvet::Params p;
        p.mode       = std::clamp (s.space, 0, 3);
        p.color      = std::clamp (s.color, 0, 3);
        p.decaySec   = decaySec;
        p.size       = std::clamp (s.size, 0.0f, 1.0f);
        p.predelayMs = 0.0f;
        p.diffusion  = std::clamp (s.diffusion, 0.0f, 1.0f);
        p.earlyLate  = earlyLate;
        p.modDepth   = std::clamp (s.motion, 0.0f, 1.0f);
        p.modRate    = 0.7f;
        p.bassMult   = 1.0f;
        p.bassXHz    = 250.0f;
        p.hiDampHz   = std::clamp (s.dampHz, 1000.0f, 18000.0f);
        p.lowCutHz   = 20.0f;     // Velvet Rewind filters the wet signal itself (instant knobs)
        p.highCutHz  = 20000.0f;
        p.width      = 1.0f;
        p.duck       = 0.0f;
        p.freeze     = false;
        return p;
    }
}

inline ImpulseResponse buildImpulseResponse (const IrSettings& s, double sampleRate, AbortFlag abort = nullptr)
{
    const float sr = (float) sampleRate;
    const int swell = std::max (64, (int) std::lround (std::clamp (s.lengthSec, 0.02f, 8.0f) * sr));
    const int skip  = (int) std::lround (0.03f * sr);

    ImpulseResponse ir;
    ir.swellSamples = swell;

    // 1. Swell: reverb noise with the space's colour. Decay = 2x length keeps the envelope's
    //    range small (about 30 dB), so dividing it out stays clean.
    std::vector<float> L, R;
    if (! detail::renderSpace (s, sampleRate, std::clamp (2.0f * s.lengthSec, 0.4f, 20.0f), 0.92f, L, R, swell + skip, abort))
    {
        ir.aborted = true;
        return ir;
    }

    const int win = std::max (32, (int) std::lround (0.006f * sr));
    const auto env = detail::envelope (L, R, win);

    const float p = shapeExponent (s.shape);
    const int fade = std::max (8, (int) std::lround (0.003f * sr));

    // Tail length (0 when the tail is off: shorter IR, less CPU)
    const float tailLevel = std::clamp (s.tail, 0.0f, 1.0f);
    const int tailLen = tailLevel > 0.001f ? (int) std::lround (tailDecaySec (s.lengthSec) * sr) : 0;

    ir.left.assign ((size_t) (swell + tailLen), 0.0f);
    ir.right.assign ((size_t) (swell + tailLen), 0.0f);

    for (int n = 0; n < swell; ++n)
    {
        const int src = skip + (swell - 1 - n);                   // reversed
        const float u = (float) (n + 1) / (float) swell;           // 0 .. 1 at the note
        float g = std::pow (u, p) / env[(size_t) src];
        const int toEnd = swell - 1 - n;
        if (toEnd < fade)
            g *= 0.5f - 0.5f * std::cos (kPi * (float) toEnd / (float) fade);
        ir.left[(size_t) n]  = L[(size_t) src] * g;
        ir.right[(size_t) n] = R[(size_t) src] * g;
    }

    const double eSwell = detail::energy (ir.left, ir.right, 0, swell);
    const float gSwell = eSwell > 1.0e-20 ? (float) std::sqrt (kSwellEnergy / eSwell) : 0.0f;
    for (int n = 0; n < swell; ++n) { ir.left[(size_t) n] *= gSwell; ir.right[(size_t) n] *= gSwell; }

    // 2. Forward tail after the note
    if (tailLen > 0)
    {
        std::vector<float> TL, TR;
        if (! detail::renderSpace (s, sampleRate, tailDecaySec (s.lengthSec), 0.75f, TL, TR, tailLen, abort))
        {
            ir.aborted = true;
            return ir;
        }

        const int tailFade = std::max (8, (int) std::lround (0.05f * sr));
        for (int n = 0; n < tailLen; ++n)
        {
            float g = 1.0f;
            const int toEnd = tailLen - 1 - n;
            if (toEnd < tailFade) g = 0.5f - 0.5f * std::cos (kPi * (float) toEnd / (float) tailFade);
            ir.left[(size_t) (swell + n)]  = TL[(size_t) n] * g;
            ir.right[(size_t) (swell + n)] = TR[(size_t) n] * g;
        }
        const double eTail = detail::energy (ir.left, ir.right, swell, swell + tailLen);
        const float gTail = eTail > 1.0e-20 ? (float) std::sqrt (kSwellEnergy * 0.8 * tailLevel * tailLevel / eTail) : 0.0f;
        for (int n = swell; n < swell + tailLen; ++n) { ir.left[(size_t) n] *= gTail; ir.right[(size_t) n] *= gTail; }
    }

    return ir;
}

//==============================================================================
// Dry delay for Pre-Verb mode. A delay change crossfades between the old and new tap (no clicks).
class DryDelay
{
public:
    void prepare (double sampleRate, int maxDelaySamples)
    {
        int size = 1;
        while (size < maxDelaySamples + 16) size <<= 1;
        for (auto& b : buf) b.assign ((size_t) size, 0.0f);
        mask = size - 1;
        writePos = 0;
        fadeStep = 1.0f / (0.04f * (float) sampleRate);
        cur = next = 0;
        fade = 1.0f;
    }

    void setDelay (int d)
    {
        d = std::clamp (d, 0, mask - 8);
        if (d == next) return;
        if (fade < 1.0f) cur = next;   // restart from the newest tap
        next = d;
        fade = 0.0f;
    }

    int getDelay() const { return next; }

    void process (float* l, float* r, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            buf[0][(size_t) writePos] = l[i];
            buf[1][(size_t) writePos] = r != nullptr ? r[i] : 0.0f;

            const int pc = (writePos - cur) & mask, pn = (writePos - next) & mask;
            if (fade >= 1.0f)
            {
                l[i] = buf[0][(size_t) pn];
                if (r != nullptr) r[i] = buf[1][(size_t) pn];
            }
            else
            {
                const float a = 0.5f - 0.5f * std::cos (kPi * fade);
                l[i] = buf[0][(size_t) pc] * (1.0f - a) + buf[0][(size_t) pn] * a;
                if (r != nullptr) r[i] = buf[1][(size_t) pc] * (1.0f - a) + buf[1][(size_t) pn] * a;
                fade += fadeStep;
                if (fade >= 1.0f) { fade = 1.0f; cur = next; }
            }
            writePos = (writePos + 1) & mask;
        }
    }

    void clear() { for (auto& b : buf) std::fill (b.begin(), b.end(), 0.0f); }

private:
    std::array<std::vector<float>, 2> buf;
    int mask = 0, writePos = 0, cur = 0, next = 0;
    float fade = 1.0f, fadeStep = 0.001f;
};

//==============================================================================
// Wet post-processing: ducking (follows the dry signal as heard), low/high cut, width.
class WetStage
{
public:
    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        duckAtt = 1.0f - std::exp (-1.0f / (0.004f * sr));
        duckRel = std::exp (-1.0f / (0.30f * sr));
        lastLow = lastHigh = -1.0f;
        reset();
    }

    void reset()
    {
        for (auto& f : lowCut)  f.clear();
        for (auto& f : highCut) f.clear();
        env = 0.0f; duckGain = 1.0f;
    }

    void setParams (float lowHz, float highHz, float widthAmt, float duckAmt)
    {
        if (std::abs (lowHz - lastLow) > 0.01f) { for (auto& f : lowCut)  f.design (sr, lowHz, false);  lastLow = lowHz; }
        if (std::abs (highHz - lastHigh) > 0.01f) { for (auto& f : highCut) f.design (sr, highHz, true);  lastHigh = highHz; }
        width = std::clamp (widthAmt, 0.0f, 1.0f);
        duck  = std::clamp (duckAmt, 0.0f, 1.0f);
    }

    // dryL/dryR: dry signal as it will be heard (delayed in Pre-Verb mode)
    void process (float* wL, float* wR, const float* dryL, const float* dryR, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            float l = wL[i], r = wR[i];

            const float a = std::max (std::abs (dryL[i]), std::abs (dryR[i]));
            env = a > env ? env + duckAtt * (a - env) : env * duckRel;
            if (duck > 0.001f)
            {
                const float envDb = 20.0f * std::log10 (env + 1e-9f);
                const float red = duck * 18.0f * std::clamp ((envDb + 36.0f) / 24.0f, 0.0f, 1.0f);
                const float target = std::pow (10.0f, -red / 20.0f);
                duckGain += (target < duckGain ? 0.02f : 0.002f) * (target - duckGain);
            }
            else
                duckGain += 0.002f * (1.0f - duckGain);
            l *= duckGain; r *= duckGain;

            l = highCut[0].process (lowCut[0].process (l));
            r = highCut[1].process (lowCut[1].process (r));

            const float mid = 0.5f * (l + r), side = 0.5f * (l - r) * width;
            wL[i] = mid + side;
            wR[i] = mid - side;
        }
    }

    float getDuckGain() const { return duckGain; }

private:
    float sr = 44100.0f;
    std::array<velvet::Biquad, 2> lowCut, highCut;
    float lastLow = -1.0f, lastHigh = -1.0f;
    float width = 1.0f, duck = 0.0f;
    float env = 0.0f, duckGain = 1.0f, duckAtt = 0.01f, duckRel = 0.999f;
};

} // namespace vrw
