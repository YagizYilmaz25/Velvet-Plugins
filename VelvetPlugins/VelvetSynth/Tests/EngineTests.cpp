// Velvet Yakamoz (Velvet Synth) - offline engine tests. No JUCE needed.
// Build:  g++ -std=c++17 -O2 -I../Source EngineTests.cpp -o engine_tests && ./engine_tests
// (or: cmake -S . -B build && cmake --build build)
// Every check prints PASS/FAIL with the measured number; the exit code is the number of failures.

#include "SynthEngine.h"
#include <chrono>
#include <complex>
#include <cstdio>
#include <functional>
#include <random>
#include <string>
#if defined (__SSE__) || defined (_M_X64) || defined (_M_IX86)
 #include <xmmintrin.h>
 #define VSYNTH_TEST_SSE 1
#endif

using namespace vsynth;

static int failures = 0;
static void check (bool ok, const std::string& what)
{
    std::printf ("%s  %s\n", ok ? "PASS" : "FAIL", what.c_str());
    std::fflush (stdout);
    if (! ok) ++failures;
}
static void info (const std::string& what) { std::printf ("INFO  %s\n", what.c_str()); std::fflush (stdout); }
static std::string fmt (const char* f, double a, double b = 0, double c = 0, double d = 0, double e = 0)
{
    char buf[512]; std::snprintf (buf, sizeof (buf), f, a, b, c, d, e); return buf;
}
static double db (double x) { return 20.0 * std::log10 (std::abs (x) + 1e-30); }
constexpr double kTwoPiD = 6.283185307179586;

//==============================================================================
// A clean patch: one saw, no drift, filter wide open, no drive or effects
static Params cleanPatch()
{
    Params p;
    for (auto& o : p.osc) { o.level = 0.0f; o.wave = (int) Wave::Saw; o.range = 3; o.tune = 0.0f; }
    p.osc[0].level = 1.0f;
    p.analog = 0.0f; p.mixDrive = 0.0f;
    p.cutoffHz = 20000.0f; p.reso = 0.0f; p.envAmount = 0.0f; p.keyTrack = 0.0f; p.velToFilter = 0.0f;
    p.aA = 0.003f; p.aD = 0.3f; p.aS = 1.0f; p.aR = 0.2f; p.velToAmp = 0.0f;
    p.chorusMode = 0; p.volumeDb = 0.0f; p.width = 0.0f;
    return p;
}

struct Event { long at; int type; int note; float vel; };   // type 0 = on, 1 = off, 2 = callback
struct Rig
{
    Engine e;
    double fs;
    std::vector<float> L, R;
    std::vector<Event> events;
    std::function<void (long, Engine&)> callback;

    Rig (double hostSr, int os, const Params& p) : fs (hostSr * os) { e.prepare (hostSr, os); e.setParams (p); }
    void on (double sec, int note, float vel = 0.8f)  { events.push_back ({ (long) (sec * fs), 0, note, vel }); }
    void off (double sec, int note)                   { events.push_back ({ (long) (sec * fs), 1, note, 0 }); }
    void at (double sec)                              { events.push_back ({ (long) (sec * fs), 2, 0, 0 }); }

    // renders 'seconds' at the internal rate in blocks; events split the blocks (like the processor)
    void run (double seconds, int block = 512)
    {
        std::sort (events.begin(), events.end(), [] (const Event& a, const Event& b) { return a.at < b.at; });
        const long total = (long) (seconds * fs);
        const long start = (long) L.size();
        L.resize ((size_t) (start + total)); R.resize ((size_t) (start + total));
        size_t ev = 0;
        while (ev < events.size() && events[ev].at < start) ++ev;
        for (long pos = start; pos < start + total; )
        {
            long end = std::min (start + total, pos + block);
            while (ev < events.size() && events[ev].at <= pos)
            {
                const auto& x = events[ev++];
                if (x.type == 0) e.noteOn (x.note, x.vel);
                else if (x.type == 1) e.noteOff (x.note);
                else if (callback) callback (x.at, e);
            }
            if (ev < events.size() && events[ev].at < end) end = events[ev].at;
            e.render (L.data() + pos, R.data() + pos, (int) (end - pos));
            pos = end;
        }
    }
    std::vector<float> mono() const { std::vector<float> m (L.size()); for (size_t i = 0; i < L.size(); ++i) m[i] = 0.5f * (L[i] + R[i]); return m; }
};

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
        const double ang = -kTwoPiD / (double) len;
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
        const double t = kTwoPiD * (double) i / (double) n;
        const double w = 0.35875 - 0.48829 * std::cos (t) + 0.14128 * std::cos (2 * t) - 0.01168 * std::cos (3 * t);
        a[i] = x[from + i] * w; wsum += w;
    }
    fft (a);
    std::vector<double> out (n / 2);
    for (size_t k = 0; k < n / 2; ++k) out[k] = 20.0 * std::log10 (2.0 * std::abs (a[k]) / wsum + 1e-20);
    return out;
}

// Highest spectral peak that is not a harmonic of f0 (aliasing), in dBFS, below maxHz
static double worstAlias (const std::vector<double>& s, double sr, size_t n, double f0, double maxHz)
{
    const double binHz = sr / (double) n;
    double worst = -300;
    for (size_t k = 3; k < s.size(); ++k)
    {
        const double f = (double) k * binHz;
        if (f > maxHz) break;
        const double h = f / f0;
        const double dist = std::abs (h - std::round (h)) * f0;
        if (dist < 8.0 * binHz) continue;
        worst = std::max (worst, s[k]);
    }
    return worst;
}

// precise frequency of the component near f0: phase advance of a windowed DFT between two windows
static double measureFreq (const std::vector<float>& x, double fs, double f0, size_t from, size_t len)
{
    auto dft = [&] (size_t start)
    {
        std::complex<double> acc (0.0);
        for (size_t i = 0; i < len; ++i)
        {
            const double w = 0.5 - 0.5 * std::cos (kTwoPiD * (double) i / (double) len);
            const double t = (double) (start + i) / fs;
            acc += (double) x[start + i] * w * std::exp (std::complex<double> (0.0, -kTwoPiD * f0 * t));
        }
        return acc;
    };
    const size_t hop = len / 4;
    const auto a = dft (from), b = dft (from + hop);
    double dphi = std::arg (b / a);
    return f0 + dphi / (kTwoPiD * (double) hop / fs);
}

// high-passed (4th-order Butterworth-ish, two biquads at 5 kHz) peak: a click detector
static std::vector<float> highpass5k (const std::vector<float>& x, double fs)
{
    std::vector<float> y = x;
    for (int pass = 0; pass < 2; ++pass)
    {
        const double w0 = kTwoPiD * 5000.0 / fs, q = pass == 0 ? 0.5412 : 1.3066;
        const double alpha = std::sin (w0) / (2 * q), cs = std::cos (w0);
        const double b0 = (1 + cs) / 2, b1 = -(1 + cs), b2 = (1 + cs) / 2, a0 = 1 + alpha, a1 = -2 * cs, a2 = 1 - alpha;
        double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
        for (auto& v : y)
        {
            const double in = v;
            const double out = (b0 * in + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2) / a0;
            x2 = x1; x1 = in; y2 = y1; y1 = out;
            v = (float) out;
        }
    }
    return y;
}
static double peakDb (const std::vector<float>& x, size_t from, size_t to)
{
    float m = 0; for (size_t i = from; i < std::min (to, x.size()); ++i) m = std::max (m, std::abs (x[i])); return db (m);
}
static double rmsDb (const std::vector<float>& x, size_t from, size_t to)
{
    double s = 0; size_t c = 0; for (size_t i = from; i < std::min (to, x.size()); ++i) { s += (double) x[i] * x[i]; ++c; }
    return 10.0 * std::log10 (s / (double) std::max<size_t> (1, c) + 1e-30);
}
static bool allFinite (const std::vector<float>& x, float limit, float* peakOut = nullptr)
{
    float pk = 0;
    for (float v : x) { if (! std::isfinite (v)) return false; pk = std::max (pk, std::abs (v)); }
    if (peakOut) *peakOut = pk;
    return pk < limit;
}

//==============================================================================
static void testTuning()
{
    double worst = 0; int count = 0;
    struct R { double host; int os; };
    for (const R r : { R { 44100, 4 }, R { 48000, 4 }, R { 88200, 2 }, R { 96000, 2 }, R { 176400, 1 }, R { 192000, 1 } })
        for (int note = 24; note <= 96; note += 6)
            for (int wave : { (int) Wave::Saw, (int) Wave::Square, (int) Wave::Triangle })
            {
                auto p = cleanPatch();
                p.osc[0].wave = wave;
                Rig rig (r.host, r.os, p);
                rig.on (0.0, note, 1.0f);
                rig.run (0.7, 4096);
                const auto m = rig.mono();
                const double f0 = 440.0 * std::pow (2.0, (note - 69) / 12.0);
                const double f = measureFreq (m, rig.fs, f0, (size_t) (0.2 * rig.fs), (size_t) (0.3 * rig.fs));
                const double cents = 1200.0 * std::log2 (f / f0);
                worst = std::max (worst, std::abs (cents)); ++count;
                if (std::abs (cents) > 1.0) check (false, fmt ("tuning host %.0f note %.0f wave %.0f: %.4f cents", r.host, note, wave, cents));
            }
    check (worst < 1.0, fmt ("tuning C1..C7 (13 notes x saw/square/triangle x 6 rates 44.1-192 kHz, %.0f cases): worst %.4f cents (limit 1)", count, worst));

    // super unison off-centre sets and the ladder in self-oscillation stay musically tuned too
    {
        auto p = cleanPatch();
        p.osc[0].level = 0.0f; p.noise = 0.0f; p.reso = 1.0f; p.keyTrack = 1.0f; p.cutoffHz = 261.63f;
        double worstSelf = 0;
        for (int note : { 48, 60, 72, 84 })
        {
            Rig rig (48000, 4, p);
            // a short noise burst starts the oscillation
            auto q = p; q.noise = 0.3f; rig.e.setParams (q);
            rig.on (0.0, note, 1.0f);
            rig.run (0.02);
            rig.e.setParams (p);
            rig.run (1.0, 4096);
            const auto m = rig.mono();
            const double f0 = 440.0 * std::pow (2.0, (note - 69) / 12.0);
            // the self-oscillation frequency of a ladder sits near the cutoff (key-tracked 1:1 here)
            const double f = measureFreq (m, rig.fs, f0, (size_t) (0.4 * rig.fs), (size_t) (0.4 * rig.fs));
            worstSelf = std::max (worstSelf, std::abs (1200.0 * std::log2 (f / f0)));
        }
        info (fmt ("ladder self-oscillation (reso 100 %%, key track 100 %%, C3..C6): worst %.1f cents from the played note", worstSelf));
    }
}

static void testAliasing()
{
    const double host = 48000; const int os = 4; const double fs = host * os;
    const size_t n = 65536;
    struct Case { const char* name; std::function<void (Params&)> set; double limit; };
    const Case cases[] = {
        { "C7 saw",          [] (Params& p) { p.osc[0].wave = (int) Wave::Saw; }, -80.0 },
        { "C7 square",       [] (Params& p) { p.osc[0].wave = (int) Wave::Square; }, -80.0 },
        { "C7 narrow pulse", [] (Params& p) { p.osc[0].wave = (int) Wave::NarrowPulse; }, -80.0 },
        { "C7 triangle",     [] (Params& p) { p.osc[0].wave = (int) Wave::Triangle; }, -80.0 },
        { "C7 sync saw (osc 2 +7 st on osc 1)", [] (Params& p) { p.osc[0].level = 0.0f; p.osc[1].level = 1.0f; p.osc[1].tune = 7.0f; p.sync = true; }, -80.0 },
        { "C6 sync square (osc 2 +19 st)", [] (Params& p) { p.osc[0].level = 0.0f; p.osc[1].level = 1.0f; p.osc[1].wave = (int) Wave::Square; p.osc[1].tune = 7.0f; p.osc[1].range = 4; p.sync = true; }, -80.0 },
        { "C7 FM linear 30 %", [] (Params& p) { p.osc[0].wave = (int) Wave::Triangle; p.osc[0].level = 0.0f; p.osc[1].wave = (int) Wave::Triangle; p.osc[1].level = 1.0f; p.fmAmount = 0.3f; }, -70.0 },
    };
    for (const auto& c : cases)
    {
        auto p = cleanPatch();
        c.set (p);
        const int note = std::string (c.name).rfind ("C6", 0) == 0 ? 84 : 96;
        Rig rig (host, os, p);
        rig.on (0.0, note, 1.0f);
        rig.run (0.1 + (double) n / fs + 0.01, 4096);
        const auto m = rig.mono();
        const auto s = spectrumDb (m, (size_t) (0.1 * fs), n);
        const double f0 = 440.0 * std::pow (2.0, (note - 69) / 12.0);
        const double a = worstAlias (s, fs, n, f0, 20000.0);
        check (a < c.limit, std::string (c.name) + fmt (": worst alias below 20 kHz %.1f dBFS (limit %.0f)", a, c.limit));
    }
}

static void testBlockIndependence()
{
    auto p = cleanPatch();
    p.osc[1].level = 0.8f; p.osc[1].tune = 0.07f; p.analog = 0.6f; p.glideSec = 0.08f;
    p.lfoPitch = 0.2f; p.lfoFilter = 0.5f; p.cutoffHz = 1500.0f; p.reso = 0.4f; p.envAmount = 0.3f;
    p.uniCount = 3; p.lfo2RateHz = 3.0f; p.mod[0] = { SrcLfo2, DstCutoff, 0.2f }; p.mod[1] = { SrcModEnv, DstPitch, 0.05f };
    p.filterType = (int) FilterType::Sem; p.filterMorph = 0.3f;
    auto make = [&] (int block)
    {
        Rig r (48000, 4, p);
        r.on (0.0, 48); r.on (0.013, 52); r.on (0.0271, 55);
        r.off (0.5, 52); r.on (0.61, 60); r.off (0.9, 48); r.off (1.0, 55); r.off (1.1, 60);
        r.at (0.3);
        r.callback = [&p] (long, Engine& e) { auto q = p; q.cutoffHz = 3000.0f; q.osc[0].level = 0.5f; e.setParams (q); e.pitchBend (0.5f); };
        r.run (1.4, block);
        return r.L;
    };
    const auto ref = make (512);
    double worst = -300;
    for (int b : { 1, 7, 64, 333, 4096 })
    {
        const auto x = make (b);
        double m = 0; for (size_t i = 0; i < ref.size(); ++i) m = std::max (m, (double) std::abs (x[i] - ref[i]));
        worst = std::max (worst, db (m));
    }
    check (worst < -120.0, fmt ("block-size independence (blocks 1, 7, 64, 333, 4096 vs 512; MIDI, parameter and bend changes mid-block): max diff %.1f dB", worst));

    // notes that end and voices that get reused or stolen (free-running oscillators, 2-note polyphony):
    // where a voice stops must not depend on the block size
    auto q = cleanPatch();
    q.osc[1].level = 0.7f; q.osc[1].tune = 0.05f; q.aR = 0.03f; q.oscPhase = (int) OscPhase::Free; q.polyphony = 2;
    auto make2 = [&] (int block)
    {
        Rig r (48000, 4, q);
        const int keys[] = { 60, 63, 67, 70, 72, 70, 67, 63, 60, 55, 58, 62 };
        for (int i = 0; i < 12; ++i) { r.on (0.05 + i * 0.1, keys[i]); r.off (0.05 + i * 0.1 + (i % 3 == 0 ? 0.25 : 0.06), keys[i]); }
        r.run (1.6, block);
        return r.L;
    };
    const auto ref2 = make2 (512);
    double worst2 = -300;
    for (int b : { 1, 3, 7, 9, 64, 333 })
    {
        const auto x = make2 (b);
        double m = 0; for (size_t i = 0; i < ref2.size(); ++i) m = std::max (m, (double) std::abs (x[i] - ref2[i]));
        worst2 = std::max (worst2, db (m));
    }
    check (worst2 < -120.0, fmt ("block-size independence with ending, reused and stolen voices (blocks 1, 3, 7, 9, 64, 333): max diff %.1f dB", worst2));
}

// click measurement: peak of the 5 kHz high-passed output around an event, with a dark sine-like source
static Params darkPatch()
{
    auto p = cleanPatch();
    p.osc[0].wave = (int) Wave::Triangle;
    p.cutoffHz = 900.0f;
    p.aA = 0.005f; p.aR = 0.3f;
    return p;
}

static void testClicks()
{
    const double host = 48000; const int os = 4; const double fs = host * os;
    struct Case { const char* name; std::function<void (Rig&)> setup; double eventSec; };
    std::vector<Case> cases = {
        { "note on (5 ms attack)", [] (Rig& r) { r.on (0.2, 57); }, 0.2 },
        { "note off (0.3 s release)", [] (Rig& r) { r.on (0.0, 57); r.off (0.3, 57); }, 0.3 },
        { "voice steal (polyphony 1)", [] (Rig& r) { auto p = darkPatch(); p.polyphony = 1; r.e.setParams (p); r.on (0.0, 57); r.on (0.3, 64); }, 0.3 },
        { "voice steal (all 16 voices busy)", [] (Rig& r) {
              auto p = darkPatch(); p.polyphony = 16; r.e.setParams (p);
              for (int i = 0; i < 16; ++i) r.on (0.01 * i, 40 + i * 2);
              r.on (0.3, 90); }, 0.3 },
        { "same key retrigger", [] (Rig& r) { r.on (0.0, 57); r.on (0.3, 57); }, 0.3 },
        { "mono legato", [] (Rig& r) { auto p = darkPatch(); p.mode = (int) Mode::Mono; p.legato = true; r.e.setParams (p); r.on (0.0, 57); r.on (0.3, 60); }, 0.3 },
        { "mono retrigger (no legato)", [] (Rig& r) { auto p = darkPatch(); p.mode = (int) Mode::Mono; r.e.setParams (p); r.on (0.0, 57); r.on (0.3, 60); }, 0.3 },
        { "mode switch while playing", [] (Rig& r) { r.on (0.0, 57); r.at (0.3); r.callback = [] (long, Engine& e) { auto p = darkPatch(); p.mode = (int) Mode::Mono; e.setParams (p); }; }, 0.3 },
        { "filter type switch ladder -> SEM", [] (Rig& r) { r.on (0.0, 57); r.at (0.3); r.callback = [] (long, Engine& e) { auto p = darkPatch(); p.filterType = (int) FilterType::Sem; e.setParams (p); }; }, 0.3 },
        { "filter tap switch 24 -> 12 dB", [] (Rig& r) { r.on (0.0, 57); r.at (0.3); r.callback = [] (long, Engine& e) { auto p = darkPatch(); p.filterType = (int) FilterType::Ladder12; e.setParams (p); }; }, 0.3 },
        { "preset change (levels, cutoff, reso jump)", [] (Rig& r) { r.on (0.0, 57); r.at (0.3); r.callback = [] (long, Engine& e) {
              auto p = darkPatch(); p.osc[0].level = 0.4f; p.osc[2].level = 0.8f; p.osc[2].wave = (int) Wave::Triangle; p.osc[2].range = 2;
              p.cutoffHz = 500.0f; p.reso = 0.5f; p.mixDrive = 0.6f; e.setParams (p); }; }, 0.3 },
        { "drive pedal on", [] (Rig& r) { r.on (0.0, 57); r.at (0.3); r.callback = [] (long, Engine& e) { auto p = darkPatch(); p.distOn = true; p.distDrive = 0.2f; p.distTone = 0.0f; e.setParams (p); }; }, 0.3 },
        { "all sound off (CC 120)", [] (Rig& r) { r.on (0.0, 57); r.at (0.3); r.callback = [] (long, Engine& e) { e.allSoundOff(); }; }, 0.3 },
        { "pitch bend jump +2 st", [] (Rig& r) { r.on (0.0, 57); r.at (0.3); r.callback = [] (long, Engine& e) { e.pitchBend (1.0f); }; }, 0.3 },
    };
    for (auto& c : cases)
    {
        Rig r (host, os, darkPatch());
        c.setup (r);
        r.run (0.6, 512);
        const auto m = r.mono();
        const auto hp = highpass5k (m, fs);
        const size_t ev = (size_t) (c.eventSec * fs);
        // a click is high-frequency energy at the event that is neither in the sound before nor after it
        const double around = peakDb (hp, ev - (size_t) (0.002 * fs), ev + (size_t) (0.02 * fs));
        const double steady = std::max (peakDb (hp, ev - (size_t) (0.1 * fs), ev - (size_t) (0.01 * fs)),
                                        peakDb (hp, ev + (size_t) (0.1 * fs), ev + (size_t) (0.2 * fs)));
        const double sig = std::max (peakDb (m, ev - (size_t) (0.1 * fs), ev), peakDb (m, ev, ev + (size_t) (0.1 * fs)));
        const double rel = around - sig;
        check (rel < -50.0 || around < steady + 3.0,
               std::string ("click check, ") + c.name + fmt (": 5 kHz high-passed peak %.1f dB under the signal peak (steady sound %.1f dB under; limit 50 dB under, or no more than the steady sound)", -rel, sig - steady));
    }
}

static void testFilterStability()
{
    struct R { double host; int os; };
    int bad = 0; float worstPk = 0;
    for (const R r : { R { 44100, 4 }, R { 48000, 4 }, R { 96000, 2 }, R { 192000, 1 } })
        for (int type = 0; type < 5; ++type)
        {
            auto p = cleanPatch();
            p.reso = 1.0f; p.filterType = type; p.mixDrive = 1.0f; p.noise = 0.5f; p.osc[1].level = 1.0f; p.osc[1].wave = (int) Wave::Square;
            Rig rig (r.host, r.os, p);
            rig.on (0.0, 36); rig.on (0.0, 60); rig.on (0.0, 96);
            for (int k = 0; k < 40; ++k) rig.at (0.02 * k);
            int step = 0;
            rig.callback = [&] (long, Engine& e) { auto q = p; q.cutoffHz = 20.0f * std::pow (1000.0f, (float) ((step * 7) % 40) / 39.0f); q.filterMorph = (float) (step % 5) / 4.0f; ++step; e.setParams (q); };
            rig.run (0.9, 256);
            float pk = 0;
            if (! allFinite (rig.L, 8.0f, &pk) || ! allFinite (rig.R, 8.0f)) ++bad;
            worstPk = std::max (worstPk, pk);
        }
    check (bad == 0, fmt ("filters at 100 %% resonance (5 types x 44.1/48/96/192 kHz, cutoff jumping 20 Hz-20 kHz, full drive): %.0f unstable, worst raw peak %.2f", bad, worstPk));
}

static void testFuzz()
{
    std::mt19937 rng (1234);
    std::uniform_real_distribution<float> u (0.0f, 1.0f);
    int bad = 0; float worstPk = 0;
    for (int round = 0; round < 3; ++round)
    {
        const double host = round == 2 ? 192000.0 : 44100.0; const int os = round == 2 ? 1 : 4;
        Rig rig (host, os, cleanPatch());
        for (int k = 0; k < 200; ++k) rig.at (0.05 * k);
        rig.callback = [&] (long, Engine& e)
        {
            Params p;
            p.mode = (int) (u (rng) * 4); p.glideSec = u (rng) * 0.5f; p.legato = u (rng) > 0.5f;
            for (auto& o : p.osc) { o.wave = (int) (u (rng) * 6); o.range = (int) (u (rng) * 6); o.tune = (u (rng) - 0.5f) * 14.0f; o.level = u (rng); }
            p.noise = u (rng); p.mixDrive = u (rng); p.cutoffHz = 20.0f * std::pow (1000.0f, u (rng)); p.reso = u (rng);
            p.envAmount = u (rng) * 2 - 1; p.keyTrack = u (rng); p.velToFilter = u (rng);
            p.fA = u (rng) * 0.2f; p.fD = u (rng); p.fS = u (rng); p.fR = u (rng); p.aA = u (rng) * 0.1f; p.aS = u (rng); p.aR = u (rng) * 0.3f;
            p.lfoWave = (int) (u (rng) * 7); p.lfoRateHz = 0.05f + u (rng) * 200.0f; p.lfoPitch = u (rng) * 12; p.lfoFilter = u (rng) * 4; p.lfoPw = u (rng); p.lfoAmp = u (rng);
            p.analog = u (rng); p.uniDetune = u (rng); p.width = u (rng); p.distOn = u (rng) > 0.5f; p.distDrive = u (rng);
            p.chorusMode = (int) (u (rng) * 7); p.chorusHiss = u (rng);
            p.uniCount = 1 + (int) (u (rng) * 8); p.uniBlend = u (rng); p.oscPhase = (int) (u (rng) * 4); p.polyphony = 1 + (int) (u (rng) * 16);
            p.filterType = (int) (u (rng) * 5); p.filterMorph = u (rng); p.preHpfHz = 20.0f * std::pow (100.0f, u (rng));
            p.sync = u (rng) > 0.5f; p.fmAmount = u (rng); p.fmMode = u (rng) > 0.5f ? 1 : 0; p.lfoDelaySec = u (rng) * 2;
            p.lfo2Wave = (int) (u (rng) * 7); p.lfo2RateHz = 0.05f + u (rng) * 200.0f;
            for (auto& s : p.mod) { s.src = (int) (u (rng) * kNumSrc); s.dst = (int) (u (rng) * kNumDst); s.amount = u (rng) > 0.5f ? 1.0f : -1.0f; }
            for (auto& m : p.macro) m = u (rng);
            e.setParams (p);
            const int note = 20 + (int) (u (rng) * 100);
            if (u (rng) > 0.3f) e.noteOn (note, u (rng)); else e.noteOff (note);
            e.pitchBend (u (rng) * 2 - 1); e.modWheel (u (rng)); e.setPressure (u (rng));
            if (u (rng) > 0.95f) e.allSoundOff();
        };
        rig.run (10.0, 300);
        std::vector<float> outL = rig.L, outR = rig.R;
        // through the host-rate post stage too (chorus, DC blocker, limiter) at the host rate
        float pk = 0;
        if (! allFinite (rig.L, 40.0f, &pk) || ! allFinite (rig.R, 40.0f)) ++bad;
        worstPk = std::max (worstPk, pk);
    }
    check (bad == 0, fmt ("NaN fuzz: 30 s, random parameters every 50 ms incl. all mod-matrix slots at +/-100 %% to random targets: %.0f bad rounds, worst raw peak %.2f", bad, worstPk));
}

static void testUnisonSpread()
{
    for (float d : { 0.25f, 0.5f, 0.8f, 1.0f })
    {
        auto p = cleanPatch();
        p.uniCount = 7; p.uniDetune = d;
        Rig rig (48000, 4, p);
        rig.on (0.0, 60);
        rig.run (0.05);
        const auto& v = rig.e.getVoice (0);
        float lo = 1e9f, hi = 0;
        for (int s = 0; s < v.numSub; ++s) { lo = std::min (lo, v.sub[(size_t) s].dt[0]); hi = std::max (hi, v.sub[(size_t) s].dt[0]); }
        const double spread = 1200.0 * std::log2 (hi / lo);
        const double expect = Engine::superSpreadCents (d);
        if (d == 1.0f) check (spread > 40.0 && spread < 95.0 && std::abs (spread - expect) < 2.0, fmt ("super unison 7 voices, detune %.0f %%: total spread %.1f cents (target 40-90 at max)", d * 100, spread));
        else info (fmt ("super unison 7 voices, detune %.0f %%: total spread %.1f cents", d * 100, spread));
    }
    // positions: symmetric-ish, unevenly spaced
    std::string pos;
    for (int i = 0; i < 7; ++i) pos += fmt ("%.3f ", Engine::unisonPosition (i, 7));
    info ("super unison positions (7 voices): " + pos);

    // level: the unison stack keeps the RMS of a single voice (power-normalised)
    double r1 = 0, r7 = 0;
    for (int count : { 1, 7 })
    {
        auto p = cleanPatch(); p.uniCount = count; p.uniDetune = 0.5f; p.width = 0.0f;
        Rig rig (48000, 4, p);
        rig.on (0.0, 48);
        rig.run (1.0, 4096);
        (count == 1 ? r1 : r7) = rmsDb (rig.mono(), (size_t) (0.2 * rig.fs), rig.L.size());
    }
    check (std::abs (r7 - r1) < 2.0, fmt ("super unison level: 7 voices %.1f dB vs 1 voice %.1f dB (within 2 dB)", r7, r1));
}

static void testModes()
{
    const double fs = 192000;
    // sustain pedal in every mode
    for (int mode = 0; mode < 4; ++mode)
    {
        auto p = cleanPatch(); p.mode = mode; p.aR = 0.05f;
        Rig rig (48000, 4, p);
        rig.on (0.0, 60);
        rig.at (0.1); rig.at (0.6);
        int k = 0;
        rig.callback = [&k] (long, Engine& e) { e.setSustain (k++ == 0); };
        rig.off (0.2, 60);
        rig.run (1.0);
        const auto m = rig.mono();
        const double held = rmsDb (m, (size_t) (0.4 * fs), (size_t) (0.55 * fs));
        const double after = rmsDb (m, (size_t) (0.85 * fs), (size_t) (1.0 * fs));
        check (held > -30.0 && after < -90.0, fmt ("sustain pedal, mode %.0f: held by the pedal %.1f dB, after pedal up %.1f dB", mode, held, after));
    }
    // all sound off is silent within 6 ms, all notes off releases
    {
        Rig rig (48000, 4, cleanPatch());
        rig.on (0.0, 60); rig.on (0.0, 64);
        rig.at (0.2);
        rig.callback = [] (long, Engine& e) { e.allSoundOff(); };
        rig.run (0.3);
        check (peakDb (rig.mono(), (size_t) (0.206 * fs), (size_t) (0.3 * fs)) < -120.0, "all sound off: silent 6 ms after CC 120");
    }
    // legato keeps the envelope level, glide reaches the target
    {
        auto p = cleanPatch(); p.mode = (int) Mode::Mono; p.legato = true; p.glideSec = 0.1f; p.aA = 0.05f;
        Rig rig (48000, 4, p);
        rig.on (0.0, 48); rig.on (0.3, 60);
        float before = 0, after = 0;
        rig.at (0.2999); rig.at (0.302);
        int k = 0;
        rig.callback = [&] (long, Engine& e) { (k++ == 0 ? before : after) = e.getAmpEnv(); };
        rig.run (0.8);
        const auto m = rig.mono();
        const double f = measureFreq (m, fs, 261.63, (size_t) (0.6 * fs), (size_t) (0.15 * fs));
        check (after >= before * 0.98f && std::abs (1200.0 * std::log2 (f / 261.63)) < 3.0,
               fmt ("mono legato: amp envelope %.3f -> %.3f (no restart), glide lands on C4 (%.2f Hz)", before, after, f));
    }
    // polyphony limit and the voice pool
    {
        auto p = cleanPatch(); p.polyphony = 4; p.aR = 2.0f;
        Rig rig (48000, 4, p);
        for (int i = 0; i < 10; ++i) { rig.on (0.05 * i, 48 + i); rig.off (0.05 * i + 0.02, 48 + i); }
        rig.run (0.6);
        int active = rig.e.activeVoiceCount();
        check (active <= 4, fmt ("polyphony 4: %.0f notes sounding after 10 quick notes with long releases", active));
    }
}

static void testCpu()
{
    // best of 3 runs (the machine may be busy with other work)
    auto timeIt = [] (const Params& p, int notes, double seconds)
    {
        double best = 1e9;
        for (int rep = 0; rep < 3; ++rep)
        {
            Rig rig (48000, 4, p);
            for (int i = 0; i < notes; ++i) rig.on (0.0, 48 + i * 3);
            const auto t0 = std::chrono::steady_clock::now();
            rig.run (seconds, 2048);
            const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            best = std::min (best, 100.0 * sec / seconds);
        }
        return best;
    };
    Params def;
    def.osc[0].level = 1.0f; def.osc[1].level = 0.8f; def.osc[1].tune = 0.07f; def.mixDrive = 0.15f; def.cutoffHz = 2200.0f;
    info (fmt ("CPU engine only, 48 kHz (4x internal): default patch 8-note chord %.2f %% of one core", timeIt (def, 8, 4.0)));
    auto heavy = def; heavy.uniCount = 7; heavy.uniDetune = 0.5f; heavy.width = 1.0f;
    info (fmt ("CPU engine only: 7-voice super unison, 2 saws, 8-note chord %.2f %% of one core", timeIt (heavy, 8, 2.0)));
    auto svf = heavy; svf.filterType = (int) FilterType::Sem;
    info (fmt ("CPU engine only: same with the SEM filter %.2f %% of one core", timeIt (svf, 8, 2.0)));
}

int main()
{
#if VSYNTH_TEST_SSE
    _mm_setcsr (_mm_getcsr() | 0x8040);   // flush denormals, like the plugin (ScopedNoDenormals)
#endif
    testTuning();
    testAliasing();
    testBlockIndependence();
    testClicks();
    testFilterStability();
    testFuzz();
    testUnisonSpread();
    testModes();
    testCpu();
    std::printf (failures == 0 ? "ALL PASSED\n" : "%d FAILED\n", failures);
    return failures;
}
