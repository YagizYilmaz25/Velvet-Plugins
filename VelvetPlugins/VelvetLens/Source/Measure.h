#pragma once
// Velvet Lens – objective measurements of a stereo mix (plain C++17).
// Loudness follows ITU-R BS.1770-5 / EBU R128 (K-weighting, gating, LRA); true peak with 8x oversampling.

#include "Analysis.h"
#include <array>

namespace vmd
{
using cplx = std::complex<float>;

struct BandStereo { float hzLo, hzHi, corr, sideToMidDb; };

struct Measurements
{
    double sampleRate = 44100, duration = 0;
    // loudness
    double integratedLufs = -70, lra = 0, maxShortTerm = -70, maxMomentary = -70;
    double truePeakDb = -100, samplePeakDb = -100, plr = 0;   // PLR = true peak - integrated
    double psrLoudest = 0;                  // PSR (3 s true peak - short-term loudness) at the loudest passages
    double crestDb = 0, lowCrestDb = 0;     // peak-to-RMS of the whole mix, and of the lows below 150 Hz
    std::vector<float> shortTerm;           // LUFS, one value per 0.5 s (3 s window)
    double shortTermStep = 0.5;
    int clippedRuns = 0;                    // runs of >= 3 samples at full scale
    double clippedSeconds = 0;
    double dcOffset = 0;
    // spectrum
    std::vector<float> thirdOctHz, thirdOctDb;     // long-term average, mid channel, dB (relative to 1 kHz octave = 0)
    std::array<float, 10> octaveDb {};             // 31.5 .. 16k octaves, relative to the 1 kHz octave
    std::vector<float> fineHz, fineDb;             // 1/24 octave (for resonances and the plot)
    // stereo
    double correlation = 1, sideToMidDb = -60, balanceDb = 0, monoLossDb = 0;
    std::vector<BandStereo> bandStereo;            // per octave
    // time series
    std::vector<float> harshSeries, sibilantEvents;   // harshness index per 0.25 s; sibilance event times
    double harshStep = 0.25;
    double noiseFloorStartDb = -120, noiseFloorEndDb = -120;
    // structure
    vdr::Analysis song;                            // tempo / sections
    std::vector<float> sectionLufs;                // per section
    bool valid = false;
};

inline const std::array<float, 10>& octaveCentres() { static const std::array<float, 10> c { 31.5f, 63, 125, 250, 500, 1000, 2000, 4000, 8000, 16000 }; return c; }

//==============================================================================
class Meter
{
public:
    // L/R at any sample rate. progress 0..1
    Measurements measure (const std::vector<float>& L, const std::vector<float>& R, double sr, std::function<void (float)> progress = {})
    {
        Measurements M;
        M.sampleRate = sr;
        const size_t n = std::min (L.size(), R.size());
        M.duration = n / sr;
        if (n < (size_t) (sr * 1.0)) return M;
        auto report = [&] (float p) { if (progress) progress (p); };
        loudness (L, R, n, sr, M); report (0.25f);
        peaks (L, R, n, sr, M); report (0.4f);
        spectrum (L, R, n, sr, M); report (0.7f);
        sibilance (L, R, n, sr, M); report (0.8f);
        structure (L, R, n, sr, M); report (1.0f);
        M.valid = true;
        return M;
    }

private:
    //--------------------------------------------------------------------------
    struct Biquad
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        double process (double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    };
    static void kWeighting (double fs, Biquad& shelf, Biquad& hp)
    {
        // coefficients derived for any rate (same design as the BS.1770 reference filters)
        {
            const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
            const double K = std::tan (M_PI * f0 / fs), Vh = std::pow (10.0, G / 20.0), Vb = std::pow (Vh, 0.4996667741545416);
            const double a0 = 1.0 + K / Q + K * K;
            shelf.b0 = (Vh + Vb * K / Q + K * K) / a0; shelf.b1 = 2.0 * (K * K - Vh) / a0; shelf.b2 = (Vh - Vb * K / Q + K * K) / a0;
            shelf.a1 = 2.0 * (K * K - 1.0) / a0; shelf.a2 = (1.0 - K / Q + K * K) / a0;
        }
        {
            const double f0 = 38.13547087602444, Q = 0.5003270373238773;
            const double K = std::tan (M_PI * f0 / fs), a0 = 1.0 + K / Q + K * K;
            hp.b0 = 1.0; hp.b1 = -2.0; hp.b2 = 1.0;
            hp.a1 = 2.0 * (K * K - 1.0) / a0; hp.a2 = (1.0 - K / Q + K * K) / a0;
        }
    }
    static double lufsOf (double meanSquare) { return -0.691 + 10.0 * std::log10 (std::max (meanSquare, 1e-12)); }

    void loudness (const std::vector<float>& L, const std::vector<float>& R, size_t n, double sr, Measurements& M)
    {
        Biquad sL, hL, sR, hR; kWeighting (sr, sL, hL); kWeighting (sr, sR, hR);
        // energy per 100 ms sub-block (blocks of 400 ms = 4 sub-blocks, 75 % overlap)
        const size_t sub = (size_t) std::round (sr * 0.1);
        std::vector<double> e; e.reserve (n / sub + 1);
        double acc = 0; size_t c = 0;
        for (size_t i = 0; i < n; ++i)
        {
            const double l = hL.process (sL.process (L[i])), r = hR.process (sR.process (R[i]));
            acc += l * l + r * r;
            if (++c == sub) { e.push_back (acc / (double) sub); acc = 0; c = 0; }
        }
        momentary.clear();
        for (size_t b = 3; b < e.size(); ++b) momentary.push_back ((e[b] + e[b - 1] + e[b - 2] + e[b - 3]) / 4.0);   // 400 ms
        // integrated: absolute gate -70, relative gate -10 LU
        double s = 0; int k = 0;
        for (auto v : momentary) if (lufsOf (v) > -70.0) { s += v; ++k; }
        if (k == 0) { M.integratedLufs = -70; return; }
        const double rel = lufsOf (s / k) - 10.0;
        s = 0; k = 0;
        for (auto v : momentary) if (lufsOf (v) > -70.0 && lufsOf (v) > rel) { s += v; ++k; }
        M.integratedLufs = k ? lufsOf (s / k) : -70.0;
        for (auto v : momentary) M.maxMomentary = std::max (M.maxMomentary, lufsOf (v));
        // short-term (3 s) every 0.5 s for the graph; LRA from 3 s windows every 0.1 s (EBU Tech 3342)
        std::vector<double> st;
        for (size_t b = 29; b < e.size(); ++b) { double m = 0; for (size_t j = b - 29; j <= b; ++j) m += e[j]; st.push_back (m / 30.0); }
        M.shortTerm.clear();
        for (size_t i = 0; i < st.size(); i += 5) M.shortTerm.push_back ((float) lufsOf (st[i]));
        for (auto v : st) M.maxShortTerm = std::max (M.maxShortTerm, lufsOf (v));
        shortTerm100 = st;
        std::vector<double> g;
        double s2 = 0; int k2 = 0;
        for (auto v : st) if (lufsOf (v) > -70.0) { s2 += v; ++k2; }
        if (k2 > 0)
        {
            const double rel2 = lufsOf (s2 / k2) - 20.0;
            for (auto v : st) { const double l = lufsOf (v); if (l > -70.0 && l > rel2) g.push_back (l); }
            if (g.size() > 2)
            {
                std::sort (g.begin(), g.end());
                M.lra = g[(size_t) std::round (0.95 * (g.size() - 1))] - g[(size_t) std::round (0.10 * (g.size() - 1))];
            }
        }
        subEnergy = e;
    }

    //--------------------------------------------------------------------------
    void peaks (const std::vector<float>& L, const std::vector<float>& R, size_t n, double sr, Measurements& M)
    {
        // 8x oversampling with a Kaiser-windowed sinc interpolator (16 taps per phase). BS.1770 asks for at least 4x;
        // 8x keeps the under-read of inter-sample peaks below about 0.1 dB up to 0.45 fs.
        constexpr int over = 8, per = 16, half = per / 2;
        static float h[over][per];
        static bool init = false;
        if (! init)
        {
            auto bessel0 = [] (double x) { double s = 1, t = 1; for (int k = 1; k < 30; ++k) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; } return s; };
            const double beta = 7.0;
            for (int p = 0; p < over; ++p)
                for (int k = 0; k < per; ++k)
                {
                    const double t = (k - half + 1) - (double) p / over;          // sample (i + k - half + 1) relative to the point i + p/over
                    const double sinc = std::abs (t) < 1e-9 ? 1.0 : std::sin (M_PI * t) / (M_PI * t);
                    const double r = t / (half + 0.5);
                    const double w = std::abs (r) >= 1.0 ? 0.0 : bessel0 (beta * std::sqrt (1.0 - r * r)) / bessel0 (beta);
                    h[p][k] = (float) (sinc * w);
                }
            init = true;
        }
        // 3 s true peak on the 100 ms grid used by the short-term loudness (for PSR)
        const size_t sub = (size_t) std::round (sr * 0.1);
        std::vector<float> subPeak (n / sub + 1, 0.0f);

        double tp = 0, spk = 0, dcL = 0, dcR = 0, sumSq = 0;
        int run = 0; size_t clippedSamples = 0;
        for (int ch = 0; ch < 2; ++ch)
        {
            const auto& x = ch == 0 ? L : R;
            run = 0;
            for (size_t i = 0; i < n; ++i)
            {
                const float a = std::abs (x[i]);
                spk = std::max (spk, (double) a);
                sumSq += (double) x[i] * x[i];
                if (a >= 0.9999f) { if (++run == 3) ++M.clippedRuns; if (run >= 3) ++clippedSamples; }
                else run = 0;
                (ch == 0 ? dcL : dcR) += x[i];
                float local = a;
                if (i >= (size_t) half && i + (size_t) half < n)
                    for (int p = 1; p < over; ++p)
                    {
                        double s = 0;
                        for (int k = 0; k < per; ++k) s += h[p][k] * x[i + (size_t) k - half + 1];
                        local = std::max (local, (float) std::abs (s));
                    }
                tp = std::max (tp, (double) local);
                float& sp = subPeak[i / sub];
                sp = std::max (sp, local);
            }
        }
        tp = std::max (tp, spk);
        M.truePeakDb = 20.0 * std::log10 (std::max (tp, 1e-9));
        M.samplePeakDb = 20.0 * std::log10 (std::max (spk, 1e-9));
        M.plr = M.truePeakDb - M.integratedLufs;
        M.clippedSeconds = clippedSamples / M.sampleRate / 2.0;
        M.dcOffset = std::max (std::abs (dcL), std::abs (dcR)) / (double) n;
        M.crestDb = M.samplePeakDb - 10.0 * std::log10 (std::max (sumSq / (2.0 * n), 1e-14));

        // PSR at the loudest passages: median over the 3 s windows within 2 LU of the loudest one
        std::vector<double> psr;
        for (size_t b = 0; b < shortTerm100.size(); ++b)
        {
            const double l = lufsOf (shortTerm100[b]);
            if (l < M.maxShortTerm - 2.0 || l < -60.0) continue;
            float pk = 0;
            for (size_t j = b; j < b + 30 && j < subPeak.size(); ++j) pk = std::max (pk, subPeak[j]);   // window b covers sub-blocks b..b+29
            psr.push_back (20.0 * std::log10 (std::max ((double) pk, 1e-9)) - l);
        }
        if (! psr.empty())
        {
            std::nth_element (psr.begin(), psr.begin() + (long) psr.size() / 2, psr.end());
            M.psrLoudest = psr[psr.size() / 2];
        }

        // low-end crest factor: mono below ~150 Hz (two 2nd-order low-passes)
        {
            Biquad a1, a2;
            const double w = 2 * M_PI * 150.0 / sr, al = std::sin (w) / (2 * 0.7071), a0 = 1 + al, cw = std::cos (w);
            for (Biquad* b : { &a1, &a2 })
            {
                b->b0 = (1 - cw) / 2 / a0; b->b1 = (1 - cw) / a0; b->b2 = b->b0; b->a1 = -2 * cw / a0; b->a2 = (1 - al) / a0;
            }
            double pk = 0, e = 0;
            for (size_t i = 0; i < n; ++i)
            {
                const double y = a2.process (a1.process (0.5 * (L[i] + R[i])));
                pk = std::max (pk, std::abs (y)); e += y * y;
            }
            M.lowCrestDb = e > 1e-12 ? 20.0 * std::log10 (std::max (pk, 1e-9)) - 10.0 * std::log10 (e / (double) n) : 0.0;
        }
    }

    //--------------------------------------------------------------------------
    void spectrum (const std::vector<float>& L, const std::vector<float>& R, size_t n, double sr, Measurements& M)
    {
        const int N = 8192, hop = N / 2;
        std::vector<float> win ((size_t) N);
        double wsum = 0;
        for (int i = 0; i < N; ++i) { win[(size_t) i] = 0.5f - 0.5f * std::cos (2.0f * 3.14159265f * i / N); wsum += win[(size_t) i] * win[(size_t) i]; }
        std::vector<double> pMid ((size_t) N / 2, 0), pL ((size_t) N / 2, 0), pR ((size_t) N / 2, 0), pS ((size_t) N / 2, 0), cross ((size_t) N / 2, 0);
        std::vector<cplx> a ((size_t) N), b ((size_t) N);
        int frames = 0;
        const double binHz = sr / N;
        // harshness (2-5 kHz vs 0.5-2 kHz) per frame, collected on a 0.25 s grid
        std::vector<float> harsh;
        for (size_t off = 0; off + (size_t) N <= n; off += (size_t) hop)
        {
            for (int i = 0; i < N; ++i) { a[(size_t) i] = { L[off + (size_t) i] * win[(size_t) i], 0 }; b[(size_t) i] = { R[off + (size_t) i] * win[(size_t) i], 0 }; }
            vdr::detail::fft (a); vdr::detail::fft (b);
            double eMid = 0, eHarsh = 0;
            for (int k = 1; k < N / 2; ++k)
            {
                const cplx l = a[(size_t) k], r = b[(size_t) k];
                const cplx m = (l + r) * 0.5f, s = (l - r) * 0.5f;
                pMid[(size_t) k] += std::norm (m); pS[(size_t) k] += std::norm (s);
                pL[(size_t) k] += std::norm (l); pR[(size_t) k] += std::norm (r);
                cross[(size_t) k] += (double) (l.real() * r.real() + l.imag() * r.imag());
                const double hz = k * binHz;
                if (hz >= 500 && hz < 2000) eMid += std::norm (m);
                else if (hz >= 2000 && hz < 5000) eHarsh += std::norm (m);
            }
            harsh.push_back ((float) (10.0 * std::log10 ((eHarsh + 1e-12) / (eMid + 1e-12))));
            ++frames;
        }
        if (frames == 0) return;
        // resample the harshness series to 0.25 s
        const double frameStep = hop / sr;
        M.harshSeries.clear();
        for (double t = 0; t < M.duration; t += M.harshStep)
        {
            const size_t i = std::min (harsh.size() - 1, (size_t) (t / frameStep));
            M.harshSeries.push_back (harsh[i]);
        }
        auto bandPower = [&] (const std::vector<double>& p, double lo, double hi) {
            double s = 0;
            for (int k = std::max (1, (int) std::ceil (lo / binHz)); k < N / 2 && k * binHz < hi; ++k) s += p[(size_t) k];
            return s;
        };
        // octaves relative to 1 kHz
        const double ref = bandPower (pMid, 1000 / std::sqrt (2.0), 1000 * std::sqrt (2.0));
        for (size_t o = 0; o < 10; ++o)
        {
            const double c = octaveCentres()[o];
            M.octaveDb[o] = (float) (10.0 * std::log10 ((bandPower (pMid, c / std::sqrt (2.0), std::min (sr / 2 - 1, c * std::sqrt (2.0))) + 1e-20) / (ref + 1e-20)));
        }
        // third octaves 20 Hz .. 20 kHz (relative to the 1 kHz octave, per-octave scaling)
        M.thirdOctHz.clear(); M.thirdOctDb.clear();
        for (int i = -17; i <= 13; ++i)
        {
            const double c = 1000.0 * std::pow (2.0, i / 3.0);
            if (c * std::pow (2.0, 1.0 / 6.0) > sr / 2) break;
            const double p = bandPower (pMid, c / std::pow (2.0, 1.0 / 6.0), c * std::pow (2.0, 1.0 / 6.0)) * 3.0;   // x3 = per-octave equivalent
            M.thirdOctHz.push_back ((float) c);
            M.thirdOctDb.push_back ((float) (10.0 * std::log10 ((p + 1e-20) / (ref + 1e-20))));
        }
        // 1/24 octave (plot + resonances)
        M.fineHz.clear(); M.fineDb.clear();
        for (double c = 25.0; c < std::min (20000.0, sr / 2 * 0.95); c *= std::pow (2.0, 1.0 / 24.0))
        {
            const double lo = c / std::pow (2.0, 1.0 / 48.0), hi = c * std::pow (2.0, 1.0 / 48.0);
            double p;
            if ((hi - lo) < 2.0 * binHz)
            {
                // narrower than the FFT resolution: interpolate the power density at the centre
                const double kf = c / binHz; const int k0 = std::max (1, (int) kf); const double fr = kf - k0;
                const double dens = (pMid[(size_t) k0] * (1 - fr) + pMid[(size_t) std::min (k0 + 1, N / 2 - 1)] * fr) / binHz;
                p = dens * (hi - lo) * 24.0;
            }
            else p = bandPower (pMid, lo, hi) * 24.0;
            M.fineHz.push_back ((float) c);
            M.fineDb.push_back ((float) (10.0 * std::log10 ((p + 1e-20) / (ref + 1e-20))));
        }
        // stereo
        double sl = 0, sr2 = 0, sc = 0, sm = 0, ss = 0;
        for (int k = 1; k < N / 2; ++k)
        {
            const double hz = k * binHz;
            if (hz < 20 || hz > 20000) continue;
            sl += pL[(size_t) k]; sr2 += pR[(size_t) k]; sc += cross[(size_t) k]; sm += pMid[(size_t) k]; ss += pS[(size_t) k];
        }
        M.correlation = sc / std::sqrt (sl * sr2 + 1e-20);
        M.sideToMidDb = 10.0 * std::log10 ((ss + 1e-20) / (sm + 1e-20));
        M.balanceDb = 10.0 * std::log10 ((sl + 1e-20) / (sr2 + 1e-20));
        // mono sum vs. average channel energy: |L+R|^2/4 = mid power vs (L^2+R^2)/2
        M.monoLossDb = 10.0 * std::log10 ((sm + 1e-20) / ((sl + sr2) / 2.0 + 1e-20));
        M.bandStereo.clear();
        for (size_t o = 0; o < 10; ++o)
        {
            const double c = octaveCentres()[o], lo = c / std::sqrt (2.0), hi = std::min (sr / 2 - 1, c * std::sqrt (2.0));
            const double bl = bandPower (pL, lo, hi), br = bandPower (pR, lo, hi), bc = bandPower (cross, lo, hi), bm = bandPower (pMid, lo, hi), bs = bandPower (pS, lo, hi);
            M.bandStereo.push_back ({ (float) lo, (float) hi, (float) (bc / std::sqrt (bl * br + 1e-20)), (float) (10.0 * std::log10 ((bs + 1e-20) / (bm + 1e-20))) });
        }
    }

    //--------------------------------------------------------------------------
    // sibilance: short bursts where 5-9 kHz jumps far above its running level and above the 1-4 kHz band
    void sibilance (const std::vector<float>& L, const std::vector<float>& R, size_t n, double sr, Measurements& M)
    {
        auto bp = [&] (double f0, double q) {
            Biquad b; const double w = 2 * M_PI * f0 / sr, al = std::sin (w) / (2 * q), a0 = 1 + al;
            b.b0 = al / a0; b.b1 = 0; b.b2 = -al / a0; b.a1 = -2 * std::cos (w) / a0; b.a2 = (1 - al) / a0; return b;
        };
        Biquad s1 = bp (7000, 1.2), s2 = bp (7000, 1.2), m1 = bp (2200, 0.9);
        const size_t blk = (size_t) (sr * 0.01);
        std::vector<float> es, em;
        double a = 0, b = 0; size_t c = 0;
        for (size_t i = 0; i < n; ++i)
        {
            const double x = 0.5 * (L[i] + R[i]);
            const double y = s2.process (s1.process (x)), z = m1.process (x);
            a += y * y; b += z * z;
            if (++c == blk) { es.push_back ((float) (a / blk)); em.push_back ((float) (b / blk)); a = b = 0; c = 0; }
        }
        M.sibilantEvents.clear();
        // running median of the sibilant band over 1 s
        const size_t W = 100;
        double lastEvent = -1;
        for (size_t i = W; i + W < es.size(); ++i)
        {
            std::vector<float> w (es.begin() + (long) (i - W / 2), es.begin() + (long) (i + W / 2));
            std::nth_element (w.begin(), w.begin() + (long) w.size() / 2, w.end());
            const float med = w[w.size() / 2];
            const double t = i * 0.01;
            if (es[i] > med * 8.0f && es[i] > em[i] * 0.6f && es[i] > 1e-6f && t - lastEvent > 0.12) { M.sibilantEvents.push_back ((float) t); lastEvent = t; }
        }
        // noise floor at the very start and end (fade-ins/outs excluded: only if there is music later)
        auto rmsDb = [&] (size_t a0, size_t a1) { double s = 0; for (size_t i = a0; i < a1 && i < n; ++i) s += 0.5 * (L[i] * L[i] + R[i] * R[i]); return 10.0 * std::log10 (s / std::max<size_t> (1, a1 - a0) + 1e-14); };
        M.noiseFloorStartDb = rmsDb (0, (size_t) (sr * 0.3));
        M.noiseFloorEndDb = rmsDb (n - std::min (n, (size_t) (sr * 0.3)), n);
    }

    //--------------------------------------------------------------------------
    void structure (const std::vector<float>& L, const std::vector<float>& R, size_t n, double sr, Measurements& M)
    {
        std::vector<float> mono (n);
        for (size_t i = 0; i < n; ++i) mono[i] = 0.5f * (L[i] + R[i]);
        vdr::Analyzer an; vdr::AnalysisOptions o;
        M.song = an.analyse (mono, sr, o);
        // section loudness from the 100 ms K-weighted energies (gated like the integrated value)
        M.sectionLufs.clear();
        for (auto& S : M.song.sections)
        {
            const double t0 = M.song.barStart (S.startBar), t1 = M.song.barStart (S.startBar + S.numBars);
            double s = 0; int k = 0;
            for (size_t b = (size_t) std::max (0.0, t0 / 0.1); b < subEnergy.size() && b * 0.1 < t1; ++b)
                if (lufsOf (subEnergy[b]) > -70) { s += subEnergy[b]; ++k; }
            M.sectionLufs.push_back ((float) (k ? lufsOf (s / k) : -70.0));
        }
    }

    std::vector<double> momentary, subEnergy, shortTerm100;
};
} // namespace vmd
