#pragma once

// Velvet Sedef (formerly Velvet Piano) – sample library + playback engine
//
// Library: manifest.json + 16-bit FLAC files (built by tools/build_piano_data.py from
// Salamander Grand V3 [CC-BY 3.0] and Upright Piano KW [CC0]). Loaded on a background
// thread, shared by every plugin instance, kept in RAM as int16.
//
// Modes: GRAND   – Yamaha C5 grand, 10 velocity layers crossfaded
//        UPRIGHT – Kawai upright, 2 layers
//        SOFT    – grand played through a felt model (velocity-dependent low-pass, softer
//                  attack, longer release, narrower image)
//        LO-FI   – upright through tape / vinyl ageing (wow, flutter, saturation, band-limit,
//                  crackle, hiss)
// Piano behaviour: damper release per register, top 19 keys undamped, continuous (half) sustain
// pedal with pedal noises, sostenuto (CC66), una corda (CC67), expression (CC11), key-release
// noises, release string resonances, an 88-string sympathetic resonance bank, stretch tuning,
// velocity curves, player / audience perspective, lid, re-strike crossfade, 128 voices with
// click-free stealing, smoothed parameters.

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <array>
#include <atomic>
#include <cmath>
#include <map>
#include <memory>
#include <vector>

namespace pn
{

constexpr int kVoices = 96;
constexpr int kMaxLayers = 16;

//==============================================================================
struct Region
{
    int key = 60, lokey = 60, hikey = 60, layer = 0;
    float vel = 64.0f, tune = 0.0f, gain = 1.0f;   // gain: loudness correction so layers rise evenly
    float slopeDb = 0.25f;                         // dB per velocity step of this key (from the fit)
    double sampleRate = 48000.0;
    std::vector<int16_t> data;   // interleaved stereo
    int frames = 0;
};

struct SampleSet
{
    juce::String name, source;
    std::vector<Region> regions;
    int layers = 1;
    std::array<std::array<int, 128>, kMaxLayers> map {};   // [layer][key] -> region index, -1 none
    std::array<float, kMaxLayers> layerVel {};
    std::array<int, 128> release {};                        // key -> index into extras, -1 none
    std::array<int, 128> resLoud {}, resSoft {};            // key -> release string resonance (extras), -1 none
    std::vector<Region> extras;                             // release + pedal noises + string resonances
    std::vector<int> pedalDown, pedalUp;
};

//==============================================================================
// Shared, lazily loaded library. Set 0 = grand, 1 = upright.
class Library : private juce::Thread
{
public:
    Library() : juce::Thread ("Velvet Piano loader") {}
    ~Library() override { stopThread (10000); }

    static juce::File defaultDataDir()
    {
        if (auto* env = std::getenv ("VELVET_PIANO_DATA")) return juce::File (juce::String (env));
        return juce::File::getSpecialLocation (juce::File::commonApplicationDataDirectory)
                   .getChildFile ("Velvet Audio").getChildFile ("Velvet Piano");
    }

    // Ask for a set; loads in the background the first time.
    void request (int set)
    {
        set = juce::jlimit (0, 1, set);
        if (state[(size_t) set].load() == 0)
        {
            int expected = 0;
            if (state[(size_t) set].compare_exchange_strong (expected, 1))
            {
                const juce::ScopedLock sl (queueLock);
                queue.push_back (set);
                if (! isThreadRunning()) startThread();
                else notify();
            }
        }
    }

    bool isReady (int set) const { return state[(size_t) juce::jlimit (0, 1, set)].load (std::memory_order_acquire) == 2; }
    bool isLoading (int set) const { return state[(size_t) juce::jlimit (0, 1, set)].load() == 1; }
    float progress (int set) const { return prog[(size_t) juce::jlimit (0, 1, set)].load(); }
    juce::String error() const { const juce::ScopedLock sl (queueLock); return lastError; }
    const SampleSet& get (int set) const { return sets[(size_t) juce::jlimit (0, 1, set)]; }
    juce::File dataDir() const { return defaultDataDir(); }

private:
    void run() override
    {
        while (! threadShouldExit())
        {
            int set = -1;
            {
                const juce::ScopedLock sl (queueLock);
                if (! queue.empty()) { set = queue.front(); queue.erase (queue.begin()); }
            }
            if (set < 0) { wait (500); continue; }
            const bool ok = load (set);
            state[(size_t) set].store (ok ? 2 : 3, std::memory_order_release);
        }
    }

    bool load (int setIndex)
    {
        const auto dir = defaultDataDir();
        const auto manifestFile = dir.getChildFile ("manifest.json");
        auto fail = [this] (const juce::String& e) { const juce::ScopedLock sl (queueLock); lastError = e; return false; };
        if (! manifestFile.existsAsFile()) return fail ("Piano samples not found in " + dir.getFullPathName() + " - run the Velvet installer.");

        const auto json = juce::JSON::parse (manifestFile);
        const auto* setObj = json.getProperty ("sets", {}).getProperty (setIndex == 0 ? "grand" : "upright", {}).getDynamicObject();
        if (setObj == nullptr) return fail ("manifest.json is damaged");

        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        SampleSet s;
        s.name = setObj->getProperty ("name").toString();
        s.source = setObj->getProperty ("source").toString();
        s.layers = juce::jlimit (1, kMaxLayers, (int) setObj->getProperty ("layers"));
        for (auto& row : s.map) row.fill (-1);
        s.release.fill (-1); s.resLoud.fill (-1); s.resSoft.fill (-1);

        auto readRegion = [&] (const juce::File& f, Region& r) -> bool
        {
            std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (f));
            if (rd == nullptr) return false;
            const int n = (int) rd->lengthInSamples;
            juce::AudioBuffer<float> b (2, n);
            rd->read (&b, 0, n, 0, true, true);
            if (rd->numChannels == 1) b.copyFrom (1, 0, b, 0, 0, n);
            r.sampleRate = rd->sampleRate;
            r.frames = n;
            r.data.resize ((size_t) n * 2);
            const float* l = b.getReadPointer (0); const float* rr = b.getReadPointer (1);
            for (int i = 0; i < n; ++i)
            {
                r.data[(size_t) (2 * i)]     = (int16_t) juce::jlimit (-32767.0f, 32767.0f, std::round (l[i] * 32767.0f));
                r.data[(size_t) (2 * i + 1)] = (int16_t) juce::jlimit (-32767.0f, 32767.0f, std::round (rr[i] * 32767.0f));
            }
            return true;
        };

        const auto* regions = setObj->getProperty ("regions").getArray();
        const auto* rels = setObj->getProperty ("releases").getArray();
        const auto* peds = setObj->getProperty ("pedal").getArray();
        const auto* ress = setObj->getProperty ("resonances").getArray();
        const int total = (regions ? regions->size() : 0) + (rels ? rels->size() : 0) + (peds ? peds->size() : 0) + (ress ? ress->size() : 0);
        int done = 0;
        if (regions != nullptr)
            for (const auto& v : *regions)
            {
                if (threadShouldExit()) return false;
                Region r;
                r.key = (int) v["key"]; r.lokey = (int) v["lokey"]; r.hikey = (int) v["hikey"];
                r.layer = juce::jlimit (0, s.layers - 1, (int) v["layer"]);
                r.vel = (float) (double) v["vel"]; r.tune = (float) (double) v["tune"];
                if (! readRegion (dir.getChildFile (v["file"].toString()), r)) return fail ("Missing sample " + v["file"].toString());
                s.regions.push_back (std::move (r));
                prog[(size_t) setIndex].store ((float) ++done / (float) juce::jmax (1, total));
            }
        if (rels != nullptr)
            for (const auto& v : *rels)
            {
                Region r; r.key = (int) v["key"];
                if (readRegion (dir.getChildFile (v["file"].toString()), r))
                {
                    s.release[(size_t) juce::jlimit (0, 127, r.key)] = (int) s.extras.size();
                    s.extras.push_back (std::move (r));
                }
                prog[(size_t) setIndex].store ((float) ++done / (float) juce::jmax (1, total));
            }
        if (peds != nullptr)
            for (const auto& v : *peds)
            {
                Region r;
                if (readRegion (dir.getChildFile (v["file"].toString()), r))
                {
                    ((bool) v["down"] ? s.pedalDown : s.pedalUp).push_back ((int) s.extras.size());
                    s.extras.push_back (std::move (r));
                }
                prog[(size_t) setIndex].store ((float) ++done / (float) juce::jmax (1, total));
            }

        if (ress != nullptr)
            for (const auto& v : *ress)
            {
                if (threadShouldExit()) return false;
                Region r; r.key = (int) v["key"]; r.lokey = (int) v["lokey"]; r.hikey = (int) v["hikey"];
                if (readRegion (dir.getChildFile (v["file"].toString()), r))
                {
                    auto& m = (bool) v["loud"] ? s.resLoud : s.resSoft;
                    for (int k = juce::jlimit (0, 127, r.lokey); k <= juce::jlimit (0, 127, r.hikey); ++k) m[(size_t) k] = (int) s.extras.size();
                    s.extras.push_back (std::move (r));
                }
                prog[(size_t) setIndex].store ((float) ++done / (float) juce::jmax (1, total));
            }

        // Even dynamics: the recorded layers do not get louder in equal steps (some are even quieter
        // than the layer below). Per key, fit loudness (attack RMS, dB) against layer velocity with a
        // straight line and nudge every layer onto it (max +-4 dB), so a velocity sweep rises smoothly
        // while each layer keeps its own timbre.
        {
            auto attackDb = [] (const Region& r)
            {
                const int n = juce::jmin (r.frames, (int) (0.15 * r.sampleRate));
                double e = 0.0;
                for (int i = 0; i < n * 2; ++i) { const double x = r.data[(size_t) i] / 32768.0; e += x * x; }
                return 10.0 * std::log10 (e / juce::jmax (1, n * 2) + 1.0e-12);
            };
            std::map<int, std::vector<int>> byKey;
            for (int i = 0; i < (int) s.regions.size(); ++i) byKey[s.regions[(size_t) i].key].push_back (i);
            for (auto& [key, idx] : byKey)
            {
                if (idx.size() < 3) continue;
                double sx = 0, sy = 0, sxx = 0, sxy = 0; std::vector<double> db;
                for (int i : idx) { const double x = s.regions[(size_t) i].vel, y = attackDb (s.regions[(size_t) i]); db.push_back (y); sx += x; sy += y; sxx += x * x; sxy += x * y; }
                const double n = (double) idx.size(), den = n * sxx - sx * sx;
                if (std::abs (den) < 1e-9) continue;
                const double b = juce::jmax (0.12, (n * sxy - sx * sy) / den), a = (sy - b * sx) / n;
                for (size_t k = 0; k < idx.size(); ++k)
                {
                    auto& r = s.regions[(size_t) idx[k]];
                    const double target = a + b * r.vel;
                    r.gain = (float) juce::Decibels::decibelsToGain (juce::jlimit (-4.0, 4.0, target - db[k]));
                    r.slopeDb = (float) juce::jlimit (0.05, 0.6, b);
                }
            }
        }

        // key maps per layer, gaps filled from the nearest region of that layer
        std::array<float, kMaxLayers> velSum {}; std::array<int, kMaxLayers> velN {};
        for (int i = 0; i < (int) s.regions.size(); ++i)
        {
            const auto& r = s.regions[(size_t) i];
            for (int k = r.lokey; k <= r.hikey; ++k) s.map[(size_t) r.layer][(size_t) juce::jlimit (0, 127, k)] = i;
            velSum[(size_t) r.layer] += r.vel; ++velN[(size_t) r.layer];
        }
        for (int L = 0; L < s.layers; ++L)
        {
            s.layerVel[(size_t) L] = velN[(size_t) L] > 0 ? velSum[(size_t) L] / (float) velN[(size_t) L] : 64.0f;
            auto& row = s.map[(size_t) L];
            for (int k = 0; k < 128; ++k)
                if (row[(size_t) k] < 0)
                {
                    int best = -1, bestD = 999;
                    for (int j = 0; j < (int) s.regions.size(); ++j)
                        if (s.regions[(size_t) j].layer == L && std::abs (s.regions[(size_t) j].key - k) < bestD)
                        { bestD = std::abs (s.regions[(size_t) j].key - k); best = j; }
                    row[(size_t) k] = best;
                }
        }
        sets[(size_t) setIndex] = std::move (s);
        prog[(size_t) setIndex].store (1.0f);
        return true;
    }

    std::array<SampleSet, 2> sets;
    std::array<std::atomic<int>, 2> state { { 0, 0 } };   // 0 idle, 1 loading, 2 ready, 3 failed
    std::array<std::atomic<float>, 2> prog { { 0.0f, 0.0f } };
    std::vector<int> queue;
    juce::CriticalSection queueLock;
    juce::String lastError;
};

//==============================================================================
struct Params
{
    int   mode = 0;            // 0 Grand, 1 Upright, 2 Soft, 3 Lo-Fi
    float tone = 0.0f;         // -1 dark .. +1 bright
    float dynamics = 0.75f;    // velocity -> loudness range
    float release = 1.0f;      // damper time multiplier
    float mechanics = 1.0f;    // key/pedal noise level
    float width = 1.0f;
    float reverb = 0.25f;
    float felt = 0.6f;         // Soft mode
    float age = 0.5f;          // Lo-Fi mode
    float a4 = 440.0f;
    float outDb = 0.0f;
    // 2.0
    int   velCurve = 0;        // 0 Normal, 1 Light (soft touch), 2 Heavy (hard touch), 3 Fixed
    float stretch = 0.5f;      // 0 equal temperament .. 1 full concert stretch (Railsback)
    float resonance = 0.35f;   // sympathetic string resonance + release string resonance
    int   perspective = 0;     // 0 player, 1 audience (left/right mirrored)
    float lid = 0.5f;          // 0 closed (dark, close) .. 1 fully open (open top, air)
};

inline int setForMode (int mode) { return (mode == 1 || mode == 3) ? 1 : 0; }

// Railsback-style stretch in cents at full strength: ~ -25 ct at A0, ~ 0 in the middle, ~ +30 ct at C8.
inline float stretchCents (int note)
{
    const float x = juce::jlimit (-1.0f, 1.0f, ((float) note - 64.0f) / 44.0f);
    return (x > 0.0f ? 30.0f : 25.0f) * x * x * x;
}

// velocity curves (input 0..1)
inline float shapeVelocity (float v, int curve)
{
    v = juce::jlimit (0.0f, 1.0f, v);
    switch (curve)
    {
        case 1:  return std::pow (v, 0.68f);   // light: soft playing already sounds full
        case 2:  return std::pow (v, 1.45f);   // heavy: you have to dig in
        case 3:  return 0.72f;                 // fixed
        default: return v;
    }
}

//==============================================================================
class Reverb
{
public:
    void prepare (float sampleRate)
    {
        sr = sampleRate;
        for (auto& l : lines) l.assign ((size_t) (0.12f * sr) + 8, 0.0f);
        pre.assign ((size_t) (0.05f * sr) + 4, 0.0f);
        reset();
    }
    void reset() { for (auto& l : lines) std::fill (l.begin(), l.end(), 0.0f); std::fill (pre.begin(), pre.end(), 0.0f); for (auto& p : pos) p = 0; for (auto& d : damp) d = 0; prePos = 0; modPh = 0; }
    void setRoom (float sizeScale, float decaySec, float dampHz)
    {
        static const float base[8] = { 0.0297f, 0.0371f, 0.0411f, 0.0437f, 0.0503f, 0.0571f, 0.0631f, 0.0691f };
        for (int i = 0; i < 8; ++i)
        {
            lens[i] = juce::jlimit (16, (int) lines[(size_t) i].size() - 4, (int) (base[i] * sizeScale * sr));
            g[i] = std::pow (10.0f, -3.0f * (float) lens[i] / (sr * decaySec));
        }
        dampA = std::exp (-juce::MathConstants<float>::twoPi * dampHz / sr);
        preLen = juce::jlimit (1, (int) pre.size() - 2, (int) (0.018f * sizeScale * sr));
    }
    inline void process (float inL, float inR, float& outL, float& outR)
    {
        pre[(size_t) prePos] = 0.5f * (inL + inR);
        const float in = pre[(size_t) ((prePos - preLen + (int) pre.size()) % (int) pre.size())];
        prePos = (prePos + 1) % (int) pre.size();
        modPh += 0.31f / sr; if (modPh >= 1.0f) modPh -= 1.0f;
        float x[8], h[8];
        for (int i = 0; i < 8; ++i)
        {
            const float mod = std::sin (juce::MathConstants<float>::twoPi * (modPh + 0.125f * (float) i)) * 0.0007f * sr;
            const auto& l = lines[(size_t) i]; const int n = (int) l.size();
            float rp = (float) pos[i] - ((float) lens[i] + mod); while (rp < 0) rp += (float) n;
            const int a = (int) rp % n; const float f = rp - std::floor (rp);
            x[i] = h[i] = l[(size_t) a] + (l[(size_t) ((a + 1) % n)] - l[(size_t) a]) * f;
        }
        for (int s = 1; s < 8; s <<= 1)
            for (int i = 0; i < 8; i += 2 * s)
                for (int j = i; j < i + s; ++j) { const float a = h[j], b = h[j + s]; h[j] = a + b; h[j + s] = a - b; }
        for (int i = 0; i < 8; ++i)
        {
            float v = h[i] * 0.35355339f * g[i];
            damp[i] = v + (damp[i] - v) * dampA;
            lines[(size_t) i][(size_t) pos[i]] = damp[i] + in * (i % 2 == 0 ? 0.6f : -0.6f);
            pos[i] = (pos[i] + 1) % (int) lines[(size_t) i].size();
        }
        outL = (x[0] + x[2] + x[4] + x[6]) * 0.45f;
        outR = (x[1] + x[3] + x[5] + x[7]) * 0.45f;
    }
private:
    float sr = 48000.0f;
    std::vector<float> lines[8], pre;
    int pos[8] {}, lens[8] { 1000, 1000, 1000, 1000, 1000, 1000, 1000, 1000 }, prePos = 0, preLen = 100;
    float g[8] {}, damp[8] {}, dampA = 0.3f, modPh = 0.0f;
};

//==============================================================================
// Sympathetic resonance: one tuned string resonator per key (A0..C8). An undamped string (sustain pedal
// down, key held, sostenuto, or one of the top strings without dampers) rings for seconds when the
// other strings excite it; a damped one dies in ~60 ms. This is what makes a pedalled chord "bloom".
class StringBank
{
public:
    static constexpr int kLo = 21, kHi = 108, kN = kHi - kLo + 1;

    void prepare (float sampleRate)
    {
        sr = sampleRate;
        const int maxLen = (int) (sr / 25.0f) + 8;
        for (auto& s : str) { s.buf.assign ((size_t) maxLen, 0.0f); s.w = 0; s.lp = 0.0f; s.g = 0.0f; }
        lpA = std::exp (-juce::MathConstants<float>::twoPi * 5200.0f / sr);
        retune (440.0f, 0.5f);
    }

    void reset() { for (auto& s : str) { std::fill (s.buf.begin(), s.buf.end(), 0.0f); s.lp = 0.0f; } }

    void retune (float a4, float stretch)
    {
        for (int i = 0; i < kN; ++i)
        {
            const int note = kLo + i;
            auto& s = str[(size_t) i];
            const float f = a4 * std::exp2 (((float) note - 69.0f + stretch * stretchCents (note) * 0.01f) / 12.0f);
            const float w = juce::MathConstants<float>::twoPi * f / sr;
            const float pd = std::atan2 (lpA * std::sin (w), 1.0f - lpA * std::cos (w)) / w;   // phase delay of the loss filter
            s.delay = juce::jlimit (2.0f, (float) s.buf.size() - 3.0f, sr / f - pd);
            s.freeT60 = juce::jmap ((float) note, 21.0f, 108.0f, 9.0f, 1.6f);
            // keyboard-position pan (player perspective: bass left)
            const float pan = juce::jmap ((float) note, 21.0f, 108.0f, -0.55f, 0.55f);
            s.gl = std::sqrt (0.5f * (1.0f - pan)); s.gr = std::sqrt (0.5f * (1.0f + pan));
        }
    }

    // undamped[k] for k in 0..127
    void setDampers (const std::array<bool, 128>& undamped, float openAmount)
    {
        for (int i = 0; i < kN; ++i)
        {
            auto& s = str[(size_t) i];
            const bool free = undamped[(size_t) (kLo + i)] || openAmount > 0.999f;
            float t60 = free ? s.freeT60 : 0.06f;
            if (! free && openAmount > 0.001f) t60 = 0.06f + (s.freeT60 - 0.06f) * openAmount * openAmount;   // half pedal
            s.gTarget = std::pow (10.0f, -3.0f * s.delay / (sr * t60));
        }
    }

    inline void process (float excite, float& outL, float& outR)
    {
        float l = 0.0f, r = 0.0f;
        for (auto& s : str)
        {
            s.g += (s.gTarget - s.g) * 0.004f;
            const int n = (int) s.buf.size();
            float rp = (float) s.w - s.delay; if (rp < 0.0f) rp += (float) n;
            const int a = (int) rp; const float f = rp - (float) a;
            const float y = s.buf[(size_t) a] + (s.buf[(size_t) (a + 1 < n ? a + 1 : 0)] - s.buf[(size_t) a]) * f;
            s.lp = y + (s.lp - y) * lpA;
            s.buf[(size_t) s.w] = excite + s.g * s.lp;
            if (++s.w >= n) s.w = 0;
            l += s.lp * s.gl; r += s.lp * s.gr;
        }
        outL = l; outR = r;
    }

private:
    struct Str { std::vector<float> buf; int w = 0; float delay = 100.0f, lp = 0.0f, g = 0.0f, gTarget = 0.0f, freeT60 = 4.0f, gl = 0.7f, gr = 0.7f; };
    std::array<Str, kN> str;
    float sr = 48000.0f, lpA = 0.5f;
};

//==============================================================================
struct Voice
{
    enum Kind { Note, Noise };
    bool active = false;
    Kind kind = Note;
    int note = 60, regA = -1, regB = -1, extra = -1;
    float gA = 1.0f, gB = 0.0f, vel = 1.0f;
    double pos = 0.0, inc = 1.0, posB = 0.0, incB = 1.0;   // the second layer may come from another key (sparse layers)
    bool keyDown = false, undamped = false, sost = false, filtered = false;
    float level = 1.0f, dampCoef = 1.0f;     // damper envelope
    float fade = 1.0f, fadeStep = 0.0f;      // retrigger / steal fade
    float atk = 1.0f, atkStep = 1.0f;        // attack ramp (Soft mode)
    float lp1[2] {}, lp2[2] {}, lpA = 0.0f;  // felt / una corda filter
    int64_t age = 0, heldSamples = 0;
    int set = 0;
};

class Engine
{
public:
    static constexpr int kPolyphony = 128, kPool = 160;

    std::array<std::atomic<float>, 128> uiKeyLevel {};   // for the animated keyboard
    std::atomic<int> uiVoices { 0 };
    std::atomic<bool> uiPedal { false }, uiSostenuto { false }, uiUnaCorda { false };
    std::atomic<float> uiPedalAmount { 0.0f };

    Engine() { for (auto& k : uiKeyLevel) k.store (0.0f); }

    void setLibrary (Library* l) { lib = l; }

    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        reverb.prepare (sr);
        strings.prepare (sr);
        wowLen = (int) (0.02f * sr) + 8;
        for (auto& w : wow) w.assign ((size_t) wowLen, 0.0f);
        for (auto& v : voices) v.active = false;
        lastRoom = -1; lastA4 = -1.0f; lastStretch = -1.0f;
        smoothK = 1.0f - std::exp (-1.0f / (0.02f * sr));
        firstBlock = true;
        reset();
    }

    void reset()
    {
        reverb.reset(); strings.reset();
        for (auto& w : wow) std::fill (w.begin(), w.end(), 0.0f);
        wowPos = 0; wowPh = flutPh = 0; for (auto& z : toneZ) z = 0; for (auto& z : lfZ) z = 0; for (auto& z : lfZ2) z = 0; for (auto& z : hpZ) z = 0;
        for (auto& z : lidZ) z = 0;
        crackle = 0; heldDown.fill (false); sostKeys.fill (false); pedal = 0.0f; pedalDown = false; sostenuto = false; unaCorda = false; expression = 1.0f;
    }

    void setParams (const Params& p)
    {
        if (p.mode != params.mode) allNotesOff();
        params = p;
        if (lib != nullptr) lib->request (setForMode (p.mode));
        const int room = p.mode;
        if (room != lastRoom)
        {
            if (p.mode == 1) reverb.setRoom (0.6f, 1.2f, 5500.0f);         // upright: room
            else if (p.mode == 3) reverb.setRoom (0.7f, 1.6f, 3500.0f);    // lo-fi: small dark room
            else if (p.mode == 2) reverb.setRoom (1.25f, 2.8f, 4500.0f);   // soft: warm hall
            else reverb.setRoom (1.2f, 2.3f, 7000.0f);                     // grand: hall
            lastRoom = room;
        }
        if (std::abs (p.a4 - lastA4) > 1.0e-4f || std::abs (p.stretch - lastStretch) > 1.0e-5f)
        {
            strings.retune (p.a4, p.stretch);
            lastA4 = p.a4; lastStretch = p.stretch;
        }
    }

    bool ready() const { return lib != nullptr && lib->isReady (setForMode (params.mode)); }

    void handleMidi (const juce::MidiMessage& m)
    {
        if (m.isNoteOn()) noteOn (m.getNoteNumber(), m.getFloatVelocity());
        else if (m.isNoteOff()) noteOff (m.getNoteNumber());
        else if (m.isController())
        {
            const int cc = m.getControllerNumber(); const float v = (float) m.getControllerValue() / 127.0f;
            if (cc == 64) setPedal (v);
            else if (cc == 66) setSostenuto (v >= 0.5f);
            else if (cc == 67) { unaCorda = v >= 0.5f; uiUnaCorda.store (unaCorda); }
            else if (cc == 11) expressionTarget = 0.1f + 0.9f * v;
            else if (cc == 120 || cc == 123) allNotesOff();
            else if (cc == 121) { expressionTarget = 1.0f; setPedal (0.0f); setSostenuto (false); unaCorda = false; uiUnaCorda.store (false); }
        }
        else if (m.isAllNotesOff() || m.isAllSoundOff()) allNotesOff();
    }

    // continuous sustain pedal (half pedalling): 0 up .. 1 fully down
    void setPedal (float amount)
    {
        amount = juce::jlimit (0.0f, 1.0f, amount);
        const bool wasDown = pedalDown;
        pedal = amount;
        uiPedalAmount.store (amount);
        if (! pedalDown && amount >= 0.5f) pedalDown = true;
        else if (pedalDown && amount < 0.4f) pedalDown = false;     // hysteresis
        uiPedal.store (pedalDown);
        if (pedalDown != wasDown && ready())
        {
            const auto& s = lib->get (setForMode (params.mode));
            const auto& list = pedalDown ? s.pedalDown : s.pedalUp;
            if (! list.empty()) startNoise (list[(size_t) (rng.nextInt ((int) list.size()))], (pedalDown ? 0.10f : 0.11f) * params.mechanics, 64, 1.0);
            if (! pedalDown)   // the damper falls on every released string: release string resonance
                for (auto& v : voices)
                    if (v.active && v.kind == Voice::Note && v.fadeStep <= 0.0f && ! v.keyDown && ! v.undamped && ! v.sost) dampResonance (v);
        }
    }

    void setSostenuto (bool down)
    {
        if (down == sostenuto) return;
        sostenuto = down;
        uiSostenuto.store (down);
        if (down)
        {
            for (auto& v : voices) if (v.active && v.kind == Voice::Note && v.keyDown) v.sost = true;
            sostKeys = heldDown;
        }
        else
        {
            for (auto& v : voices) v.sost = false;
            sostKeys.fill (false);
        }
    }

    void allNotesOff() { for (auto& v : voices) if (v.active) { v.fadeStep = juce::jmax (v.fadeStep, 1.0f / (0.03f * sr)); } heldDown.fill (false); }

    void render (float* L, float* R, int start, int n)
    {
        const auto& p = params;
        const bool soft = p.mode == 2, lofi = p.mode == 3;
        const int curSet = setForMode (p.mode);
        const float setTrim = curSet == 0 ? -5.0f : -11.0f;   // libraries are recorded at different levels
        const float outTarget = juce::Decibels::decibelsToGain (p.outDb + setTrim + (soft ? 7.0f : 0.0f) + (lofi ? 4.0f : 0.0f));
        if (firstBlock) { outG = outTarget; tiltLoS = 1.0f - 0.45f * p.tone; tiltHiS = 1.0f + 0.6f * p.tone; widthS = p.width; revS = p.reverb; resS = p.resonance; lidS = p.lid; firstBlock = false; }
        const float tiltA = std::exp (-juce::MathConstants<float>::twoPi * 900.0f / sr);
        const float tiltLoT = 1.0f - 0.45f * p.tone, tiltHiT = 1.0f + 0.6f * p.tone;
        const float widthT = p.width * (soft ? 0.75f : (lofi ? 0.55f : 1.0f));
        const float age = lofi ? p.age : 0.0f;
        const float lofiLpA = std::exp (-juce::MathConstants<float>::twoPi * (7500.0f - 4500.0f * age) / sr);
        const float lofiHpA = std::exp (-juce::MathConstants<float>::twoPi * (60.0f + 120.0f * age) / sr);
        const float drive = 1.0f + 2.5f * age;
        const float wowDepth = age * 0.0016f * sr, flutDepth = age * 0.00012f * sr;
        const bool mirror = p.perspective == 1;
        // lid: a gentle high shelf (closed lid = darker, more direct), plus air in the room send
        const float lidA = std::exp (-juce::MathConstants<float>::twoPi * 2500.0f / sr);

        // damper state for this segment
        const float openAmt = juce::jlimit (0.0f, 1.0f, (pedal - 0.2f) / 0.6f);   // half-pedal zone 20..80 %
        const float dampAmt = 1.0f - openAmt;
        std::array<bool, 128> undamped {};
        for (int k = 0; k < 128; ++k) undamped[(size_t) k] = heldDown[(size_t) k] || sostKeys[(size_t) k] || k >= 90;
        strings.setDampers (undamped, openAmt);

        // per-voice damper coefficients
        for (auto& v : voices)
        {
            if (! v.active || v.kind != Voice::Note) continue;
            if (v.keyDown || v.undamped || v.sost || dampAmt <= 0.001f) { v.dampCoef = 1.0f; continue; }
            const float t = juce::jmap ((float) juce::jlimit (21, 96, v.note), 21.0f, 96.0f, 0.42f, 0.10f)
                            * p.release * (soft ? 1.7f : 1.0f) / std::pow (dampAmt, 1.5f);
            v.dampCoef = std::exp (-1.0f / (juce::jmax (0.01f, t / 6.9f) * sr));   // t = time to -60 dB
        }

        const bool resOn = p.resonance > 0.001f || resS > 0.001f;
        const bool libOk = lib != nullptr;

        for (int i = start; i < start + n; ++i)
        {
            outG += (outTarget - outG) * smoothK;
            tiltLoS += (tiltLoT - tiltLoS) * smoothK; tiltHiS += (tiltHiT - tiltHiS) * smoothK;
            widthS += (widthT - widthS) * smoothK; revS += (p.reverb - revS) * smoothK;
            resS += (p.resonance - resS) * smoothK; lidS += (p.lid - lidS) * smoothK;
            expression += (expressionTarget - expression) * smoothK;

            float sl = 0.0f, srr = 0.0f;
            if (libOk)
                for (auto& v : voices)
                {
                    if (! v.active) continue;
                    if (! lib->isReady (v.set)) { v.active = false; continue; }
                    const auto& s = lib->get (v.set);
                    float a = 0.0f, b = 0.0f;
                    if (v.kind == Voice::Note)
                    {
                        const Region* ra = v.regA >= 0 ? &s.regions[(size_t) v.regA] : nullptr;
                        const Region* rb = v.regB >= 0 ? &s.regions[(size_t) v.regB] : nullptr;
                        bool ended = true;
                        if (ra != nullptr && v.pos < ra->frames - 3) { addFrame (*ra, v.pos, v.gA, a, b); ended = false; }
                        if (rb != nullptr && v.gB > 0.001f && v.posB < rb->frames - 3) { addFrame (*rb, v.posB, v.gB, a, b); ended = false; }
                        v.pos += v.inc; v.posB += v.incB;
                        ++v.heldSamples;
                        if (ended) { v.active = false; continue; }
                        if (v.dampCoef < 1.0f) { v.level *= v.dampCoef; if (v.level < 1.0e-4f) { v.active = false; continue; } }
                        if (v.atk < 1.0f) { v.atk = juce::jmin (1.0f, v.atk + v.atkStep); }
                        if (v.filtered)
                        {
                            for (int c = 0; c < 2; ++c)
                            {
                                float& x = c == 0 ? a : b;
                                v.lp1[c] = x + (v.lp1[c] - x) * v.lpA;
                                v.lp2[c] = v.lp1[c] + (v.lp2[c] - v.lp1[c]) * v.lpA;
                                x = v.lp2[c];
                            }
                        }
                        const float g = v.level * v.atk;
                        a *= g; b *= g;
                    }
                    else
                    {
                        const auto& r = s.extras[(size_t) v.extra];
                        if (v.pos >= r.frames - 3) { v.active = false; continue; }
                        addFrame (r, v.pos, v.gA, a, b);
                        v.pos += v.inc;
                    }
                    if (v.fadeStep > 0.0f) { v.fade -= v.fadeStep; if (v.fade <= 0.0f) { v.active = false; continue; } a *= v.fade; b *= v.fade; }
                    sl += a; srr += b;
                }

            // sympathetic resonance (excited by everything that sounds)
            if (resOn)
            {
                float rl, rr;
                strings.process ((sl + srr) * 0.0035f, rl, rr);
                const float amt = resS * resS * 1.0f;
                sl += rl * amt; srr += rr * amt;
            }

            float x[2] = { sl, srr };
            if (mirror) std::swap (x[0], x[1]);

            // tone tilt (shelf around 900 Hz)
            for (int c = 0; c < 2; ++c)
            {
                toneZ[c] = x[c] + (toneZ[c] - x[c]) * tiltA;
                x[c] = toneZ[c] * tiltLoS + (x[c] - toneZ[c]) * tiltHiS;
            }
            // lid: closed lid rolls off the top (-6 dB shelf), open lid adds a little air (+2 dB)
            {
                const float hiG = lidS < 0.5f ? 0.5f + lidS : 1.0f + 0.5f * (lidS - 0.5f);   // 50 % = neutral
                for (int c = 0; c < 2; ++c)
                {
                    lidZ[c] = x[c] + (lidZ[c] - x[c]) * lidA;
                    x[c] = lidZ[c] + (x[c] - lidZ[c]) * hiG;
                }
            }

            // lo-fi ageing
            if (lofi)
            {
                wowPh += 0.55f / sr; if (wowPh >= 1.0f) wowPh -= 1.0f;
                flutPh += 6.7f / sr; if (flutPh >= 1.0f) flutPh -= 1.0f;
                const float d = 3.0f + wowDepth * (0.5f + 0.5f * std::sin (juce::MathConstants<float>::twoPi * wowPh))
                                     + flutDepth * (0.5f + 0.5f * std::sin (juce::MathConstants<float>::twoPi * flutPh));
                float noise = (rng.nextFloat() * 2.0f - 1.0f) * 0.0012f * age;
                if (rng.nextFloat() < 0.00025f * age) crackle = (rng.nextFloat() * 0.5f + 0.2f) * age * 0.12f;
                noise += crackle * (rng.nextFloat() * 2.0f - 1.0f); crackle *= 0.85f;
                for (int c = 0; c < 2; ++c)
                {
                    wow[c][(size_t) wowPos] = x[c];
                    float rp = (float) wowPos - d; while (rp < 0) rp += (float) wowLen;
                    const int ai = (int) rp % wowLen; const float f = rp - std::floor (rp);
                    float y = wow[c][(size_t) ai] + (wow[c][(size_t) ((ai + 1) % wowLen)] - wow[c][(size_t) ai]) * f;
                    y = std::tanh (y * drive) / drive;
                    lfZ[c] = y + (lfZ[c] - y) * lofiLpA; lfZ2[c] = lfZ[c] + (lfZ2[c] - lfZ[c]) * lofiLpA; y = lfZ2[c];
                    hpZ[c] = y + (hpZ[c] - y) * lofiHpA; y -= hpZ[c];
                    x[c] = y + noise;
                }
                wowPos = (wowPos + 1) % wowLen;
            }

            // width
            const float mid = 0.5f * (x[0] + x[1]), side = 0.5f * (x[0] - x[1]) * widthS;
            x[0] = mid + side; x[1] = mid - side;

            // reverb (always running so turning it up never clicks)
            {
                float rl, rr; reverb.process (x[0], x[1], rl, rr);
                const float send = revS * (0.7f + 0.2f * lidS);
                x[0] += rl * send; x[1] += rr * send;
            }

            // transparent safety limiter (soft knee above -1 dBFS)
            const float og = outG * expression;
            for (int c = 0; c < 2; ++c)
            {
                float y = x[c] * og;
                const float ay = std::abs (y);
                if (ay > 0.89f) y = std::copysign (0.89f + 0.11f * std::tanh ((ay - 0.89f) / 0.11f), y);
                x[c] = y;
            }
            L[i] += x[0];
            if (R != nullptr) R[i] += x[1];
        }
        publish();
    }

private:
    inline void addFrame (const Region& r, double pos, float g, float& a, float& b) const
    {
        const int i = (int) pos;
        const float f = (float) (pos - i);
        const int16_t* d = r.data.data();
        const float sc = g * (1.0f / 32768.0f);
        if (i >= 1 && i + 2 < r.frames)
        {
            const int16_t* q = d + 2 * (i - 1);
            for (int c = 0; c < 2; ++c)
            {
                const float y0 = q[c], y1 = q[2 + c], y2 = q[4 + c], y3 = q[6 + c];
                const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
                (c == 0 ? a : b) += (((c3 * f + c2) * f + c1) * f + y1) * sc;
            }
            return;
        }
        auto at = [&] (int k, int c) { const int kk = juce::jlimit (0, r.frames - 1, k); return (float) d[2 * kk + c]; };
        for (int c = 0; c < 2; ++c)
        {
            const float y0 = at (i - 1, c), y1 = at (i, c), y2 = at (i + 1, c), y3 = at (i + 2, c);
            const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
            (c == 0 ? a : b) += (((c3 * f + c2) * f + c1) * f + y1) * sc;
        }
    }

    // Free voice from the pool; above the polyphony the oldest released (else oldest) note fades out in 4 ms.
    Voice* allocate()
    {
        int sounding = 0;
        Voice* victim = nullptr;
        for (auto& v : voices)
        {
            if (! v.active || v.fadeStep > 0.0f) continue;
            ++sounding;
            if (victim == nullptr) { victim = &v; continue; }
            const bool vr = ! v.keyDown, br = ! victim->keyDown;
            const bool vn = v.kind == Voice::Noise, bn = victim->kind == Voice::Noise;
            if ((vn && ! bn) || (vn == bn && ((vr && ! br) || (vr == br && v.age < victim->age)))) victim = &v;
        }
        if (sounding >= kPolyphony && victim != nullptr) victim->fadeStep = 1.0f / (0.004f * sr);
        for (auto& v : voices) if (! v.active) return &v;
        Voice* best = &voices[0];   // pool exhausted: reuse the most faded voice
        for (auto& v : voices) if (v.fadeStep > 0.0f && v.fade < best->fade) best = &v;
        return best;
    }

    void startNoise (int extra, float gain, int note, double pitchRatio)
    {
        const int setIdx = setForMode (params.mode);
        if (! ready()) return;
        const auto& s = lib->get (setIdx);
        if (extra < 0 || extra >= (int) s.extras.size() || gain <= 1.0e-5f) return;
        auto* v = allocate();
        *v = Voice();
        v->active = true; v->kind = Voice::Noise; v->extra = extra; v->gA = gain; v->note = note;
        v->inc = s.extras[(size_t) extra].sampleRate / sr * pitchRatio;
        v->set = setIdx;
        v->age = ++ageCounter;
    }

    double noteRatio (int note, float sampleTuneCents, int sampleKey, double sampleRate) const
    {
        const double semis = (note - sampleKey) + sampleTuneCents / 100.0 + 12.0 * std::log2 (params.a4 / 440.0)
                             + params.stretch * stretchCents (note) / 100.0;
        return std::exp2 (semis / 12.0) * sampleRate / sr;
    }

    void noteOn (int note, float velocity)
    {
        if (note < 0 || note > 127) return;
        heldDown[(size_t) note] = true;
        uiKeyLevel[(size_t) note].store (juce::jmax (0.35f, velocity));
        if (velocity <= 0.0f) { noteOff (note); return; }
        if (! ready()) return;
        const auto& p = params;
        const auto& s = lib->get (setForMode (p.mode));
        const bool soft = p.mode == 2;

        // re-strike: the old vibration is replaced (fast fade)
        for (auto& v : voices)
            if (v.active && v.kind == Voice::Note && v.note == note) v.fadeStep = juce::jmax (v.fadeStep, 1.0f / (0.06f * sr));

        // velocity -> layer position (+ curve / felt / una corda)
        float vel = shapeVelocity (velocity, p.velCurve);
        if (soft) vel *= 0.55f + 0.15f * (1.0f - p.felt);
        if (unaCorda) vel *= 0.84f;
        const float v127 = 1.0f + vel * 126.0f;
        int la = 0, lb = 0; float t = 0.0f;
        if (s.layers > 1)
        {
            if (v127 <= s.layerVel[0]) { la = lb = 0; }
            else if (v127 >= s.layerVel[(size_t) s.layers - 1]) { la = lb = s.layers - 1; }
            else
                for (int L = 0; L + 1 < s.layers; ++L)
                    if (v127 >= s.layerVel[(size_t) L] && v127 <= s.layerVel[(size_t) L + 1])
                    { la = L; lb = L + 1; t = (v127 - s.layerVel[(size_t) L]) / (s.layerVel[(size_t) L + 1] - s.layerVel[(size_t) L]); break; }
        }
        // Many layers (Grand): play one layer and bend its level along the key's loudness line. Two
        // correlated recordings crossfaded would partly cancel (phase), which dents the dynamics.
        float bendDb = 0.0f;
        if (s.layers > 3)
        {
            const int pick = t < 0.5f ? la : lb;
            const int rp = s.map[(size_t) pick][(size_t) note];
            if (rp >= 0) bendDb = juce::jlimit (-6.0f, 6.0f, s.regions[(size_t) rp].slopeDb * (v127 - s.layerVel[(size_t) pick]));
            la = lb = pick; t = 0.0f;
        }
        const int ra = s.map[(size_t) la][(size_t) note], rb = s.map[(size_t) lb][(size_t) note];
        if (ra < 0) return;

        auto* v = allocate();
        *v = Voice();
        v->active = true; v->kind = Voice::Note; v->note = note; v->vel = vel;
        v->regA = ra; v->regB = (rb != ra) ? rb : -1;
        v->set = setForMode (p.mode);
        v->gA = std::cos (t * juce::MathConstants<float>::halfPi);
        v->gB = v->regB >= 0 ? std::sin (t * juce::MathConstants<float>::halfPi) : 0.0f;
        // dynamics: natural layer loudness, plus an extra gain curve
        const float extra = std::pow (juce::jmax (0.02f, vel), 1.6f * p.dynamics) / std::pow (0.7f, 1.6f * p.dynamics);
        const float g = juce::jlimit (0.05f, 3.0f, extra * (s.layers > 2 ? 0.5f : 1.0f) + (s.layers > 2 ? 0.5f : 0.0f));
        v->gA *= g * s.regions[(size_t) ra].gain * juce::Decibels::decibelsToGain (bendDb);
        if (v->regB >= 0) v->gB *= g * s.regions[(size_t) v->regB].gain; else v->gB = 0.0f;
        const auto& r = s.regions[(size_t) ra];
        v->inc = noteRatio (note, r.tune, r.key, r.sampleRate);
        if (v->regB >= 0) { const auto& rB = s.regions[(size_t) v->regB]; v->incB = noteRatio (note, rB.tune, rB.key, rB.sampleRate); }
        v->keyDown = true;
        v->undamped = note >= 90;                 // top strings have no dampers
        v->sost = false;
        v->age = ++ageCounter;
        if (soft)
        {
            v->atk = 0.0f; v->atkStep = 1.0f / (0.004f * sr);
            const float fc = (700.0f + 3800.0f * std::pow (vel, 1.4f)) * (1.4f - 0.8f * p.felt) * (1.0f + 0.004f * (float) (note - 60))
                             * (unaCorda ? 0.75f : 1.0f);
            v->lpA = std::exp (-juce::MathConstants<float>::twoPi * juce::jlimit (300.0f, 16000.0f, fc) / sr);
            v->filtered = true;
        }
        else if (unaCorda)
        {
            // soft pedal: the hammer hits the strings with its softer felt -> fewer high partials
            const float fc = (2200.0f + 7000.0f * std::pow (vel, 1.3f)) * (1.0f + 0.006f * (float) (note - 60));
            v->lpA = std::exp (-juce::MathConstants<float>::twoPi * juce::jlimit (600.0f, 18000.0f, fc) / sr);
            v->filtered = true;
        }
    }

    void noteOff (int note)
    {
        if (note < 0 || note > 127) return;
        heldDown[(size_t) note] = false;
        for (auto& v : voices)
            if (v.active && v.kind == Voice::Note && v.note == note && v.keyDown)
            {
                v.keyDown = false;
                if (! ready()) continue;
                const auto& s = lib->get (setForMode (params.mode));
                // key release noise (Grand only), quieter the longer the key was held
                const int ex = s.release[(size_t) note];
                if (ex >= 0 && v.fadeStep <= 0.0f)
                {
                    const float held = (float) v.heldSamples / sr;
                    const float g = 0.06f * params.mechanics * (0.35f + 0.65f * v.vel) * juce::Decibels::decibelsToGain (-2.0f * held);
                    startNoise (ex, g, note, 1.0);
                }
                if (! pedalDown && ! v.undamped && ! v.sost && v.fadeStep <= 0.0f) dampResonance (v);
            }
    }

    // the harmonics left ringing in the strings as the damper falls (Grand only)
    void dampResonance (const Voice& v)
    {
        if (params.resonance <= 0.001f || ! ready()) return;
        const auto& s = lib->get (setForMode (params.mode));
        const int ex = (v.vel * 127.0f >= 45.0f ? s.resLoud : s.resSoft)[(size_t) juce::jlimit (0, 127, v.note)];
        if (ex < 0) return;
        const float held = (float) v.heldSamples / sr;
        const float g = 0.42f * params.resonance * (0.3f + 0.7f * v.vel) * v.level * juce::Decibels::decibelsToGain (-7.0f * held);
        if (g < 0.002f) return;
        const auto& r = s.extras[(size_t) ex];
        startNoise (ex, g, v.note, noteRatio (v.note, 0.0f, r.key, r.sampleRate) / (r.sampleRate / sr));
    }

    void publish()
    {
        int n = 0;
        std::array<float, 128> lv {};
        for (auto& v : voices)
            if (v.active && v.kind == Voice::Note)
            {
                ++n;
                lv[(size_t) v.note] = juce::jmax (lv[(size_t) v.note], v.level * (v.keyDown ? 1.0f : 0.6f));
            }
        uiVoices.store (n);
        for (int k = 0; k < 128; ++k)
            uiKeyLevel[(size_t) k].store (heldDown[(size_t) k] ? juce::jmax (0.5f, lv[(size_t) k]) : lv[(size_t) k] * 0.5f);
    }

    Library* lib = nullptr;
    float sr = 48000.0f;
    Params params;
    std::array<Voice, kPool> voices {};
    int64_t ageCounter = 0;
    float pedal = 0.0f;
    bool pedalDown = false, sostenuto = false, unaCorda = false, firstBlock = true;
    std::array<bool, 128> heldDown {}, sostKeys {};
    Reverb reverb;
    StringBank strings;
    int lastRoom = -1;
    float lastA4 = -1.0f, lastStretch = -1.0f;
    std::vector<float> wow[2];
    int wowLen = 1, wowPos = 0;
    float wowPh = 0, flutPh = 0, toneZ[2] {}, lfZ[2] {}, lfZ2[2] {}, hpZ[2] {}, lidZ[2] {}, crackle = 0;
    float smoothK = 0.01f, outG = 1.0f, tiltLoS = 1.0f, tiltHiS = 1.0f, widthS = 1.0f, revS = 0.25f, resS = 0.35f, lidS = 0.5f;
    float expression = 1.0f, expressionTarget = 1.0f;
    juce::Random rng { 88 };
};

} // namespace pn
