#pragma once

// Velvet Amp – chromatic tuner. The audio thread pushes the input (decimated 4x) into a lock-free
// ring; the UI runs YIN on it.

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>
#include <cmath>

namespace va
{

class Tuner
{
public:
    static constexpr int kRing = 4096;

    void prepare (double sr) { fs = sr; dec = juce::jmax (1, (int) std::round (sr / 12000.0)); lp1 = lp2 = 0.0f; cnt = 0; }

    // audio thread
    void push (const float* x, int n)
    {
        const float a = std::exp (-juce::MathConstants<float>::twoPi * 1500.0f / (float) fs);
        int w = writePos.load (std::memory_order_relaxed);
        for (int i = 0; i < n; ++i)
        {
            lp1 = x[i] + (lp1 - x[i]) * a; lp2 = lp1 + (lp2 - lp1) * a;
            if (++cnt >= dec) { cnt = 0; ring[(size_t) w] = lp2; w = (w + 1) & (kRing - 1); }
        }
        writePos.store (w, std::memory_order_release);
    }

    // UI thread: returns frequency in Hz (0 = no clear pitch) and a level
    float detect (float& level)
    {
        const int N = 2048, W = 1024;
        const int w = writePos.load (std::memory_order_acquire);
        std::array<float, 2048> buf {};
        float pk = 0.0f;
        for (int i = 0; i < N; ++i) { buf[(size_t) i] = ring[(size_t) ((w - N + i + kRing) & (kRing - 1))]; pk = juce::jmax (pk, std::abs (buf[(size_t) i])); }
        level = pk;
        if (pk < 0.003f) return 0.0f;
        const double srD = fs / dec;
        const int minLag = (int) (srD / 1400.0), maxLag = juce::jmin (N - W - 1, (int) (srD / 28.0));   // down to a 5-string low B
        std::array<float, 1024> d {};
        float run = 0.0f; int best = -1;
        for (int lag = 1; lag <= maxLag; ++lag)
        {
            float s = 0.0f;
            for (int i = 0; i < W; ++i) { const float diff = buf[(size_t) i] - buf[(size_t) (i + lag)]; s += diff * diff; }
            run += s;
            d[(size_t) lag] = run > 0.0f ? s * (float) lag / run : 1.0f;
            if (lag >= minLag && best < 0 && d[(size_t) lag] < 0.12f)
            {
                // walk to the local minimum
                int l = lag; while (l + 1 <= maxLag) { float s2 = 0.0f; for (int i = 0; i < W; ++i) { const float diff = buf[(size_t) i] - buf[(size_t) (i + l + 1)]; s2 += diff * diff; }
                    run += s2; d[(size_t) (l + 1)] = s2 * (float) (l + 1) / run; if (d[(size_t) (l + 1)] >= d[(size_t) l]) break; ++l; }
                best = l; break;
            }
        }
        if (best <= 1 || best >= maxLag) return 0.0f;
        const float y0 = d[(size_t) best - 1], y1 = d[(size_t) best], y2 = d[(size_t) best + 1];
        const float denom = y0 - 2.0f * y1 + y2;
        const float shift = std::abs (denom) > 1e-9f ? 0.5f * (y0 - y2) / denom : 0.0f;
        return (float) (srD / ((double) best + shift));
    }

private:
    std::array<float, kRing> ring {};
    std::atomic<int> writePos { 0 };
    double fs = 48000.0; int dec = 4, cnt = 0; float lp1 = 0.0f, lp2 = 0.0f;
};

inline juce::String noteName (float hz, float& cents)
{
    static const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const float midi = 69.0f + 12.0f * std::log2 (hz / 440.0f);
    const int n = (int) std::lround (midi);
    cents = (midi - (float) n) * 100.0f;
    return juce::String (names[((n % 12) + 12) % 12]) + juce::String (n / 12 - 1);
}

} // namespace va
