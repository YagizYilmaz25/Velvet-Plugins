#pragma once

// Velvet Ud – physical-model oud engine (plain C++17, no JUCE).
//
// Per voice: one course = two digital-waveguide strings, slightly detuned
// (the natural chorus of a double course), excited by a modelled risha
// (plectrum) stroke filtered by the pluck position.
// Shared: modal body resonator (bowl + soundboard modes), six sympathetic
// open strings, a small stereo room.
// Tuning: Arel-Ezgi-Uzdilek maqams on the 53-comma (Holdrian) division.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace ud
{

constexpr float kPi    = 3.14159265358979f;
constexpr float kTwoPi = 6.28318530717959f;

//==============================================================================
// Maqams. Turkish ones (Arel-Ezgi-Uzdilek) in commas of the 53-comma octave (1 comma = 1200/53 cents),
// Arabic ones in cents on the 24-tone (quarter-tone) grid. kararCents moves the karar itself off the
// 12-TET key: Segah / Huzzam rest on Segah, one comma below E (-15 ct); Sikah / Huzam on E half-flat (-50 ct).
struct Makam { const char* name; std::array<float, 7> steps; int kind; float kararCents; };   // kind: 0 12-TET, 1 commas, 2 cents
constexpr int kNumMakams = 22, kCustomMakam = 21;

inline const std::array<Makam, kNumMakams>& makams()
{
    static const std::array<Makam, kNumMakams> m {{
        { "12-TET",      { 0, 9, 18, 22, 31, 40, 49 }, 0, 0.0f },
        { "Rast",        { 0, 9, 17, 22, 31, 40, 48 }, 1, 0.0f },
        { "Ussak",       { 0, 8, 13, 22, 31, 35, 44 }, 1, 0.0f },
        { "Huseyni",     { 0, 8, 13, 22, 31, 39, 44 }, 1, 0.0f },
        { "Hicaz",       { 0, 5, 17, 22, 31, 39, 44 }, 1, 0.0f },
        { "Hicazkar",    { 0, 5, 17, 22, 31, 36, 48 }, 1, 0.0f },
        { "Saba",        { 0, 8, 13, 18, 30, 35, 44 }, 1, 0.0f },
        { "Nihavend",    { 0, 9, 13, 22, 31, 35, 48 }, 1, 0.0f },
        { "Kurdi",       { 0, 4, 13, 22, 31, 35, 44 }, 1, 0.0f },
        { "Buselik",     { 0, 9, 13, 22, 31, 35, 44 }, 1, 0.0f },
        { "Cargah",      { 0, 9, 18, 22, 31, 40, 49 }, 1, 0.0f },
        // 2.0 (appended: older projects keep their index)
        { "Segah",       { 0, 5, 14, 23, 31, 36, 45 }, 1, -15.09f },
        { "Huzzam",      { 0, 5, 14, 19, 31, 36, 45 }, 1, -15.09f },
        { "Karcigar",    { 0, 8, 13, 22, 27, 39, 44 }, 1, 0.0f },
        { "Suzinak",     { 0, 9, 17, 22, 31, 36, 48 }, 1, 0.0f },
        { "Kurdilihicazkar", { 0, 4, 13, 22, 27, 39, 44 }, 1, 0.0f },
        { "Rast (Arabic)",  { 0, 200, 350, 500, 700, 900, 1050 }, 2, 0.0f },
        { "Bayati",      { 0, 150, 300, 500, 700, 800, 1000 }, 2, 0.0f },
        { "Sikah",       { 0, 150, 350, 550, 700, 850, 1050 }, 2, -50.0f },
        { "Huzam",       { 0, 150, 350, 450, 750, 850, 1050 }, 2, -50.0f },
        { "Saba (Arabic)",  { 0, 150, 300, 400, 700, 800, 1000 }, 2, 0.0f },
        { "Custom",      { 0, 0, 0, 0, 0, 0, 0 }, 3, 0.0f },
    }};
    return m;
}

// Cents offset from 12-TET for each pitch class (absolute, C = 0); inScale marks the keys that carry a
// degree. Custom: every key, with the 12 offsets the player set.
inline void makamOffsets (int makamIndex, int karar, std::array<float, 12>& offsets, std::array<bool, 12>& inScale,
                          const std::array<float, 12>* custom = nullptr)
{
    offsets.fill (0.0f);
    inScale.fill (false);
    const auto& mk = makams()[(size_t) std::clamp (makamIndex, 0, kNumMakams - 1)];
    if (mk.kind == 3)
    {
        for (int pc = 0; pc < 12; ++pc) { offsets[(size_t) pc] = custom != nullptr ? (*custom)[(size_t) pc] : 0.0f; inScale[(size_t) pc] = true; }
        return;
    }
    for (float st : mk.steps)
    {
        const double cents = mk.kararCents + (mk.kind == 2 ? (double) st : st * 1200.0 / 53.0);
        const int semis = (int) std::floor (cents / 100.0 + 0.5);   // half-flats land on the higher key (E-50 on E)
        const int pc = ((karar + semis) % 12 + 12) % 12;
        offsets[(size_t) pc] = mk.kind == 0 ? 0.0f : (float) (cents - 100.0 * semis);
        inScale[(size_t) pc] = true;
    }
}

//==============================================================================
inline float fastTanh (float x)
{
    x = std::clamp (x, -3.0f, 3.0f);
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

class DelayLine
{
public:
    void setMaxSamples (int n)
    {
        int size = 1;
        while (size < n + 8) size <<= 1;
        buf.assign ((size_t) size, 0.0f);
        mask = size - 1;
        w = 0;
    }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); }
    void push (float x) { buf[(size_t) w] = x; w = (w + 1) & mask; }
    float readInt (int d) const { return buf[(size_t) ((w - d) & mask)]; }
    float readFrac (float d) const
    {
        d = std::clamp (d, 2.0f, (float) (mask - 4));
        const int i = (int) d;
        const float f = d - (float) i;
        const float y0 = readInt (i - 1), y1 = readInt (i), y2 = readInt (i + 1), y3 = readInt (i + 2);
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }
private:
    std::vector<float> buf;
    int mask = 0, w = 0;
};

struct Biquad
{
    float b0 = 0, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void bandpass (float sr, float f, float q, float gain)
    {
        const float w = kTwoPi * std::min (f, 0.45f * sr) / sr;
        const float alpha = std::sin (w) / (2.0f * q);
        const float a0 = 1.0f + alpha;
        b0 = gain * alpha / a0; b1 = 0; b2 = -gain * alpha / a0;
        a1 = -2.0f * std::cos (w) / a0; a2 = (1.0f - alpha) / a0;
    }
    void peaking (float sr, float f, float q, float gainDb)
    {
        const float A = std::pow (10.0f, gainDb / 40.0f);
        const float w = kTwoPi * std::min (f, 0.45f * sr) / sr;
        const float alpha = std::sin (w) / (2.0f * q), cs = std::cos (w);
        const float a0 = 1.0f + alpha / A;
        b0 = (1.0f + alpha * A) / a0; b1 = -2.0f * cs / a0; b2 = (1.0f - alpha * A) / a0;
        a1 = -2.0f * cs / a0; a2 = (1.0f - alpha / A) / a0;
    }
    void lowpass (float sr, float f, float q)
    {
        const float w = kTwoPi * std::min (f, 0.45f * sr) / sr;
        const float alpha = std::sin (w) / (2.0f * q), cs = std::cos (w);
        const float a0 = 1.0f + alpha;
        b0 = (1.0f - cs) * 0.5f / a0; b1 = (1.0f - cs) / a0; b2 = b0;
        a1 = -2.0f * cs / a0; a2 = (1.0f - alpha) / a0;
    }
    float process (float x)
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void clear() { z1 = z2 = 0; }
};

struct Rng
{
    uint32_t s = 22222;
    float next() { s = s * 1664525u + 1013904223u; return (float) (s >> 8) * (2.0f / 16777216.0f) - 1.0f; }
};

//==============================================================================
struct UdParams
{
    int   makam      = 4;      // Hicaz
    int   karar      = 2;      // D
    int   transpose  = 0;      // semitones
    float fineCents  = 0.0f;
    float hardness   = 0.45f;  // risha hardness 0..1
    float finger     = 0.40f;  // fingertip softness on stopped (non-open) notes
    float humanize   = 0.5f;   // per-note random variation
    float pickPos    = 0.18f;  // fraction of string length from the bridge
    float velSens    = 0.8f;
    float decaySec   = 3.2f;   // T60 around A3 (open strings; stopped notes are shorter)
    float damping    = 0.35f;  // 0..1, high-frequency loss in the string
    float detuneCents = 2.5f;  // between the two strings of a course
    float releaseSec = 0.3f;
    float body       = 0.75f;
    float sympathetic = 0.4f;
    float room       = 0.25f;
    float width      = 0.6f;
    bool  tremolo    = false;
    float tremRate   = 11.0f;  // strokes per second
    int   mode       = 1;      // 0 Poly, 1 Legato (poly + automatic slides), 2 Mono
    float glideMs    = 70.0f;
    float bendRange  = 2.0f;   // semitones
    float vibratoCents = 18.0f; // finger vibrato depth on sustained notes
    float vibratoRate  = 6.0f;  // Hz
    float compress   = 0.35f;  // gentle output compression 0..1
    float volumeDb   = -6.0f;
    std::array<float, 12> custom {};   // Custom makam: cents per pitch class
};

//==============================================================================
class UdEngine
{
public:
    static constexpr int kVoices = 24, kPolyphony = 16;   // above 16 notes the oldest fades out in 5 ms

    void prepare (double sampleRate)
    {
        sr = (float) sampleRate;
        const int maxDelay = (int) (sr / 25.0f) + 16;   // lowest note ~25 Hz
        for (auto& v : voices)
        {
            for (auto& s : v.str) s.line.setMaxSamples (maxDelay);
            v.excDelay.setMaxSamples (maxDelay);
            v.active = false;
        }
        for (auto& s : symp) s.line.setMaxSamples (maxDelay);
        for (auto& l : roomLines) l.setMaxSamples ((int) (0.09f * sr));
        for (auto& a : roomDiff) a.setMaxSamples ((int) (0.02f * sr));
        for (auto& m : micLp) { m.clear(); m.lowpass (sr, 9500.0f, 0.6f); }
        for (auto& m : presence) { m.clear(); m.peaking (sr, 3000.0f, 0.9f, 6.0f); }
        for (auto& m : lowMidCut) { m.clear(); m.peaking (sr, 160.0f, 0.8f, -2.5f); }
        attackDecay = std::exp (-1.0f / (0.045f * sr));
        scoopDecay  = std::exp (-1.0f / (0.035f * sr));
        clickDecay  = std::exp (-1.0f / (0.004f * sr));
        for (auto& v : voices) v.clickBp.bandpass (sr, 3600.0f, 1.1f, 1.0f);
        killCoef = std::exp (-1.0f / (0.0012f * sr));   // ~ -60 dB in 8 ms
        compAtt = 1.0f - std::exp (-1.0f / (0.005f * sr));
        compRel = 1.0f - std::exp (-1.0f / (0.12f * sr));
        for (auto& b : bodyModes) b.clear();
        noteLevel.fill (0.0f);
        firstParams = true;
    }

    void setParams (const UdParams& np)
    {
        const bool tuningChanged = firstParams || np.makam != p.makam || np.karar != p.karar
                                   || (np.makam == kCustomMakam && np.custom != p.custom);
        p = np;
        if (tuningChanged)
        {
            makamOffsets (p.makam, p.karar, offsets, inScale, &p.custom);
            retuneVoices();   // ringing notes glide to the new tuning instead of jumping
        }

        // Body: air (Helmholtz) mode + soundboard modes of a bowl-backed oud
        static constexpr float modes[12][3] = {
            {  98.0f,  7.0f, 1.00f }, { 185.0f, 10.0f, 0.75f }, { 290.0f, 12.0f, 0.85f }, { 420.0f, 14.0f, 0.70f },
            { 560.0f, 16.0f, 0.50f }, { 780.0f, 18.0f, 0.40f }, { 1050.0f, 20.0f, 0.32f }, { 1500.0f, 22.0f, 0.26f },
            { 2300.0f, 22.0f, 0.20f }, { 3200.0f, 18.0f, 0.14f }, { 1050.0f, 4.0f, 0.40f }, { 2900.0f, 3.0f, 0.38f } };
        if (firstParams)
            for (size_t i = 0; i < bodyModes.size(); ++i)
                bodyModes[i].bandpass (sr, modes[i][0], modes[i][1], modes[i][2]);

        // Sympathetic open courses (Arabic tuning C2 F2 A2 D3 G3 C4), follow transpose
        static constexpr int open[6] = { 36, 41, 45, 50, 55, 60 };
        for (size_t i = 0; i < symp.size(); ++i)
        {
            const float f = noteToFreq ((float) open[i] + offsets[(size_t) (open[i] % 12)] * 0.01f);
            symp[i].delay = sr / f - 0.35f;
            symp[i].gain  = std::pow (10.0f, -3.0f / (f * 2.5f));
        }

        // Room: feedback for ~1.3 s, warm damping
        for (size_t k = 0; k < 4; ++k)
            roomGain[k] = std::pow (10.0f, -3.0f * roomMs[k] * 0.001f / 1.3f);

        // Compressor
        compRatio  = 1.0f + 3.0f * std::clamp (p.compress, 0.0f, 1.0f);
        compMakeup = std::pow (10.0f, (5.0f * std::clamp (p.compress, 0.0f, 1.0f)) / 20.0f);

        firstParams = false;
    }

    //==========================================================================
    void noteOn (int note, float velocity)
    {
        heldStack.erase (std::remove (heldStack.begin(), heldStack.end(), note), heldStack.end());
        heldStack.push_back (note);

        if (p.mode == 2)   // Mono
        {
            Voice* v = findMonoVoice();
            if (v != nullptr && v->held) { legatoTo (*v, note, velocity); return; }
            if (v != nullptr) { startVoice (*v, note, velocity, true); return; }
        }
        else if (p.mode == 1)   // Legato: overlapping nearby notes slide on the same string
        {
            Voice* best = nullptr;
            for (auto& v : voices)
                if (v.active && v.held && v.note != note && std::abs (v.note - note) <= 5 && v.heldTime > 0.04f
                    && (best == nullptr || v.heldTime < best->heldTime))
                    best = &v;
            if (best != nullptr) { legatoTo (*best, note, velocity); return; }
        }

        for (auto& v : voices)   // same note again: re-pluck the same string
            if (v.active && v.note == note && v.killFade >= 1.0f) { startVoice (v, note, velocity, false); return; }

        startVoice (allocateVoice(), note, velocity, true);
    }

    void noteOff (int note)
    {
        heldStack.erase (std::remove (heldStack.begin(), heldStack.end(), note), heldStack.end());

        if (p.mode == 2 && ! heldStack.empty())
        {
            if (Voice* v = findMonoVoice(); v != nullptr && v->note == note)
            {
                const int back = heldStack.back();
                v->note = back;
                v->targetPitch = tunedPitch (back);
                return;
            }
        }

        for (auto& v : voices)
            if (v.active && v.note == note && v.held)
            {
                v.held = false;
                v.sustained = sustainPedal;
            }
    }

    void setSustain (bool down)
    {
        sustainPedal = down;
        if (! down)
            for (auto& v : voices) v.sustained = false;
    }

    void pitchBend (float minus1to1) { bend = std::clamp (minus1to1, -1.0f, 1.0f); }
    void modWheel (float zeroTo1)    { wheel = std::clamp (zeroTo1, 0.0f, 1.0f); }
    void setPressure (float zeroTo1) { pressure = std::clamp (zeroTo1, 0.0f, 1.0f); }

    void allNotesOff()
    {
        heldStack.clear();
        for (auto& v : voices) { v.held = false; v.sustained = false; }
    }

    //==========================================================================
    // Renders (overwrites) numSamples into L and R.
    void process (float* L, float* R, int numSamples)
    {
        std::fill (L, L + numSamples, 0.0f);
        std::fill (R, R + numSamples, 0.0f);

        const float width = std::clamp (p.width, 0.0f, 1.0f);
        const float glideK = p.glideMs > 0.0f ? 1.0f - std::exp (-1.0f / (0.001f * p.glideMs * sr)) : 1.0f;
        const float tremActive = p.tremolo ? 1.0f : (wheel > 0.04f ? wheel : 0.0f);

        for (auto& v : voices)
        {
            if (! v.active) continue;

            // Loop parameters for this block
            const bool releasing = ! v.held && ! v.sustained;
            const float panBase = std::clamp (((float) v.note - 57.0f) / 30.0f, -1.0f, 1.0f) * 0.35f * width;
            const float gL[2] = { std::sqrt (0.5f * (1.0f - (panBase - 0.12f * width))), std::sqrt (0.5f * (1.0f - (panBase + 0.12f * width))) };
            const float gR[2] = { std::sqrt (0.5f * (1.0f + (panBase - 0.12f * width))), std::sqrt (0.5f * (1.0f + (panBase + 0.12f * width))) };
            const float finger = v.openString ? 0.0f : std::clamp (p.finger, 0.0f, 1.0f);
            const float S = 0.08f + 0.42f * std::clamp (p.damping + 0.2f * finger + (releasing ? 0.35f : 0.0f), 0.0f, 1.0f);

            // Fingertip: extra in-loop low-pass, cutoff relative to the note, with phase-delay and gain compensation
            const float fBlock = std::min (noteToFreq (v.pitch + bend * p.bendRange), sr * 0.2f);
            const float fc = std::min (fBlock * (3.5f + 30.0f * (1.0f - finger)), 0.45f * sr);
            const float lpA = finger > 0.001f ? 1.0f - std::exp (-kTwoPi * fc / sr) : 1.0f;
            const float w0 = kTwoPi * fBlock / sr;
            const float re = 1.0f - (1.0f - lpA) * std::cos (w0), im = (1.0f - lpA) * std::sin (w0);
            const float lpDelay = std::atan2 (im, re) / w0;
            const float lpGainComp = std::sqrt (re * re + im * im) / lpA;    // 1 / |H(w0)|
            const float t60Scale = 1.0f - 0.7f * finger;
            const float detMul = std::exp2 (p.detuneCents * 0.5f / 1200.0f);
            v.ctlFresh = true;

            for (int i = 0; i < numSamples; ++i)
            {
                v.pitch += glideK * (v.targetPitch - v.pitch);
                v.attackBend *= attackDecay;
                v.scoop *= scoopDecay;

                // Finger vibrato: fades in on held notes after ~0.3 s; aftertouch adds more
                float vib = 0.0f;
                if (v.held)
                {
                    v.heldTime += 1.0f / sr;
                    const float fade = std::clamp ((v.heldTime - 0.3f) / 0.5f, 0.0f, 1.0f);
                    const float depth = p.vibratoCents * fade + pressure * 45.0f;
                    if (depth > 0.01f)
                    {
                        v.vibPhase += p.vibratoRate * v.vibRateVar / sr;
                        if (v.vibPhase >= 1.0f) v.vibPhase -= 1.0f;
                        vib = std::sin (kTwoPi * v.vibPhase) * depth * 0.01f;
                    }
                }
                const float pitch = v.pitch + bend * p.bendRange + vib + v.attackBend + v.scoop;
                // frequency-dependent loop values change slowly: refresh them every 8 samples
                if ((i & 7) == 0 || v.ctlFresh)
                {
                    v.ctlFresh = false;
                    v.f0 = std::min (noteToFreq (pitch), sr * 0.2f);   // keeps the string loop at >= 5 samples per period
                    const float T60 = releasing ? std::max (0.03f, p.releaseSec) : decayFor (v.f0) * t60Scale;
                    for (int s2 = 0; s2 < 2; ++s2)
                    {
                        const float fs = v.f0 * (s2 == 0 ? detMul : 1.0f / detMul);
                        v.strF[s2] = fs;
                        v.strG[s2] = std::min (0.99995f, std::exp (-6.9077553f / (fs * T60)));
                    }
                }
                const float f0 = v.f0;

                // Tremolo: repeated risha strokes while the key is held
                if (tremActive > 0.0f && v.held)
                {
                    v.tremPhase += p.tremRate / sr;
                    if (v.tremPhase >= 1.0f)
                    {
                        v.tremPhase -= 1.0f;
                        v.upStroke = ! v.upStroke;
                        triggerExcitation (v, v.velocity * (0.6f + 0.35f * tremActive) * (v.upStroke ? 0.9f : 1.0f),
                                           v.upStroke ? -0.06f : 0.0f);
                    }
                }

                // Excitation, comb-filtered by the pluck position
                float exc = 0.0f;
                if (v.excRemaining > 0)
                {
                    const float t = (float) v.excAge;
                    const float pulse = t < v.pulseLen ? 0.5f - 0.5f * std::cos (kTwoPi * t / v.pulseLen) : 0.0f;
                    const float noise = rng.next() * std::exp (-t * v.noiseDecay);
                    float raw = v.excAmp * (pulse + v.noiseAmt * noise);
                    v.excLp += v.excLpCoef * (raw - v.excLp);
                    exc = v.excLp;
                    ++v.excAge; --v.excRemaining;
                }
                const float period = sr / f0;
                const float pickDelay = std::max (2.0f, p.pickPos * v.pickVar * period);
                const float excOut = exc - 0.9f * v.excDelay.readFrac (pickDelay);
                v.excDelay.push (exc);

                // Two strings of the course
                float outL = 0.0f, outR = 0.0f, mono = 0.0f;
                for (int s = 0; s < 2; ++s)
                {
                    auto& st = v.str[(size_t) s];
                    const float d = std::max (2.0f, sr / v.strF[s] - S - lpDelay);
                    const float y = st.line.readFrac (d);
                    float filtered = (1.0f - S) * y + S * st.prev;
                    st.prev = y;
                    st.lp += lpA * (filtered - st.lp);
                    // the gain compensation restores the decay at f0, but the low-pass passes lower frequencies at
                    // full level, so the total loop gain is capped below 1 there (high notes went unstable otherwise)
                    const float loopG = std::min (lpGainComp * v.strG[s], 0.99995f);
                    filtered = st.lp * loopG;
                    st.line.push (filtered * v.killFade + excOut * (s == 0 ? 1.0f : 0.82f));
                    outL += y * gL[s];
                    outR += y * gR[s];
                    mono += y;
                }

                // Direct risha click
                float click = exc * 0.04f * p.hardness;
                if (v.clickEnvState > 1.0e-4f)
                {
                    click += v.clickBp.process (rng.next()) * v.clickAmp * v.clickEnvState;
                    v.clickEnvState *= clickDecay;
                }
                if (v.killFade < 1.0f) { v.killFade *= killCoef; outL *= v.killFade; outR *= v.killFade; click *= v.killFade; }
                L[i] += outL + click;
                R[i] += outR + click;

                const float a = std::abs (mono);
                v.level = a > v.level ? a : v.level * 0.9997f;
            }

            if ((releasing && v.level < 2.0e-5f && v.excRemaining <= 0) || v.killFade < 1.0e-4f)
                v.active = false;
            ++v.age;
        }

        // Shared post-processing: body, sympathetic strings, room, output
        const float bodyAmt = std::clamp (p.body, 0.0f, 1.0f);
        const float sympAmt = std::clamp (p.sympathetic, 0.0f, 1.0f);
        const float roomAmt = std::clamp (p.room, 0.0f, 1.0f);
        const float vol = std::pow (10.0f, p.volumeDb / 20.0f);

        for (int i = 0; i < numSamples; ++i)
        {
            const float mid = 0.5f * (L[i] + R[i]);

            float bodyOut = 0.0f;
            for (auto& m : bodyModes) bodyOut += m.process (mid);
            bodyOut *= 0.9f;

            float sympOut = 0.0f;
            if (sympAmt > 0.001f)
            {
                for (auto& s : symp)
                {
                    const float y = s.line.readFrac (s.delay);
                    const float filt = 0.65f * y + 0.35f * s.prev;
                    s.prev = y;
                    s.line.push (filt * s.gain + mid * 0.012f);
                    sympOut += y;
                }
                sympOut *= 0.5f * sympAmt;
            }

            const float dryScale = 1.0f - 0.35f * bodyAmt;
            const float wet = bodyOut * bodyAmt;
            float l = L[i] * dryScale + wet + sympOut;
            float r = R[i] * dryScale + wet + sympOut * 0.8f;

            // Warm room: 2 diffusers + 4-line FDN (~1.3 s)
            if (roomAmt > 0.001f)
            {
                float in = 0.5f * (l + r) * 0.25f;
                for (size_t k = 0; k < 2; ++k)
                {
                    const float dly = roomDiff[k].readInt ((int) (roomDiffMs[k] * 0.001f * sr));
                    const float w = in - 0.6f * dly;
                    roomDiff[k].push (w);
                    in = dly + 0.6f * w;
                }

                float y[4];
                for (size_t k = 0; k < 4; ++k)
                {
                    y[k] = roomLines[k].readInt ((int) (roomMs[k] * 0.001f * sr));
                    roomLp[k] += 0.3f * (y[k] - roomLp[k]);
                    y[k] = roomLp[k] * roomGain[k];
                }
                const float s = 0.5f * (y[0] + y[1] + y[2] + y[3]);
                for (size_t k = 0; k < 4; ++k)
                    roomLines[k].push ((y[k] - s) + in * (k % 2 == 0 ? 1.0f : -1.0f));
                l += (y[0] + 0.4f * y[2]) * roomAmt;
                r += (y[1] + 0.4f * y[3]) * roomAmt;
            }

            // Gentle compression (stereo-linked)
            if (p.compress > 0.001f)
            {
                const float peak = std::max (std::abs (l), std::abs (r));
                compEnv += (peak > compEnv ? compAtt : compRel) * (peak - compEnv);
                const float levelDb = 20.0f * std::log10 (compEnv + 1e-9f);
                const float over = levelDb - (-20.0f);
                const float grDb = over > 0.0f ? over * (1.0f - 1.0f / compRatio) : 0.0f;
                const float gain = std::pow (10.0f, -grDb / 20.0f) * compMakeup;
                l *= gain; r *= gain;
            }

            // Close-mic warmth: gentle roll-off above ~9.5 kHz
            l = micLp[0].process (presence[0].process (lowMidCut[0].process (l)));
            r = micLp[1].process (presence[1].process (lowMidCut[1].process (r)));

            l *= vol; r *= vol;
            L[i] = softClip (l);
            R[i] = softClip (r);
        }

        // Levels for the UI
        noteLevel.fill (0.0f);
        for (const auto& v : voices)
            if (v.active)
                noteLevel[(size_t) std::clamp (v.note, 0, 127)] = std::max (noteLevel[(size_t) std::clamp (v.note, 0, 127)], v.level);
    }

    float getNoteLevel (int note) const { return noteLevel[(size_t) std::clamp (note, 0, 127)]; }
    const std::array<float, 12>& getOffsets() const { return offsets; }
    const std::array<bool, 12>&  getInScale() const { return inScale; }
    float tunedPitch (int note) const
    {
        note = std::clamp (note, 0, 127);
        if (useNoteTable) return (float) note + noteTable[(size_t) note] * 0.01f;
        return (float) note + offsets[(size_t) (note % 12)] * 0.01f;
    }
    // MTS-ESP / MIDI Tuning Standard: per-note retuning in cents (nullptr = use the makam again)
    void setNoteTable (const float* centsOrNull)
    {
        const bool was = useNoteTable;
        useNoteTable = centsOrNull != nullptr;
        bool changed = was != useNoteTable;
        if (useNoteTable)
            for (int i = 0; i < 128; ++i) { if (std::abs (noteTable[(size_t) i] - centsOrNull[i]) > 0.01f) changed = true; noteTable[(size_t) i] = centsOrNull[i]; }
        if (changed) retuneVoices();
    }
    float noteToFreq (float pitch) const
    {
        return 440.0f * std::exp2 ((pitch + (float) p.transpose + p.fineCents * 0.01f - 69.0f) / 12.0f);
    }

private:
    struct Str { DelayLine line; float prev = 0.0f, lp = 0.0f; };
    struct SympStr { DelayLine line; float prev = 0.0f, delay = 100.0f, gain = 0.99f; };

    struct Voice
    {
        bool active = false, held = false, sustained = false, upStroke = false;
        int note = 60;
        float velocity = 1.0f;
        float pitch = 60.0f, targetPitch = 60.0f;
        std::array<Str, 2> str;
        DelayLine excDelay;
        int excAge = 0, excRemaining = 0;
        float excAmp = 0, pulseLen = 20, noiseAmt = 0.3f, noiseDecay = 0.01f, excLp = 0, excLpCoef = 0.5f;
        float tremPhase = 0.0f, level = 0.0f, heldTime = 0.0f, vibPhase = 0.0f;
        float attackBend = 0.0f, humanCents = 0.0f, pickVar = 1.0f, scoop = 0.0f, vibRateVar = 1.0f;
        float clickAmp = 0.0f, clickEnvState = 0.0f;
        float killFade = 1.0f;     // < 1: being stolen, fades to silence
        float f0 = 220.0f, strF[2] { 220.0f, 220.0f }, strG[2] { 0.99f, 0.99f };
        bool ctlFresh = true;
        Biquad clickBp;
        bool openString = false;
        uint64_t age = 0;
    };

    static constexpr float roomMs[4] = { 41.3f, 53.9f, 61.7f, 73.1f };
    static constexpr float roomDiffMs[2] = { 7.3f, 11.9f };

    static float softClip (float x)
    {
        const float a = std::abs (x);
        if (a < 0.8f) return x;
        return std::copysign (0.8f + 0.2f * fastTanh ((a - 0.8f) / 0.2f), x);
    }

    float decayFor (float f) const
    {
        return std::clamp (p.decaySec * std::pow (220.0f / f, 0.4f), 0.15f, 20.0f);
    }

    void triggerExcitation (Voice& v, float amp, float brightOffset)
    {
        const float hard = std::clamp (p.hardness + brightOffset, 0.0f, 1.0f);
        const float vel = std::clamp (amp, 0.0f, 1.2f);
        const float bright = std::clamp (hard * (0.4f + 0.75f * vel), 0.02f, 1.0f);

        v.pulseLen   = sr * (0.0028f - 0.0021f * bright);             // 0.7 .. 2.8 ms
        v.noiseAmt   = 0.08f + 0.28f * bright;
        v.noiseDecay = 1.0f / (sr * (0.0005f + 0.0010f * bright));
        v.excLpCoef  = 1.0f - std::exp (-kTwoPi * (800.0f + 8000.0f * bright * bright) / sr);

        // Plectrum click / scrape: short band-passed noise burst heard directly (~10 ms)
        v.clickAmp = 0.10f * (0.25f + hard) * vel;
        v.clickEnvState = 1.0f;
        v.excAmp     = 0.55f * vel;
        v.excAge     = 0;
        v.excRemaining = (int) (sr * 0.006f);
    }

    void legatoTo (Voice& v, int note, float velocity)
    {
        // Same string, no new risha stroke
        v.note = note;
        v.targetPitch = tunedPitch (note) + v.humanCents * 0.01f;
        v.held = true;
        v.sustained = false;
        v.heldTime = 0.0f;
        v.openString = isOpen (note);
        if (p.glideMs <= 0.0f)
        {
            // Hammer-on / pull-off: instant pitch change with a light finger impulse
            v.pitch = v.targetPitch;
            triggerExcitation (v, velocity * 0.3f, -0.3f);
        }
    }

    static bool isOpen (int note)
    {
        static constexpr int open[6] = { 36, 41, 45, 50, 55, 60 };
        for (int o : open) if (note == o) return true;
        return false;
    }

    void startVoice (Voice& v, int note, float velocity, bool fresh)
    {
        const float sens = std::clamp (p.velSens, 0.0f, 1.0f);
        const float vel = (1.0f - sens) * 0.75f + sens * velocity;

        if (fresh)
        {
            for (auto& s : v.str) { s.line.clear(); s.prev = 0.0f; s.lp = 0.0f; }
            v.excDelay.clear();
            v.pitch = tunedPitch (note);
            v.level = 0.0f;
            v.age = 0;
            v.excLp = 0.0f;
        }

        const float hum = std::clamp (p.humanize, 0.0f, 1.0f);
        v.humanCents = rng.next() * 3.0f * hum;
        v.pickVar = 1.0f + 0.15f * hum * rng.next();
        v.openString = isOpen (note);
        v.attackBend = (0.06f + 0.10f * vel) * (0.6f + 0.4f * (1.0f - p.hardness));   // low-tension pitch settle
        v.vibRateVar = 1.0f + 0.1f * hum * rng.next();
        // Some notes are entered with a small upward scoop from below, as on a fretless neck
        v.scoop = (0.5f + 0.5f * rng.next() > 1.0f - 0.35f * hum) ? -(0.2f + 0.3f * (0.5f + 0.5f * rng.next())) : 0.0f;

        v.active = true;
        v.killFade = 1.0f;
        v.held = true;
        v.sustained = false;
        v.note = note;
        v.targetPitch = tunedPitch (note) + v.humanCents * 0.01f;
        if (fresh) v.pitch = v.targetPitch;
        v.velocity = vel;
        v.tremPhase = 0.0f;
        v.upStroke = false;
        v.heldTime = 0.0f;
        triggerExcitation (v, vel, 0.1f * hum * rng.next());
    }

    Voice& allocateVoice()
    {
        int sounding = 0;
        Voice* victim = nullptr;   // the quietest released voice, else the oldest
        float bestScore = 1e9f;
        for (auto& v : voices)
        {
            if (! v.active || v.killFade < 1.0f) continue;
            ++sounding;
            const float score = (v.held ? 10.0f : 0.0f) + v.level - (float) v.age * 1e-6f;
            if (score < bestScore) { bestScore = score; victim = &v; }
        }
        if (sounding >= kPolyphony && victim != nullptr) victim->killFade = 0.9999f;   // starts fading
        for (auto& v : voices) if (! v.active) return v;
        Voice* best = &voices[0];   // pool full: take the most faded one
        for (auto& v : voices) if (v.killFade < best->killFade) best = &v;
        return *best;
    }

    void retuneVoices()
    {
        for (auto& v : voices)
            if (v.active) v.targetPitch = tunedPitch (v.note) + v.humanCents * 0.01f;
    }

    Voice* findMonoVoice()
    {
        Voice* best = nullptr;
        for (auto& v : voices)
            if (v.active && (best == nullptr || v.age < best->age)) best = &v;
        return best != nullptr ? best : &voices[0];
    }

    float sr = 44100.0f;
    UdParams p;
    bool firstParams = true;
    std::array<float, 12> offsets {};
    std::array<bool, 12> inScale {};

    std::array<Voice, kVoices> voices;
    std::array<SympStr, 6> symp;
    std::array<Biquad, 12> bodyModes;
    std::array<DelayLine, 4> roomLines;
    std::array<DelayLine, 2> roomDiff;
    std::array<Biquad, 2> micLp, presence, lowMidCut;
    std::array<float, 4> roomLp {}, roomGain {};
    float compEnv = 0.0f, compAtt = 0.01f, compRel = 0.001f, compRatio = 2.0f, compMakeup = 1.0f;
    float pressure = 0.0f, attackDecay = 0.999f, scoopDecay = 0.999f, clickDecay = 0.99f, killCoef = 0.99f;
    bool useNoteTable = false;
    std::array<float, 128> noteTable {};

    std::vector<int> heldStack;
    bool sustainPedal = false;
    float bend = 0.0f, wheel = 0.0f;
    Rng rng;
    std::array<float, 128> noteLevel {};
};

} // namespace ud
