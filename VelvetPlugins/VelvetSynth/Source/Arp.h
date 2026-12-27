#pragma once

// Velvet Yakamoz (formerly Velvet Synth) – arpeggiator. Works as a MIDI transformer in front of the synth engine:
// held keys go in, timed arpeggio notes come out. Follows the host tempo and, while the host
// transport runs, locks its steps to the host's bar position.

#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>
#include <algorithm>
#include <array>

namespace vsynth
{

class Arpeggiator
{
public:
    enum PatternMode { Up, Down, UpDown, Random, Played };

    struct Settings
    {
        bool enabled = false;
        int  mode = Up;
        int  octaves = 1;
        int  rate = 3;           // index into kRates
        float gate = 0.6f;       // 0.05..1
        bool latch = false;
    };

    static constexpr double kStepsPerBeat[6] = { 1.0, 2.0, 3.0, 4.0, 6.0, 8.0 };   // 1/4 1/8 1/8T 1/16 1/16T 1/32

    void prepare (double sr)
    {
        sampleRate = sr;
        held.reserve (128);
        latched.reserve (128);
        out.ensureSize (2048);
        reset();
    }

    void reset()
    {
        held.clear();
        latched.clear();
        current = -1;
        stepIndex = 0;
        samplesToStep = 0.0;
        samplesToOff = -1.0;
        wasEnabled = false;
        direction = 1;
        random.setSeed (0x5eed2101);   // the random mode plays the same sequence on every render / bounce
        lastRandom = -1;
    }

    // Replaces the note events in 'midi' with arpeggio notes when enabled.
    void process (juce::MidiBuffer& midi, int numSamples, const Settings& s,
                  double bpm, bool hostPlaying, double ppqAtBlockStart)
    {
        if (! s.enabled)
        {
            if (wasEnabled)
            {
                // switching off: stop our note, let the held keys sound normally again
                out.clear();
                if (current >= 0) out.addEvent (juce::MidiMessage::noteOff (1, current), 0);
                for (const auto& h : held) out.addEvent (juce::MidiMessage::noteOn (1, h.note, (juce::uint8) h.vel), 0);
                for (const auto m : midi) out.addEvent (m.getMessage(), m.samplePosition);
                midi.swapWith (out);
                current = -1;
                latched.clear();
                wasEnabled = false;
            }
            trackOnly (midi);
            return;
        }

        if (! wasEnabled)
        {
            // switching on: silence the keys that were sounding directly
            out.clear();
            for (const auto& h : held) out.addEvent (juce::MidiMessage::noteOff (1, h.note), 0);
            for (const auto m : midi) out.addEvent (m.getMessage(), m.samplePosition);
            midi.swapWith (out);
            wasEnabled = true;
            samplesToStep = 0.0;
            stepIndex = 0;
        }

        bpm = juce::jlimit (20.0, 400.0, bpm > 0.0 ? bpm : 120.0);
        const double spb = kStepsPerBeat[juce::jlimit (0, 5, s.rate)];
        const double stepLen = sampleRate * 60.0 / bpm / spb;

        if (hostPlaying)
        {
            // align the next step to the host grid
            const double posSteps = ppqAtBlockStart * spb;
            double frac = posSteps - std::floor (posSteps);
            if (frac > 0.9999) frac = 0.0;
            samplesToStep = (frac < 1.0e-6) ? 0.0 : (1.0 - frac) * stepLen;
            hostStep = (long long) std::ceil (posSteps - 1.0e-6);
        }

        out.clear();
        auto it = midi.begin();

        for (int i = 0; i < numSamples; ++i)
        {
            // incoming events at this sample
            while (it != midi.end() && (*it).samplePosition <= i)
            {
                const auto msg = (*it).getMessage();
                if (msg.isNoteOn())
                {
                    if (s.latch && heldCount() == 0) latched.clear();
                    const bool firstKey = activeSet (s).empty();
                    addHeld (msg.getNoteNumber(), msg.getVelocity());
                    if (s.latch) addLatched (msg.getNoteNumber(), msg.getVelocity());
                    if (firstKey && ! hostPlaying) { samplesToStep = 0.0; stepIndex = 0; direction = 1; }
                }
                else if (msg.isNoteOff())
                {
                    removeHeld (msg.getNoteNumber());
                }
                else if (msg.isAllNotesOff() || msg.isAllSoundOff())
                {
                    held.clear(); latched.clear();
                    out.addEvent (msg, i);
                }
                else
                    out.addEvent (msg, i);
                ++it;
            }

            const auto& set = activeSet (s);

            if (set.empty() && current >= 0)
            {
                out.addEvent (juce::MidiMessage::noteOff (1, current), i);
                current = -1;
                samplesToOff = -1.0;
            }

            if (samplesToOff >= 0.0)
            {
                samplesToOff -= 1.0;
                if (samplesToOff < 0.0 && current >= 0)
                {
                    out.addEvent (juce::MidiMessage::noteOff (1, current), i);
                    current = -1;
                }
            }

            if (samplesToStep <= 0.0)
            {
                if (! set.empty())
                {
                    if (current >= 0) out.addEvent (juce::MidiMessage::noteOff (1, current), i);
                    const int seqSize = buildSequence (set, s);
                    const int idx = nextIndex (seqSize, s.mode, hostPlaying);
                    current = seq[(size_t) idx].note;
                    out.addEvent (juce::MidiMessage::noteOn (1, current, (juce::uint8) seq[(size_t) idx].vel), i);
                    samplesToOff = juce::jlimit (0.05, 1.0, (double) s.gate) * stepLen - 1.0;
                    if (s.gate >= 0.999f) samplesToOff = -1.0;   // tie: off happens at the next step
                }
                samplesToStep += stepLen;
                ++hostStep;
            }
            samplesToStep -= 1.0;
        }

        while (it != midi.end()) { out.addEvent ((*it).getMessage(), (*it).samplePosition); ++it; }
        midi.swapWith (out);
    }

private:
    struct Key { int note; int vel; };

    void trackOnly (const juce::MidiBuffer& midi)
    {
        for (const auto m : midi)
        {
            const auto msg = m.getMessage();
            if (msg.isNoteOn())       addHeld (msg.getNoteNumber(), msg.getVelocity());
            else if (msg.isNoteOff()) removeHeld (msg.getNoteNumber());
            else if (msg.isAllNotesOff() || msg.isAllSoundOff()) held.clear();
        }
    }

    int heldCount() const { return (int) held.size(); }

    const std::vector<Key>& activeSet (const Settings& s) const { return (s.latch && held.empty()) ? latched : (s.latch ? latched : held); }

    void addHeld (int n, int v)    { removeHeld (n); if (held.size() < 128) held.push_back ({ n, std::max (1, v) }); }
    void removeHeld (int n)        { held.erase (std::remove_if (held.begin(), held.end(), [n] (const Key& k) { return k.note == n; }), held.end()); }
    void addLatched (int n, int v)
    {
        latched.erase (std::remove_if (latched.begin(), latched.end(), [n] (const Key& k) { return k.note == n; }), latched.end());
        if (latched.size() < 128) latched.push_back ({ n, std::max (1, v) });
    }

    // fills 'seq' (fixed capacity, no allocation on the audio thread) and returns its length
    int buildSequence (const std::vector<Key>& set, const Settings& s)
    {
        int nb = 0;
        for (const auto& k : set) if (nb < (int) base.size()) base[(size_t) nb++] = k;
        if (s.mode != Played)
            std::sort (base.begin(), base.begin() + nb, [] (const Key& a, const Key& b) { return a.note < b.note; });

        int count = 0;
        const int oct = juce::jlimit (1, 4, s.octaves);
        for (int o = 0; o < oct; ++o)
            for (int i = 0; i < nb; ++i)
                if (base[(size_t) i].note + 12 * o <= 127 && count < (int) seq.size())
                    seq[(size_t) count++] = { base[(size_t) i].note + 12 * o, base[(size_t) i].vel };
        if (count == 0) seq[(size_t) count++] = set.front();
        return count;
    }

    int nextIndex (int size, int mode, bool hostPlaying)
    {
        if (size <= 1) { stepIndex = 0; return 0; }
        juce::ignoreUnused (hostPlaying);
        int idx = 0;
        switch (mode)
        {
            case Down:
                idx = size - 1 - (stepIndex % size);
                ++stepIndex;
                break;
            case UpDown:
            {
                const int period = 2 * size - 2;
                const int p = stepIndex % period;
                idx = p < size ? p : period - p;
                ++stepIndex;
                break;
            }
            case Random:
            {
                int r = random.nextInt (size);
                if (r == lastRandom && size > 1) r = (r + 1 + random.nextInt (size - 1)) % size;
                lastRandom = r;
                idx = r;
                break;
            }
            case Up: case Played: default:
                idx = stepIndex % size;
                ++stepIndex;
                break;
        }
        return juce::jlimit (0, size - 1, idx);
    }

    double sampleRate = 48000.0;
    std::vector<Key> held, latched;
    int current = -1;
    int stepIndex = 0, direction = 1, lastRandom = -1;
    long long hostStep = 0;
    double samplesToStep = 0.0, samplesToOff = -1.0;
    bool wasEnabled = false;
    juce::Random random { 0x5eed2101 };
    juce::MidiBuffer out;                    // reused every block (keeps its capacity)
    std::array<Key, 128> base {};
    std::array<Key, 512> seq {};
};

} // namespace vsynth
