// Velvet Magma (Velvet 808) - offline engine tests. No JUCE needed.
// Build:  g++ -std=c++17 -O2 -I../Source EngineTests.cpp -o engine_tests && ./engine_tests
// (or: cmake -S . -B build && cmake --build build)
// Every check prints PASS/FAIL with the measured number; the exit code is the number of failures.

#include "Engine808.h"
#include <cstdio>
#include <complex>
#include <random>
#include <string>
#include <chrono>
#if defined (__SSE__) || defined (_M_X64)
 #include <xmmintrin.h>
#endif

using namespace v808;

static int failures = 0;
static void check (bool ok, const std::string& what)
{
    std::printf ("%s  %s\n", ok ? "PASS" : "FAIL", what.c_str());
    if (! ok) ++failures;
}
static std::string fmt (const char* f, double a, double b = 0, double c = 0, double d = 0)
{
    char buf[256]; std::snprintf (buf, sizeof (buf), f, a, b, c, d); return buf;
}

//==============================================================================
// A "clean" patch: pure sine, no punch/click/drive, full sustain.
static Params cleanVoice()
{
    Params p;
    p.punch = 0; p.click = 0; p.attackMs = 1; p.sustain = 1; p.decayMs = 1000; p.releaseMs = 200; p.velocity = 0;
    p.glideMode = GlideMode::Legato; p.glideMs = 100;
    return p;
}
static FxParams cleanFx()
{
    FxParams f;
    f.drive = 0; f.sub = 0; f.toneHz = 20000; f.outputDb = 0; f.ceilingDb = 0;
    return f;
}

struct Rig
{
    Engine e;
    double sr;
    Rig (double s, const Params& p, const FxParams& f) : sr (s) { e.setVoiceParams (p); e.setFxParams (f); e.prepare (s); }
    std::vector<float> L, R;
    void run (int n, int block = 512)
    {
        const size_t start = L.size();
        L.resize (start + (size_t) n); R.resize (start + (size_t) n);
        for (int pos = 0; pos < n; pos += block)
        {
            const int m = std::min (block, n - pos);
            e.render (L.data() + start + pos, R.data() + start + pos, m);
        }
    }
    void runSeconds (double s, int block = 512) { run ((int) (s * sr), block); }
};

// zero-crossing frequency estimate with linear interpolation
static double zcFreq (const std::vector<float>& x, size_t from, size_t to, double sr)
{
    double first = -1, last = -1; int count = 0;
    for (size_t i = from + 1; i < to; ++i)
        if (x[i - 1] < 0.0f && x[i] >= 0.0f)
        {
            const double t = (double) (i - 1) + x[i - 1] / (x[i - 1] - x[i]);
            if (first < 0) first = t; else ++count;
            last = t;
        }
    return count > 0 ? sr * count / (last - first) : 0.0;
}

//==============================================================================
static void fft (std::vector<std::complex<double>>& a)
{
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i)
    {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap (a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1)
    {
        const double ang = -kTwoPi / (double) len;
        const std::complex<double> wl (std::cos (ang), std::sin (ang));
        for (size_t i = 0; i < n; i += len)
        {
            std::complex<double> w (1.0);
            for (size_t k = 0; k < len / 2; ++k)
            {
                const auto u = a[i + k], v = a[i + k + len / 2] * w;
                a[i + k] = u + v; a[i + k + len / 2] = u - v;
                w *= wl;
            }
        }
    }
}

// Spectrum in dBFS (sine of amplitude 1 -> 0 dB), Blackman-Harris window
static std::vector<double> spectrumDb (const std::vector<float>& x, size_t from, size_t n)
{
    std::vector<std::complex<double>> a (n);
    double wsum = 0;
    for (size_t i = 0; i < n; ++i)
    {
        const double t = kTwoPi * (double) i / (double) n;
        const double w = 0.35875 - 0.48829 * std::cos (t) + 0.14128 * std::cos (2 * t) - 0.01168 * std::cos (3 * t);
        a[i] = x[from + i] * w; wsum += w;
    }
    fft (a);
    std::vector<double> db (n / 2);
    for (size_t k = 0; k < n / 2; ++k) db[k] = 20.0 * std::log10 (2.0 * std::abs (a[k]) / wsum + 1e-20);
    return db;
}

// Highest spectral peak that is not a harmonic of f0 (aliasing), in dBFS, below maxHz
static double worstAlias (const std::vector<double>& db, double sr, size_t n, double f0, double maxHz)
{
    const double binHz = sr / (double) n;
    double worst = -300;
    for (size_t k = 3; k < db.size(); ++k)
    {
        const double f = (double) k * binHz;
        if (f > maxHz) break;
        const double h = f / f0;
        const double dist = std::abs (h - std::round (h)) * f0;    // Hz to the nearest harmonic
        if (dist < 8.0 * binHz) continue;
        worst = std::max (worst, db[k]);
    }
    return worst;
}

//==============================================================================
static void testOversampler()
{
    // 1 kHz and 18 kHz sines through up/down: delay = latency, error small
    for (double f : { 1000.0, 18000.0 })
    {
        Oversampler4x os;
        const double sr = 48000;
        const int n = 20000, lat = Oversampler4x::latency();
        std::vector<float> y ((size_t) n);
        for (int i = 0; i < n; ++i)
        {
            float u[4];
            os.up ((float) (0.5 * std::sin (kTwoPi * f * i / sr)), u);
            y[(size_t) i] = os.down (u);
        }
        double err = 0, sig = 0;
        for (int i = 2000; i < n; ++i)
        {
            const double ref = 0.5 * std::sin (kTwoPi * f * (i - lat) / sr);
            err = std::max (err, std::abs (y[(size_t) i] - ref));
            sig = std::max (sig, std::abs ((double) y[(size_t) i]));
        }
        const double gainDb = 20 * std::log10 (sig / 0.5);
        check (std::abs (gainDb) < 0.05 && 20 * std::log10 (err + 1e-12) < (f < 10000 ? -80.0 : -50.0),
               fmt ("oversampler %.0f Hz: gain %.3f dB, error vs delayed input %.1f dBFS (latency %.0f samples)", f, gainDb, 20 * std::log10 (err + 1e-12), lat));
    }
}

static void testTuning()
{
    struct T { int note; double hz; const char* name; };
    const T notes[] = { { 24, 32.7032, "C1" }, { 33, 55.0, "A1" }, { 36, 65.4064, "C2" } };
    double worst = 0;
    for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
        for (const auto& t : notes)
            for (int wave = 0; wave < kNumWaves; ++wave)
            {
                auto p = cleanVoice();
                p.wave = (Wave) wave;
                auto f = cleanFx();
                f.drive = 0.4f;   // through the shaper and the oversampler
                Rig r (sr, p, f);
                r.e.getVoice().noteOn (t.note, 1.0f);
                r.runSeconds (2.0);
                const double hz = zcFreq (r.L, (size_t) (0.5 * sr), (size_t) (2.0 * sr), sr);
                const double cents = 1200.0 * std::log2 (hz / t.hz);
                worst = std::max (worst, std::abs (cents));
                if (std::abs (cents) > 1.0)
                    check (false, fmt ("tuning sr %.0f note %.0f wave %.0f: %.3f cents", sr, t.note, wave, cents));
            }
    check (worst < 1.0, fmt ("tuning C1 / A1 / C2, 5 waves, 44.1-192 kHz: worst error %.4f cents (limit 1)", worst));
}

static void testGlide()
{
    const double sr = 48000;
    struct Case { GlideCurve curve; bool rate; float expectMid; const char* name; };
    const Case cases[] = {
        { GlideCurve::Linear, false, 0.5f, "linear / time" },
        { GlideCurve::Exponential, false, (1.0f - std::exp (-2.3f)) / (1.0f - std::exp (-4.6f)), "exponential / time" },
        { GlideCurve::SCurve, false, 0.5f, "s-curve / time" },
        { GlideCurve::Linear, true, 0.5f, "linear / rate" },
        { GlideCurve::Exponential, true, (1.0f - std::exp (-2.3f)) / (1.0f - std::exp (-4.6f)), "exponential / rate" },
        { GlideCurve::SCurve, true, 0.5f, "s-curve / rate" },
    };
    for (const auto& c : cases)
    {
        auto p = cleanVoice();
        p.glideCurve = c.curve;
        p.glideConstantRate = c.rate;
        p.glideMs = 120;
        Rig r (sr, p, cleanFx());
        auto& v = r.e.getVoice();
        v.noteOn (36, 1.0f);
        r.run (4800);
        v.noteOn (43, 1.0f);          // overlapping: legato slide of 7 semitones
        const double expectMs = c.rate ? 120.0 * 7.0 / 12.0 : 120.0;
        std::vector<float> trace;
        int reach = -1;
        for (int i = 0; i < (int) (0.3 * sr); ++i)
        {
            r.run (1, 1);
            trace.push_back (v.getPitch());
            if (reach < 0 && ! v.isGliding() && std::abs (v.getPitch() - 43.0f) < 1e-4f) reach = i + 1;
        }
        const double ms = reach * 1000.0 / sr;
        const size_t midIdx = (size_t) (expectMs * 0.5 * 0.001 * sr) - 1;
        const double mid = (trace[midIdx] - 36.0) / 7.0;
        check (std::abs (ms - expectMs) < 0.1 && std::abs (mid - c.expectMid) < 0.01,
               std::string ("glide ") + c.name + fmt (": reaches the target after %.2f ms (expected %.2f), halfway point at %.3f of the interval (expected %.3f)", ms, expectMs, mid, c.expectMid));
    }
    // overlap rule: in Legato mode separate notes do not slide
    auto p = cleanVoice();
    Rig r (sr, p, cleanFx());
    auto& v = r.e.getVoice();
    v.noteOn (36, 1.0f); r.run (4800); v.noteOff (36); r.run (480); v.noteOn (43, 1.0f); r.run (1, 1);
    check (std::abs (v.getPitch() - 43.0f) < 1e-4f, "legato mode: a non-overlapping note does not glide");
}

static double maxD1 (const std::vector<float>& x, size_t a, size_t b)
{
    double m = 0;
    for (size_t i = std::max<size_t> (a, 1); i < b && i < x.size(); ++i)
        m = std::max (m, (double) std::abs (x[i] - x[i - 1]));
    return m;
}

static void testClicks()
{
    for (double sr : { 48000.0, 192000.0 })
    {
        for (int heavy = 0; heavy < 2; ++heavy)
        {
            auto p = cleanVoice();
            auto f = cleanFx();
            if (heavy) { p.wave = Wave::Square; p.harmonics = 1; f.drive = 0.8f; f.driveType = DriveType::Hard; f.keepSubClean = true; f.width = 1; f.glue = 0.6f; f.clip = 0.5f; }
            p.sustain = 1;
            const char* tag = heavy ? "heavy patch" : "clean sine";
            // reference: steady note
            Rig ref (sr, p, f);
            ref.e.getVoice().noteOn (43, 1.0f);
            ref.runSeconds (1.0);
            const double steady = maxD1 (ref.L, (size_t) (0.3 * sr), (size_t) (1.0 * sr));

            // retrigger at full level, legato slide, slide back, note off
            Rig r (sr, p, f);
            auto& v = r.e.getVoice();
            v.noteOn (43, 1.0f);   r.runSeconds (0.4137);
            v.noteOff (43);        v.noteOn (36, 1.0f);   r.runSeconds (0.3);   // retrigger (non-overlapping, still ringing)
            v.noteOn (43, 1.0f);   r.runSeconds (0.3);                         // legato up
            v.noteOff (43);        r.runSeconds (0.3);                         // back to 36 (glide)
            v.noteOff (36);        r.runSeconds (0.5);                         // release
            const double ev = maxD1 (r.L, (size_t) (0.40 * sr), r.L.size());
            check (ev <= steady * 1.25 + 1e-4,
                   std::string ("no clicks (") + tag + fmt (", %.0f kHz): max sample step during retrigger/legato/glide/release %.5f vs steady note %.5f", sr / 1000, ev, steady));
        }
    }
}

// switching the drive type, the wave and the split mode while a note rings: no jump
static void testSwitchClicks()
{
    const double sr = 48000;
    auto p = cleanVoice();
    auto f = cleanFx(); f.drive = 0.8f;
    double steady = 0;
    for (int t = 0; t < kNumDriveTypes; ++t)
    {
        f.driveType = (DriveType) t;
        Rig ref (sr, p, f);
        ref.e.getVoice().noteOn (43, 1.0f); ref.runSeconds (0.5);
        steady = std::max (steady, maxD1 (ref.L, (size_t) (0.2 * sr), ref.L.size()));
    }
    {
        // the final state (Saw + harmonics, split on) is steeper than a driven sine: include it in the reference
        auto p2 = p; p2.wave = Wave::Saw; p2.harmonics = 1;
        auto f2 = f; f2.driveType = DriveType::Rectify; f2.keepSubClean = true;
        Rig ref (sr, p2, f2);
        ref.e.getVoice().noteOn (43, 1.0f); ref.runSeconds (0.5);
        steady = std::max (steady, maxD1 (ref.L, (size_t) (0.2 * sr), ref.L.size()));
    }
    f.driveType = DriveType::Soft;
    Rig r (sr, p, f);
    r.e.getVoice().noteOn (43, 1.0f); r.runSeconds (0.3);
    for (int t = 1; t < kNumDriveTypes; ++t) { f.driveType = (DriveType) t; r.e.setFxParams (f); r.runSeconds (0.05); }
    f.keepSubClean = true; r.e.setFxParams (f); r.runSeconds (0.1);
    p.wave = Wave::Saw; p.harmonics = 1; r.e.setVoiceParams (p); r.runSeconds (0.1);
    const double ev = maxD1 (r.L, (size_t) (0.3 * sr), r.L.size());
    check (ev <= steady * 1.25, fmt ("no clicks when switching drive type / drive mode / wave mid-note: max step %.4f vs steady %.4f", ev, steady));
}

// shaper stage alone: plain shaper vs ADAA, both at 4x (before/after numbers for the report)
static double aliasOfStage (DriveType type, float drive, bool adaa, double f0, double sr, bool oversample)
{
    Oversampler4x os;
    AdaaShaper sh; sh.reset (type);
    const double g = driveGain (drive);
    const float mk = makeupGain (type, drive, 0.5f);
    const size_t n = 65536, warm = 4000;
    std::vector<float> y (n + warm);
    for (size_t i = 0; i < n + warm; ++i)
    {
        const float x = (float) (0.5 * std::sin (kTwoPi * f0 * (double) i / sr));
        if (oversample)
        {
            float u[4];
            os.up (x, u);
            for (auto& s : u) s = (float) ((adaa ? sh.process (s, g) : shaper::f (type, s * shaper::pre (type, g))) * mk);
            y[i] = os.down (u);
        }
        else
            y[i] = (float) ((adaa ? sh.process (x, g) : shaper::f (type, x * shaper::pre (type, g))) * mk);
    }
    auto db = spectrumDb (y, warm, n);
    return worstAlias (db, sr, n, f0, 20000.0);
}

static void testAliasing()
{
    const double sr = 48000, f0 = 1046.5;   // C6: "1 kHz-ish" content
    for (auto t : { DriveType::Hard, DriveType::Fold, DriveType::Soft, DriveType::Rectify, DriveType::Diode })
    {
        const char* nm[] = { "Soft", "Tape", "Hard", "Fold", "Tube", "Diode", "Rectify" };
        const double none = aliasOfStage (t, 1.0f, false, f0, sr, false);
        const double os = aliasOfStage (t, 1.0f, false, f0, sr, true);
        const double both = aliasOfStage (t, 1.0f, true, f0, sr, true);
        check (both < -80.0 || (both < -60.0 && t == DriveType::Hard),
               std::string ("alias ") + nm[(int) t] + fmt (", %.0f Hz sine at full drive: no OS %.1f dBFS, 4x OS %.1f dBFS, 4x OS + ADAA %.1f dBFS", f0, none, os, both));
    }

    // the full engine on a high note (punch and click off so the pitch is steady)
    for (auto t : { DriveType::Hard, DriveType::Fold })
    {
        auto p = cleanVoice(); p.wave = Wave::Sine;
        auto f = cleanFx(); f.drive = 1.0f; f.driveType = t; f.ceilingDb = 0.0f; f.outputDb = -6.0f;
        Rig r (sr, p, f);
        r.e.getVoice().noteOn (84, 1.0f);
        r.runSeconds (2.0);
        auto db = spectrumDb (r.L, (size_t) (0.4 * sr), 65536);
        const double a = worstAlias (db, sr, 65536, 440.0 * std::pow (2.0, (84 - 69) / 12.0), 20000.0);
        check (a < -60.0, fmt ("full engine, note C6, drive 100 %%, type %.0f: worst alias %.1f dBFS", (double) (int) t, a));
    }
}

static void testNaN()
{
    std::mt19937 rng (3);
    std::uniform_real_distribution<float> u (0, 1);
    int nans = 0; float peak = 0;
    for (double sr : { 44100.0, 192000.0 })
    {
        Params p; FxParams f;
        Rig r (sr, p, f);
        for (int blk = 0; blk < 600; ++blk)
        {
            p.tune = u (rng) < 0.5f ? -24.0f : 24.0f; p.fine = (u (rng) - 0.5f) * 200;
            p.punch = 24 * u (rng); p.punchMs = 5 + 295 * u (rng); p.click = u (rng); p.drop = 12 * u (rng);
            p.attackMs = 200 * u (rng) * u (rng); p.decayMs = 50 + 9950 * u (rng); p.sustain = u (rng); p.releaseMs = 5 + 2995 * u (rng);
            p.glideMode = (GlideMode) (rng() % 3); p.glideMs = 1500 * u (rng); p.bendRange = 24;
            p.wave = (Wave) (rng() % kNumWaves); p.harmonics = u (rng); p.octave = u (rng); p.sigh = 3 * u (rng); p.sighMs = 20 + 980 * u (rng);
            p.glideCurve = (GlideCurve) (rng() % 3); p.glideConstantRate = rng() % 2; p.velPunch = u (rng);
            f.driveType = (DriveType) (rng() % kNumDriveTypes); f.drive = u (rng) < 0.3f ? 1.0f : u (rng); f.toneHz = 200 + 19800 * u (rng);
            f.sub = u (rng); f.outputDb = -24 + 36 * u (rng); f.keepSubClean = rng() % 2; f.xoverHz = 60 + 90 * u (rng);
            f.driveMix = u (rng); f.velDrive = u (rng); f.width = u (rng); f.glue = u (rng); f.clip = u (rng);
            f.ceilingDb = -6 * u (rng); f.lowCut = (int) (rng() % 4);
            r.e.setVoiceParams (p); r.e.setFxParams (f);
            if (blk % 3 == 0) r.e.getVoice().noteOn (12 + (int) (rng() % 100), u (rng));
            if (blk % 5 == 0) r.e.getVoice().noteOff (12 + (int) (rng() % 100));
            if (blk % 7 == 0) r.e.getVoice().setPitchBend (u (rng) * 2 - 1);
            r.run (256, 256);
        }
        for (size_t i = 0; i < r.L.size(); ++i)
        {
            if (! std::isfinite (r.L[i]) || ! std::isfinite (r.R[i])) ++nans;
            else peak = std::max ({ peak, std::abs (r.L[i]), std::abs (r.R[i]) });
        }
    }
    check (nans == 0 && peak <= 1.0f, fmt ("extreme parameter fuzz (44.1 / 192 kHz, 600 blocks each): NaN/Inf %.0f, peak %.2f dBFS (ceiling 0 dBFS)", nans, 20 * std::log10 (peak + 1e-12)));
}

static void testBlockSizes()
{
    Params p; p.wave = Wave::Saw; p.harmonics = 0.7f; p.sigh = 1.0f; p.glideCurve = GlideCurve::SCurve;
    FxParams f; f.drive = 0.7f; f.driveType = DriveType::Fold; f.keepSubClean = true; f.width = 0.6f; f.glue = 0.5f; f.clip = 0.5f; f.lowCut = 1;
    auto renderWith = [&] (int block)
    {
        Rig r (48000, p, f);
        auto& v = r.e.getVoice();
        // note events at fixed sample positions independent of the block size
        const int events[] = { 1000, 30000, 42000, 70000 };
        int pos = 0, e = 0;
        while (pos < 96000)
        {
            int next = std::min (96000, pos + block);
            if (e < 4 && events[e] < next) next = events[e];
            if (next > pos) { r.run (next - pos, next - pos); pos = next; }
            if (e < 4 && pos == events[e])
            {
                if (e == 0) v.noteOn (36, 0.9f); else if (e == 1) v.noteOn (43, 0.9f); else if (e == 2) v.noteOff (43); else v.noteOff (36);
                ++e;
            }
        }
        return r.L;
    };
    const auto ref = renderWith (512);
    double worst = 0;
    for (int b : { 1, 7, 32, 4096 })
    {
        const auto o = renderWith (b);
        double d = 0; for (size_t i = 0; i < ref.size(); ++i) d = std::max (d, (double) std::abs (o[i] - ref[i]));
        worst = std::max (worst, d);
    }
    check (20 * std::log10 (worst + 1e-30) < -100, fmt ("engine block sizes 1/7/32/4096 vs 512: max difference %.1f dB", 20 * std::log10 (worst + 1e-30)));
}

static void testSampleRateLevel()
{
    double lo = 1e9, hi = -1e9;
    for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
    {
        Params p; p.harmonics = 0.6f; p.wave = Wave::Warm;
        FxParams f; f.drive = 0.6f; f.driveType = DriveType::Tape; f.keepSubClean = true;
        Rig r (sr, p, f);
        r.e.getVoice().noteOn (31, 1.0f); r.runSeconds (1.0);
        double s = 0; for (size_t i = (size_t) (0.1 * sr); i < r.L.size(); ++i) s += (double) r.L[i] * r.L[i];
        const double db = 10 * std::log10 (s / (double) (r.L.size() - (size_t) (0.1 * sr)));
        lo = std::min (lo, db); hi = std::max (hi, db);
    }
    check (hi - lo < 0.2, fmt ("level across 44.1-192 kHz (driven patch): spread %.3f dB", hi - lo));
}

static void testMonoSub()
{
    // width must leave the low end mono: L-R content below 150 Hz
    const double sr = 48000;
    Params p; p.wave = Wave::Saw; p.harmonics = 1;
    FxParams f; f.drive = 0.7f; f.width = 1.0f;
    Rig r (sr, p, f);
    r.e.getVoice().noteOn (36, 1.0f); r.runSeconds (1.5);
    std::vector<float> side (r.L.size()), mid (r.L.size());
    for (size_t i = 0; i < r.L.size(); ++i) { side[i] = 0.5f * (r.L[i] - r.R[i]); mid[i] = 0.5f * (r.L[i] + r.R[i]); }
    auto sdb = spectrumDb (side, 12000, 32768), mdb = spectrumDb (mid, 12000, 32768);
    double sideLow = -300, midLow = -300, sideHigh = -300;
    for (size_t k = 1; k < sdb.size(); ++k)
    {
        const double fHz = (double) k * sr / 32768.0;
        if (fHz < 150) { sideLow = std::max (sideLow, sdb[k]); midLow = std::max (midLow, mdb[k]); }
        if (fHz > 600 && fHz < 5000) sideHigh = std::max (sideHigh, sdb[k]);
    }
    check (sideLow < midLow - 40 && sideHigh > -60,
           fmt ("width 100 %%: side below 150 Hz %.1f dB vs mid %.1f dB (mono sub); side above 600 Hz %.1f dB (wide top)", sideLow, midLow, sideHigh));
}

static void testCpu()
{
    Params p; p.wave = Wave::Saw; p.harmonics = 1; p.octave = 1;
    FxParams f; f.drive = 0.8f; f.driveType = DriveType::Fold; f.keepSubClean = true; f.width = 1; f.glue = 0.7f; f.clip = 0.6f; f.lowCut = 2;
    for (double sr : { 48000.0, 192000.0 })
    {
        Rig r (sr, p, f);
        r.e.getVoice().noteOn (36, 1.0f);
        const auto t0 = std::chrono::steady_clock::now();
        r.runSeconds (10.0);
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("INFO  CPU heaviest patch at %.0f kHz: %.2f %% of one core\n", sr / 1000, 100.0 * sec / 10.0);
    }
}

int main()
{
   #if defined (__SSE__) || defined (_M_X64)
    _mm_setcsr (_mm_getcsr() | 0x8040);   // flush denormals to zero, as juce::ScopedNoDenormals does in the plugin
   #endif
    testOversampler();
    testTuning();
    testGlide();
    testClicks();
    testSwitchClicks();
    testAliasing();
    testNaN();
    testBlockSizes();
    testSampleRateLevel();
    testMonoSub();
    testCpu();
    std::printf (failures == 0 ? "ALL PASSED\n" : "%d FAILED\n", failures);
    return failures;
}
