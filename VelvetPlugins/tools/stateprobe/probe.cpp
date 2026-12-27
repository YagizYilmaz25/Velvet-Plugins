// stateprobe – saves and restores VST3 states the way a DAW does, and renders audio, to compare two builds.
//   stateprobe info  <plugin.vst3> <out.json>
//   stateprobe save  <plugin.vst3> <outdir> [maxPrograms]      writes NNN.comp / NNN.ctrl / NNN.json
//   stateprobe check <plugin.vst3> <statedir> <outdir> [secs]  loads each NNN.comp/.ctrl, writes NNN.json (parameters),
//                                                              NNN.f32 (stereo audio) and NNN.re.comp (saved again)
#include "pluginterfaces/base/funknown.h"
#include "pluginterfaces/base/ipluginbase.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivstcomponent.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "pluginterfaces/vst/ivstevents.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include "pluginterfaces/vst/ivstprocesscontext.h"
#include "pluginterfaces/vst/ivstunits.h"
#include "public.sdk/source/common/memorystream.h"
#include "public.sdk/source/vst/hosting/hostclasses.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <thread>
#include <vector>
#if defined (_WIN32)
 #include <windows.h>
#elif defined (__APPLE__)
 #include <Cocoa/Cocoa.h>
#else
 #include <dlfcn.h>
#endif
using namespace Steinberg;
using namespace Steinberg::Vst;
namespace fs = std::filesystem;

static void pump (int ms)      // runs the message loop, as a DAW's main thread does
{
    const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds (ms);
    do {
       #if defined (_WIN32)
        MSG m; while (PeekMessageW (&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage (&m); DispatchMessageW (&m); }
        Sleep (2);
       #elif defined (__APPLE__)
        CFRunLoopRunInMode (kCFRunLoopDefaultMode, 0.005, false);
       #else
        std::this_thread::sleep_for (std::chrono::milliseconds (3));
       #endif
    } while (std::chrono::steady_clock::now() < end);
}

static std::string utf8 (const char16* s)
{
    std::string o;
    for (; *s; ++s)
    {
        const unsigned c = (unsigned short) *s;
        if (c < 0x80) o += (char) c;
        else if (c < 0x800) { o += (char) (0xc0 | (c >> 6)); o += (char) (0x80 | (c & 63)); }
        else { o += (char) (0xe0 | (c >> 12)); o += (char) (0x80 | ((c >> 6) & 63)); o += (char) (0x80 | (c & 63)); }
    }
    return o;
}
static std::string q (const std::string& s)
{
    std::string o = "\"";
    for (char c : s) { if (c == '"' || c == '\\') { o += '\\'; o += c; } else if ((unsigned char) c < 32) o += ' '; else o += c; }
    return o + "\"";
}
static std::string num (double v) { char b[64]; std::snprintf (b, sizeof b, "%.9g", v); return b; }

// the one helper hostclasses.cpp needs from the SDK's utility folder, which JUCE does not ship
#if __has_include("public.sdk/source/vst/utility/stringconvert.h")
 #include "public.sdk/source/vst/utility/stringconvert.h"
#endif
namespace Steinberg::Vst::StringConvert { bool convert (const std::string& s, String128 str) { size_t i = 0; for (; i < s.size() && i < 127; ++i) str[i] = (char16) s[i]; str[i] = 0; return true; } }

struct Handler : IComponentHandler
{
    tresult PLUGIN_API beginEdit (ParamID) override { return kResultOk; }
    tresult PLUGIN_API performEdit (ParamID, ParamValue) override { return kResultOk; }
    tresult PLUGIN_API endEdit (ParamID) override { return kResultOk; }
    tresult PLUGIN_API restartComponent (int32) override { return kResultOk; }
    tresult PLUGIN_API queryInterface (const TUID iid, void** obj) override
    { if (FUnknownPrivate::iidEqual (iid, IComponentHandler::iid) || FUnknownPrivate::iidEqual (iid, FUnknown::iid)) { *obj = this; return kResultOk; } *obj = nullptr; return kNoInterface; }
    uint32 PLUGIN_API addRef() override { return 1; }
    uint32 PLUGIN_API release() override { return 1; }
};

// stack-owned event list and parameter changes (JUCE ships the SDK without the ready-made ones)
#define PLAIN_UNKNOWN(I) \
    tresult PLUGIN_API queryInterface (const TUID iid, void** obj) override { if (FUnknownPrivate::iidEqual (iid, I::iid) || FUnknownPrivate::iidEqual (iid, FUnknown::iid)) { *obj = this; return kResultOk; } *obj = nullptr; return kNoInterface; } \
    uint32 PLUGIN_API addRef() override { return 1; } uint32 PLUGIN_API release() override { return 1; }
struct EventList : IEventList
{
    std::vector<Event> v;
    int32 PLUGIN_API getEventCount() override { return (int32) v.size(); }
    tresult PLUGIN_API getEvent (int32 i, Event& e) override { if (i < 0 || i >= (int32) v.size()) return kResultFalse; e = v[(size_t) i]; return kResultOk; }
    tresult PLUGIN_API addEvent (Event& e) override { v.push_back (e); return kResultOk; }
    PLAIN_UNKNOWN (IEventList)
};
struct ValueQueue : IParamValueQueue
{
    ParamID id = 0; std::vector<std::pair<int32, ParamValue>> v;
    ParamID PLUGIN_API getParameterId() override { return id; }
    int32 PLUGIN_API getPointCount() override { return (int32) v.size(); }
    tresult PLUGIN_API getPoint (int32 i, int32& o, ParamValue& x) override { if (i < 0 || i >= (int32) v.size()) return kResultFalse; o = v[(size_t) i].first; x = v[(size_t) i].second; return kResultOk; }
    tresult PLUGIN_API addPoint (int32 o, ParamValue x, int32& i) override { i = (int32) v.size(); v.push_back ({ o, x }); return kResultOk; }
    PLAIN_UNKNOWN (IParamValueQueue)
};
struct ParameterChanges : IParameterChanges
{
    std::vector<std::unique_ptr<ValueQueue>> v;
    int32 PLUGIN_API getParameterCount() override { return (int32) v.size(); }
    IParamValueQueue* PLUGIN_API getParameterData (int32 i) override { return i < 0 || i >= (int32) v.size() ? nullptr : v[(size_t) i].get(); }
    IParamValueQueue* PLUGIN_API addParameterData (const ParamID& id, int32& i) override
    {
        for (i = 0; i < (int32) v.size(); ++i) if (v[(size_t) i]->id == id) return v[(size_t) i].get();
        v.push_back (std::make_unique<ValueQueue>()); v.back()->id = id; return v.back().get();
    }
    PLAIN_UNKNOWN (IParameterChanges)
};

struct Module
{
    IPluginFactory* factory = nullptr;
   #if defined (_WIN32)
    HMODULE h = nullptr;
   #elif defined (__APPLE__)
    CFBundleRef b = nullptr;
   #else
    void* h = nullptr;
   #endif
    bool open (const fs::path& p)
    {
        using Get = IPluginFactory* (PLUGIN_API*) ();
       #if defined (_WIN32)
        fs::path dll = p;
        if (fs::is_directory (p)) dll = p / "Contents" / "x86_64-win" / p.filename();
        h = LoadLibraryW (dll.wstring().c_str());
        if (! h) { std::fprintf (stderr, "LoadLibrary failed %lu\n", GetLastError()); return false; }
        if (auto init = (bool (*)()) GetProcAddress (h, "InitDll")) init();
        auto get = (Get) GetProcAddress (h, "GetPluginFactory");
       #elif defined (__APPLE__)
        auto url = CFURLCreateFromFileSystemRepresentation (nullptr, (const UInt8*) p.c_str(), (CFIndex) p.string().size(), true);
        b = CFBundleCreate (nullptr, url);
        if (! b || ! CFBundleLoadExecutable (b)) { std::fprintf (stderr, "cannot load the bundle\n"); return false; }
        if (auto entry = (bool (*) (CFBundleRef)) CFBundleGetFunctionPointerForName (b, CFSTR ("bundleEntry"))) entry (b);
        auto get = (Get) CFBundleGetFunctionPointerForName (b, CFSTR ("GetPluginFactory"));
       #else
        const auto so = p / "Contents" / "x86_64-linux" / (p.stem().string() + ".so");
        h = dlopen (so.c_str(), RTLD_NOW | RTLD_LOCAL);
        if (! h) { std::fprintf (stderr, "%s\n", dlerror()); return false; }
        if (auto entry = (bool (*) (void*)) dlsym (h, "ModuleEntry")) entry (h);
        auto get = (Get) dlsym (h, "GetPluginFactory");
       #endif
        if (! get) return false;
        factory = get();
        return factory != nullptr;
    }
};

struct Plug
{
    IComponent* comp = nullptr; IAudioProcessor* proc = nullptr; IEditController* ctl = nullptr;
    IConnectionPoint *c1 = nullptr, *c2 = nullptr;
    Handler handler; bool single = false; std::string cid, cname;
    std::vector<ParameterInfo> params;

    bool create (Module& m, HostApplication& host)
    {
        for (int i = 0; i < m.factory->countClasses(); ++i)
        {
            PClassInfo ci; m.factory->getClassInfo (i, &ci);
            if (std::strcmp (ci.category, kVstAudioEffectClass) != 0) continue;
            char s[33]; FUID::fromTUID (ci.cid).toString (s); cid = s; cname = ci.name;
            if (m.factory->createInstance (ci.cid, IComponent::iid, (void**) &comp) != kResultOk) return false;
            break;
        }
        if (! comp || comp->initialize (&host) != kResultOk) return false;
        comp->queryInterface (IAudioProcessor::iid, (void**) &proc);
        if (comp->queryInterface (IEditController::iid, (void**) &ctl) == kResultOk && ctl) single = true;
        else
        {
            TUID c; if (comp->getControllerClassId (c) != kResultOk) return false;
            if (m.factory->createInstance (c, IEditController::iid, (void**) &ctl) != kResultOk || ! ctl) return false;
            ctl->initialize (&host);
        }
        ctl->setComponentHandler (&handler);
        comp->queryInterface (IConnectionPoint::iid, (void**) &c1); ctl->queryInterface (IConnectionPoint::iid, (void**) &c2);
        if (! single && c1 && c2) { c1->connect (c2); c2->connect (c1); }
        MemoryStream st; if (comp->getState (&st) == kResultOk) { st.seek (0, IBStream::kIBSeekSet, nullptr); ctl->setComponentState (&st); }
        readParams();
        return proc != nullptr;
    }
    void readParams() { params.clear(); for (int i = 0; i < ctl->getParameterCount(); ++i) { ParameterInfo p {}; ctl->getParameterInfo (i, p); params.push_back (p); } }
    void destroy()
    {
        if (! single && c1 && c2) { c1->disconnect (c2); c2->disconnect (c1); }
        if (c1) c1->release(); if (c2) c2->release();
        ctl->setComponentHandler (nullptr);
        if (! single) ctl->terminate();
        comp->terminate();
        ctl->release(); proc->release(); comp->release();
        ctl = nullptr; proc = nullptr; comp = nullptr;
    }
    static constexpr int kBlock = 512; static constexpr double kRate = 48000.0;
    void activate()
    {
        SpeakerArrangement in = SpeakerArr::kStereo, out = SpeakerArr::kStereo;
        const int nIn = comp->getBusCount (kAudio, kInput), nOut = comp->getBusCount (kAudio, kOutput);
        std::vector<SpeakerArrangement> ins ((size_t) std::max (1, nIn), in), outs ((size_t) std::max (1, nOut), out);
        proc->setBusArrangements (nIn ? ins.data() : nullptr, nIn, nOut ? outs.data() : nullptr, nOut);
        ProcessSetup s { kRealtime, kSample32, kBlock, kRate }; proc->setupProcessing (s);
        for (int i = 0; i < nIn; ++i) comp->activateBus (kAudio, kInput, i, i == 0);
        for (int i = 0; i < nOut; ++i) comp->activateBus (kAudio, kOutput, i, i == 0);
        for (int i = 0; i < comp->getBusCount (kEvent, kInput); ++i) comp->activateBus (kEvent, kInput, i, true);
        comp->setActive (true); proc->setProcessing (true);
    }
    void deactivate() { proc->setProcessing (false); comp->setActive (false); }

    int64 pos = 0;
    // one block; pc may carry parameter changes. Input: a decaying plucked chord pattern plus a voice-like glide.
    void block (IParameterChanges* pc, std::vector<float>* rec, bool sound)
    {
        const int nIn = comp->getBusCount (kAudio, kInput), nOut = comp->getBusCount (kAudio, kOutput);
        static std::vector<std::vector<float>> store (32, std::vector<float> (kBlock));
        std::vector<AudioBusBuffers> ib ((size_t) nIn), ob ((size_t) nOut);
        std::vector<std::vector<float*>> ptr; ptr.reserve ((size_t) (nIn + nOut));
        size_t k = 0;
        const auto chans = [&] (int dir, int i) { BusInfo bi {}; comp->getBusInfo (kAudio, dir, i, bi); SpeakerArrangement a = 0; proc->getBusArrangement (dir, i, a); int n = SpeakerArr::getChannelCount (a); return i == 0 ? n : (dir == kInput ? n : n); };
        for (int d = 0; d < 2; ++d)
            for (int i = 0; i < (d ? nOut : nIn); ++i)
            {
                const int n = chans (d ? kOutput : kInput, i); ptr.emplace_back();
                for (int c = 0; c < n; ++c) { auto& v = store[k++ % store.size()]; std::fill (v.begin(), v.end(), 0.0f); ptr.back().push_back (v.data()); }
                auto& b = d ? ob[(size_t) i] : ib[(size_t) i];
                b.numChannels = n; b.silenceFlags = 0; b.channelBuffers32 = ptr.back().data();
            }
        static const std::vector<float> file = [] { std::vector<float> v; if (auto* f = std::getenv ("PROBE_INPUT")) { std::ifstream i (f, std::ios::binary); float x; while (i.read ((char*) &x, 4)) v.push_back (x); } return v; }();
        if (nIn && sound && ! file.empty())      // a mono 48 kHz float recording instead of the built-in signal
        {
            for (int c = 0; c < ib[0].numChannels; ++c) for (int s = 0; s < kBlock; ++s) ib[0].channelBuffers32[c][s] = file[(size_t) ((pos + s) % (int64) file.size())];
        }
        else if (nIn && sound)
            for (int c = 0; c < ib[0].numChannels; ++c)
                for (int s = 0; s < kBlock; ++s)
                {
                    const double t = (double) (pos + s) / kRate, beat = std::fmod (t, 0.5), glide = 220.0 * (t < 1.0 ? t + 0.02 * std::sin (t * 31.0) : 1.0 + (t - 1.0) * 1.03);
                    double x = 0; for (int h = 1; h <= 6; ++h) x += std::sin (6.283185307 * 110.0 * h * beat) / h * std::exp (-beat * (3.0 + h));
                    x += 0.35 * std::sin (6.283185307 * glide) + 0.12 * std::sin (6.283185307 * 3.0 * glide);
                    ib[0].channelBuffers32[c][s] = (float) (0.35 * x * (c ? 0.9 : 1.0));
                }
        EventList ev; ParameterChanges po;
        if (sound && comp->getBusCount (kEvent, kInput) > 0)
        {
            static const int notes[] = { 48, 60, 64, 67 };
            const auto add = [&] (double at, bool on, int note)
            {
                const auto smp = (int64) (at * kRate); if (smp < pos || smp >= pos + kBlock) return;
                Event e {}; e.sampleOffset = (int32) (smp - pos);
                if (on) { e.type = Event::kNoteOnEvent; e.noteOn.pitch = (int16) note; e.noteOn.velocity = 0.8f; e.noteOn.noteId = note; }
                else { e.type = Event::kNoteOffEvent; e.noteOff.pitch = (int16) note; e.noteOff.velocity = 0.5f; e.noteOff.noteId = note; }
                ev.addEvent (e);
            };
            for (int i = 0; i < 4; ++i) { add (0.05 + 0.3 * i, true, notes[i]); add (0.05 + 0.3 * i + 0.55, false, notes[i]); }
        }
        ProcessContext ctx {}; ctx.state = ProcessContext::kPlaying | ProcessContext::kTempoValid | ProcessContext::kTimeSigValid | ProcessContext::kProjectTimeMusicValid | ProcessContext::kBarPositionValid | ProcessContext::kContTimeValid;
        ctx.sampleRate = kRate; ctx.projectTimeSamples = pos; ctx.continousTimeSamples = pos; ctx.tempo = 120.0; ctx.timeSigNumerator = 4; ctx.timeSigDenominator = 4;
        ctx.projectTimeMusic = (double) pos / kRate * 2.0; ctx.barPositionMusic = std::floor (ctx.projectTimeMusic / 4.0) * 4.0;
        ProcessData d; d.processMode = kRealtime; d.symbolicSampleSize = kSample32; d.numSamples = kBlock;
        d.numInputs = nIn; d.numOutputs = nOut; d.inputs = ib.data(); d.outputs = ob.data();
        d.inputParameterChanges = pc; d.outputParameterChanges = &po; d.inputEvents = &ev; d.processContext = &ctx;
        proc->process (d);
        if (rec && nOut) for (int s = 0; s < kBlock; ++s) for (int c = 0; c < 2; ++c) rec->push_back (ob[0].channelBuffers32[std::min (c, ob[0].numChannels - 1)][s]);
        pos += kBlock;
    }
    // sets parameters the way a DAW does: controller and processor both hear of it
    void set (const std::vector<std::pair<ParamID, double>>& v)
    {
        ParameterChanges pc;
        for (auto& [id, x] : v) { ctl->setParamNormalized (id, x); int32 i = 0; auto* pq = pc.addParameterData (id, i); int32 j = 0; pq->addPoint (0, x, j); }
        block (&pc, nullptr, false);
    }
    std::vector<char> state (bool controller)
    {
        MemoryStream s; if ((controller ? ctl->getState (&s) : comp->getState (&s)) != kResultOk) return {};
        return { s.getData(), s.getData() + s.getSize() };
    }
    void restore (std::vector<char> c, std::vector<char> e)
    {
        { MemoryStream s (c.data(), (TSize) c.size()); comp->setState (&s); }
        { MemoryStream s (c.data(), (TSize) c.size()); ctl->setComponentState (&s); }
        if (! e.empty()) { MemoryStream s (e.data(), (TSize) e.size()); ctl->setState (&s); }
    }
    std::string json()
    {
        std::string o = "{\"cid\":" + q (cid) + ",\"class\":" + q (cname) + ",\"latency\":" + num (proc->getLatencySamples()) + ",\"tail\":" + num (proc->getTailSamples()) + ",\"params\":[";
        bool first = true;
        for (auto& p : params)
        {
            if (p.unitId < 0) continue;
            String128 t {}; const double v = ctl->getParamNormalized (p.id); ctl->getParamStringByValue (p.id, v, t);
            o += (first ? "\n" : ",\n"); first = false;
            o += "{\"id\":" + std::to_string (p.id) + ",\"title\":" + q (utf8 (p.title)) + ",\"units\":" + q (utf8 (p.units)) + ",\"steps\":" + std::to_string (p.stepCount) + ",\"def\":" + num (p.defaultNormalizedValue)
               + ",\"flags\":" + std::to_string (p.flags) + ",\"v\":" + num (v) + ",\"text\":" + q (utf8 (t)) + "}";
        }
        return o + "]}\n";
    }
};

static void put (const fs::path& p, const void* d, size_t n) { std::ofstream f (p, std::ios::binary); f.write ((const char*) d, (std::streamsize) n); }
static std::vector<char> get (const fs::path& p) { std::ifstream f (p, std::ios::binary); return { std::istreambuf_iterator<char> (f), {} }; }
static bool cc (const ParameterInfo& p) { return utf8 (p.title).rfind ("MIDI CC", 0) == 0; }

int main (int argc, char** argv)
{
    if (argc < 4) { std::fprintf (stderr, "usage: info|save|check ...\n"); return 2; }
   #if defined (_WIN32)
    CoInitializeEx (nullptr, COINIT_APARTMENTTHREADED); SetErrorMode (SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
   #elif defined (__APPLE__)
    [NSApplication sharedApplication];
   #endif
    const std::string mode = argv[1]; const fs::path plugin = fs::absolute (fs::u8path (argv[2])), out = fs::u8path (argv[3]);
    Module m; if (! m.open (plugin)) { std::fprintf (stderr, "cannot open %s\n", argv[2]); return 3; }
    HostApplication host;
    if (mode == "info")
    {
        Plug p; if (! p.create (m, host)) return 4;
        const auto j = p.json(); put (out, j.data(), j.size()); p.destroy(); pump (50);
    }
    else if (mode == "save")
    {
        fs::create_directories (out);
        const int maxPrograms = argc > 4 ? std::atoi (argv[4]) : 12;
        int n = 0;
        Plug p; if (! p.create (m, host)) return 4;
        p.activate(); pump (60);
        const auto dump = [&] (const std::string& what)
        {
            pump (120); p.block (nullptr, nullptr, false); pump (30);
            char b[16]; std::snprintf (b, sizeof b, "%03d", n++);
            const auto c = p.state (false), e = p.state (true); const auto j = p.json();
            put (out / (std::string (b) + ".comp"), c.data(), c.size()); put (out / (std::string (b) + ".ctrl"), e.data(), e.size()); put (out / (std::string (b) + ".json"), j.data(), j.size());
            std::printf ("%s %s %zu bytes\n", b, what.c_str(), c.size());
        };
        dump ("default");
        const ParameterInfo* prog = nullptr;
        for (auto& i : p.params) if (i.flags & ParameterInfo::kIsProgramChange) prog = &i;
        if (prog && prog->stepCount > 0)
        {
            const int count = prog->stepCount + 1, step = std::max (1, count / std::max (1, maxPrograms));
            for (int i = 0; i < count; i += step) { p.set ({ { prog->id, (double) i / prog->stepCount } }); pump (40); String128 t {}; p.ctl->getParamStringByValue (prog->id, (double) i / prog->stepCount, t); dump ("program " + std::to_string (i) + " " + utf8 (t)); }
        }
        unsigned seed = 12345;
        for (int r = 0; r < 4; ++r)   // user-made settings: every parameter somewhere else
        {
            std::vector<std::pair<ParamID, double>> v;
            for (auto& i : p.params)
            {
                if ((i.flags & (ParameterInfo::kIsProgramChange | ParameterInfo::kIsReadOnly | ParameterInfo::kIsBypass)) || cc (i)) continue;
                seed = seed * 1103515245u + 12345u; double x = (double) ((seed >> 8) & 0xffff) / 65535.0;
                if (i.stepCount > 0) x = std::floor (x * (i.stepCount + 0.999)) / i.stepCount;
                v.push_back ({ i.id, x });
            }
            p.set (v); dump ("random " + std::to_string (r));
        }
        p.deactivate(); p.destroy(); pump (50);
    }
    else if (mode == "check" && argc > 4)
    {
        const fs::path states = out, dest = fs::u8path (argv[4]); const double secs = argc > 5 ? std::atof (argv[5]) : 2.0;
        fs::create_directories (dest);
        std::vector<fs::path> files; for (auto& f : fs::directory_iterator (states)) if (f.path().extension() == ".comp" && f.path().stem().string().find ('.') == std::string::npos) files.push_back (f.path());
        std::sort (files.begin(), files.end());
        for (auto& f : files)      // a new instance each, as when a project is opened
        {
            const auto stem = f.stem().string();
            Plug p; if (! p.create (m, host)) return 4;
            p.restore (get (f), get (states / (stem + ".ctrl")));
            p.activate(); pump (std::getenv ("PROBE_WAIT") ? std::atoi (std::getenv ("PROBE_WAIT")) : 700);                      // cabinets, captures and samples load in the background
            for (int i = 0; i < 12; ++i) p.block (nullptr, nullptr, false);
            pump (60); p.pos = 0;
            std::vector<float> a; const int blocks = (int) (secs * Plug::kRate / Plug::kBlock);
            for (int i = 0; i < blocks; ++i) p.block (nullptr, &a, true);
            pump (20);
            const auto j = p.json(); const auto c = p.state (false);
            put (dest / (stem + ".json"), j.data(), j.size()); put (dest / (stem + ".f32"), a.data(), a.size() * sizeof (float)); put (dest / (stem + ".re.comp"), c.data(), c.size());
            p.deactivate(); p.destroy(); pump (20);
        }
        std::printf ("%zu states\n", files.size());
    }
    else return 2;
    std::fflush (nullptr);
   #if defined (_WIN32)
    TerminateProcess (GetCurrentProcess(), 0);
   #endif
    std::_Exit (0);     // plugin unloading is pluginval's job
}
