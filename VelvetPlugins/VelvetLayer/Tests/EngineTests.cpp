// Velvet Hale (Velvet Layer) engine tests: offline renders straight through ly::Engine (no host).
// Built only with -DVELVETLAYER_BUILD_TESTS=ON. Usage: velvetlayer_engine_tests [quick]
//
//  1. pitch accuracy of every layer, sine + harmonic tones C2..C6, all qualities      (< 2 cents)
//  2. layer purity (energy outside the expected partials) and amplitude steadiness
//  3. formant preservation (spectral envelope of the shifted layer vs the input)
//  4. transients: pre-echo before onsets with ATTACK KEEP 0 / 35 / 100 %
//  5. latency: dry path delayed by exactly the reported latency, impulse peaks line up
//  6. sample-rate and block-size independence
//  7. click-free module switches, quality / space-mode switches
//  8. mono bass, NaN / runaway fuzz, CPU

#include "../Source/LayerEngine.h"
#include <chrono>
#include <cstdio>
#include <functional>
#include <random>
#include <cstdlib>

namespace
{
int failures = 0;
void report (bool ok, const juce::String& what)
{
    std::printf ("%s  %s\n", ok ? "PASS" : "FAIL", what.toRawUTF8());
    if (! ok) ++failures;
}
void info (const juce::String& what) { std::printf ("INFO  %s\n", what.toRawUTF8()); }

constexpr double pi2 = 6.283185307179586;

// "clean" params: one layer, nothing else
ly::Params clean()
{
    ly::Params p;
    p.harmOn = true; p.sub = p.up = p.air = p.inter = p.dbl = 0.0f;
    p.bloomOn = false; p.bloom = 0.0f; p.spaceOn = false; p.textureOn = false; p.motionOn = false; p.monoBass = false;
    p.attackKeep = 0.0f; p.dry = 0.0f; p.layerDb = 0.0f; p.outDb = -12.0f;   // -12 dB: stay far below the limiter
    p.formantMode = 0;
    return p;
}

struct Signal { std::vector<float> l, r; };

Signal render (ly::Params p, double sr, const std::vector<float>& in, int block = 512,
               std::function<void (ly::Params&, int)> perBlock = {}, ly::Engine* useEngine = nullptr, int* latencyOut = nullptr)
{
    std::unique_ptr<ly::Engine> own;
    ly::Engine* e = useEngine;
    if (e == nullptr) { own = std::make_unique<ly::Engine>(); e = own.get(); e->prepare (sr, p.quality); }
    e->setParams (p);
    Signal s; s.l.resize (in.size()); s.r.resize (in.size());
    std::vector<float> L ((size_t) block), R ((size_t) block);
    int bi = 0;
    for (size_t pos = 0; pos < in.size(); pos += (size_t) block, ++bi)
    {
        const int n = (int) std::min ((size_t) block, in.size() - pos);
        if (perBlock) { perBlock (p, bi); e->setParams (p); }
        for (int i = 0; i < n; ++i) L[(size_t) i] = R[(size_t) i] = in[pos + (size_t) i];
        ly::BlockInfo bi2; bi2.playing = false; bi2.bpm = 120.0;
        e->process (L.data(), R.data(), n, bi2);
        for (int i = 0; i < n; ++i) { s.l[pos + (size_t) i] = L[(size_t) i]; s.r[pos + (size_t) i] = R[(size_t) i]; }
    }
    if (latencyOut) *latencyOut = e->getLatency();
    return s;
}

std::vector<float> tone (double sr, double f0, double seconds, int harmonics, double amp = 0.3, double attack = 0.01)
{
    std::vector<float> x ((size_t) (sr * seconds));
    double norm = 0; for (int h = 1; h <= harmonics; ++h) norm += 1.0 / h;
    for (size_t i = 0; i < x.size(); ++i)
    {
        const double t = (double) i / sr;
        double s = 0;
        for (int h = 1; h <= harmonics; ++h) if (h * f0 < sr * 0.45) s += std::sin (pi2 * f0 * h * t) / h;
        x[i] = (float) (amp * s / norm * std::min (1.0, t / attack));
    }
    return x;
}

// complex demodulation at f over a Hann-weighted segment
std::complex<double> demod (const std::vector<float>& y, double sr, double f, size_t from, size_t len)
{
    std::complex<double> acc;
    for (size_t i = 0; i < len && from + i < y.size(); ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (pi2 * (double) i / (double) len);
        const double t = (double) (from + i) / sr;
        acc += (double) y[from + i] * w * std::polar (1.0, -pi2 * f * t);
    }
    return acc * (2.0 / (0.5 * (double) len));
}

// frequency error (cents) of the partial expected at f, measured from the phase drift between two segments,
// plus the amplitude steadiness (max-min of short-window magnitudes in dB)
struct PitchResult { double cents = 0, ampDb = -200, wobbleDb = 0; };
PitchResult measurePitch (const std::vector<float>& y, double sr, double f, double t0, double span)
{
    PitchResult r;
    const size_t seg = (size_t) (0.12 * sr);
    const size_t a = (size_t) (t0 * sr), b = (size_t) ((t0 + span) * sr);
    // coarse-to-fine: unwrap with several intermediate segments
    const int steps = 8;
    double phase = 0.0, prev = std::arg (demod (y, sr, f, a, seg));
    for (int s = 1; s <= steps; ++s)
    {
        const size_t pos = a + (size_t) ((double) (b - a) * s / steps);
        const double ph = std::arg (demod (y, sr, f, pos, seg));
        double d = ph - prev; d -= pi2 * std::round (d / pi2);
        phase += d; prev = ph;
    }
    const double df = phase / (pi2 * ((double) (b - a) / sr));
    r.cents = 1200.0 * std::log2 ((f + df) / f);
    double mx = -1e9, mn = 1e9;
    for (size_t pos = a; pos + seg <= b + seg; pos += seg / 3)
    {
        const double m = 20 * std::log10 (std::abs (demod (y, sr, f + df, pos, seg)) + 1e-12);
        mx = std::max (mx, m); mn = std::min (mn, m);
    }
    r.ampDb = mx; r.wobbleDb = mx - mn;
    return r;
}

// energy fraction outside +-4 bins of the expected partials (Blackman-Harris, 2^15 points)
double impurity (const std::vector<float>& y, double sr, double fundamental, size_t from)
{
    const int order = 15, n = 1 << order;
    juce::dsp::FFT fft (order);
    std::vector<float> buf ((size_t) (2 * n), 0.0f);
    for (int i = 0; i < n && from + (size_t) i < y.size(); ++i)
    {
        const double t = (double) i / (n - 1);
        const double w = 0.35875 - 0.48829 * std::cos (pi2 * t) + 0.14128 * std::cos (2 * pi2 * t) - 0.01168 * std::cos (3 * pi2 * t);
        buf[(size_t) i] = (float) (y[from + (size_t) i] * w);
    }
    fft.performFrequencyOnlyForwardTransform (buf.data(), true);
    double inside = 0, total = 0;
    const double binHz = sr / n;
    for (int k = 2; k < n / 2; ++k)
    {
        const double e = (double) buf[(size_t) k] * buf[(size_t) k];
        total += e;
        const double hf = k * binHz / fundamental;
        const double near0 = std::abs (hf - std::round (hf)) * fundamental / binHz;
        if (std::round (hf) >= 1 && near0 <= 4.0) inside += e;
    }
    return total > 0 ? 1.0 - inside / total : 0.0;
}

double rmsDb (const std::vector<float>& y, size_t a, size_t b)
{
    double s = 0; for (size_t i = a; i < b && i < y.size(); ++i) s += (double) y[i] * y[i];
    return 10 * std::log10 (s / (double) std::max<size_t> (1, b - a) + 1e-30);
}

double peakAbs (const std::vector<float>& y) { double m = 0; for (float v : y) m = std::max (m, (double) std::abs (v)); return m; }

const char* qualityName (int q) { static const char* n[3] = { "Low latency", "Normal", "Pad" }; return n[q]; }

//==============================================================================
void testPitch (bool quick)
{
    std::printf ("\n== 1-2. pitch accuracy, purity, steadiness per layer ==\n");
    struct Layer { const char* name; float ratio; std::function<void (ly::Params&)> set; };
    const std::vector<Layer> layersDef {
        { "SUB -12", 0.5f, [] (ly::Params& p) { p.sub = 1.0f; p.subTone = 4; } },
        { "OCT +12", 2.0f, [] (ly::Params& p) { p.up = 1.0f; } },
        { "AIR +24", 4.0f, [] (ly::Params& p) { p.air = 1.0f; } },
        { "5th +7",  std::pow (2.0f, 7.0f / 12.0f), [] (ly::Params& p) { p.inter = 1.0f; p.interval = 0; } },
        { "4th +5",  std::pow (2.0f, 5.0f / 12.0f), [] (ly::Params& p) { p.inter = 1.0f; p.interval = 1; } },
        { "4th -5",  std::pow (2.0f, -5.0f / 12.0f), [] (ly::Params& p) { p.inter = 1.0f; p.interval = 2; } },
        { "12th +19", std::pow (2.0f, 19.0f / 12.0f), [] (ly::Params& p) { p.inter = 1.0f; p.interval = 3; } },
    };
    const std::vector<int> notes = quick ? std::vector<int> { 36, 60, 84 } : std::vector<int> { 36, 40, 43, 48, 55, 60, 64, 67, 72, 79, 84 };
    const double sr = 48000.0;
    for (int q = 0; q < 3; ++q)
    {
        double worst = 0; juce::String worstAt; double worstWob = 0; juce::String wobAt; double worstImp = 0; juce::String impAt;
        int measured = 0, skipped = 0;
        for (const auto& L : layersDef)
            for (int harm : { 1, 8 })
                for (int note : notes)
                {
                    const double f0 = 440.0 * std::pow (2.0, (note - 69) / 12.0);
                    const double fout = f0 * L.ratio;
                    if (fout > 9000.0 && harm == 8) continue;
                    if (fout > 18000.0 || (L.ratio > 3.0f && fout > 2200.0 * 8)) continue;
                    // AIR is a shimmer-only layer (high-passed at 2.2 kHz): only measure where it passes
                    if (L.ratio > 3.0f && fout < 1500.0) { ++skipped; continue; }
                    // Low latency (1024 points = 21 ms window) cannot resolve the lowest octave: skip below C3 there
                    if (q == 0 && f0 < 125.0) { ++skipped; continue; }
                    auto p = clean(); L.set (p); p.quality = q;
                    auto in = tone (sr, f0, 1.6, harm);
                    int lat = 0;
                    auto out = render (p, sr, in, 512, {}, nullptr, &lat);
                    auto r = measurePitch (out.l, sr, fout, 0.55 + lat / sr, 0.6);
                    ++measured;
                    if (std::abs (r.cents) > std::abs (worst)) { worst = r.cents; worstAt = juce::String (L.name) + " note " + juce::String (note) + (harm == 1 ? " sine" : " harmonic"); }
                    if (r.wobbleDb > worstWob) { worstWob = r.wobbleDb; wobAt = juce::String (L.name) + " note " + juce::String (note) + (harm == 1 ? " sine" : " harmonic"); }
                    if (harm == 8 && fout < 4000.0)
                    {
                        const double imp = impurity (out.l, sr, fout, (size_t) ((0.5 + lat / sr) * sr));
                        if (imp > worstImp) { worstImp = imp; impAt = juce::String (L.name) + " note " + juce::String (note); }
                        if (std::getenv ("VL_TABLE") != nullptr)
                            std::printf ("   q%d %-9s note %d: impurity %.3f %%, ripple %.2f dB, err %.3f c\n", q, L.name, note, imp * 100.0, r.wobbleDb, r.cents);
                    }
                }
        report (std::abs (worst) < 2.0, juce::String ("pitch, ") + qualityName (q) + ": worst error " + juce::String (worst, 3) + " cents (" + worstAt + "), "
                 + juce::String (measured) + " tones" + (skipped ? ", " + juce::String (skipped) + " outside the layer's range" : juce::String()));
        info (juce::String ("steadiness, ") + qualityName (q) + ": worst amplitude ripple of a held partial " + juce::String (worstWob, 2) + " dB (" + wobAt + ")");
        info (juce::String ("purity, ") + qualityName (q) + ": worst energy outside the expected partials (harmonic tones, partials < 4 kHz) "
              + juce::String (worstImp * 100.0, 3) + " % (" + impAt + ")");
    }
}

//==============================================================================
// vowel-like source: harmonic amplitudes follow a formant envelope
double vowelEnv (double f)
{
    auto pk = [] (double fq, double c, double bw, double g) { const double x = (fq - c) / bw; return g / (1.0 + x * x); };
    return 0.02 + pk (f, 700, 260, 1.0) + pk (f, 1220, 300, 0.6) + pk (f, 2600, 400, 0.3);
}

void testFormant()
{
    std::printf ("\n== 3. formant preservation (vowel-like tone, f0 220 Hz) ==\n");
    const double sr = 48000.0, f0 = 220.0;
    std::vector<float> in ((size_t) (sr * 1.6));
    for (size_t i = 0; i < in.size(); ++i)
    {
        const double t = (double) i / sr;
        double s = 0;
        for (int h = 1; h * f0 < 8000.0; ++h) s += vowelEnv (h * f0) * std::sin (pi2 * f0 * h * t + 0.3 * h * h);
        in[i] = (float) (0.15 * s * std::min (1.0, t / 0.01));
    }
    for (int layer = 0; layer < 2; ++layer)
    {
        const double ratio = layer == 0 ? 2.0 : std::pow (2.0, 7.0 / 12.0);
        double errOff = 0, errOn = 0;
        for (int mode : { 0, 1 })
        {
            auto p = clean(); p.formantMode = mode;
            if (layer == 0) p.up = 1.0f; else { p.inter = 1.0f; p.interval = 0; }
            int lat = 0;
            auto out = render (p, sr, in, 512, {}, nullptr, &lat);
            const size_t a = (size_t) ((0.6 + lat / sr) * sr), len = (size_t) (0.5 * sr);
            // compare log-amplitudes of output partials (relative to the input's own envelope at that frequency)
            std::vector<double> errs;
            double ref = 0; int cnt = 0;
            for (int h = 1; h * f0 * ratio < 4000.0; ++h)
            {
                const double fo = h * f0 * ratio;
                const double m = std::abs (demod (out.l, sr, fo, a, len));
                const double target = vowelEnv (fo);
                errs.push_back (20 * std::log10 (m / target)); ref += errs.back(); ++cnt;
            }
            ref /= cnt;   // remove the overall level
            double e = 0; for (double v : errs) e += (v - ref) * (v - ref);
            e = std::sqrt (e / cnt);
            (mode == 0 ? errOff : errOn) = e;
        }
        report (errOn < errOff * 0.6 && errOn < 4.0, juce::String (layer == 0 ? "OCT +12" : "5th +7") + ": RMS deviation from the input's formant envelope (partials < 4 kHz): "
                 + juce::String (errOff, 1) + " dB without, " + juce::String (errOn, 1) + " dB with formant preservation");
    }
    // formant knob moves the envelope: +12 st on OCT should push the spectral centroid up
    {
        double cent[2] {};
        for (int i = 0; i < 2; ++i)
        {
            auto p = clean(); p.formantMode = 1; p.up = 1.0f; p.formantSt = i == 0 ? -6.0f : 6.0f;
            int lat = 0; auto out = render (p, sr, in, 512, {}, nullptr, &lat);
            const size_t a = (size_t) ((0.6 + lat / sr) * sr), len = (size_t) (0.5 * sr);
            double num = 0, den = 0;
            for (int h = 1; h * f0 * 2.0 < 8000.0; ++h) { const double fo = h * f0 * 2.0; const double m = std::abs (demod (out.l, sr, fo, a, len)); num += fo * m * m; den += m * m; }
            cent[i] = num / den;
        }
        report (cent[1] > cent[0] * 1.2, "FORMANT -6 st -> +6 st moves the layer's spectral centroid " + juce::String (cent[0], 0) + " Hz -> " + juce::String (cent[1], 0) + " Hz");
    }
}

//==============================================================================
void testTransients()
{
    std::printf ("\n== 4. transients: pre-echo before onsets (OCT layer, plucked tone) ==\n");
    const double sr = 48000.0;
    // plucks every 400 ms: instant attack, exponential decay
    std::vector<float> in ((size_t) (sr * 2.4), 0.0f);
    std::vector<size_t> onsets;
    for (int k = 0; k < 5; ++k)
    {
        const size_t o = (size_t) ((0.2 + 0.4 * k) * sr);
        onsets.push_back (o);
        const double f = 220.0 * std::pow (2.0, (k % 3) * 4 / 12.0);
        for (size_t i = 0; i < (size_t) (0.38 * sr); ++i)
        {
            const double t = (double) i / sr;
            double s = 0; for (int h = 1; h <= 6; ++h) s += std::sin (pi2 * f * h * t) / h;
            in[o + i] += (float) (0.3 * s * std::exp (-t / 0.08));
        }
    }
    for (int q : { 0, 1, 2 })
    {
        juce::String line;
        double preAt[3] {};
        int idx = 0;
        for (float keep : { 0.0f, 0.35f, 1.0f })
        {
            auto p = clean(); p.up = 1.0f; p.attackKeep = keep; p.quality = q;
            int lat = 0; auto out = render (p, sr, in, 512, {}, nullptr, &lat);
            double pre = 0, post = 0;
            for (size_t o : onsets)
            {
                const size_t oo = o + (size_t) lat;
                for (size_t i = oo - (size_t) (0.03 * sr); i < oo - (size_t) (0.002 * sr); ++i) pre += (double) out.l[i] * out.l[i];
                for (size_t i = oo; i < oo + (size_t) (0.03 * sr); ++i) post += (double) out.l[i] * out.l[i];
            }
            preAt[idx++] = 10 * std::log10 (pre / post + 1e-30);
        }
        line << qualityName (q) << ": pre-echo (28 ms before each onset vs 30 ms after) " << juce::String (preAt[0], 1) << " dB at ATTACK KEEP 0 %, "
             << juce::String (preAt[1], 1) << " dB at 35 %, " << juce::String (preAt[2], 1) << " dB at 100 %";
        report (preAt[2] < preAt[0] - 10.0 && preAt[1] < preAt[0] - 1.0, line);
    }
    // onset sharpness of the full sound (dry + layer): 10 -> 90 % rise time of the envelope at the first onset
    {
        auto p = clean(); p.up = 1.0f; p.dry = 1.0f; p.attackKeep = 0.35f;
        int lat = 0; auto out = render (p, sr, in, 512, {}, nullptr, &lat);
        const size_t oo = onsets[1] + (size_t) lat;
        double env = 0, pk = 0; std::vector<double> e;
        for (size_t i = oo - (size_t) (0.02 * sr); i < oo + (size_t) (0.03 * sr); ++i) { env = std::max (std::abs ((double) out.l[i]), env * 0.995); e.push_back (env); pk = std::max (pk, env); }
        int i10 = -1, i90 = -1;
        for (int i = 0; i < (int) e.size(); ++i) { if (i10 < 0 && e[(size_t) i] > 0.1 * pk) i10 = i; if (i90 < 0 && e[(size_t) i] > 0.9 * pk) i90 = i; }
        info ("rise time 10->90 % of dry + OCT layer at an onset (ATTACK KEEP 35 %): " + juce::String ((i90 - i10) / sr * 1000.0, 2) + " ms; "
              "first 10 % at " + juce::String ((i10 - (int) (0.02 * sr)) / sr * 1000.0, 2) + " ms from the dry onset");
    }
}

//==============================================================================
void testLatency()
{
    std::printf ("\n== 5. latency and dry/wet alignment ==\n");
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (int q = 0; q < 3; ++q)
        {
            std::vector<float> in ((size_t) (sr * 0.8), 0.0f);
            const size_t at = (size_t) (0.2 * sr);
            in[at] = 0.5f;
            // dry only: exact delay
            auto p = clean(); p.quality = q; p.dry = 1.0f; p.outDb = 0.0f;
            int lat = 0; auto dryOut = render (p, sr, in, 512, {}, nullptr, &lat);
            size_t pkI = 0; float pkV = 0; for (size_t i = 0; i < dryOut.l.size(); ++i) if (std::abs (dryOut.l[i]) > pkV) { pkV = std::abs (dryOut.l[i]); pkI = i; }
            const bool exact = pkI == at + (size_t) lat && std::abs (pkV - 0.5f) < 1e-5f;
            // 50 % layer mix: dry + OCT + SUB + bloom etc. at defaults: one peak, at the same place
            ly::Params d; d.quality = q; d.monoBass = true;
            int lat2 = 0; auto mix = render (d, sr, in, 512, {}, nullptr, &lat2);
            size_t pk2 = 0; float pv2 = 0; for (size_t i = 0; i < mix.l.size(); ++i) if (std::abs (mix.l[i]) > pv2) { pv2 = std::abs (mix.l[i]); pk2 = i; }
            // layers only (no dry): a Gaussian 1 kHz tone burst (sigma 6 ms) through OCT; its 2 kHz envelope must peak where
            // the dry burst's envelope peaks (an impulse has no spectral peaks for a peak-locked vocoder to move)
            std::vector<float> burst ((size_t) (sr * 0.8), 0.0f);
            for (size_t i = 0; i < burst.size(); ++i) { const double t = (double) i / sr - 0.3; burst[i] = (float) (0.5 * std::exp (-0.5 * t * t / (0.006 * 0.006)) * std::sin (pi2 * 1000.0 * t)); }
            auto lo = clean(); lo.quality = q; lo.up = 1.0f; lo.outDb = 0.0f;
            auto wet = render (lo, sr, burst, 512, {}, nullptr, nullptr);
            double bestE = 0; long pk3 = 0;
            const size_t wlen = (size_t) (0.004 * sr);
            for (size_t c = (size_t) (0.25 * sr) + (size_t) lat; c < (size_t) (0.35 * sr) + (size_t) lat; c += (size_t) std::max (1.0, sr / 48000.0))
            {
                const double e = std::abs (demod (wet.l, sr, 2000.0, c - wlen / 2, wlen));
                if (e > bestE) { bestE = e; pk3 = (long) c; }
            }
            const long off3 = pk3 - (long) ((size_t) (0.3 * sr) + (size_t) lat);
            const bool ok = exact && lat == ly::latencyFor (q, sr) && pk2 == at + (size_t) lat2 && std::abs ((double) off3 / sr) < 0.0005;
            report (ok, juce::String (sr / 1000.0, 1) + " kHz " + qualityName (q) + ": latency " + juce::String (lat) + " samples (" + juce::String (lat / sr * 1000.0, 1)
                    + " ms); dry delayed exactly: " + (exact ? "yes" : "NO") + "; default mix peak offset " + juce::String ((long) pk2 - (long) (at + (size_t) lat2))
                    + "; layer burst envelope offset " + juce::String ((double) off3 / sr * 1000.0, 2) + " ms");
        }
}

//==============================================================================
void testRates()
{
    std::printf ("\n== 6. sample-rate and block-size independence ==\n");
    auto melody = [] (double sr)
    {
        std::vector<float> x ((size_t) (sr * 3.0), 0.0f);
        const int ks[] = { 60, 62, 64, 67, 69, 67, 64, 62 };
        double ph = 0;
        for (size_t i = 0; i < x.size(); ++i)
        {
            const double t = (double) i / sr; const int idx = (int) (t / 0.35);
            if (idx >= 8) break;
            const double tn = t - idx * 0.35;
            const double f = 440.0 * std::pow (2.0, (ks[idx] - 69) / 12.0) * (1.0 + 0.004 * std::sin (pi2 * 5.5 * t));
            ph += f / sr;
            double s = 0; for (int h = 1; h <= 8; ++h) s += std::sin (pi2 * ph * h) / (h * 1.3);
            x[i] = (float) (0.25 * s * std::min (1.0, tn / 0.02) * std::min (1.0, (0.35 - tn) / 0.05));
        }
        return x;
    };
    ly::Params d;   // defaults
    std::vector<double> lv;
    juce::String line;
    for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
    {
        auto out = render (d, sr, melody (sr));
        const double r = rmsDb (out.l, (size_t) (0.1 * sr), out.l.size());
        lv.push_back (r); line << juce::String (sr / 1000.0, 1) << "k " << juce::String (r, 2) << " dB  ";
    }
    const auto mm = std::minmax_element (lv.begin(), lv.end());
    report (*mm.second - *mm.first < 1.0, "default sound level across 44.1..192 kHz (spread " + juce::String (*mm.second - *mm.first, 2) + " dB): " + line);
    // the same layer partial levels across rates (OCT on a 220 Hz tone)
    {
        std::vector<double> a;
        for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
        {
            auto p = clean(); p.up = 1.0f;
            int lat = 0; auto out = render (p, sr, tone (sr, 220.0, 1.5, 1), 512, {}, nullptr, &lat);
            a.push_back (measurePitch (out.l, sr, 440.0, 0.5 + lat / sr, 0.5).ampDb);
        }
        const auto m2 = std::minmax_element (a.begin(), a.end());
        report (*m2.second - *m2.first < 0.5, "OCT layer level across 44.1..192 kHz: spread " + juce::String (*m2.second - *m2.first, 2) + " dB");
    }
    // block sizes vs 512 (defaults and a heavy setting)
    for (int heavy = 0; heavy < 2; ++heavy)
    {
        ly::Params p;
        if (heavy) { p.sub = 0.6f; p.air = 0.4f; p.inter = 0.5f; p.bloom = 0.8f; p.spaceMode = 3; p.spaceAmt = 0.6f; p.lofi = 0.3f; p.wobble = 0.5f; p.octDelayMs = 12.0f; p.formantMode = 2; }
        const auto in = melody (48000.0);
        auto ref = render (p, 48000.0, in, 512);
        double worst = -300; int worstB = 0;
        for (int bs : { 1, 7, 32, 333, 4096 })
        {
            auto o = render (p, 48000.0, in, bs);
            double m = 0; for (size_t i = 0; i < o.l.size(); ++i) m = std::max ({ m, (double) std::abs (o.l[i] - ref.l[i]), (double) std::abs (o.r[i] - ref.r[i]) });
            const double db = 20 * std::log10 (m + 1e-30);
            if (db > worst) { worst = db; worstB = bs; }
        }
        report (worst < -100.0, juce::String (heavy ? "heavy setting" : "defaults") + ": block sizes 1/7/32/333/4096 vs 512, worst difference " + juce::String (worst, 1) + " dB (block " + juce::String (worstB) + ")");
    }
}

//==============================================================================
// clicks: high-passed (> 6 kHz) output while a module / mode switches, on a pure low tone
void testClicks()
{
    std::printf ("\n== 7. click-free switches ==\n");
    const double sr = 48000.0;
    auto in = tone (sr, 196.0, 4.0, 1, 0.3, 0.05);
    auto hpPeak = [&] (const Signal& s, size_t a, size_t b)
    {
        // 4th-order-ish high-pass at 6 kHz (two cascaded SVF high-passes)
        ly::SVF2 f1, f2; f1.set (6000.0f, (float) sr); f2.set (6000.0f, (float) sr);
        double m = 0; size_t at = 0;
        for (size_t i = 0; i < b && i < s.l.size(); ++i)
        {
            float l1, h1, l2, h2; f1.tick (s.l[i], 0, l1, h1); f2.tick (h1, 0, l2, h2);
            if (i >= a && std::abs (h2) > m) { m = std::abs (h2); at = i; }
        }
        if (std::getenv ("VL_CLICKAT") != nullptr) std::printf ("   peak at sample %zu (block %zu + %zu)\n", at, at / 512, at % 512);
        return 20 * std::log10 (m + 1e-12);
    };
    struct Sw { const char* name; std::function<void (ly::Params&, bool)> set; };
    const std::vector<Sw> sws {
        { "HARMONY on/off", [] (ly::Params& p, bool b) { p.harmOn = b; } },
        { "BLOOM on/off",   [] (ly::Params& p, bool b) { p.bloomOn = b; } },
        { "SPACE on/off",   [] (ly::Params& p, bool b) { p.spaceOn = b; } },
        { "TEXTURE on/off", [] (ly::Params& p, bool b) { p.textureOn = b; } },
        { "MOTION on/off",  [] (ly::Params& p, bool b) { p.motionOn = b; } },
        { "MONO BASS on/off", [] (ly::Params& p, bool b) { p.monoBass = b; } },
        { "DOUBLE mode",    [] (ly::Params& p, bool b) { p.doubleMode = b ? 1 : 0; } },
        { "SPACE mode Hall/Room", [] (ly::Params& p, bool b) { p.spaceMode = b ? 0 : 2; } },
        { "SUB TONE soft/steep 2k", [] (ly::Params& p, bool b) { p.subTone = b ? 0 : 1; } },
        { "FORMANT off/up", [] (ly::Params& p, bool b) { p.formantMode = b ? 1 : 0; } },
        { "OCT DELAY 0/20 ms", [] (ly::Params& p, bool b) { p.octDelayMs = b ? 0.0f : 20.0f; } },
        { "DRY 100/0 %",    [] (ly::Params& p, bool b) { p.dry = b ? 1.0f : 0.0f; } },
        { "QUALITY Normal/Pad", [] (ly::Params& p, bool b) { p.quality = b ? 1 : 2; } },
    };
    ly::Params base; base.sub = 0.4f; base.wobble = 0.0f; base.lowCutHz = 20.0f; base.highCutHz = 5000.0f; base.lofi = 0.0f;
    // the steady baseline (no switches)
    const double steady = hpPeak (render (base, sr, in), (size_t) (0.8 * sr), in.size());
    double worst = -300; juce::String worstName;
    juce::String table;
    for (const auto& s : sws)
    {
        auto out = render (base, sr, in, 512, [&] (ly::Params& p, int b)
        {
            const int sw = b / 47;   // toggle every ~0.5 s
            if (b >= 75) s.set (p, sw % 2 == 0);
        });
        const double pk = hpPeak (out, (size_t) (0.8 * sr), in.size());
        table << s.name << " " << juce::String (pk, 1) << " dB; ";
        if (pk > worst) { worst = pk; worstName = s.name; }
    }
    info ("high-passed (> 6 kHz) peak while switching: " + table);
    report (worst < -45.0, "worst switch transient " + juce::String (worst, 1) + " dBFS (" + worstName + "), steady baseline " + juce::String (steady, 1) + " dBFS");
}

//==============================================================================
void testMonoBassFuzzCpu (bool quick)
{
    std::printf ("\n== 8. mono bass, fuzz, CPU ==\n");
    const double sr = 48000.0;
    // mono bass: side content below 120 Hz of the layers (double + motion + bloom on a 55 Hz tone)
    {
        double side[2] {};
        for (int mb = 0; mb < 2; ++mb)
        {
            ly::Params p; p.sub = 0.8f; p.dbl = 0.8f; p.dry = 0.0f; p.monoBass = mb == 1; p.panDepth = 0.8f; p.width = 2.0f; p.lowCutHz = 20.0f;
            auto out = render (p, sr, tone (sr, 82.4, 2.0, 1));
            std::vector<float> sd (out.l.size()), md (out.l.size());
            for (size_t i = 0; i < sd.size(); ++i) { sd[i] = 0.5f * (out.l[i] - out.r[i]); md[i] = 0.5f * (out.l[i] + out.r[i]); }
            double es = 0, em = 0;
            for (double f : { 41.2, 82.4 })
            {
                es += std::norm (demod (sd, sr, f, (size_t) (0.6 * sr), (size_t) (1.2 * sr)));
                em += std::norm (demod (md, sr, f, (size_t) (0.6 * sr), (size_t) (1.2 * sr)));
            }
            side[mb] = 10 * std::log10 (es / (em + 1e-30) + 1e-30);
        }
        report (side[1] < side[0] - 12.0 && side[1] < -20.0, "MONO BASS: side vs mid at 41 + 82 Hz (sub, double, auto-pan, width 200 %) " + juce::String (side[0], 1) + " dB off -> " + juce::String (side[1], 1) + " dB on");
    }
    // fuzz: random parameters every block, hot / odd input (incl. NaN and Inf bursts), 3 sample rates
    {
        std::mt19937 rng (5);
        std::uniform_real_distribution<float> u (0.0f, 1.0f);
        double worstPk = 0; int bad = 0, trips = 0;
        for (double fsr : { 44100.0, 96000.0, 192000.0 })
        {
            ly::Engine e; e.prepare (fsr, 1);
            std::vector<float> in ((size_t) (fsr * (quick ? 6.0 : 20.0)));
            for (size_t i = 0; i < in.size(); ++i)
            {
                const double t = (double) i / fsr;
                in[i] = (float) (std::sin (pi2 * 110.0 * t * (1.0 + 0.5 * std::sin (t))) * (1.0 + 3.0 * (std::fmod (t, 2.0) < 0.2)) + (u (rng) - 0.5f) * 0.2f);
                if (i % 77777 == 5) in[i] = std::numeric_limits<float>::quiet_NaN();
                if (i % 99991 == 7) in[i] = std::numeric_limits<float>::infinity();
            }
            auto out = render (ly::Params(), fsr, in, 256, [&] (ly::Params& p, int)
            {
                auto pick = [&] (int n) { return (int) (u (rng) * (float) n) % n; };
                switch (pick (24))
                {
                    case 0: p.sub = u (rng); break;           case 1: p.up = u (rng); break;
                    case 2: p.air = u (rng); break;           case 3: p.inter = u (rng); p.interval = pick (4); break;
                    case 4: p.dbl = u (rng); p.detuneCents = 2.0f + 23.0f * u (rng); break;
                    case 5: p.bloom = u (rng); p.bloomSec = 0.3f + 11.7f * u (rng); p.freeze = u (rng) < 0.3f; break;
                    case 6: p.spaceMode = pick (4); p.decay = 0.5f + 19.5f * u (rng); p.spaceAmt = u (rng); break;
                    case 7: p.wobble = u (rng); p.lofi = u (rng); break;
                    case 8: p.lowCutHz = 20.0f * std::pow (100.0f, u (rng)); p.highCutHz = 1000.0f * std::pow (20.0f, u (rng)); break;
                    case 9: p.panRate = pick (6); p.panDepth = u (rng); p.width = 2.0f * u (rng); break;
                    case 10: p.layerDb = -36.0f + 48.0f * u (rng); p.outDb = -24.0f + 36.0f * u (rng); p.dry = u (rng); break;
                    case 11: p.quality = pick (3); break;
                    case 12: p.formantMode = pick (3); p.formantSt = -12.0f + 24.0f * u (rng); break;
                    case 13: p.attackKeep = u (rng); break;
                    case 14: p.subTone = pick (5); p.monoBass = u (rng) < 0.5f; break;
                    case 15: p.doubleMode = pick (2); p.doubleMs = 10.0f + 20.0f * u (rng); break;
                    case 16: p.octDelayMs = 30.0f * u (rng); break;
                    case 17: p.wowHz = 0.3f + 2.7f * u (rng); p.flutterHz = 5.0f + 10.0f * u (rng); break;
                    case 18: p.harmOn = u (rng) < 0.8f; p.bloomOn = u (rng) < 0.8f; break;
                    case 19: p.spaceOn = u (rng) < 0.8f; p.textureOn = u (rng) < 0.8f; p.motionOn = u (rng) < 0.8f; break;
                    default: break;
                }
            }, &e);
            for (size_t i = 0; i < out.l.size(); ++i) { if (! std::isfinite (out.l[i]) || ! std::isfinite (out.r[i])) ++bad; worstPk = std::max ({ worstPk, (double) std::abs (out.l[i]), (double) std::abs (out.r[i]) }); }
            trips += e.getSanitizeTrips();
        }
        report (bad == 0 && worstPk <= 0.9661, "fuzz (44.1/96/192 kHz, random parameters every block, NaN/Inf and +12 dB bursts in the input): non-finite samples "
                + juce::String (bad) + ", worst peak " + juce::String (20 * std::log10 (worstPk + 1e-30), 2) + " dBFS, runaway resets " + juce::String (trips));
    }
    // silence: CPU and output after the input stops
    {
        ly::Params p; p.bloom = 0.8f; p.spaceAmt = 0.6f;
        std::vector<float> in = tone (sr, 220.0, 2.0, 6);
        in.resize ((size_t) (sr * 32.0), 0.0f);
        auto t0 = std::chrono::steady_clock::now();
        auto out = render (p, sr, in);
        const double all = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::vector<float> tail (out.l.end() - (std::ptrdiff_t) sr, out.l.end());
        // CPU of the last 10 s alone (bloom released, reverb decayed)
        ly::Engine e; e.prepare (sr, 1); e.setParams (p);
        std::vector<float> L (512, 0.0f), R (512, 0.0f);
        ly::BlockInfo bi;
        auto t1 = std::chrono::steady_clock::now();
        for (int b = 0; b < (int) (10.0 * sr / 512); ++b) { std::fill (L.begin(), L.end(), 0.0f); std::fill (R.begin(), R.end(), 0.0f); e.process (L.data(), R.data(), 512, bi); }
        const double silentCpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - t1).count() / 10.0 * 100.0;
        report (20 * std::log10 (peakAbs (tail) + 1e-30) < -90.0, "silence: last second of a 30 s tail peaks at " + juce::String (20 * std::log10 (peakAbs (tail) + 1e-30), 1)
                + " dBFS; CPU in digital silence " + juce::String (silentCpu, 2) + " % of one core (whole render " + juce::String (all / 32.0 * 100.0, 2) + " %)");
    }
    // CPU per quality, defaults and a heavy setting
    {
        auto in = tone (sr, 261.6, 10.0, 8);
        for (int heavy = 0; heavy < 2; ++heavy)
        {
            juce::String line;
            for (int q = 0; q < 3; ++q)
            {
                ly::Params p; p.quality = q;
                if (heavy) { p.sub = 0.6f; p.air = 0.4f; p.inter = 0.5f; p.bloom = 0.8f; p.spaceMode = 3; p.spaceAmt = 0.6f; p.lofi = 0.3f; p.wobble = 0.5f; p.octDelayMs = 12.0f; p.formantMode = 2; }
                auto t0 = std::chrono::steady_clock::now();
                render (p, sr, in);
                const double cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 10.0 * 100.0;
                line << qualityName (q) << " " << juce::String (cpu, 2) << " %  ";
            }
            info (juce::String ("CPU, 48 kHz / 512, ") + (heavy ? "heavy setting (all layers, formants, bloom, shimmer, texture): " : "defaults: ") + line);
        }
    }
}
} // namespace

int main (int argc, char** argv)
{
    const bool quick = argc > 1 && juce::String (argv[1]) == "quick";
    juce::ScopedNoDenormals nd;
    testPitch (quick);
    testFormant();
    testTransients();
    testLatency();
    testRates();
    testClicks();
    testMonoBassFuzzCpu (quick);
    std::printf ("\n%s\n", failures == 0 ? "ALL ENGINE TESTS PASSED" : (juce::String (failures) + " FAILED").toRawUTF8());
    return failures == 0 ? 0 : 1;
}
