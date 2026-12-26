#pragma once

// Velvet Syrup – pitch-preserving read head ("stretch voice").
//
// A voice maps output time t to a source position p(t) in the history and
// renders it with one of three cores:
//   WSOLA    – waveform-similarity overlap-add (Hann, 50 % overlap, normalised
//              cross-correlation search), forward or reversed grains.
//   SPECTRAL – phase vocoder, 4x overlap, instantaneous frequency from two
//              analysis frames, identity phase locking, stereo-coherent
//              (both channels get the same phase rotation per bin).
//   GRANULAR – 4x overlapping Hann grains with random position jitter.
//
// Transient handling (forward voices): onsets found by the engine are played
// once, at their exact time, straight from the source (unit speed, short
// splice before the onset); the core then continues from the end of that
// direct segment. Grains/frames are steered so they never contain the next
// onset (no doubled attacks) and never re-read the last attack.
//
// Every switch between the direct reader and a core is seamless: the core is
// started with "identity" grains/frames that reproduce the source exactly up
// to the switch point.

#include "SyrupDsp.h"

namespace syrup
{

struct StretchCtx
{
    const History* hist = nullptr;
    const OnsetList* onsets = nullptr;
    const int64_t* writeIdx = nullptr;
    double sr = 44100.0;
    int maxGrain = 3528;    // WSOLA grain upper bound (80 ms)
    int maxGran = 5292;     // granular grain upper bound (120 ms)
    int search = 441;       // WSOLA search radius (10 ms)
    int pvN = 2048;         // phase vocoder frame size
};

enum class Core { wsola = 0, spectral = 1, granular = 2 };

class StretchVoice
{
public:
    void prepare (const StretchCtx& c)
    {
        ctx = c;
        int n = 1; while (n < 2 * std::max (ctx.maxGrain, ctx.maxGran) + 16) n <<= 1;
        accL.assign ((size_t) n, 0.0f); accR.assign ((size_t) n, 0.0f); accMask = n - 1;
        int m = 1; while (m < 2 * ctx.pvN + 16) m <<= 1;
        pvAccL.assign ((size_t) m, 0.0f); pvAccR.assign ((size_t) m, 0.0f); pvAccMask = m - 1;
        winW.assign ((size_t) ctx.maxGran + 2, 0.0f);
        corrA.assign ((size_t) ctx.maxGrain + 2, 0.0f);

        // phase vocoder
        const int N = ctx.pvN;
        pvH = N / 4;
        fft.prepare (N);
        pvWin.resize ((size_t) N);
        for (int i = 0; i < N; ++i) pvWin[(size_t) i] = (float) (0.5 - 0.5 * std::cos (2.0 * kPi * i / N));
        zA.assign ((size_t) N, {}); zB.assign ((size_t) N, {});
        const size_t nb = (size_t) N / 2 + 1;
        XL.assign (nb, {}); XR.assign (nb, {});
        phiOut.assign (nb, 0.0f); omega.assign (nb, 0.0f); refPh.assign (nb, 0.0f); mag.assign (nb, 0.0f);
        peaks.assign (nb, 0); rotor.assign (nb, {}); newPh.assign (nb, 0.0f);
        scratchL.assign (nb, {}); scratchR.assign (nb, {});

        Xs     = std::max<int64_t> (8, (int64_t) (0.0025 * ctx.sr));
        hold   = (int64_t) (0.030 * ctx.sr);
        minSeg = 2 * Xs + (int64_t) (0.005 * ctx.sr);
        attackGuard = (int64_t) (0.015 * ctx.sr);
        nearStart = (int64_t) (0.015 * ctx.sr);
        tConv = 0.20 * ctx.sr;
        active = false;
    }

    // now: current output time (<= O). Before O the voice plays the source
    // unprocessed (pre-roll), from O on it follows p(t) = S + rate * (t - O).
    void start (int64_t now, int64_t O_, int64_t S_, double rate_, Core core_, float grainMs, float transientAmt, float texture_, uint32_t seed)
    {
        O = O_; S = S_; rate = rate_;
        dir = rate >= 0.0 ? 1 : -1;
        core = core_;
        if (dir < 0 && core == Core::spectral) core = Core::wsola;
        texture = std::clamp (texture_, 0.0f, 1.0f);
        rng.seed (seed);

        G   = std::clamp ((int) (grainMs * 0.001 * ctx.sr) & ~1, 64, ctx.maxGrain & ~1);
        Ha  = G / 2;
        Gg  = std::clamp ((int) (1.5 * grainMs * 0.001 * ctx.sr) & ~3, 128, ctx.maxGran & ~3);
        gHop = Gg / 4;
        designWindow (core == Core::granular ? Gg : G);

        transients = transientAmt > 0.0f && dir > 0;
        switch (core)
        {
            case Core::wsola:    ceilExt = G;  floorExt = attackGuard; break;
            case Core::granular: ceilExt = Gg; floorExt = attackGuard; break;
            case Core::spectral: ceilExt = 3 * ctx.pvN / 8; floorExt = attackGuard + 3 * ctx.pvN / 8; break;
        }

        outIdx = now;
        directOn = true; dOff = S - O; directEnd = O;
        coreOn = false; xfLeft = 0;
        lastOn = INT64_MIN / 4; floorSrc = -1e300;
        nextOn = -1; Tnext = 0; refreshCountdown = 0;
        queryPos = S;

        if (transients)
        {
            // an onset right at the start (e.g. the downbeat): play it straight, then hold
            const int64_t o0 = ctx.onsets->nextAfter (S - Xs - 1);
            if (o0 >= 0 && o0 <= S + nearStart)
            {
                lastOn = o0;
                floorSrc = (double) (o0 + floorExt);
                directEnd = O + (o0 - S) + hold;
                queryPos = o0;
            }
        }
        refreshNext();
        active = true;
    }

    void tick (float& l, float& r)
    {
        if (transients)
        {
            if (nextOn < 0 && --refreshCountdown <= 0) { refreshNext(); refreshCountdown = 32; }
            if (nextOn >= 0 && outIdx >= Tnext - Xs) startSplice();
        }
        if (directOn && outIdx >= directEnd)
        {
            beginCore (outIdx, outIdx + dOff);
            directOn = false;
        }

        float cl = 0.0f, cr = 0.0f;
        if (directOn) { const int64_t s = outIdx + dOff; cl = ctx.hist->l (s); cr = ctx.hist->r (s); }
        else if (coreOn) coreTick (cl, cr);

        if (xfLeft > 0)
        {
            float pl, pr;
            if (xfFromCore) coreTick (pl, pr);
            else { const int64_t s = outIdx + xfPrevOff; pl = ctx.hist->l (s); pr = ctx.hist->r (s); }
            const float u = 1.0f - (float) xfLeft / (float) xfLen;
            const float gi = (float) std::sin (0.5 * kPi * u), go = (float) std::cos (0.5 * kPi * u);
            cl = cl * gi + pl * go;
            cr = cr * gi + pr * go;
            if (--xfLeft == 0 && xfFromCore && directOn) coreOn = false;
        }

        l = cl; r = cr;
        ++outIdx;
    }

    bool active = false;

private:
    //==========================================================================
    double nominal (double t) const { return (double) S + rate * (t - (double) O); }

    int64_t outputTimeOf (int64_t src) const { return O + (int64_t) std::llround ((double) (src - S) / rate); }

    void refreshNext()
    {
        if (! transients || nextOn >= 0) return;
        for (int guard = 0; guard < 8; ++guard)
        {
            const int64_t o = ctx.onsets->nextAfter (std::max (queryPos, lastOn));
            if (o < 0) return;
            const int64_t T = outputTimeOf (o);
            if (T - Xs <= outIdx) { queryPos = o; continue; }   // learned too late (or inside a direct hold): skip
            nextOn = o; Tnext = T;
            return;
        }
    }

    void startSplice()
    {
        const int64_t o = nextOn, T = Tnext;
        nextOn = -1;
        if (xfLeft > 0) { xfLeft = 0; if (xfFromCore) coreOn = false; }

        if (directOn) { xfFromCore = false; xfPrevOff = dOff; }
        else          { xfFromCore = true; }
        directOn = true;
        dOff = o - T;
        xfLen = xfLeft = (int) std::max<int64_t> (1, T - outIdx);

        lastOn = o; queryPos = o;
        floorSrc = (double) (o + floorExt);

        int64_t dEnd = T + hold;
        const int64_t o2 = ctx.onsets->nextAfter (o);
        if (o2 >= 0 && dEnd > outputTimeOf (o2) - Xs - minSeg)
            dEnd = INT64_MAX / 4;   // onsets too close: stay direct until the next splice
        directEnd = dEnd;
        refreshNext();
    }

    void beginCore (int64_t t, int64_t src)
    {
        coreOn = true;
        tCur = (double) t; pCur = (double) src;
        slope = rate;
        switch (core)
        {
            case Core::wsola:    wsolaBegin (t, src); break;
            case Core::spectral: pvBegin (t, src); break;
            case Core::granular: granBegin (t, src); break;
        }
    }

    void coreTick (float& l, float& r)
    {
        if (core == Core::spectral)
        {
            while (pvNextC - ctx.pvN / 2 <= cOut) pvFrame();
            const size_t k = (size_t) (cOut & pvAccMask);
            l = pvAccL[k]; r = pvAccR[k]; pvAccL[k] = 0.0f; pvAccR[k] = 0.0f;
        }
        else
        {
            if (core == Core::wsola) { while (nextGrain <= cOut) wsolaGrain(); }
            else                     { while (nextGrain <= cOut) granGrain(); }
            const size_t k = (size_t) (cOut & accMask);
            l = accL[k]; r = accR[k]; accL[k] = 0.0f; accR[k] = 0.0f;
        }
        ++cOut;
    }

    // Source position for a grain starting (WSOLA, granular) or a frame centred (spectral) at output time tg.
    double target (int64_t tg)
    {
        double p = pCur + slope * ((double) tg - tCur);
        if (transients)
        {
            refreshNext();
            const double maxSlope = 4.0 * std::max (1.0, rate);
            double ceilP = 1e300;
            if (nextOn >= 0)
            {
                ceilP = (double) (nextOn - Xs - ceilExt);
                const double goalT = (double) (Tnext - Xs);
                slope = std::clamp ((ceilP - p) / std::max (1.0, goalT - (double) tg), 0.0, maxSlope);
            }
            else
            {
                const double goalT = (double) tg + tConv;
                slope = std::clamp ((nominal (goalT) - p) / tConv, 0.25 * rate, maxSlope);
            }
            p = std::min (std::max (p, floorSrc), ceilP);
        }
        else
            slope = rate;
        pCur = p; tCur = (double) tg;
        return p;
    }

    int64_t histLo() const { return *ctx.writeIdx - ctx.hist->capacity() + 64; }

    void designWindow (int len)
    {
        for (int i = 0; i < len; ++i) winW[(size_t) i] = (float) (0.5 - 0.5 * std::cos (2.0 * kPi * i / len));   // periodic Hann
        winLen = len;
    }

    void clearAcc() { std::fill (accL.begin(), accL.end(), 0.0f); std::fill (accR.begin(), accR.end(), 0.0f); }

    //==========================================================================
    // WSOLA
    void wsolaBegin (int64_t t, int64_t src)
    {
        clearAcc();
        cOut = t;
        const int64_t tv = t - Ha, sv = src - dir * Ha;   // virtual grain, exactly aligned with the source at t
        for (int i = Ha; i < G; ++i)
        {
            const size_t k = (size_t) ((tv + i) & accMask);
            const int64_t s = sv + dir * i;
            accL[k] += ctx.hist->l (s) * winW[(size_t) i];
            accR[k] += ctx.hist->r (s) * winW[(size_t) i];
        }
        prevSrc = sv;
        nextGrain = t;
    }

    void wsolaGrain()
    {
        const int64_t tg = nextGrain;
        const int64_t p = (int64_t) std::llround (target (tg));
        const int64_t natural = prevSrc + dir * Ha;
        const int64_t w = *ctx.writeIdx;
        const auto& h = *ctx.hist;

        int64_t lo, hi;
        if (dir > 0)
        {
            lo = std::max (p - ctx.search, histLo());
            hi = std::min (p + ctx.search, w - 2 - G);
            if (transients)
            {
                lo = std::max (lo, (int64_t) std::ceil (std::min (floorSrc, 1e18)));
                if (nextOn >= 0) hi = std::min (hi, nextOn - Xs - G);
            }
        }
        else
        {
            lo = std::max (p - ctx.search, histLo() + G);
            hi = std::min (p + ctx.search, w - 2);
        }

        int64_t best;
        if (lo >= hi) best = std::min (std::max (p, std::min (lo, hi)), hi);
        else
        {
            for (int i = 0; i < Ha; ++i) corrA[(size_t) i] = h.m (natural + dir * i);
            auto score = [&] (int64_t c, int step)
            {
                double xy = 0.0, yy = 1e-12;
                for (int i = 0; i < Ha; i += step)
                {
                    const float b = h.m (c + dir * i);
                    xy += (double) corrA[(size_t) i] * b;
                    yy += (double) b * b;
                }
                return xy / std::sqrt (yy);
            };
            double bestScore = -1e300;
            best = std::clamp (p, lo, hi);
            for (int64_t c = lo; c <= hi; c += 4)
            {
                const double s = score (c, 2);
                if (s > bestScore) { bestScore = s; best = c; }
            }
            const int64_t coarse = best;
            for (int64_t c = std::max (lo, coarse - 3); c <= std::min (hi, coarse + 3); ++c)
            {
                const double s = score (c, 1);
                if (s > bestScore) { bestScore = s; best = c; }
            }
        }

        for (int i = 0; i < G; ++i)
        {
            const size_t k = (size_t) ((tg + i) & accMask);
            const int64_t s = best + dir * i;
            const float wv = winW[(size_t) i];
            accL[k] += h.l (s) * wv;
            accR[k] += h.r (s) * wv;
        }
        prevSrc = best;
        nextGrain += Ha;
    }

    //==========================================================================
    // Granular
    void granBegin (int64_t t, int64_t src)
    {
        clearAcc();
        cOut = t;
        for (int k = 1; k <= 3; ++k)   // identity grains: the output equals the source until new grains fade in
        {
            const int64_t ts = t - (int64_t) k * gHop;
            const int64_t s0 = src + dir * (ts - t);
            for (int i = (int) (t - ts); i < Gg; ++i)
            {
                const size_t kk = (size_t) ((ts + i) & accMask);
                const int64_t s = s0 + dir * i;
                accL[kk] += 0.5f * ctx.hist->l (s) * winW[(size_t) i];
                accR[kk] += 0.5f * ctx.hist->r (s) * winW[(size_t) i];
            }
        }
        nextGrain = t;
    }

    void granGrain()
    {
        const int64_t tg = nextGrain;
        const double p = target (tg);
        const double jit = ((double) rng.uni() - 0.5) * texture * 0.6 * Gg;
        int64_t s0 = (int64_t) std::llround (p + jit);
        const int64_t w = *ctx.writeIdx;
        int64_t lo, hi;
        if (dir > 0)
        {
            lo = histLo(); hi = w - 2 - Gg;
            if (transients)
            {
                lo = std::max (lo, (int64_t) std::ceil (std::min (floorSrc, 1e18)));
                if (nextOn >= 0) hi = std::min (hi, nextOn - Xs - Gg);
            }
        }
        else { lo = histLo() + Gg; hi = w - 2; }
        s0 = std::min (std::max (s0, lo), hi);
        const auto& h = *ctx.hist;

        // align the grain's phase with what is already in the output (keeps tones steady, the jitter keeps the texture)
        {
            const int span = Gg / 2, rad = ctx.search / 2;
            const int64_t clo = std::max (lo, s0 - rad), chi = std::min (hi, s0 + rad);
            if (clo < chi)
            {
                for (int i = 0; i < span; ++i)
                {
                    const size_t k = (size_t) ((tg + i) & accMask);
                    corrA[(size_t) i] = accL[k] + accR[k];
                }
                auto score = [&] (int64_t c, int step)
                {
                    double xy = 0.0, yy = 1e-12;
                    for (int i = 0; i < span; i += step)
                    {
                        const float b = h.m (c + dir * i) * winW[(size_t) i];
                        xy += (double) corrA[(size_t) i] * b; yy += (double) b * b;
                    }
                    return xy / std::sqrt (yy);
                };
                double bestS = -1e300; int64_t best = s0;
                for (int64_t c = clo; c <= chi; c += 3)
                {
                    const double sc = score (c, 3);
                    if (sc > bestS) { bestS = sc; best = c; }
                }
                const int64_t coarse = best;
                for (int64_t c = std::max (clo, coarse - 2); c <= std::min (chi, coarse + 2); ++c)
                {
                    const double sc = score (c, 1);
                    if (sc > bestS) { bestS = sc; best = c; }
                }
                s0 = best;
            }
        }

        const float g = 0.5f;
        for (int i = 0; i < Gg; ++i)
        {
            const size_t k = (size_t) ((tg + i) & accMask);
            const int64_t s = s0 + dir * i;
            const float wv = winW[(size_t) i] * g;
            accL[k] += h.l (s) * wv;
            accR[k] += h.r (s) * wv;
        }
        nextGrain += gHop;
    }

    //==========================================================================
    // Phase vocoder
    void pvAnalyse (int64_t centre, std::vector<std::complex<float>>& z, std::complex<float>* outL, std::complex<float>* outR)
    {
        const int N = ctx.pvN;
        const auto& h = *ctx.hist;
        const int64_t first = centre - N / 2;
        for (int n = 0; n < N; ++n)
        {
            const float wv = pvWin[(size_t) n];
            z[(size_t) n] = { h.l (first + n) * wv, h.r (first + n) * wv };
        }
        fft.transform (z.data(), false);
        for (int k = 0; k <= N / 2; ++k)
        {
            const auto a = z[(size_t) k], b = std::conj (z[(size_t) ((N - k) & (N - 1))]);
            outL[k] = 0.5f * (a + b);
            outR[k] = std::complex<float> (0.0f, -0.5f) * (a - b);
        }
    }

    void pvBegin (int64_t t, int64_t src)
    {
        const int N = ctx.pvN, H = pvH;
        std::fill (pvAccL.begin(), pvAccL.end(), 0.0f); std::fill (pvAccR.begin(), pvAccR.end(), 0.0f);
        cOut = t;
        const float norm = 1.0f / 1.5f;   // sum of Hann^2 at 4x overlap
        const auto& h = *ctx.hist;
        for (int64_t c = t - H; c <= t + H; c += H)   // identity frames: exact reconstruction up to the switch
        {
            const int64_t s = src + (c - t);
            for (int n = 0; n < N; ++n)
            {
                const int64_t tt = c - N / 2 + n;
                if (tt < t) continue;
                const float wv = pvWin[(size_t) n] * pvWin[(size_t) n] * norm;
                const size_t k = (size_t) (tt & pvAccMask);
                pvAccL[k] += h.l (s - N / 2 + n) * wv;
                pvAccR[k] += h.r (s - N / 2 + n) * wv;
            }
        }
        // phases of the last identity frame start the propagation
        pvAnalyse (src + H, zA, XL.data(), XR.data());
        for (int k = 0; k <= N / 2; ++k)
        {
            std::complex<float> m = XL[(size_t) k] + XR[(size_t) k];
            if (std::norm (m) < 0.05f * (std::norm (XL[(size_t) k]) + std::norm (XR[(size_t) k])))
                m = std::norm (XL[(size_t) k]) >= std::norm (XR[(size_t) k]) ? XL[(size_t) k] : XR[(size_t) k];
            phiOut[(size_t) k] = std::arg (m);
        }
        pvNextC = t + 2 * H;
    }

    void pvFrame()
    {
        const int N = ctx.pvN, H = pvH, nb = N / 2 + 1;
        const int64_t c = pvNextC;
        int64_t p = (int64_t) std::llround (target (c));
        p = std::min (p, *ctx.writeIdx - 2 - N / 2);
        p = std::max (p, histLo() + N / 2 + H);

        // previous analysis frame (H earlier) for the instantaneous frequency
        auto& prevL = scratchL; auto& prevR = scratchR;
        pvAnalyse (p - H, zB, prevL.data(), prevR.data());
        pvAnalyse (p, zA, XL.data(), XR.data());

        float maxMag = 0.0f;
        for (int k = 0; k < nb; ++k)
        {
            const auto xl = XL[(size_t) k], xr = XR[(size_t) k];
            std::complex<float> m = xl + xr, mp = prevL[(size_t) k] + prevR[(size_t) k];
            const float e = std::norm (xl) + std::norm (xr);
            if (std::norm (m) < 0.05f * e)
            {
                const bool useL = std::norm (xl) >= std::norm (xr);
                m  = useL ? xl : xr;
                mp = useL ? prevL[(size_t) k] : prevR[(size_t) k];
            }
            mag[(size_t) k] = std::sqrt (e);
            maxMag = std::max (maxMag, mag[(size_t) k]);
            const float a = std::arg (m), ap = std::arg (mp);
            refPh[(size_t) k] = a;
            const double expected = 2.0 * kPi * k * H / N;
            omega[(size_t) k] = (float) (expected + princarg ((double) a - ap - expected));
        }

        // peaks of the magnitude spectrum
        int np = 0;
        const float floorMag = maxMag * 1e-5f;
        for (int k = 2; k < nb - 2; ++k)
        {
            const float v = mag[(size_t) k];
            if (v > floorMag && v > mag[(size_t) k - 1] && v >= mag[(size_t) k + 1] && v > mag[(size_t) k - 2] && v >= mag[(size_t) k + 2])
                peaks[(size_t) np++] = k;
        }

        auto rotateBin = [&] (int k, std::complex<float> rot)
        {
            XL[(size_t) k] *= rot; XR[(size_t) k] *= rot;
        };

        if (np == 0)
        {
            for (int k = 1; k < nb - 1; ++k)
            {
                const float ph = (float) princarg (phiOut[(size_t) k] + omega[(size_t) k]);
                const float th = ph - refPh[(size_t) k];
                rotateBin (k, std::polar (1.0f, th));
                phiOut[(size_t) k] = ph;
            }
        }
        else
        {
            // identity phase locking: every bin rotates like its region's peak
            int region = -1;
            float th = 0.0f;
            std::complex<float> rot (1.0f, 0.0f);
            for (int k = 1; k < nb - 1; ++k)
            {
                int r = region < 0 ? 0 : region;
                while (r + 1 < np && k > (peaks[(size_t) r] + peaks[(size_t) r + 1]) / 2) ++r;
                if (r != region)
                {
                    region = r;
                    const int kp = peaks[(size_t) region];
                    th = (float) princarg ((double) phiOut[(size_t) kp] + omega[(size_t) kp] - refPh[(size_t) kp]);   // previous output phase of the peak
                    rot = std::polar (1.0f, th);
                }
                rotor[(size_t) k] = rot;
                newPh[(size_t) k] = (float) princarg ((double) refPh[(size_t) k] + th);
            }
            for (int k = 1; k < nb - 1; ++k)
            {
                rotateBin (k, rotor[(size_t) k]);
                phiOut[(size_t) k] = newPh[(size_t) k];
            }
        }
        // DC and Nyquist stay real (needed for the packed inverse transform)
        XL[0] = { XL[0].real(), 0.0f }; XR[0] = { XR[0].real(), 0.0f };
        XL[(size_t) nb - 1] = { XL[(size_t) nb - 1].real(), 0.0f }; XR[(size_t) nb - 1] = { XR[(size_t) nb - 1].real(), 0.0f };

        // packed inverse: z = YL + i YR
        const std::complex<float> I (0.0f, 1.0f);
        for (int k = 0; k < nb; ++k) zA[(size_t) k] = XL[(size_t) k] + I * XR[(size_t) k];
        for (int k = nb; k < N; ++k) zA[(size_t) k] = std::conj (XL[(size_t) (N - k)]) + I * std::conj (XR[(size_t) (N - k)]);
        fft.transform (zA.data(), true);

        const float norm = 1.0f / (1.5f * (float) N);
        const int64_t first = c - N / 2;
        for (int n = 0; n < N; ++n)
        {
            const size_t k = (size_t) ((first + n) & pvAccMask);
            const float wv = pvWin[(size_t) n] * norm;
            pvAccL[k] += zA[(size_t) n].real() * wv;
            pvAccR[k] += zA[(size_t) n].imag() * wv;
        }
        pvNextC += H;
    }

    //==========================================================================
    StretchCtx ctx;
    Core core = Core::wsola;
    Rng rng;

    int64_t O = 0, S = 0;
    double rate = 0.5;
    int dir = 1;
    float texture = 0.5f;
    bool transients = false;

    // timing
    int64_t outIdx = 0;
    bool directOn = true, coreOn = false, xfFromCore = false;
    int64_t dOff = 0, directEnd = 0, xfPrevOff = 0;
    int xfLeft = 0, xfLen = 1;

    // transients / steering
    int64_t Xs = 110, hold = 1323, minSeg = 400, attackGuard = 660, nearStart = 660;
    int64_t lastOn = 0, nextOn = -1, Tnext = 0, queryPos = 0;
    int refreshCountdown = 0;
    double floorSrc = -1e300, tConv = 8820.0;
    int64_t ceilExt = 0, floorExt = 0;
    double tCur = 0.0, pCur = 0.0, slope = 0.5;

    // grain cores
    int G = 2206, Ha = 1103, Gg = 3308, gHop = 827, winLen = 0;
    std::vector<float> winW, corrA, accL, accR;
    int64_t accMask = 0, cOut = 0, nextGrain = 0, prevSrc = 0;

    // phase vocoder
    FFT fft;
    int pvH = 512;
    std::vector<float> pvWin, pvAccL, pvAccR, phiOut, omega, refPh, mag, newPh;
    std::vector<int> peaks;
    std::vector<std::complex<float>> zA, zB, XL, XR, rotor, scratchL, scratchR;
    int64_t pvAccMask = 0, pvNextC = 0;
};

} // namespace syrup
