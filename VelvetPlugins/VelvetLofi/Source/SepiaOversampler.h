#pragma once

// Velvet Sepia – linear-phase half-band oversampler (2x stages, cascaded to 4x)
//
// The filter taps come from JUCE's equiripple half-band design (the same design JUCE's own
// Oversampling class uses at maximum quality: up -90 dB, down -75 dB stop band, first stage
// transition 0.05 / 0.06 of the rate). The processing is our own: polyphase, only the non-zero
// taps of every phase, ring buffers with a mirrored copy so each dot product reads contiguous
// memory. About 6x cheaper than juce::dsp::Oversampling's FIR stage, same response.
// Latency (in base-rate samples) is exact and reported by latencySamples().

#include <juce_dsp/juce_dsp.h>
#include <array>
#include <vector>

namespace vlofi
{

class Halfband2x
{
public:
    void design (float twUp, float dbUp, float twDown, float dbDown)
    {
        build (*juce::dsp::FilterDesign<float>::designFIRLowpassHalfBandEquirippleMethod (twUp, dbUp), up);
        build (*juce::dsp::FilterDesign<float>::designFIRLowpassHalfBandEquirippleMethod (twDown, dbDown), down);
        for (auto& s : upState)   s.assign ((size_t) (2 * up.histLen), 0.0f);
        for (auto& s : downState) s.assign ((size_t) (2 * down.histLen), 0.0f);
        for (auto& s : downOdd)   s.assign ((size_t) (2 * down.histLen), 0.0f);
        reset();
    }

    void reset()
    {
        for (auto& s : upState) std::fill (s.begin(), s.end(), 0.0f);
        for (auto& s : downState) std::fill (s.begin(), s.end(), 0.0f);
        for (auto& s : downOdd) std::fill (s.begin(), s.end(), 0.0f);
        upPos.fill (0); downPos.fill (0);
    }

    // latency of up + down at the LOWER rate of this stage (measured exact: the down branch reads
    // the newer of its two input samples first, which takes half a sample off the textbook value)
    float latency() const { return 0.5f * (float) (up.order + down.order) * 0.5f - 0.5f; }

    // one input sample -> two output samples
    inline void upsample (int ch, float x, float& y0, float& y1)
    {
        auto& buf = upState[(size_t) ch];
        int& pos = upPos[(size_t) ch];
        pos = (pos == 0 ? up.histLen : pos) - 1;
        buf[(size_t) pos] = x;
        buf[(size_t) (pos + up.histLen)] = x;
        const float* h = buf.data() + pos;   // h[j] = x[n - j]
        y0 = 2.0f * dot (up.phase[0], h);
        y1 = 2.0f * dot (up.phase[1], h);
    }

    // two input samples (in time order) -> one output sample
    inline float downsample (int ch, float x0, float x1)
    {
        // y[n] = sum h[2j] v[2n - 2j] + sum h[2j + 1] v[2n - 2j - 1]; with v[2n] = x1, v[2n - 1] = x0
        auto& ev = downState[(size_t) ch];
        auto& od = downOdd[(size_t) ch];
        int& pos = downPos[(size_t) ch];
        pos = (pos == 0 ? down.histLen : pos) - 1;
        ev[(size_t) pos] = x1; ev[(size_t) (pos + down.histLen)] = x1;
        od[(size_t) pos] = x0; od[(size_t) (pos + down.histLen)] = x0;
        return dot (down.phase[0], ev.data() + pos) + dot (down.phase[1], od.data() + pos);
    }

private:
    // one polyphase branch: dense taps c[0..n) applied to h[start + k] (a half-band branch is dense
    // or a single centre tap, so no index table is needed)
    struct Phase { std::vector<float> c; int start = 0; };
    struct Fir { std::array<Phase, 2> phase; int histLen = 1, order = 0; };

    static inline float dot (const Phase& p, const float* h)
    {
        const float* c = p.c.data();
        const float* x = h + p.start;
        const int n = (int) p.c.size();
        float a0 = 0.0f, a1 = 0.0f, a2 = 0.0f, a3 = 0.0f;
        int k = 0;
        for (; k + 4 <= n; k += 4)
        {
            a0 += c[k] * x[k];
            a1 += c[k + 1] * x[k + 1];
            a2 += c[k + 2] * x[k + 2];
            a3 += c[k + 3] * x[k + 3];
        }
        for (; k < n; ++k) a0 += c[k] * x[k];
        return (a0 + a1) + (a2 + a3);
    }

    static void build (const juce::dsp::FIR::Coefficients<float>& co, Fir& f)
    {
        const float* raw = co.getRawCoefficients();
        const int N = (int) co.getFilterOrder() + 1;
        f.order = N - 1;
        f.histLen = N / 2 + 2;
        for (int p = 0; p < 2; ++p)
        {
            // keep the span from the first to the last non-zero tap of this branch
            int first = -1, last = -1;
            for (int j = 0; 2 * j + p < N; ++j)
                if (std::abs (raw[2 * j + p]) > 1.0e-9f) { if (first < 0) first = j; last = j; }
            auto& ph = f.phase[(size_t) p];
            ph.c.clear();
            ph.start = std::max (0, first);
            if (first >= 0)
                for (int j = first; j <= last; ++j) ph.c.push_back (std::abs (raw[2 * j + p]) > 1.0e-9f ? raw[2 * j + p] : 0.0f);
        }
    }

    Fir up, down;
    std::array<std::vector<float>, 2> upState, downState, downOdd;
    std::array<int, 2> upPos {}, downPos {};
};

// 2x or 4x oversampler for two channels, block based (up to kMax base samples per call)
class Oversampler
{
public:
    static constexpr int kMax = 32;

    void prepare (int factorLog2)
    {
        log2 = juce::jlimit (1, 2, factorLog2);
        stage1.design (0.05f, -90.0f, 0.06f, -75.0f);
        stage2.design (0.10f, -90.0f, 0.12f, -75.0f);
        reset();
    }
    void reset() { stage1.reset(); stage2.reset(); }

    int factor() const { return 1 << log2; }
    float latencySamples() const { return stage1.latency() + (log2 == 2 ? 0.5f * stage2.latency() : 0.0f); }

    // in: n base samples -> data(ch): n * factor samples
    void up (int ch, const float* in, int n)
    {
        float* o = osBuf[(size_t) ch].data();
        for (int i = 0; i < n; ++i)
        {
            float a, b;
            stage1.upsample (ch, in[i], a, b);
            if (log2 == 1) { o[2 * i] = a; o[2 * i + 1] = b; }
            else
            {
                stage2.upsample (ch, a, o[4 * i], o[4 * i + 1]);
                stage2.upsample (ch, b, o[4 * i + 2], o[4 * i + 3]);
            }
        }
    }
    void down (int ch, float* out, int n)
    {
        const float* o = osBuf[(size_t) ch].data();
        for (int i = 0; i < n; ++i)
        {
            if (log2 == 1) out[i] = stage1.downsample (ch, o[2 * i], o[2 * i + 1]);
            else
            {
                const float a = stage2.downsample (ch, o[4 * i], o[4 * i + 1]);
                const float b = stage2.downsample (ch, o[4 * i + 2], o[4 * i + 3]);
                out[i] = stage1.downsample (ch, a, b);
            }
        }
    }
    float* data (int ch) { return osBuf[(size_t) ch].data(); }

private:
    int log2 = 2;
    Halfband2x stage1, stage2;
    std::array<std::array<float, kMax * 4>, 2> osBuf {};
};

} // namespace vlofi
