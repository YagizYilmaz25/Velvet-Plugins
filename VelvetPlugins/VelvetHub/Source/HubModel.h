#pragma once
// Velvet Hub – catalogue, manifest, installed-version detection, download + install queue.

#include <juce_gui_extra/juce_gui_extra.h>
#include <juce_cryptography/juce_cryptography.h>
#include <atomic>
#include <deque>
#include <functional>

#if JUCE_WINDOWS
 #include <windows.h>
 #include <shellapi.h>
#endif

namespace hub
{
// Where the hub looks for the list of products. Releases of the public repo carry
// manifest.json plus one small Setup.exe per product (built by GitHub Actions).
inline juce::String manifestUrl()
{
    const auto env = juce::SystemStats::getEnvironmentVariable ("VELVET_HUB_MANIFEST", {});
    return env.isNotEmpty() ? env : juce::String ("https://github.com/YagizYilmaz25/Velvet-Audio/releases/latest/download/manifest.json");
}
inline juce::String hubVersion() { return "1.4.0"; }

//==============================================================================
inline int compareVersions (const juce::String& a, const juce::String& b)
{
    auto pa = juce::StringArray::fromTokens (a, ".", ""), pb = juce::StringArray::fromTokens (b, ".", "");
    for (int i = 0; i < juce::jmax (pa.size(), pb.size()); ++i)
    {
        const int x = i < pa.size() ? pa[i].getIntValue() : 0, y = i < pb.size() ? pb[i].getIntValue() : 0;
        if (x != y) return x < y ? -1 : 1;
    }
    return 0;
}

inline juce::String formatSize (juce::int64 bytes)
{
    if (bytes <= 0) return {};
    if (bytes < 1024 * 1024) return juce::String (juce::jmax<juce::int64> (1, bytes / 1024)) + " KB";
    return (bytes < 10 * 1024 * 1024 ? juce::String ((double) bytes / (1024.0 * 1024.0), 1) : juce::String (juce::roundToInt ((double) bytes / (1024.0 * 1024.0)))) + " MB";
}

//==============================================================================
struct Product
{
    juce::String id, name, category, tagline, vst3;   // vst3 = bundle folder name, used to detect a copy installed by the all-in-one setup
    juce::uint32 colour = 0xff808080;
    juce::int64 approxSize = 0;

    // from the manifest
    juce::String latest, url, sha256;
    juce::int64 size = 0;

    // on this computer
    juce::String installed;          // "" = not installed, "?" = found but no version recorded
    bool hasUninstaller = false;

    // job state (message thread)
    enum class State { idle, queued, downloading, installing, uninstalling, failed };
    State state = State::idle;
    juce::String message;
    std::shared_ptr<std::atomic<float>> progress = std::make_shared<std::atomic<float>> (0.0f);

    bool isInstalled() const { return installed.isNotEmpty(); }
    bool updateAvailable() const { return isInstalled() && latest.isNotEmpty() && (installed == "?" || compareVersions (installed, latest) < 0); }
    bool busy() const { return state == State::queued || state == State::downloading || state == State::installing || state == State::uninstalling; }
    juce::int64 displaySize() const { return size > 0 ? size : approxSize; }
};

inline std::vector<Product> catalogue()
{
    auto mb = [] (int n) { return (juce::int64) n * 1024 * 1024; };
    return {
        { "amp",       "Velvet Amp",       "Gitar",      juce::String::fromUTF8 ("Amfi programı: 231 gerçek amfi ve pedal kaydı (NAM), BassPick bas amfisi, pedalbord, kabin, ASIO ile canlı çalma."), "Velvet Amp.vst3",       0xfff2b544, mb (110) },
        { "mixdoc",    "Velvet Lens",        juce::String::fromUTF8 ("Araç"), juce::String::fromUTF8 ("Şarkını dinler, mix ve master eksiklerini bulur, nasıl düzelteceğini anlatır: LUFS, frekans, stereo, referans."), "", 0xff6fd0ff, mb (8) },
        { "drummer",   "Velvet Drummer",   juce::String::fromUTF8 ("Araç"), juce::String::fromUTF8 ("Şarkını dinler, seçtiğin türde bateri yazar (MIDI): jazz, pop, rock, trap, funk, roman..."), "", 0xffff7a8a, mb (8) },
        { "drive",     "Velvet Drive",     "Gitar",      juce::String::fromUTF8 ("Overdrive / distortion / fuzz pedalı, tüplü amfi ve kabin. Tek eklentide gitar sesi."),            "Velvet Drive.vst3",     0xffd9822b, mb (6) },
        { "piano",     "Velvet Piano",     juce::String::fromUTF8 ("Enstrüman"),  juce::String::fromUTF8 ("Grand, duvar piyanosu, soft ve lo-fi piyano. Gerçek piyano örnekleri."),                           "Velvet Piano.vst3",     0xffe8e1d0, mb (70) },
        { "synth",     "Velvet Synth",     juce::String::fromUTF8 ("Enstrüman"),  juce::String::fromUTF8 ("4 osilatörlü analog synth: 24 dB ladder filtre, poly / mono / unison / parafonik, drive, chorus, arpej."), "Velvet Synth.vst3",     0xffc8ff4d, mb (6) },
        { "bass808",   "Velvet Magma",     juce::String::fromUTF8 ("Enstrüman"),  juce::String::fromUTF8 ("808 bas (eski adı: Velvet 808): slide, punch, harmonikler, 7 tip aliasing'siz distortion, temiz mono sub, glue, clipper. 50 hazır ses."), "Velvet 808.vst3",       0xffff8a3d, mb (6) },
        { "sampler",   "Velvet Sampler",   juce::String::fromUTF8 ("Enstrüman"),  juce::String::fromUTF8 ("Sesi sürükle bırak, dilimle, klavyeyle çal. Klasik ve dilim modları."),                           "Velvet Sampler.vst3",   0xff6fd0ff, mb (6) },
        { "vox",       "Velvet Vox",       "Efekt",      juce::String::fromUTF8 ("Otomatik vokal zinciri: vokalini dinler; autotune, gate, EQ, de-esser, kompresör, saturasyon, reverb ve delay'i sesine göre kurar. 50 sanatçı tonu."), "Velvet Vox.vst3",       0xffff6f9c, mb (6) },
        { "tune",      "Velvet Tune",      "Efekt",      juce::String::fromUTF8 ("Autotune: doğal düzeltmeden sert robot sesine. Tonu kendisi bulur, formantı korur, MIDI ile nota seçilir, canlı mod."), "Velvet Tune.vst3",      0xff4ff0c8, mb (5) },
        { "rewind",    "Velvet Rewind",    "Efekt",      juce::String::fromUTF8 ("Ters reverb: yankı notanın önünde yükselip notaya bağlanır (pre-verb) ya da notadan sonra ters kuyruk olarak gelir. Tempoya kilitli."), "Velvet Rewind.vst3",    0xffc59bff, mb (5) },
        { "comp",      "Velvet Comp",      "Efekt",      juce::String::fromUTF8 ("Kompresör: davul ve mix bus'ı toparlar. Bus (VCA), FET (All Buttons dahil), Opto ve Clean karakterleri, paralel mix, 20 hazır ayar."), "Velvet Comp.vst3",      0xffffb347, mb (5) },
        { "limit",     "Velvet Limit",     "Efekt",      juce::String::fromUTF8 ("Master limiter ve LUFS ölçer: şarkını Spotify, Apple Music, YouTube seviyesine getirir. True peak tavan, AUTO kazanç, clipper, 12 hazır ayar."), "Velvet Limit.vst3",     0xffff5a4e, mb (5) },
        { "lofi",      "Velvet Lofi",      "Efekt",      juce::String::fromUTF8 ("Lofi ve eski kayıt tınısı: kaset wow / flutter ve saturasyonu, plak cızırtısı, bit crusher, sample rate düşürme. 15 hazır ayar."), "Velvet Lofi.vst3",      0xffffb27a, mb (5) },
        { "reverb",    "Velvet Reverb",    "Efekt",      juce::String::fromUTF8 ("16 hatlı FDN ve plate reverb: oda, salon, plate, ducking."),                                       "Velvet Reverb.vst3",    0xff8f7cff, mb (5) },
        { "eq",        "Velvet EQ",        "Efekt",      juce::String::fromUTF8 ("8 bantlı profesyonel EQ, canlı analizör ve M/S."),                                                 "Velvet EQ.vst3",        0xff4fd1a5, mb (5) },
        { "delay",     "Velvet Delay",     "Efekt",      "Tape, BBD, dijital ve diffuse delay. Ping-pong, ducking, freeze.",                               "Velvet Delay.vst3",     0xff2fb3b8, mb (5) },
        { "chorus",    "Velvet Chorus",    "Efekt",      "Juno I / II, Dimension, Ensemble ve Wide chorus.",                                                 "Velvet Chorus.vst3",    0xff4f9fd0, mb (5) },
        { "sidechain", "Velvet Sidechain", "Efekt",      juce::String::fromUTF8 ("Eğri çizerek sidechain pompası; tetikleyiciler ve çok bantlı mod."),                              "Velvet Sidechain.vst3", 0xffff6b8a, mb (5) },
        { "halftime",  "Velvet HalfTime",  "Efekt",      juce::String::fromUTF8 ("Tempoya kilitli yarı hız: tape ya da perdeyi koruyan mod."),                                       "Velvet HalfTime.vst3",  0xffffa35c, mb (5) },
        { "layer",     "Velvet Layer",     "Efekt",      juce::String::fromUTF8 ("Sese uyumlu armonik katmanlar ekler: genişlik, doku, hareket."),                                   "Velvet Layer.vst3",     0xffb48cff, mb (5) },
    };
}

//==============================================================================
// Installed-version detection. Every Velvet installer (single product or all-in-one) writes
// HKLM\SOFTWARE\Velvet Audio\Products\<id>\Version; a VST3 folder without that value counts as "?".
inline juce::File vst3Folder()
{
   #if JUCE_WINDOWS
    return juce::File (juce::SystemStats::getEnvironmentVariable ("CommonProgramW6432", "C:\\Program Files\\Common Files")).getChildFile ("VST3");
   #elif JUCE_MAC
    return juce::File ("/Library/Audio/Plug-Ins/VST3");
   #else
    return juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile (".vst3");
   #endif
}

inline juce::String appIdFor (const juce::String& id) { return "VelvetAudio." + id; }

// macOS: where the .pkg of each product puts things
inline juce::File macVersionFile (const juce::String& id) { return juce::File ("/Library/Application Support/Velvet Audio/Products").getChildFile (id + ".version"); }
inline juce::String macAppName (const juce::String& id)
{
    if (id == "amp") return "Velvet Amp";
    if (id == "drummer") return "Velvet Drummer";
    if (id == "mixdoc") return "Velvet Lens";
    if (id == "hub") return "Velvet Hub";
    return {};
}
inline juce::String shellQuote (const juce::String& s) { return "'" + s.replace ("'", "'\\''") + "'"; }

inline void detectInstalled (Product& p)
{
   #if JUCE_WINDOWS
    const juce::String key = "HKEY_LOCAL_MACHINE\\SOFTWARE\\Velvet Audio\\Products\\" + p.id + "\\Version";
    p.installed = juce::WindowsRegistry::getValue (key, {});
    const juce::String un = "HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\" + appIdFor (p.id) + "_is1\\UninstallString";
    p.hasUninstaller = juce::WindowsRegistry::getValue (un, {}).isNotEmpty();
   #elif JUCE_MAC
    // every Velvet .pkg writes /Library/Application Support/Velvet Audio/Products/<id>.version
    const auto vf = macVersionFile (p.id);
    p.installed = vf.existsAsFile() ? vf.loadFileAsString().trim() : juce::String();
    p.hasUninstaller = vf.existsAsFile();
    if (p.installed.isEmpty() && macAppName (p.id).isNotEmpty() && juce::File ("/Applications").getChildFile (macAppName (p.id) + ".app").exists()) p.installed = "?";
   #else
    // development builds: a JSON file stands in for the registry
    p.installed = {};
    p.hasUninstaller = false;
    const juce::File fake (juce::SystemStats::getEnvironmentVariable ("VELVET_HUB_FAKE_STATE", {}));
    const auto state = fake.existsAsFile() ? juce::JSON::parse (fake) : juce::var();
    if (auto* o = state.getDynamicObject())
        if (o->hasProperty (p.id)) { p.installed = o->getProperty (p.id).toString(); p.hasUninstaller = true; }
   #endif
    if (p.installed.isEmpty() && p.vst3.isNotEmpty() && vst3Folder().getChildFile (p.vst3).exists()) p.installed = "?";
}

inline juce::String uninstallCommand (const Product& p)
{
   #if JUCE_WINDOWS
    return juce::WindowsRegistry::getValue ("HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\" + appIdFor (p.id) + "_is1\\UninstallString", {}).unquoted();
   #elif JUCE_MAC
    // a shell command (run as admin) that removes everything the product's .pkg installed
    juce::StringArray paths;
    if (p.vst3.isNotEmpty())
    {
        paths.add ("/Library/Audio/Plug-Ins/VST3/" + p.vst3);
        paths.add ("/Library/Audio/Plug-Ins/Components/" + p.vst3.upToLastOccurrenceOf (".vst3", false, false) + ".component");
    }
    if (macAppName (p.id).isNotEmpty()) paths.add ("/Applications/" + macAppName (p.id) + ".app");
    if (p.id == "piano") paths.add ("/Library/Velvet Audio/Velvet Piano");
    if (p.id == "amp") paths.add ("/Library/Velvet Audio/Velvet Amp");
    paths.add (macVersionFile (p.id).getFullPathName());
    juce::String cmd = "rm -rf";
    for (auto& s : paths) cmd << " " << shellQuote (s);
    cmd << "; pkgutil --forget com.velvetaudio." << p.id << " >/dev/null 2>&1; true";
    return cmd;
   #else
    juce::ignoreUnused (p);
    return {};
   #endif
}

//==============================================================================
struct Manifest
{
    bool ok = false;
    juce::String error, release, hubLatest, hubUrl;
    struct Entry { juce::String version, url, sha256; juce::int64 size = 0; };   // for this platform
    std::map<juce::String, Entry> entries;

    static Manifest parse (const juce::String& text)
    {
        Manifest m;
        auto v = juce::JSON::parse (text);
        auto* o = v.getDynamicObject();
        if (o == nullptr) { m.error = juce::String::fromUTF8 ("manifest okunamadı"); return m; }
        m.release = o->getProperty ("release").toString();
        if (auto* h = o->getProperty ("hub").getDynamicObject())
        {
            m.hubLatest = h->getProperty ("version").toString();
           #if JUCE_MAC
            m.hubUrl = h->getProperty ("macUrl").toString();
           #else
            m.hubUrl = h->getProperty ("url").toString();
           #endif
        }
        if (auto* arr = o->getProperty ("products").getArray())
            for (auto& e : *arr)
                if (auto* po = e.getDynamicObject())
                {
                   #if JUCE_MAC
                    // macOS: the "mac" object holds the .pkg (missing = no Mac build of that product yet)
                    auto* mo = po->getProperty ("mac").getDynamicObject();
                    if (mo == nullptr) continue;
                    m.entries[po->getProperty ("id").toString()] = { mo->getProperty ("version").toString(), mo->getProperty ("url").toString(),
                                                                       mo->getProperty ("sha256").toString().toLowerCase(), (juce::int64) mo->getProperty ("size") };
                   #else
                    m.entries[po->getProperty ("id").toString()] = { po->getProperty ("version").toString(), po->getProperty ("url").toString(),
                                                                       po->getProperty ("sha256").toString().toLowerCase(), (juce::int64) po->getProperty ("size") };
                   #endif
                }
        m.ok = ! m.entries.empty();
        if (! m.ok) m.error = juce::String::fromUTF8 ("manifest boş");
        return m;
    }
};

inline juce::File dataDir()
{
    auto d = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Velvet Audio").getChildFile ("Velvet Hub");
    d.createDirectory();
    return d;
}
inline juce::File downloadDir()
{
    auto d = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("VelvetHub");
    d.createDirectory();
    return d;
}

// Blocking download with progress (0..1). Returns an error message or {} on success.
inline juce::String download (const juce::String& url, const juce::File& dest, std::atomic<float>& progress, const std::atomic<bool>& cancel)
{
    int status = 0;
    juce::StringPairArray headers;
    auto opts = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                    .withConnectionTimeoutMs (20000).withNumRedirectsToFollow (10)
                    .withStatusCode (&status).withResponseHeaders (&headers)
                    .withExtraHeaders ("User-Agent: VelvetHub/" + hubVersion());
    auto in = juce::URL (url).createInputStream (opts);
    if (in == nullptr) return juce::String::fromUTF8 ("bağlantı kurulamadı");
    if (status != 0 && status >= 400) return juce::String::fromUTF8 ("sunucu hatası (") + juce::String (status) + ")";
    dest.deleteFile();
    juce::FileOutputStream out (dest);
    if (! out.openedOk()) return juce::String::fromUTF8 ("dosya yazılamadı");
    const auto total = in->getTotalLength();
    juce::HeapBlock<char> buf (1 << 16);
    juce::int64 done = 0;
    for (;;)
    {
        if (cancel.load()) return "iptal edildi";
        const int n = in->read (buf.get(), 1 << 16);
        if (n < 0) return "indirme kesildi";
        if (n == 0) { if (in->isExhausted() || total <= 0 || done >= total) break; juce::Thread::sleep (5); continue; }
        if (! out.write (buf.get(), (size_t) n)) return "disk dolu olabilir";
        done += n;
        if (total > 0) progress.store ((float) ((double) done / (double) total));
    }
    out.flush();
    if (total > 0 && done < total) return juce::String::fromUTF8 ("indirme yarım kaldı");
    return {};
}

// SHA-256 of a file, read in 1 MB blocks (JUCE's SHA256(File) reads 64 bytes per system call,
// which made checking a 100 MB installer take seconds of CPU).
inline juce::String sha256Hex (const juce::File& f)
{
    auto raw = f.createInputStream();
    if (raw == nullptr) return {};
    juce::BufferedInputStream in (raw.release(), 1 << 20, true);
    return juce::SHA256 (in, -1).toHexString();
}

//==============================================================================
// Runs a list of commands with administrator rights: the hub starts a second copy of itself
// elevated (one UAC prompt for the whole batch) which runs each installer and writes exit codes.
struct ElevatedBatch
{
    struct Cmd { juce::String id, exe, args; };

    // returns per-id exit codes (-1 = could not run); error set if the batch could not start at all
    static std::map<juce::String, int> run (const std::vector<Cmd>& cmds, juce::String& error)
    {
        std::map<juce::String, int> result;
        auto dir = downloadDir();
        auto listFile = dir.getChildFile ("batch.txt"), resFile = dir.getChildFile ("batch_result.txt");
        juce::String list;
        for (auto& c : cmds) list << c.id << "\t" << c.exe << "\t" << c.args << "\n";
        listFile.replaceWithText (list);
        resFile.deleteFile();
       #if JUCE_WINDOWS
        const auto self = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getFullPathName();
        const juce::String params = "--run-batch \"" + listFile.getFullPathName() + "\" \"" + resFile.getFullPathName() + "\"";
        SHELLEXECUTEINFOW sei {};
        sei.cbSize = sizeof (sei);
        sei.fMask = SEE_MASK_NOCLOSEPROCESS;
        sei.lpVerb = L"runas";
        const wchar_t* wFile = self.toWideCharPointer();
        const wchar_t* wParams = params.toWideCharPointer();
        sei.lpFile = wFile;
        sei.lpParameters = wParams;
        sei.nShow = SW_HIDE;
        if (! ShellExecuteExW (&sei) || sei.hProcess == nullptr)
        {
            error = GetLastError() == ERROR_CANCELLED ? juce::String::fromUTF8 ("yönetici izni verilmedi") : juce::String::fromUTF8 ("kurulum başlatılamadı");
            return result;
        }
        WaitForSingleObject (sei.hProcess, INFINITE);
        CloseHandle (sei.hProcess);
       #elif JUCE_MAC
        // one shell script for the whole batch, run once with administrator rights (one password prompt)
        auto script = dir.getChildFile ("batch.sh");
        juce::String sh = "#!/bin/sh\n";
        for (auto& c : cmds)
            sh << shellQuote (c.exe) << " " << c.args << " >/dev/null 2>&1; echo \"" << c.id << "\t$?\" >> " << shellQuote (resFile.getFullPathName()) << "\n";
        sh << "killall -9 AudioComponentRegistrar >/dev/null 2>&1; true\n";
        script.replaceWithText (sh);
        juce::ChildProcess cp;
        const juce::String apple = "do shell script \"/bin/sh " + shellQuote (script.getFullPathName()).replace ("\"", "\\\"") + "\" with administrator privileges";
        if (! cp.start (juce::StringArray { "/usr/bin/osascript", "-e", apple })) { error = juce::String::fromUTF8 ("kurulum başlatılamadı"); return result; }
        cp.waitForProcessToFinish (-1);
        if (! resFile.existsAsFile()) { error = juce::String::fromUTF8 ("yönetici izni verilmedi"); return result; }
       #else
        runBatchFile (listFile, resFile);   // development: no elevation
       #endif
        for (auto& line : juce::StringArray::fromLines (resFile.loadFileAsString()))
            if (line.contains ("\t")) result[line.upToFirstOccurrenceOf ("\t", false, false)] = line.fromFirstOccurrenceOf ("\t", false, false).getIntValue();
        return result;
    }

    // executed inside the elevated copy
    static void runBatchFile (const juce::File& listFile, const juce::File& resFile)
    {
        juce::String res;
        for (auto& line : juce::StringArray::fromLines (listFile.loadFileAsString()))
        {
            auto parts = juce::StringArray::fromTokens (line, "\t", "");
            if (parts.size() < 2) continue;
            int code = -1;
           #if JUCE_WINDOWS
            juce::String cmd = "\"" + parts[1] + "\" " + (parts.size() > 2 ? parts[2] : juce::String());
            STARTUPINFOW si {}; si.cb = sizeof (si);
            PROCESS_INFORMATION pi {};
            const wchar_t* wide = cmd.toWideCharPointer();
            std::vector<wchar_t> mutableCmd (wide, wide + wcslen (wide) + 1);
            if (CreateProcessW (nullptr, mutableCmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi))
            {
                WaitForSingleObject (pi.hProcess, INFINITE);
                DWORD ec = 1; GetExitCodeProcess (pi.hProcess, &ec); code = (int) ec;
                CloseHandle (pi.hProcess); CloseHandle (pi.hThread);
            }
           #else
            // simulate: record the product as installed / removed in the fake state file
            const juce::File fake (juce::SystemStats::getEnvironmentVariable ("VELVET_HUB_FAKE_STATE", {}));
            if (fake.getFullPathName().isNotEmpty())
            {
                auto v = fake.existsAsFile() ? juce::JSON::parse (fake) : juce::var (new juce::DynamicObject());
                if (auto* o = v.getDynamicObject())
                {
                    if (parts[2].contains ("UNINSTALL")) o->removeProperty (parts[0]);
                    else o->setProperty (parts[0], parts[2].fromFirstOccurrenceOf ("VER=", false, false).upToFirstOccurrenceOf (" ", false, false));
                    fake.replaceWithText (juce::JSON::toString (v));
                }
            }
            code = 0;
           #endif
            res << parts[0] << "\t" << code << "\n";
            resFile.replaceWithText (res);
        }
    }
};

inline juce::String installerArgs (const Product& p, const juce::File& pkg = {})
{
    juce::ignoreUnused (p, pkg);
   #if JUCE_MAC
    return "-pkg " + shellQuote (pkg.getFullPathName()) + " -target /";
   #endif
    return "/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /SP- /CLOSEAPPLICATIONS"
         #if ! JUCE_WINDOWS
           + juce::String (" VER=") + p.latest
         #endif
        ;
}

inline void openFolder (const juce::File& f) { if (f.exists()) f.startAsProcess(); else f.getParentDirectory().startAsProcess(); }
} // namespace hub
