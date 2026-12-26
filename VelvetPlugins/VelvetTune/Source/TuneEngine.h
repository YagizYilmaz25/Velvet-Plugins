#pragma once

// Velvet Tune – pitch correction engine (shared by Velvet Tune and Velvet Vox)
//
//   detection : McLeod normalised square difference (FFT autocorrelation), band-limited input,
//               voicing hysteresis, octave-jump guard against the previous frame
//   correction: nearest note of the scale (or of the held MIDI notes) with hysteresis, retune time
//               (0 ms = hard tune), humanize (sustained notes are corrected more slowly), amount,
//               transpose, automatic key detection (Krumhansl profiles over the sung notes),
//               flex-tune (only notes near the target are corrected), natural vibrato scaling
//               (vibrato = pitch minus its slow 2-pole centre), tracking (voicing selectivity)
//   shifting  : pitch-synchronous overlap-add (TD-PSOLA). Grains are two source periods long and cut
//               at pitch marks that follow the waveform (cross-correlation), so the formants of the
//               voice stay where they are. Formant shift = resampled grains. Unvoiced sound (s, t, f,
//               breaths) and silence pass through unchanged.
//
// No allocation after prepare(). All sizes come from the sample rate. Mono detection, up to two
// channels shifted with the same marks.

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <complex>
#include <cstdint>
#include <vector>

namespace vtune
{

constexpr int kMaxCh = 2;
constexpr double kPi = 3.14159265358979323846;

//==============================================================================
// scales (pitch-class masks, bit 0 = key note)
struct ScaleDef { const char* name; uint16_t mask; int family; };   // family: 0 any, 1 major-like, 2 minor-like
inline uint16_t maskOf (std::initializer_list<int> pcs) { uint16_t m = 0; for (int p : pcs) m = (uint16_t) (m | (1u << p)); return m; }

inline const std::vector<ScaleDef>& scales()
{
    static const std::vector<ScaleDef> s {
        { "Kromatik",           0x0fff,                               0 },
        { "Majör",              maskOf ({ 0, 2, 4, 5, 7, 9, 11 }),     1 },
        { "Minör",              maskOf ({ 0, 2, 3, 5, 7, 8, 10 }),     2 },
        { "Armonik minör",      maskOf ({ 0, 2, 3, 5, 7, 8, 11 }),     2 },
        { "Melodik minör",      maskOf ({ 0, 2, 3, 5, 7, 9, 11 }),     2 },
        { "Majör pentatonik",   maskOf ({ 0, 2, 4, 7, 9 }),            1 },
        { "Minör pentatonik",   maskOf ({ 0, 3, 5, 7, 10 }),           2 },
        { "Blues",              maskOf ({ 0, 3, 5, 6, 7, 10 }),        2 },
        { "Dorian",             maskOf ({ 0, 2, 3, 5, 7, 9, 10 }),     2 },
        { "Frigyen (Kürdi)",    maskOf ({ 0, 1, 3, 5, 7, 8, 10 }),     2 },
        { "Lidyen",             maskOf ({ 0, 2, 4, 6, 7, 9, 11 }),     1 },
        { "Miksolidyen",        maskOf ({ 0, 2, 4, 5, 7, 9, 10 }),     1 },
        { "Hicaz",              maskOf ({ 0, 1, 4, 5, 7, 8, 10 }),     2 },
    };
    return s;
}
constexpr int kScaleMajor = 1, kScaleMinor = 2;

inline const char* noteName (int pc)
{
    static const char* n[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return n[((pc % 12) + 12) % 12];
}

//==============================================================================
struct Settings
{
    int   key = -1;               // -1 automatic, 0..11 = C..B
    int   scale = kScaleMajor;
    float speedMs = 15.0f;        // retune time, 0 = hard tune
    float humanize = 0.2f;        // 0..1
    float amount = 1.0f;          // 0..1
    float transposeSt = 0.0f;     // semitones
    float fineCents = 0.0f;
    float formantSt = 0.0f;       // formant shift
    bool  formantPreserve = true; // false: formants move with the pitch
    float refHz = 440.0f;
    int   range = 1;              // 0 high voice, 1 most voices, 2 low voice
    bool  lowLatency = false;
    bool  useMidi = true;
    uint16_t midiMask = 0;        // pitch classes held on the MIDI input
    // added in 1.2 (defaults = the 1.1 behaviour)
    float flex = 0.0f;            // 0..1: 0 corrects every note, higher only corrects notes already close to the target
    float vibrato = 0.0f;         // -1..1: scales the singer's own vibrato (-1 removes it, +1 doubles it, also over hard tune)
    float tracking = 0.5f;        // 0..1: 0 choosy (only clear notes), 1 relaxed (breathy / noisy voices)
};

// one detection frame, for the display
struct ViewFrame { float inSemi = -1.0f, outSemi = -1.0f, clarity = 0.0f; int target = -1; };

//==============================================================================
namespace detail
{
    // in-place radix-2 complex FFT
    class Fft
    {
    public:
        void prepare (int size)
        {
            n = size;
            rev.assign ((size_t) n, 0);
            int bits = 0; while ((1 << bits) < n) ++bits;
            for (int i = 0; i < n; ++i)
            {
                int r = 0;
                for (int b = 0; b < bits; ++b) if (i & (1 << b)) r |= 1 << (bits - 1 - b);
                rev[(size_t) i] = r;
            }
            tw.resize ((size_t) n / 2);
            for (int i = 0; i < n / 2; ++i) tw[(size_t) i] = std::polar (1.0, -2.0 * kPi * i / n);
        }
        void run (std::complex<double>* x, bool inverse) const
        {
            for (int i = 0; i < n; ++i) if (i < rev[(size_t) i]) std::swap (x[i], x[rev[(size_t) i]]);
            for (int len = 2; len <= n; len <<= 1)
            {
                const int half = len >> 1, step = n / len;
                for (int i = 0; i < n; i += len)
                    for (int j = 0; j < half; ++j)
                    {
                        auto w = tw[(size_t) (j * step)];
                        if (inverse) w = std::conj (w);
                        const auto u = x[i + j], v = x[i + j + half] * w;
                        x[i + j] = u + v; x[i + j + half] = u - v;
                    }
            }
        }
    private:
        int n = 0;
        std::vector<int> rev;
        std::vector<std::complex<double>> tw;
    };

    struct Biquad
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        void lowpass (double f, double sr, double q = 0.7071)  { design (f, sr, q, false); }
        void highpass (double f, double sr, double q = 0.7071) { design (f, sr, q, true); }
        void design (double f, double sr, double q, bool hp)
        {
            const double w = 2.0 * kPi * f / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q), a0 = 1.0 + al;
            if (hp) { b0 = (1 + c) / 2 / a0; b1 = -(1 + c) / a0; b2 = b0; }
            else    { b0 = (1 - c) / 2 / a0; b1 = (1 - c) / a0;  b2 = b0; }
            a1 = -2 * c / a0; a2 = (1 - al) / a0;
        }
        float tick (float x)
        {
            const double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y;
            return (float) y;
        }
        void reset() { z1 = z2 = 0; }
    };

    // polyphase windowed-sinc interpolator (8 taps, 512 phases)
    struct Sinc
    {
        static constexpr int taps = 8, phases = 512;
        std::vector<float> table;
        Sinc()
        {
            table.resize ((size_t) (phases + 1) * taps);
            auto bessel0 = [] (double x) { double s = 1, t = 1; for (int k = 1; k < 30; ++k) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; } return s; };
            const double beta = 7.0;
            for (int p = 0; p <= phases; ++p)
            {
                const double frac = (double) p / phases;
                double sum = 0;
                for (int t = 0; t < taps; ++t)
                {
                    const double x = (double) (t - taps / 2 + 1) - frac;   // taps at -3..+4 around the integer part
                    const double sinc = std::abs (x) < 1e-9 ? 1.0 : std::sin (kPi * x * 0.94) / (kPi * x * 0.94) * 0.94;
                    const double r = x / (taps / 2.0);
                    const double win = std::abs (r) >= 1.0 ? 0.0 : bessel0 (beta * std::sqrt (1.0 - r * r)) / bessel0 (beta);
                    table[(size_t) (p * taps + t)] = (float) (sinc * win);
                    sum += sinc * win;
                }
                for (int t = 0; t < taps; ++t) table[(size_t) (p * taps + t)] = (float) (table[(size_t) (p * taps + t)] / sum);
            }
        }
    };
    inline const Sinc& sinc() { static const Sinc s; return s; }

    // Krumhansl-Kessler key profiles
    inline const std::array<double, 12>& majorProfile() { static const std::array<double, 12> p { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 }; return p; }
    inline const std::array<double, 12>& minorProfile() { static const std::array<double, 12> p { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 }; return p; }
}

//==============================================================================
// Key from the notes that were sung: a pitch-class histogram (slowly forgetting) matched to major
// and minor profiles.
class KeyFinder
{
public:
    void reset() { hist.fill (0.0); voicedSec = 0.0; key = -1; minor = false; confidence = 0.0f; }

    void add (float semi, float weight, float seconds, float forgetSec = 40.0f)
    {
        const double decay = std::exp (-seconds / forgetSec);
        for (auto& h : hist) h *= decay;
        const float pcF = std::fmod (std::fmod (semi, 12.0f) + 12.0f, 12.0f);
        const int pc = (int) std::lround (pcF) % 12;
        const float off = std::abs (pcF - std::round (pcF));            // 0..0.5
        hist[(size_t) pc] += weight * seconds * (1.0 - off * 1.4);      // in tune notes count more
        voicedSec += seconds;
        if (++counter % 16 == 0) evaluate();
    }

    void evaluate()
    {
        if (voicedSec < 3.0) return;
        double mean = 0; for (double h : hist) mean += h; mean /= 12.0;
        double best = -2, second = -2; int bestKey = 0; bool bestMinor = false;
        for (int m = 0; m < 2; ++m)
        {
            const auto& prof = m == 0 ? detail::majorProfile() : detail::minorProfile();
            double pm = 0; for (double v : prof) pm += v; pm /= 12.0;
            for (int k = 0; k < 12; ++k)
            {
                double num = 0, dh = 0, dp = 0;
                for (int i = 0; i < 12; ++i)
                {
                    const double a = hist[(size_t) ((i + k) % 12)] - mean, b = prof[(size_t) i] - pm;
                    num += a * b; dh += a * a; dp += b * b;
                }
                const double r = dh > 1e-12 ? num / std::sqrt (dh * dp) : 0.0;
                if (r > best) { second = best; best = r; bestKey = k; bestMinor = m == 1; }
                else if (r > second) second = r;
            }
        }
        // relative major / minor share the same notes: the profiles decide, but only switch with a margin
        const bool same = bestKey == key && bestMinor == minor;
        if (key < 0 || same || best > currentScore() + 0.04)
        {
            key = bestKey; minor = bestMinor;
        }
        confidence = (float) std::clamp ((best - second) * 4.0 + std::min (1.0, voicedSec / 12.0) * 0.5, 0.0, 1.0);
        lastBest = best;
    }

    int  getKey() const { return key; }
    bool isMinor() const { return minor; }
    float getConfidence() const { return confidence; }
    double getVoicedSeconds() const { return voicedSec; }
    bool ready() const { return key >= 0; }

private:
    double currentScore() const
    {
        if (key < 0) return -2;
        double mean = 0; for (double h : hist) mean += h; mean /= 12.0;
        const auto& prof = minor ? detail::minorProfile() : detail::majorProfile();
        double pm = 0; for (double v : prof) pm += v; pm /= 12.0;
        double num = 0, dh = 0, dp = 0;
        for (int i = 0; i < 12; ++i)
        {
            const double a = hist[(size_t) ((i + key) % 12)] - mean, b = prof[(size_t) i] - pm;
            num += a * b; dh += a * a; dp += b * b;
        }
        return dh > 1e-12 ? num / std::sqrt (dh * dp) : 0.0;
    }

    std::array<double, 12> hist {};
    double voicedSec = 0.0, lastBest = 0.0;
    int key = -1, counter = 0;
    bool minor = false;
    float confidence = 0.0f;
};

//==============================================================================
// McLeod pitch method on one window
class PitchDetector
{
public:
    struct Result { float hz = 0.0f, clarity = 0.0f; };

    void prepare (double sampleRate, int windowSize)
    {
        sr = sampleRate; w = windowSize;
        n = 1; while (n < 2 * w) n <<= 1;
        fft.prepare (n);
        buf.assign ((size_t) n, {});
        nsdf.assign ((size_t) w, 0.0f);
    }

    // x: w samples (already band limited). minLag/maxLag in samples. prevHz: last voiced pitch or 0.
    Result analyse (const float* x, int minLag, int maxLag, float prevHz)
    {
        maxLag = std::min (maxLag, w / 2 + w / 4);
        double mean = 0; for (int i = 0; i < w; ++i) mean += x[i]; mean /= w;
        for (int i = 0; i < n; ++i) buf[(size_t) i] = i < w ? std::complex<double> (x[i] - mean, 0.0) : std::complex<double> (0.0, 0.0);
        fft.run (buf.data(), false);
        for (auto& c : buf) c = std::complex<double> (std::norm (c), 0.0);
        fft.run (buf.data(), true);
        const double inv = 1.0 / n;

        // m(tau) = sum x[j]^2 + x[j+tau]^2
        double m = 0; for (int i = 0; i < w; ++i) { const double v = x[i] - mean; m += 2.0 * v * v; }
        if (m < 1e-12) return {};
        const int top = std::min (maxLag + 2, w - 1);
        nsdf[0] = 1.0f;
        for (int tau = 1; tau <= top; ++tau)
        {
            const double a = x[tau - 1] - mean, b = x[w - tau] - mean;
            m -= a * a + b * b;
            nsdf[(size_t) tau] = m > 1e-12 ? (float) (2.0 * buf[(size_t) tau].real() * inv / m) : 0.0f;
        }

        // key maxima between positive-going zero crossings (skip the zero-lag lobe)
        int tau = 1;
        while (tau < top && nsdf[(size_t) tau] > 0.0f) ++tau;
        std::array<int, 64> peaks {}; int np = 0; float nmax = 0.0f;
        while (tau < top && np < 64)
        {
            while (tau < top && nsdf[(size_t) tau] <= 0.0f) ++tau;
            int best = -1;
            while (tau < top && nsdf[(size_t) tau] > 0.0f)
            {
                if (best < 0 || nsdf[(size_t) tau] > nsdf[(size_t) best]) best = tau;
                ++tau;
            }
            if (best > 0 && best >= minLag - 1 && best <= maxLag + 1)
            {
                peaks[(size_t) np++] = best;
                nmax = std::max (nmax, nsdf[(size_t) best]);
            }
        }
        if (np == 0 || nmax < 0.3f) return {};

        int pick = -1;
        for (int i = 0; i < np; ++i) if (nsdf[(size_t) peaks[(size_t) i]] >= 0.88f * nmax) { pick = peaks[(size_t) i]; break; }
        if (pick < 0) return {};

        float lag, clar;
        interp (pick, lag, clar);

        // octave guard: stay with the previous octave when the waveform supports it
        if (prevHz > 0.0f)
        {
            const float prevLag = (float) (sr / prevHz);
            const float ratio = prevLag / lag;
            if (ratio > 1.85f && ratio < 2.15f)           // picked an octave up
            {
                const int l2 = localMax ((int) std::lround (lag * 2.0f), 3, top);
                if (l2 > 0 && nsdf[(size_t) l2] >= 0.86f * clar) interp (l2, lag, clar);
            }
            else if (ratio > 0.46f && ratio < 0.54f)      // picked an octave down
            {
                const int l2 = localMax ((int) std::lround (lag * 0.5f), 3, top);
                if (l2 >= minLag && nsdf[(size_t) l2] >= 0.80f * clar) interp (l2, lag, clar);
            }
        }
        if (lag < (float) minLag - 0.5f || lag > (float) maxLag + 0.5f) return {};
        return { (float) (sr / lag), std::min (1.0f, clar) };
    }

private:
    int localMax (int centre, int radius, int top) const
    {
        int best = -1;
        for (int t = std::max (2, centre - radius); t <= std::min (top - 1, centre + radius); ++t)
            if (best < 0 || nsdf[(size_t) t] > nsdf[(size_t) best]) best = t;
        return best;
    }
    void interp (int t, float& lag, float& val) const
    {
        const float a = nsdf[(size_t) t - 1], b = nsdf[(size_t) t], c = nsdf[(size_t) t + 1];
        const float d = a - 2.0f * b + c;
        float off = std::abs (d) > 1e-9f ? 0.5f * (a - c) / d : 0.0f;
        off = std::clamp (off, -0.5f, 0.5f);
        lag = (float) t + off;
        val = b - 0.25f * (a - c) * off;
    }

    double sr = 44100;
    int w = 2048, n = 4096;
    detail::Fft fft;
    std::vector<std::complex<double>> buf;
    std::vector<float> nsdf;
};

//==============================================================================
class Engine
{
public:
    // ---------------------------------------------------------------- setup
    void prepare (double sampleRate, int numChannels)
    {
        sr = sampleRate;
        nCh = std::clamp (numChannels, 1, kMaxCh);
        ringSize = 1; while (ringSize < (int) (sr * 0.75)) ringSize <<= 1;
        mask = ringSize - 1;
        for (int c = 0; c < kMaxCh; ++c) { in[c].assign ((size_t) ringSize, 0.0f); acc[c].assign ((size_t) ringSize, 0.0f); }
        mono.assign ((size_t) ringSize, 0.0f);
        det.assign ((size_t) ringSize, 0.0f);
        wsum.assign ((size_t) ringSize, 0.0f);
        int wMax = 1; while (wMax < (int) (sr * 0.04)) wMax <<= 1;
        window.assign ((size_t) wMax, 0.0f);
        { int w = 1; while (w < (int) (sr * 0.02)) w <<= 1; detLow.prepare (sr, w); }
        detStudio.prepare (sr, wMax);
        frames.assign (kFrames, {});
        marks.assign (kMarks, {});
        configure (cfgLow);
        prepared = true;
    }

    // latency in samples for a mode at a sample rate (what the plugin reports to the host)
    static int latencyFor (double sampleRate, bool lowLatency)
    {
        const int lcap = capFor (sampleRate, lowLatency);
        return (int) std::ceil (2.7 * lcap) + 16;
    }
    int latencySamples() const { return delay; }
    bool isLowLatency() const { return cfgLow; }

    void setSettings (const Settings& s)
    {
        if (s.lowLatency != cfgLow) configure (s.lowLatency);   // resets: the host is told the new latency
        if (s.range != set.range) setRange (s.range);
        set = s;
    }

    void reset()
    {
        for (int c = 0; c < kMaxCh; ++c) { std::fill (in[c].begin(), in[c].end(), 0.0f); std::fill (acc[c].begin(), acc[c].end(), 0.0f); }
        std::fill (mono.begin(), mono.end(), 0.0f);
        std::fill (det.begin(), det.end(), 0.0f);
        std::fill (wsum.begin(), wsum.end(), 0.0f);
        hp.reset(); lp1.reset(); lp2.reset();
        count = 0;
        frameCount = 0; lastFrame = -1;
        markHead = 0; markTail = 0; markNear = 0;
        nextSyn = 0.0; pending.valid = false;
        voiced = false; lastHz = 0.0f; offset = 0.0f; target = -1; heldSec = 0.0f; candidate = -1; candidateSec = 0.0f;
        centre1 = centre2 = 0.0f;
        fadeIn = 0.0f; envIn = envOut = 0.0f; levelGain = 1.0f;
    }

    // ---------------------------------------------------------------- audio
    // ch[c] for c < numChannels, processed in place
    void process (float* const* ch, int numChannels, int n)
    {
        if (! prepared) return;
        const int nc = std::clamp (numChannels, 1, nCh);
        const float fadeStep = 1.0f / (float) (0.01 * sr);
        for (int i = 0; i < n; ++i)
        {
            // ---- input ----
            const int64_t t = count;
            const int idx = (int) (t & mask);
            float m = 0.0f;
            for (int c = 0; c < nc; ++c) { const float v = sane (ch[c][i]); in[c][(size_t) idx] = v; m += v; }
            m /= (float) nc;
            mono[(size_t) idx] = m;
            det[(size_t) idx] = lp2.tick (lp1.tick (hp.tick (m)));
            ++count;

            if (count >= win && (count % hop) == 0) analyseFrame();
            placeMarks();

            // ---- output ----
            const int64_t o = count - 1 - delay;
            if (o < 0) { for (int c = 0; c < nc; ++c) ch[c][i] = 0.0f; continue; }
            emitGrains (o, nc);
            const int oi = (int) (o & mask);
            const float ws = wsum[(size_t) oi];
            const float norm = 1.0f / std::max (ws, 0.85f);   // equal loudness when grains overlap more (pitch up)
            fadeIn = std::min (1.0f, fadeIn + fadeStep);

            // keep the loudness of the input: overlapping grains of a shifted voice add up a little
            // quieter than the original (slow, +-3.5 dB at most)
            float eIn = 0.0f, eOut = 0.0f;
            for (int c = 0; c < nc; ++c)
            {
                const float y = acc[c][(size_t) oi] * norm, x = in[c][(size_t) oi];
                eIn += x * x; eOut += y * y;
            }
            envIn += levelCoef * (eIn - envIn);
            envOut += levelCoef * (eOut - envOut);
            const float want = envOut > 1e-9f && envIn > 1e-9f ? std::clamp (std::sqrt (envIn / envOut), 0.67f, 1.5f) : 1.0f;
            levelGain += gainCoef * (want - levelGain);
            const float g = norm * fadeIn * levelGain;

            for (int c = 0; c < nc; ++c)
            {
                ch[c][i] = acc[c][(size_t) oi] * g;
                acc[c][(size_t) oi] = 0.0f;
            }
            wsum[(size_t) oi] = 0.0f;
        }
    }

    // ---------------------------------------------------------------- display (any thread)
    static constexpr int kView = 1024;
    // newest frame index written; frames are hop seconds apart
    int viewWritten() const { return viewIndex.load (std::memory_order_acquire); }
    ViewFrame viewAt (int i) const { return view[(size_t) (i & (kView - 1))]; }
    double viewHopSeconds() const { return (double) hop / sr; }
    int  shownKey() const       { return effKey.load(); }       // key in use, -1 = none yet
    int  shownScale() const     { return effScale.load(); }
    int  foundKey() const       { return keyFound.load(); }     // what the key finder hears
    bool foundMinor() const     { return keyFoundMinor.load(); }
    float foundConfidence() const { return keyConf.load(); }
    void resetKeyFinder()       { keyResetRequest.store (1); }

private:
    struct Frame { int64_t t = 0; float hz = 0.0f, outHz = 0.0f, clarity = 0.0f; };
    struct Mark  { int64_t pos = 0; float period = 0.0f; bool voiced = false; };
    struct Grain { bool valid = false; double s = 0; int64_t a = 0; float lo = 0, step = 1, spacing = 0; };
    static constexpr int kFrames = 2048, kMarks = 8192;

    static float sane (float v) { return std::isfinite (v) ? std::clamp (v, -8.0f, 8.0f) : 0.0f; }
    static int capFor (double sampleRate, bool low) { return (int) std::lround (sampleRate * (low ? 0.009 : 1.0 / 70.0)); }

    void configure (bool low)
    {
        cfgLow = low;
        win = 1; while (win < (int) (sr * (low ? 0.02 : 0.04))) win <<= 1;
        hop = std::max (32, win / 8);
        lcap = capFor (sr, low);
        delay = latencyFor (sr, low);
        unvoicedPeriod = (int) std::lround (sr * 0.005);
        levelCoef = (float) (1.0 - std::exp (-1.0 / (0.15 * sr)));
        gainCoef  = (float) (1.0 - std::exp (-1.0 / (0.08 * sr)));
        detector = low ? &detLow : &detStudio;
        hp.highpass (55.0, sr); lp1.lowpass (1500.0, sr); lp2.lowpass (1500.0, sr);
        setRange (set.range);
        reset();
    }

    void setRange (int r)
    {
        const float lo = r == 0 ? 120.0f : r == 2 ? 50.0f : 70.0f;
        const float hi = r == 0 ? 1300.0f : r == 2 ? 500.0f : 1000.0f;
        minLag = std::max (8, (int) std::floor (sr / hi));
        maxLag = std::min ((int) std::ceil (sr / lo), win * 3 / 4);
    }

    // ---------------------------------------------------------------- detection + correction
    void analyseFrame()
    {
        if (keyResetRequest.exchange (0) == 1) keys.reset();
        const int64_t start = count - win;
        double e = 0;
        for (int i = 0; i < win; ++i)
        {
            window[(size_t) i] = det[(size_t) ((start + i) & mask)];
            const float v = mono[(size_t) ((start + i) & mask)];
            e += (double) v * v;
        }
        const float rmsDb = (float) (10.0 * std::log10 (e / win + 1e-20));
        auto r = detector->analyse (window.data(), minLag, maxLag, voiced ? lastHz : 0.0f);

        // tracking: how clear a note has to be to count as sung (0.5 = the 1.1 thresholds 0.78 / 0.62)
        const float trk = std::clamp (set.tracking, 0.0f, 1.0f) - 0.5f;
        const float enterThr = 0.78f - 0.18f * trk, stayThr = 0.62f - 0.20f * trk;
        const bool loud = rmsDb > -55.0f - 8.0f * std::max (0.0f, trk);
        const bool nowVoiced = loud && r.hz > 0.0f && r.clarity >= (voiced ? stayThr : enterThr);
        const float hopSec = (float) (hop / sr);

        Frame f;
        f.t = count - win / 2;
        f.clarity = r.clarity;
        ViewFrame vf;
        vf.clarity = r.clarity;

        if (nowVoiced)
        {
            // one-frame spikes of more than 9 semitones are detection errors: keep the last pitch
            float hz = r.hz;
            if (voiced && lastHz > 0.0f && std::abs (12.0f * std::log2 (hz / lastHz)) > 9.0f && ++spikeCount < 2) hz = lastHz;
            else spikeCount = 0;

            const float semi = 69.0f + 12.0f * std::log2 (hz / set.refHz);
            // slow centre of the pitch (2-pole, ~2.2 Hz): what is left is vibrato / fast movement
            if (! voiced) centre1 = centre2 = semi;
            const float cA = 1.0f - std::exp (-2.0f * (float) kPi * 2.2f * hopSec);
            centre1 += cA * (semi - centre1);
            centre2 += cA * (centre1 - centre2);
            const float vib = semi - centre2;
            keys.add (semi, std::max (0.0f, r.clarity - 0.5f) * 2.0f, hopSec);
            const uint16_t allowed = allowedMask();
            int tgt = chooseTarget (semi, allowed);
            // a new note has to last a moment (vibrato peaks don't flip the note) unless the jump is clear
            if (tgt == target) candidate = -1;
            else if (target >= 0 && ((allowed >> (((target % 12) + 12) % 12)) & 1))
            {
                if (tgt != candidate) { candidate = tgt; candidateSec = 0.0f; }
                candidateSec += hopSec;
                if (std::abs (semi - (float) target) < 0.85f && candidateSec < 0.035f) tgt = target;
            }
            if (tgt != target) { target = tgt; heldSec = 0.0f; candidate = -1; } else heldSec += hopSec;

            float desired = (float) target - semi;
            // flex-tune: notes that are far from the target (slides, blue notes) are left alone
            if (set.flex > 0.001f)
            {
                const float zone = 1.0f - 0.94f * std::clamp (set.flex, 0.0f, 1.0f);    // semitones
                const float dist = std::abs (centre2 - (float) target);
                desired *= std::clamp (1.0f - (dist - 0.6f * zone) / (0.4f * zone), 0.0f, 1.0f);
            }
            const float ramp = std::clamp ((heldSec - 0.15f) / 0.35f, 0.0f, 1.0f);
            const float tau = set.speedMs * 0.001f + set.humanize * 0.30f * ramp;
            const float a = tau <= 1.0e-4f ? 0.0f : std::exp (-hopSec / tau);
            if (! voiced) offset = 0.0f;
            offset = a * offset + (1.0f - a) * desired;

            // natural vibrato: how much of the singer's vibrato (~5.5 Hz) the correction follows away
            // (a = 1 hard tune, ~0 slow), then reduce what is left (minus) or bring back / deepen it (plus)
            const float wv = 2.0f * (float) kPi * 5.5f * tau;
            const float follow = std::clamp (set.amount, 0.0f, 1.0f) / std::sqrt (1.0f + wv * wv);
            const float vk = std::clamp (set.vibrato, -1.0f, 1.0f);
            const float vibAdj = vk < 0.0f ? vk * (1.0f - follow) * vib
                                           : vk * (follow + 0.6f * (1.0f - follow)) * vib;
            const float outSemi = semi + set.amount * offset + vibAdj + set.transposeSt + set.fineCents * 0.01f;
            f.hz = hz;
            f.outHz = set.refHz * std::pow (2.0f, (outSemi - 69.0f) / 12.0f);
            vf.inSemi = semi; vf.outSemi = outSemi; vf.target = target;
            lastHz = hz;
        }
        else
        {
            offset *= std::exp (-hopSec / 0.02f);
            target = voiced ? target : -1;
            spikeCount = 0;
        }
        voiced = nowVoiced;

        const int64_t k = frameCount++;
        frames[(size_t) (k % kFrames)] = f;
        lastFrame = k;

        const int vi = viewIndex.load (std::memory_order_relaxed) + 1;
        view[(size_t) (vi & (kView - 1))] = vf;
        viewIndex.store (vi, std::memory_order_release);

        keyFound.store (keys.getKey()); keyFoundMinor.store (keys.isMinor()); keyConf.store (keys.getConfidence());
    }

    uint16_t allowedMask()
    {
        if (set.useMidi && set.midiMask != 0) { effKey.store (-1); effScale.store (0); return set.midiMask; }
        const auto& sc = scales();
        int scale = std::clamp (set.scale, 0, (int) sc.size() - 1);
        int key = set.key;
        if (key < 0)
        {
            if (! keys.ready()) { effKey.store (-1); effScale.store (0); return 0x0fff; }   // still listening: chromatic
            key = keys.getKey();
            const bool minor = keys.isMinor();
            if (scale == kScaleMajor || scale == kScaleMinor) scale = minor ? kScaleMinor : kScaleMajor;
            else if (sc[(size_t) scale].family == 2 && ! minor) key = (key + 9) % 12;   // relative minor
            else if (sc[(size_t) scale].family == 1 && minor)   key = (key + 3) % 12;   // relative major
        }
        effKey.store (key); effScale.store (scale);
        const uint16_t m = sc[(size_t) scale].mask;
        return (uint16_t) (((m << key) | (m >> (12 - key))) & 0x0fff);
    }

    int chooseTarget (float semi, uint16_t allowed) const
    {
        auto ok = [allowed] (int note) { return (allowed >> (((note % 12) + 12) % 12)) & 1; };
        int best = -1; float bestD = 1e9f;
        const int c = (int) std::lround (semi);
        for (int d = -6; d <= 6; ++d)
            if (ok (c + d))
            {
                const float dist = std::abs (semi - (float) (c + d));
                if (dist < bestD) { bestD = dist; best = c + d; }
            }
        if (best < 0) return c;
        // hysteresis: keep the current note until the voice is clearly closer to another one
        if (target >= 0 && ok (target) && best != target && std::abs (semi - (float) target) < bestD + 0.14f) return target;
        return best;
    }

    // frame lookup by time
    bool frameAt (int64_t t, Frame& out) const
    {
        if (lastFrame < 0) return false;
        const double kf = (double) (t - (int64_t) (win - win / 2)) / hop;   // frame k centre = (k+1)*hop... see below
        int64_t k0 = (int64_t) std::floor (kf);
        k0 = std::clamp<int64_t> (k0, std::max<int64_t> (0, lastFrame - kFrames + 2), lastFrame);
        const int64_t k1 = std::min (k0 + 1, lastFrame);
        const auto& a = frames[(size_t) (k0 % kFrames)];
        const auto& b = frames[(size_t) (k1 % kFrames)];
        if (k1 == k0 || t <= a.t) { out = a; return true; }
        if (t >= b.t) { out = b; return true; }
        const float x = (float) (t - a.t) / (float) (b.t - a.t);
        if (a.hz > 0.0f && b.hz > 0.0f)
        {
            out = a;
            out.hz = a.hz * std::pow (b.hz / a.hz, x);
            out.outHz = a.outHz * std::pow (b.outHz / a.outHz, x);
            return true;
        }
        out = x < 0.5f ? a : b;
        return true;
    }

    // ---------------------------------------------------------------- pitch marks
    void placeMarks()
    {
        if (markHead == markTail)   // first mark
        {
            marks[0] = { count - 1, (float) unvoicedPeriod, false };
            markHead = 1; markTail = 0; markNear = 0;
        }
        for (int guard = 0; guard < 8; ++guard)
        {
            const Mark last = marks[(size_t) ((markHead - 1) % kMarks)];
            Frame f;
            const bool have = frameAt (last.pos, f);
            const bool v = have && f.hz > 0.0f;
            float period = v ? (float) (sr / f.hz) : (float) unvoicedPeriod;
            period = std::clamp (period, (float) minLag * 0.9f, (float) maxLag * 1.1f);
            const int64_t m0 = last.pos + (int64_t) std::lround (period);
            const int search = (v && last.voiced) ? (int) (period / 6.0f) : 0;
            const int halfW = (int) (period * 0.5f);
            if (m0 + search + halfW + 2 >= count) return;

            int64_t pos = m0;
            if (search > 0)
            {
                double best = -1e30; int bestD = 0; double bestNorm = 0;
                double e0 = 0;
                for (int j = -halfW; j < halfW; ++j) { const float x = mono[(size_t) ((last.pos + j) & mask)]; e0 += (double) x * x; }
                for (int d = -search; d <= search; ++d)
                {
                    double c = 0, e1 = 0;
                    for (int j = -halfW; j < halfW; ++j)
                    {
                        const float x = mono[(size_t) ((last.pos + j) & mask)];
                        const float y = mono[(size_t) ((m0 + d + j) & mask)];
                        c += (double) x * y; e1 += (double) y * y;
                    }
                    const double nc = c / std::sqrt (e0 * e1 + 1e-20);
                    if (nc > best) { best = nc; bestD = d; bestNorm = nc; }
                }
                if (bestNorm > 0.3) pos = m0 + bestD;
            }
            Frame fm;
            const bool hm = frameAt (pos, fm);
            const bool vm = hm && fm.hz > 0.0f;
            const float pm = vm ? std::clamp ((float) (sr / fm.hz), (float) minLag * 0.9f, (float) maxLag * 1.1f) : (float) unvoicedPeriod;
            marks[(size_t) (markHead % kMarks)] = { pos, pm, vm };
            ++markHead;
            if (markHead - markTail > kMarks - 4) ++markTail;
            if (markNear < markTail) markNear = markTail;
        }
    }

    int64_t nearestMark (double s)
    {
        while (markNear + 1 < markHead && (double) marks[(size_t) ((markNear + 1) % kMarks)].pos <= s) ++markNear;
        const auto& a = marks[(size_t) (markNear % kMarks)];
        if (markNear + 1 < markHead)
        {
            const auto& b = marks[(size_t) ((markNear + 1) % kMarks)];
            if ((double) b.pos - s < s - (double) a.pos) return markNear + 1;
        }
        return markNear;
    }

    // ---------------------------------------------------------------- synthesis
    void emitGrains (int64_t o, int nc)
    {
        for (int guard = 0; guard < 16; ++guard)
        {
            if (! pending.valid) makeGrain();
            if (std::ceil (pending.s - pending.lo) > (double) o) return;
            addGrain (pending, nc, o);
            nextSyn = pending.s + pending.spacing;
            pending.valid = false;
        }
    }

    void makeGrain()
    {
        Grain g;
        g.s = nextSyn;
        const int64_t mi = nearestMark (g.s);
        const Mark mk = marks[(size_t) (mi % kMarks)];
        g.a = mk.pos;

        Frame f;
        const bool have = frameAt ((int64_t) std::llround (g.s), f);
        const bool v = have && f.hz > 0.0f && mk.voiced;
        float outPeriod = mk.period;
        float ratio = 1.0f;
        if (v)
        {
            outPeriod = (float) (sr / std::max (20.0f, f.outHz));
            outPeriod = std::clamp (outPeriod, mk.period / 2.2f, mk.period * 2.2f);
            ratio = mk.period / outPeriod;
        }
        float step = std::pow (2.0f, -set.formantSt / 12.0f);
        if (! set.formantPreserve && v) step *= ratio;
        if (! v) step = 1.0f;                                 // unvoiced sound passes through unchanged
        step = std::clamp (step, 0.5f, cfgLow ? 1.15f : 2.0f);

        float lo = std::min (mk.period / step, (float) lcap);
        // never read past what has arrived (grain is added when the output reaches its start)
        const double arriveAtStart = std::ceil (g.s - lo) + delay;   // input count when added
        const double avail = arriveAtStart - 6.0 - (double) g.a;
        if (lo * step > avail) lo = (float) std::max (8.0, avail / step);
        g.lo = std::max (4.0f, lo);
        g.step = step;
        g.spacing = std::max (8.0f, outPeriod);
        g.valid = true;
        pending = g;
    }

    void addGrain (const Grain& g, int nc, int64_t firstOut)
    {
        const auto& tab = detail::sinc().table;
        const int64_t k0 = std::max (firstOut, (int64_t) std::ceil (g.s - g.lo)), k1 = (int64_t) std::floor (g.s + g.lo);
        const float invLo = 1.0f / g.lo;
        const bool exact = g.step == 1.0f && std::abs (g.s - std::round (g.s)) < 1e-9;
        for (int64_t k = k0; k <= k1; ++k)
        {
            const float u = (float) ((double) k - g.s);
            const float w = 0.5f + 0.5f * std::cos ((float) kPi * u * invLo);
            const int oi = (int) (k & mask);
            wsum[(size_t) oi] += w;
            if (exact)
            {
                const int si = (int) ((g.a + (int64_t) std::lround (u)) & mask);
                for (int c = 0; c < nc; ++c) acc[c][(size_t) oi] += w * in[c][(size_t) si];
                continue;
            }
            const double src = (double) g.a + (double) u * g.step;
            const double fl = std::floor (src);
            const int64_t base = (int64_t) fl;
            const int ph = (int) std::lround ((src - fl) * detail::Sinc::phases);
            const float* coef = &tab[(size_t) (ph * detail::Sinc::taps)];
            for (int c = 0; c < nc; ++c)
            {
                float s = 0.0f;
                for (int t = 0; t < detail::Sinc::taps; ++t)
                    s += coef[t] * in[c][(size_t) ((base + t - detail::Sinc::taps / 2 + 1) & mask)];
                acc[c][(size_t) oi] += w * s;
            }
        }
    }

    // ---------------------------------------------------------------- state
    double sr = 44100.0;
    int nCh = 1, ringSize = 0, mask = 0;
    bool prepared = false, cfgLow = false;
    int win = 2048, hop = 256, lcap = 630, delay = 1717, unvoicedPeriod = 220, minLag = 44, maxLag = 630;
    Settings set;

    std::array<std::vector<float>, kMaxCh> in, acc;
    std::vector<float> mono, det, wsum, window;
    detail::Biquad hp, lp1, lp2;
    PitchDetector detStudio, detLow, *detector = &detStudio;
    KeyFinder keys;

    int64_t count = 0;
    std::vector<Frame> frames; int64_t frameCount = 0, lastFrame = -1;
    std::vector<Mark> marks; int64_t markHead = 0, markTail = 0, markNear = 0;
    double nextSyn = 0.0; Grain pending;
    float fadeIn = 0.0f, envIn = 0.0f, envOut = 0.0f, levelGain = 1.0f, levelCoef = 0.0f, gainCoef = 0.0f;

    float centre1 = 0.0f, centre2 = 0.0f;
    bool voiced = false; float lastHz = 0.0f, offset = 0.0f, heldSec = 0.0f; int target = -1, spikeCount = 0, candidate = -1; float candidateSec = 0.0f;

    std::array<ViewFrame, kView> view {};
    std::atomic<int> viewIndex { 0 };
    std::atomic<int> effKey { -1 }, effScale { 0 }, keyFound { -1 }, keyResetRequest { 0 };
    std::atomic<bool> keyFoundMinor { false };
    std::atomic<float> keyConf { 0.0f };
};

} // namespace vtune
