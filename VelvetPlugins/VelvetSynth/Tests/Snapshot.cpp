// Velvet Yakamoz (Velvet Synth): processor-level developer tool (not shipped).
//   velvetsynth_tool snapshot <out.png> [program] [page 0|1|2, 3 = browser] [scale] [search]   editor picture without a host window
//   velvetsynth_tool levels                                             loudness table of every factory preset
//   velvetsynth_tool state <state.bin>                                  load a saved plugin state, print what came back
//   velvetsynth_tool midi                                               MIDI and arpeggiator checks
//   velvetsynth_tool cpu [program]                                      CPU of the whole processor (48 kHz, 512)
// The plugin sources are compiled straight into this app (a hosted VST3 editor lives in a native child window
// that an offscreen snapshot cannot see, and the level table needs the preset categories).
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <chrono>
#include <set>

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

namespace
{
    int failures = 0;
    void check (bool ok, const juce::String& what) { std::cout << (ok ? "PASS  " : "FAIL  ") << what << std::endl; if (! ok) ++failures; }

    std::unique_ptr<VelvetSynthAudioProcessor> makeProc (double sr = 48000.0, int block = 512)
    {
        std::unique_ptr<VelvetSynthAudioProcessor> p (dynamic_cast<VelvetSynthAudioProcessor*> (createPluginFilter()));
        p->setRateAndBufferSizeDetails (sr, block);
        p->prepareToPlay (sr, block);
        return p;
    }

    struct Note { double start, len; int note; float vel; };

    // the same note patterns as the team's test host (vhost)
    std::vector<Note> pattern (const juce::String& name)
    {
        std::vector<Note> n;
        if (name == "chord")       { for (int k : { 48, 52, 55, 59 }) n.push_back ({ 0.05, 1.6, k, 0.8f }); }
        else if (name == "melody") { const int ks[] = { 60, 63, 67, 70, 72, 70, 67, 63 }; for (int i = 0; i < 8; ++i) n.push_back ({ 0.05 + i * 0.25, 0.22, ks[i], 0.6f + 0.05f * (float) (i % 4) }); }
        else if (name == "bass")   { const int ks[] = { 36, 36, 39, 43, 36, 31 }; for (int i = 0; i < 6; ++i) n.push_back ({ 0.05 + i * 0.35, 0.3, ks[i], 0.9f }); }
        else if (name == "keys")   { const int ks[4][3] = { { 57, 60, 64 }, { 53, 57, 60 }, { 55, 59, 62 }, { 52, 55, 60 } };
                                     for (int c = 0; c < 4; ++c) for (int k : ks[c]) n.push_back ({ 0.05 + c * 0.5, 0.45, k, 0.7f }); }
        else if (name == "fx")     { n.push_back ({ 0.05, 2.6, 57, 0.8f }); }                       // one long note (risers, drones)
        else if (name == "hits")   { for (int i = 0; i < 7; ++i) n.push_back ({ 0.05 + i * 0.4, 0.1, i % 2 == 0 ? 45 : 52, 0.9f }); }
        return n;
    }

    juce::AudioBuffer<float> render (VelvetSynthAudioProcessor& p, double seconds, const std::vector<Note>& notes, double sr = 48000.0, int block = 512)
    {
        const int total = (int) (seconds * sr);
        juce::AudioBuffer<float> out (2, total), buf (2, block);
        juce::MidiBuffer midi;
        for (int pos = 0; pos < total; pos += block)
        {
            const int n = juce::jmin (block, total - pos);
            juce::AudioBuffer<float> b (buf.getArrayOfWritePointers(), 2, n);
            b.clear();
            midi.clear();
            for (const auto& nt : notes)
            {
                const int on = (int) (nt.start * sr), off = (int) ((nt.start + nt.len) * sr);
                if (on >= pos && on < pos + n) midi.addEvent (juce::MidiMessage::noteOn (1, nt.note, nt.vel), on - pos);
                if (off >= pos && off < pos + n) midi.addEvent (juce::MidiMessage::noteOff (1, nt.note), off - pos);
            }
            p.processBlock (b, midi);
            for (int c = 0; c < 2; ++c) out.copyFrom (c, pos, b, c, 0, n);
        }
        return out;
    }

    // ITU-R BS.1770 integrated loudness (K-weighting at 48 kHz, 400 ms blocks, absolute and relative gates)
    double lufs (const juce::AudioBuffer<float>& x)
    {
        // K-weighting biquads for 48 kHz (BS.1770-4)
        const double b1[3] = { 1.53512485958697, -2.69169618940638, 1.19839281085285 }, a1[3] = { 1.0, -1.69065929318241, 0.73248077421585 };
        const double b2[3] = { 1.0, -2.0, 1.0 }, a2[3] = { 1.0, -1.99004745483398, 0.99007225036621 };
        std::vector<double> ms ((size_t) x.getNumSamples(), 0.0);
        for (int c = 0; c < x.getNumChannels(); ++c)
        {
            double z1[2] = { 0, 0 }, z2[2] = { 0, 0 };
            for (int i = 0; i < x.getNumSamples(); ++i)
            {
                const double in = x.getSample (c, i);
                const double y1 = b1[0] * in + z1[0]; z1[0] = b1[1] * in - a1[1] * y1 + z1[1]; z1[1] = b1[2] * in - a1[2] * y1;
                const double y2 = b2[0] * y1 + z2[0]; z2[0] = b2[1] * y1 - a2[1] * y2 + z2[1]; z2[1] = b2[2] * y1 - a2[2] * y2;
                ms[(size_t) i] += y2 * y2;
            }
        }
        const int blockLen = 19200, hop = 4800;
        std::vector<double> blocks;
        for (int s = 0; s + blockLen <= x.getNumSamples(); s += hop)
        {
            double sum = 0; for (int i = 0; i < blockLen; ++i) sum += ms[(size_t) (s + i)];
            blocks.push_back (sum / blockLen);
        }
        auto loud = [] (double p) { return -0.691 + 10.0 * std::log10 (p + 1e-30); };
        double sum = 0; int cnt = 0;
        for (double b : blocks) if (loud (b) > -70.0) { sum += b; ++cnt; }
        if (cnt == 0) return -100.0;
        const double rel = loud (sum / cnt) - 10.0;
        sum = 0; cnt = 0;
        for (double b : blocks) if (loud (b) > rel) { sum += b; ++cnt; }
        return cnt > 0 ? loud (sum / cnt) : -100.0;
    }

    double peakDb (const juce::AudioBuffer<float>& x)
    {
        float m = 0; for (int c = 0; c < x.getNumChannels(); ++c) m = juce::jmax (m, x.getMagnitude (c, 0, x.getNumSamples()));
        return 20.0 * std::log10 (m + 1e-30);
    }

    // which test pattern suits a preset (the 2.0 presets keep the choice they were level-matched with)
    juce::String patternFor (const vsynth::FactoryPreset& fp, int index = 0)
    {
        // 2.0 presets: their 2.0 menu category decides, as when they were level-matched
        static const auto legacy = vsynth::detail::legacyPresets();
        const juce::String cat (index < (int) legacy.size() ? legacy[(size_t) index].category : fp.category), name (juce::String::fromUTF8 (fp.name));
        if (index >= vsynth::detail::kLegacyCount)
        {
            if (cat == "Bass") return "bass";
            if (cat == "Lead") return "melody";
            if (cat == "Keys" || cat == "Bells" || cat == "Pluck" || cat == "Chords") return "keys";
            if (cat == "FX" || cat == "Atmosphere") return "fx";
            if (cat == "Percussion") return "hits";
            return "chord";   // pads, organs, brass & strings, arps
        }
        bool arp = false, mono = false;
        float sustain = 0.8f;
        for (const auto& kv : fp.values)
        {
            if (juce::String (kv.first) == "arp" && kv.second > 0.5f) arp = true;
            if (juce::String (kv.first) == "mode" && (kv.second > 0.5f && kv.second < 2.5f)) mono = true;
            if (juce::String (kv.first) == "as") sustain = kv.second;
        }
        if (arp) return "chord";
        // plucks, bells and keys that die away by themselves: repeated chords
        if (! mono && sustain < 0.35f) return "keys";
        const bool chordName = name.containsIgnoreCase ("chord") || name.containsIgnoreCase ("future bass");
        if (! chordName && (cat == "Bass" || name.containsIgnoreCase ("bass") || name.containsIgnoreCase (" bas") || name.endsWithIgnoreCase ("bas")))
            return "bass";
        if (mono || cat == "Lead" || name.containsIgnoreCase ("lead")) return "melody";
        return "chord";
    }
}

static int cmdSnapshot (int argc, char** argv)
{
    if (argc < 3) { std::cerr << "usage: velvetsynth_tool snapshot out.png [program] [page] [scale]\n"; return 1; }
    juce::ScopedJuceInitialiser_GUI gui;
    const int program = argc > 3 ? juce::String (argv[3]).getIntValue() : 0;
    const int page = argc > 4 ? juce::String (argv[4]).getIntValue() : 0;
    const float scale = argc > 5 ? juce::String (argv[5]).getFloatValue() : 1.0f;

    auto proc = makeProc();
    proc->setCurrentProgram (program);
    proc->editorScale = 1.0f;

    juce::AudioBuffer<float> buf (2, 512);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc->createEditorIfNeeded());
    // page 3 = the preset browser over page 1 (optional search text as the 6th argument)
    if (auto* e = dynamic_cast<VelvetSynthAudioProcessorEditor*> (ed.get()))
    {
        e->showPage (page >= 3 ? 0 : page);
        if (page >= 3)
        {
            e->getPanel().showBrowser (true);
            if (argc > 6) e->getPanel().getBrowser().setSearchText (juce::String::fromUTF8 (argv[6]));
        }
    }
    ed->setSize (SynthPanel::kWidth, SynthPanel::kHeight);
    for (int i = 0; i < 70; ++i)
    {
        juce::MidiBuffer midi;
        if (i == 2) for (int k : { 48, 55, 60, 64 }) midi.addEvent (juce::MidiMessage::noteOn (1, k, (juce::uint8) 100), 0);
        proc->processBlock (buf, midi);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (12);
    }
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, scale);
    juce::File f (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]));
    f.deleteFile();
    juce::FileOutputStream os (f);
    juce::PNGImageFormat png;
    png.writeImageToStream (img, os);
    std::cout << "editor " << ed->getWidth() << "x" << ed->getHeight() << " program " << program << " ("
              << proc->getProgramName (program) << "), page " << page << " -> " << f.getFullPathName() << "\n";
    proc->editorBeingDeleted (ed.get());
    ed.reset();
    return 0;
}

static int cmdLevels()
{
    const auto& list = vsynth::factoryPresets();
    std::map<juce::String, std::vector<double>> byCat;
    std::cout << "index\tcategory\tpattern\tLUFS\tpeak dBFS\tvolume dB\tname\n";
    for (int i = 0; i < (int) list.size(); ++i)
    {
        auto p = makeProc();
        p->setCurrentProgram (i);
        p->prepareToPlay (48000.0, 512);
        const auto pat = patternFor (list[(size_t) i], i);
        auto out = render (*p, 3.0, pattern (pat));
        const double l = lufs (out), pk = peakDb (out);
        byCat[juce::String (list[(size_t) i].category)].push_back (l);
        std::cout << i << "\t" << list[(size_t) i].category << "\t" << pat << "\t" << juce::String (l, 2) << "\t" << juce::String (pk, 2)
                  << "\t" << juce::String (p->getParam ("volume"), 1) << "\t" << p->getProgramName (i) << "\n";
    }
    double lo = 1e9, hi = -1e9;
    for (auto& [cat, v] : byCat)
    {
        if (cat == "Init") continue;
        const auto mm = std::minmax_element (v.begin(), v.end());
        std::cout << "CATEGORY\t" << cat << "\t" << (int) v.size() << " presets\tLUFS " << juce::String (*mm.first, 1) << " .. " << juce::String (*mm.second, 1) << "\n";
        double mean = 0; for (double x : v) mean += x; mean /= (double) v.size();
        for (double x : v) { lo = juce::jmin (lo, x - mean); hi = juce::jmax (hi, x - mean); }
    }
    std::cout << "worst deviation from the category mean: " << juce::String (lo, 2) << " / +" << juce::String (hi, 2) << " LU\n";
    return 0;
}

static int cmdState (int argc, char** argv)
{
    if (argc < 3) { std::cerr << "usage: velvetsynth_tool state file.bin\n"; return 1; }
    juce::MemoryBlock mb;
    juce::File (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2])).loadFileAsData (mb);
    auto p = makeProc();
    p->setStateInformation (mb.getData(), (int) mb.getSize());
    std::cout << "program " << p->getCurrentProgram() << " (" << p->getProgramName (p->getCurrentProgram()) << "), preset name shown: \""
              << p->getPresetName() << "\"\n";
    juce::MemoryBlock again; p->getStateInformation (again);
    auto xml = juce::AudioProcessor::getXmlFromBinary (again.getData(), (int) again.getSize());
    if (xml != nullptr) std::cout << "saved again: version " << xml->getStringAttribute ("version") << ", presetName \"" << xml->getStringAttribute ("presetName") << "\"\n";
    // parameters that did not exist in the old state are at their defaults
    // (the 2.0 parameters are the ones after "verbmix", the last 1.x parameter)
    int nonDefault = 0;
    bool newer = false;
    juce::String which;
    for (auto* prm : p->getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
        {
            if (newer && std::abs (rp->getValue() - rp->getDefaultValue()) > 1.0e-6f) { ++nonDefault; which << " " << rp->getParameterID(); }
            if (rp->getParameterID() == "verbmix") newer = true;
        }
    std::cout << "2.0 parameters away from their default: " << nonDefault << which << "\n";
    return 0;
}

static int cmdMidi()
{
    const double sr = 48000.0;
    auto rms = [] (const juce::AudioBuffer<float>& b, int from, int to)
    {
        double s = 0; for (int c = 0; c < 2; ++c) for (int i = from; i < to; ++i) s += (double) b.getSample (c, i) * b.getSample (c, i);
        return 10.0 * std::log10 (s / (2.0 * (to - from)) + 1e-30);
    };
    auto run = [&] (VelvetSynthAudioProcessor& p, double seconds, std::function<void (int, juce::MidiBuffer&)> events)
    {
        const int block = 480, total = (int) (seconds * sr);
        juce::AudioBuffer<float> out (2, total), buf (2, block);
        for (int pos = 0, bi = 0; pos < total; pos += block, ++bi)
        {
            juce::MidiBuffer midi;
            events (bi, midi);
            buf.clear();
            p.processBlock (buf, midi);
            for (int c = 0; c < 2; ++c) out.copyFrom (c, pos, buf, c, 0, juce::jmin (block, total - pos));
        }
        return out;
    };
    // note-on with velocity 0 is a note-off
    {
        auto p = makeProc();
        auto out = run (*p, 2.0, [] (int bi, juce::MidiBuffer& m) {
            if (bi == 1) m.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
            if (bi == 20) m.addEvent (juce::MidiMessage (0x90, 60, 0), 0); });
        check (rms (out, 48000, 96000) < -100.0, "note-on with velocity 0 ends the note: " + juce::String (rms (out, 48000, 96000), 1) + " dB a second later");
    }
    // CC 120 (all sound off) silences at once, CC 123 (all notes off) releases
    for (int cc : { 120, 123 })
    {
        auto p = makeProc();
        auto out = run (*p, 1.5, [cc] (int bi, juce::MidiBuffer& m) {
            if (bi == 1) for (int k : { 48, 52, 55 }) m.addEvent (juce::MidiMessage::noteOn (1, k, (juce::uint8) 100), 0);
            if (bi == 30) m.addEvent (juce::MidiMessage::controllerEvent (1, cc, 0), 0); });
        const int at = 30 * 480;
        const double after = rms (out, at + 480, at + 960), late = rms (out, at + 48000, at + 52000);
        if (cc == 120) check (after < -100.0, "CC 120 all sound off: " + juce::String (after, 1) + " dB 10-20 ms later");
        else check (late < -100.0 && after > -60.0, "CC 123 all notes off: release tail " + juce::String (after, 1) + " dB, silent a second later (" + juce::String (late, 1) + " dB)");
    }
    // arpeggiator: 1/16 at 120 BPM (no host transport) = 8 notes per second, all in the held chord
    {
        std::set<int> notes;
        const int block = 480;
        vsynth::Arpeggiator arp; arp.prepare (sr);
        vsynth::Arpeggiator::Settings s; s.enabled = true; s.rate = 3; s.mode = 0; s.octaves = 2; s.gate = 0.5f;
        int count = 0; bool outside = false;
        for (int bi = 0; bi < 100; ++bi)
        {
            juce::MidiBuffer midi;
            if (bi == 0) for (int k : { 60, 64, 67 }) midi.addEvent (juce::MidiMessage::noteOn (1, k, (juce::uint8) 100), 0);
            arp.process (midi, block, s, 120.0, false, 0.0);
            for (const auto ev : midi)
                if (ev.getMessage().isNoteOn())
                {
                    ++count; notes.insert (ev.getMessage().getNoteNumber());
                    const int nn = ev.getMessage().getNoteNumber();
                    if (nn != 60 && nn != 64 && nn != 67 && nn != 72 && nn != 76 && nn != 79) outside = true;
                }
        }
        check (count >= 8 && count <= 9 && ! outside && notes.size() == 6, "arpeggiator 1/16 at 120 BPM, 2 octaves: " + juce::String (count) + " notes in 1 s, "
               + juce::String ((int) notes.size()) + " different keys, all from the chord");
        // host sync: with the transport running, steps land on the 1/16 grid
        vsynth::Arpeggiator arp2; arp2.prepare (sr);
        double ppq = 0.37;   // starts between two steps
        int firstAt = -1;
        for (int bi = 0; bi < 20 && firstAt < 0; ++bi)
        {
            juce::MidiBuffer midi;
            if (bi == 0) midi.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
            arp2.process (midi, block, s, 120.0, true, ppq);
            for (const auto ev : midi) if (ev.getMessage().isNoteOn() && firstAt < 0) firstAt = bi * block + ev.samplePosition;
            ppq += block / sr * 2.0;   // 120 BPM = 2 beats per second
        }
        const double expect = (0.5 - 0.37) / 2.0 * sr;   // next 1/16 (0.25 beat) after 0.37 is 0.5
        check (firstAt >= 0 && std::abs (firstAt - expect) <= 2.0, "arpeggiator host sync: first step at sample " + juce::String (firstAt) + ", the grid says " + juce::String (expect, 1));
    }
    // sustain pedal in every voice mode
    for (int mode = 0; mode < 4; ++mode)
    {
        auto p = makeProc();
        if (auto* m = p->apvts.getParameter ("mode")) m->setValueNotifyingHost (m->convertTo0to1 ((float) mode));
        if (auto* r = p->apvts.getParameter ("ar")) r->setValueNotifyingHost (r->convertTo0to1 (0.05f));
        auto out = run (*p, 2.0, [] (int bi, juce::MidiBuffer& m) {
            if (bi == 1) m.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
            if (bi == 5) m.addEvent (juce::MidiMessage::controllerEvent (1, 64, 127), 0);
            if (bi == 10) m.addEvent (juce::MidiMessage::noteOff (1, 60), 0);
            if (bi == 60) m.addEvent (juce::MidiMessage::controllerEvent (1, 64, 0), 0); });
        const double held = rms (out, 40 * 480, 55 * 480), after = rms (out, 85 * 480, 95 * 480);
        check (held > -40.0 && after < -90.0, "sustain pedal, mode " + juce::String (mode) + ": held " + juce::String (held, 1) + " dB, after pedal up " + juce::String (after, 1) + " dB");
    }
    std::cout << (failures == 0 ? "ALL PASSED" : juce::String (failures) + " FAILED") << std::endl;
    return failures;
}

static int cmdCpu (int argc, char** argv)
{
    const int program = argc > 2 ? juce::String (argv[2]).getIntValue() : 0;
    const double seconds = argc > 3 ? juce::String (argv[3]).getDoubleValue() : 5.0;
    const int reps = argc > 4 ? juce::String (argv[4]).getIntValue() : 3;
    double best = 1e9;
    for (int rep = 0; rep < reps; ++rep)
    {
        auto p = makeProc();
        p->setCurrentProgram (program);
        p->prepareToPlay (48000.0, 512);
        std::vector<Note> chord;
        for (int i = 0; i < 8; ++i) chord.push_back ({ 0.01, 100.0, 48 + i * 3, 0.8f });
        render (*p, 0.5, chord);   // warm up
        const auto t0 = std::chrono::steady_clock::now();
        // the notes keep sounding (note-offs at 100 s)
        {
            const int total = (int) (seconds * 48000.0), block = 512;
            juce::AudioBuffer<float> buf (2, block);
            juce::MidiBuffer midi;
            for (int pos = 0; pos < total; pos += block) { buf.clear(); p->processBlock (buf, midi); }
        }
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        best = juce::jmin (best, 100.0 * sec / seconds);
    }
    std::cout << "CPU, whole processor, 48 kHz / 512, 8-note chord held, program " << program << " ("
              << vsynth::factoryPresets()[(size_t) juce::jlimit (0, vsynth::factoryPresetCount() - 1, program)].name << "): "
              << juce::String (best, 2) << " % of one core (best of " << reps << ")\n";
    return 0;
}

// block-size independence of the whole processor: renders a pattern at several host block sizes
static int cmdBlocks (int argc, char** argv)
{
    const juce::String pat = argc > 2 ? juce::String (argv[2]) : juce::String ("melody");
    const int program = argc > 3 ? juce::String (argv[3]).getIntValue() : -1;
    auto make = [&] (int block) { auto p = makeProc (48000.0, block); if (program >= 0) { p->setCurrentProgram (program); p->prepareToPlay (48000.0, block); } return p; };
    auto refP = make (512);
    const auto notes = pattern (pat);
    auto ref = render (*refP, 2.0, notes, 48000.0, 512);
    for (int bs : { 1, 3, 7, 8, 9, 32, 333 })
    {
        auto p = make (bs);
        auto out = render (*p, 2.0, notes, 48000.0, bs);
        float worst = 0.0f; int first = -1;
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < out.getNumSamples(); ++i)
            {
                const float d = std::abs (out.getSample (c, i) - ref.getSample (c, i));
                if (d > 1.0e-4f && (first < 0 || i < first)) first = i;
                worst = juce::jmax (worst, d);
            }
        check (20.0 * std::log10 (worst + 1e-30) < -40.0, "block " + juce::String (bs) + ": max diff " + juce::String (20.0 * std::log10 (worst + 1e-30), 1)
               + " dB, first at " + juce::String (first / 48000.0, 4) + " s");
    }
    return failures == 0 ? 0 : 3;
}

// voice states after a part of a pattern (debugging)
static int cmdVoices (int argc, char** argv)
{
    const int block = argc > 2 ? juce::String (argv[2]).getIntValue() : 512;
    const double seconds = argc > 3 ? juce::String (argv[3]).getDoubleValue() : 1.0;
    auto p = makeProc (48000.0, block);
    render (*p, seconds, pattern ("melody"), 48000.0, block);
    const auto& e = p->getEngine();
    for (int i = 0; i < vsynth::Engine::kMaxVoices; ++i)
    {
        const auto& v = e.getVoice (i);
        if (! v.active() && v.note < 0) continue;
        std::cout << i << " note " << v.note << " age " << (int) v.age << " gate " << (int) v.gateOn << " active " << (int) v.active()
                  << " aenv " << v.aenv.getValue() << " fading " << (int) v.fading << "\n";
    }
    return 0;
}

int main (int argc, char** argv)
{
    if (argc < 2) { std::cerr << "usage: velvetsynth_tool snapshot|levels|state|midi|cpu ...\n"; return 1; }
    const juce::String cmd (argv[1]);
    if (cmd == "snapshot") return cmdSnapshot (argc, argv);
    juce::ScopedJuceInitialiser_GUI gui;
    if (cmd == "levels") return cmdLevels();
    if (cmd == "state")  return cmdState (argc, argv);
    if (cmd == "midi")   return cmdMidi();
    if (cmd == "cpu")    return cmdCpu (argc, argv);
    if (cmd == "blocks") return cmdBlocks (argc, argv);
    if (cmd == "voices") return cmdVoices (argc, argv);
    std::cerr << "unknown command\n";
    return 1;
}
