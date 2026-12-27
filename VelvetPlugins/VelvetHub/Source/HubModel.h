#pragma once
// Velvet Hub – catalogue, manifest, installed-version detection, download + install queue.

#include <juce_gui_extra/juce_gui_extra.h>
#include <juce_cryptography/juce_cryptography.h>
#include "HubAssets.h"
#include <atomic>
#include <deque>
#include <functional>

#if JUCE_WINDOWS
 #include <windows.h>
 #include <shellapi.h>
 #include <tlhelp32.h>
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
inline juce::String hubVersion() { return "2.1.0"; }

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
    juce::String formerName;         // shown for one release after a rename, so people still find it
    juce::String aliases;            // other earlier names, space separated; only used by the search box
    juce::String shortText;          // one short sentence for the card and the top of the product page
    juce::String facts;              // up to three "big text|label" pairs separated by ';' for the product page

    juce::String addonOf;            // id of the product this one extends: optional, never part of "install everything"

    juce::String notes;              // "what's new" from the manifest

    // from the manifest
    juce::String latest, url, sha256;
    juce::int64 size = 0;

    // on this computer
    juce::String installed;          // "" = not installed, "?" = found but no version recorded
    bool hasUninstaller = false;

    // job state (message thread)
    enum class State { idle, queued, downloading, ready, installing, uninstalling, failed };   // ready = downloaded, waits for the installer
    State state = State::idle;
    juce::String message;
    std::shared_ptr<std::atomic<float>> progress = std::make_shared<std::atomic<float>> (0.0f);

    bool isAddon() const { return addonOf.isNotEmpty(); }
    bool isInstalled() const { return installed.isNotEmpty(); }
    bool updateAvailable() const { return isInstalled() && latest.isNotEmpty() && (installed == "?" || compareVersions (installed, latest) < 0); }
    bool busy() const { return stoppable() || state == State::installing || state == State::uninstalling; }
    bool stoppable() const { return state == State::queued || state == State::downloading || state == State::ready; }
    juce::int64 displaySize() const { return size > 0 ? size : approxSize; }
};

inline std::vector<Product> catalogue()
{
    auto mb = [] (int n) { return (juce::int64) n * 1024 * 1024; };
    return {
        // BEGIN GENERATED catalogue (installer/sync_catalogue.py writes this from installer/catalog.json)
        { "amp", juce::String ("Velvet AmpRig"), juce::String ("Gitar"), juce::String::fromUTF8 ("Amfi programı: 11 elektro gitar amfisi, 3 akustik gitar amfisi ve piezo düzeltmesi, BassPick bas amfisi, pedalbord, çift mikrofonlu kabin, canlı çalma. İstersen AmpRig Kayıt Paketi ile 231 topluluk kaydı ekleyebilirsin."), juce::String ("Velvet Amp.vst3"), 0xffe9b75a, mb (7), juce::String ("Velvet Amp"), juce::String ("Velvet Citadel"), juce::String::fromUTF8 ("Gitar ve bas için amfi simülasyonu."), juce::String::fromUTF8 ("11|elektro gitar amfisi;3|akustik gitar amfisi;59|hazır ayar") },
        { "ampcaps", juce::String::fromUTF8 ("AmpRig Kayıt Paketi"), juce::String ("Gitar"), juce::String::fromUTF8 ("AmpRig için isteğe bağlı ek: NAM topluluğunun kaydettiği 231 amfi ve pedal. AmpRig bu paket olmadan da eksiksiz çalışır. Eski sürümden kayıtların varsa yeniden indirmen gerekmez. Kayıtlar GNU GPL v3 lisansıyla dağıtılır, kaydedenlerin adları paketin içinde yazar."), juce::String (""), 0xffc9a26a, mb (28), juce::String (""), juce::String (""), juce::String::fromUTF8 ("AmpRig'e 231 amfi ve pedal kaydı ekler."), juce::String::fromUTF8 ("231|amfi ve pedal kaydı;NAM|topluluğundan;GPL v3|açık lisans"), juce::String ("amp") },
        { "mixdoc", juce::String ("Velvet MixCheck"), juce::String::fromUTF8 ("Araç"), juce::String::fromUTF8 ("Şarkını dinler, mix ve master eksiklerini bulur, nasıl düzelteceğini anlatır: LUFS, true peak, PSR, frekans, stereo, Spotify ve Apple Music seviyesi, referans karşılaştırma."), juce::String (""), 0xff6fc6f2, mb (8), juce::String ("Velvet Lens"), juce::String ("Velvet Mix Doktoru"), juce::String::fromUTF8 ("Mix'ini inceler, neyi düzelteceğini söyler."), juce::String::fromUTF8 ("LUFS|ve true peak ölçümü;Spotify|ve Apple Music seviyesi;Referans|şarkıyla karşılaştırma") },
        { "drummer", juce::String ("Velvet BeatMaker"), juce::String::fromUTF8 ("Araç"), juce::String::fromUTF8 ("Şarkını dinler, seçtiğin türde bateri yazar (MIDI): 25 tür; house, drill, reggaeton, afrobeats, metal, halay... Gerçek davulcu gibi kayan zamanlama."), juce::String (""), 0xff7fb4e8, mb (8), juce::String ("Velvet Drummer"), juce::String ("Velvet Tokmak"), juce::String::fromUTF8 ("Şarkına uygun davul yazar."), juce::String::fromUTF8 ("25|müzik türü;MIDI|olarak davul partisi;Doğal|zamanlama") },
        { "ud", juce::String ("Velvet Ud"), juce::String::fromUTF8 ("Enstrüman"), juce::String::fromUTF8 ("Fiziksel modelle çalan ud: 22 makam (Türk 53 koma ve Arap çeyrek ses), segah ve hüzzam karar komaları, kendi akordun, tremolo, perdesiz sapta kaydırma, MTS-ESP desteği. 16 hazır ses."), juce::String ("Velvet Ud.vst3"), 0xffe0a35c, mb (6), juce::String (""), juce::String (""), juce::String::fromUTF8 ("22 makamla çalınabilen gerçekçi ud."), juce::String::fromUTF8 ("22|makam;53|komalı Türk ses sistemi;16|hazır ses") },
        { "drive", juce::String ("Velvet Overdrive"), juce::String ("Gitar"), juce::String::fromUTF8 ("Tek eklentide gitar rigi: overdrive / distortion / fuzz pedalı, 11 lambalı amfi modeli, çift mikrofonlu kabin ve noise gate."), juce::String ("Velvet Drive.vst3"), 0xffff8a4c, mb (6), juce::String ("Velvet Drive"), juce::String ("Velvet Kiln"), juce::String::fromUTF8 ("Gitar için distortion, amfi ve kabin."), juce::String::fromUTF8 ("3|pedal: overdrive, distortion, fuzz;11|lambalı amfi modeli;2|kabin mikrofonu") },
        { "piano", juce::String ("Velvet Piano"), juce::String::fromUTF8 ("Enstrüman"), juce::String::fromUTF8 ("Gerçek konser kuyruklu ve duvar piyanosu: 10 vuruş katmanı, tel rezonansı, yarım pedal, sostenuto ve una corda, gerçek akort genişletme, 24 hazır ses."), juce::String ("Velvet Piano.vst3"), 0xffead9b0, mb (100), juce::String (""), juce::String ("Velvet Sedef"), juce::String ("Kuyruklu piyano ve duvar piyanosu."), juce::String::fromUTF8 ("10|vuruş katmanı;24|hazır ses;2|gerçek piyano") },
        { "synth", juce::String ("Velvet PolySynth"), juce::String::fromUTF8 ("Enstrüman"), juce::String::fromUTF8 ("4 osilatörlü synth: analog dalgalar ve 8 dalga tablosu, oranlı FM, ring mod, 8 sesli süper unison, ladder ve SEM filtreler, 8 yuvalı mod matrisi, arpej. Aramalı tarayıcıyla 430 hazır ses."), juce::String ("Velvet Synth.vst3"), 0xffb9f25a, mb (6), juce::String ("Velvet Synth"), juce::String ("Velvet Yakamoz"), juce::String::fromUTF8 ("430 hazır sesli synthesizer."), juce::String::fromUTF8 ("430|hazır ses;4|osilatör;8|dalga tablosu") },
        { "bass808", juce::String ("Velvet 808 Bass"), juce::String::fromUTF8 ("Enstrüman"), juce::String::fromUTF8 ("Trap, drill ve phonk için profesyonel 808 bas: üç eğrili glide, harmonikler, sub temiz kalırken distortion, glue kompresör ve clipper. 50 hazır ses."), juce::String ("Velvet 808.vst3"), 0xffff9a45, mb (6), juce::String ("Velvet 808"), juce::String ("Velvet Magma"), juce::String::fromUTF8 ("Trap ve drill için 808 bas."), juce::String::fromUTF8 ("50|hazır ses;3|glide eğrisi;Sub|distortion altında temiz") },
        { "sampler", juce::String ("Velvet LoopSampler"), juce::String::fromUTF8 ("Enstrüman"), juce::String::fromUTF8 ("Sesi sürükle bırak, dilimle, çal: BPM bulma, tempoya uydurma (perdeyi bozmadan), 12-bit / 8-bit / bant karakteri, choke, dilim başına perde ve ses, MIDI olarak sürükleme."), juce::String ("Velvet Sampler.vst3"), 0xffff6b5e, mb (6), juce::String ("Velvet Sampler"), juce::String ("Velvet Kolaj"), juce::String::fromUTF8 ("Sesleri dilimler, klavyeden çalar."), juce::String::fromUTF8 ("12-bit|ve 8-bit karakter;BPM|kendiliğinden bulunur;MIDI|olarak sürüklenir") },
        { "vox", juce::String ("Velvet VocalChain"), juce::String ("Efekt"), juce::String::fromUTF8 ("Otomatik vokal zinciri: sesini dinler; perde düzeltme, gate, dinamik EQ, de-esser, FET/opto kompresör, 4x saturasyon, doubler, reverb ve delay'i kurar. 58 stil tonu."), juce::String ("Velvet Vox.vst3"), 0xffff7fa6, mb (6), juce::String ("Velvet Vox"), juce::String ("Velvet Lark"), juce::String ("Vokal efektlerini kendisi ayarlar."), juce::String::fromUTF8 ("58|stil tonu;4x|saturasyon;Perde|düzeltme dahil bütün zincir") },
        { "tune", juce::String ("Velvet PitchFix"), juce::String ("Efekt"), juce::String::fromUTF8 ("Perde düzeltme: doğal düzeltmeden sert robot sesine. Yalnızca yakın notaları düzeltme, vibrato kontrolü, tonu kendisi bulur, formant, MIDI, canlı mod."), juce::String ("Velvet Tune.vst3"), 0xff5fe6c0, mb (5), juce::String ("Velvet Tune"), juce::String ("Velvet Compass"), juce::String::fromUTF8 ("Vokaldeki yanlış notaları düzeltir."), juce::String::fromUTF8 ("Ton|kendiliğinden bulunur;MIDI|ile nota seçimi;Canlı|kayıt modu") },
        { "rewind", juce::String ("Velvet ReverseVerb"), juce::String ("Efekt"), juce::String::fromUTF8 ("Ters reverb: yankı notanın önünde yükselip notaya bağlanır (pre-verb) ya da notadan sonra tersten duyulur. Tempoya kilitli, 8 mekân (Shimmer ve Cathedral dahil), 35 hazır ayar."), juce::String ("Velvet Rewind.vst3"), 0xffb48cff, mb (5), juce::String ("Velvet Rewind"), juce::String (""), juce::String::fromUTF8 ("Notadan önce yükselen ters reverb."), juce::String::fromUTF8 ("8|mekân;35|hazır ayar;Tempoya|kilitli") },
        { "comp", juce::String ("Velvet Compressor"), juce::String ("Efekt"), juce::String::fromUTF8 ("Kompresör: Bus, FET (All Buttons), Opto, Vari-Mu, Clean ve Master karakterleri; look-ahead, Mid/Side, harici sidechain, sidechain EQ, 4x oversampling, 35 hazır ayar."), juce::String ("Velvet Comp.vst3"), 0xffff9566, mb (5), juce::String ("Velvet Comp"), juce::String ("Velvet Clasp"), juce::String ("Ses seviyesini dengeler."), juce::String::fromUTF8 ("6|kompresör karakteri;35|hazır ayar;4x|oversampling") },
        { "limit", juce::String ("Velvet MasterLimiter"), juce::String ("Efekt"), juce::String::fromUTF8 ("Master limiter ve LUFS ölçer: Modern ve Safe dahil 6 stil, true peak tavan, AUTO kazanç, clipper, 16/24 bit dither, PSR ve PLR göstergesi, 20 hazır ayar."), juce::String ("Velvet Limit.vst3"), 0xffff7a5c, mb (5), juce::String ("Velvet Limit"), juce::String ("Velvet Zenith"), juce::String::fromUTF8 ("Şarkıyı bozmadan yüksek sese çıkarır."), juce::String::fromUTF8 ("6|limiter stili;20|hazır ayar;LUFS|ölçer içinde") },
        { "lofi", juce::String ("Velvet LofiTape"), juce::String ("Efekt"), juce::String::fromUTF8 ("Kaset, plak ve eski sampler rengi: 7 bant türü, plak aşınması, 12-bit crusher, küçük oda ve yay yankısı. 43 hazır ayar."), juce::String ("Velvet Lofi.vst3"), 0xffe8a9a0, mb (5), juce::String ("Velvet Lofi"), juce::String ("Velvet Sepia"), juce::String::fromUTF8 ("Sese kaset ve plak havası verir."), juce::String::fromUTF8 ("7|bant türü;43|hazır ayar;12-bit|crusher") },
        { "reverb", juce::String ("Velvet SpaceVerb"), juce::String ("Efekt"), juce::String::fromUTF8 ("Odadan katedrale, plakadan shimmer'a stüdyo kalitesinde reverb: 9 mekân, 3 bantlı sönme, Attack, dahili EQ. 47 hazır ayar."), juce::String ("Velvet Reverb.vst3"), 0xff8fb0ff, mb (5), juce::String ("Velvet Reverb"), juce::String ("Velvet Kubbe"), juce::String::fromUTF8 ("Sese oda ve salon yankısı ekler."), juce::String::fromUTF8 ("9|mekân;47|hazır ayar;3|bantlı sönme") },
        { "eq", juce::String ("Velvet MixEQ"), juce::String ("Efekt"), juce::String::fromUTF8 ("8 bantlı parametrik EQ: analog gibi doğal eğriler, dinamik bantlar, bant solo, auto gain, 96 dB/oct'a kadar eğim, Mid/Side ve canlı analizör."), juce::String ("Velvet EQ.vst3"), 0xfff0d18a, mb (5), juce::String ("Velvet EQ"), juce::String ("Velvet Contour"), juce::String ("Bas, orta ve tizleri ayarlar."), juce::String::fromUTF8 ("8|bant;96|dB/oct'a kadar eğim;Canlı|analizör") },
        { "delay", juce::String ("Velvet EchoDelay"), juce::String ("Efekt"), juce::String::fromUTF8 ("Bant, BBD, kaset, çok kafalı ve ters ekolarla stüdyo delay'i: swing, Feel, Ratio, Tap. 44 hazır ayar."), juce::String ("Velvet Delay.vst3"), 0xff4fd0dc, mb (5), juce::String ("Velvet Delay"), juce::String ("Velvet Canyon"), juce::String ("Sese tekrar eden ekolar ekler."), juce::String::fromUTF8 ("44|hazır ayar;Tap|ile tempo;Ters|ve çok kafalı ekolar") },
        { "chorus", juce::String ("Velvet Chorus"), juce::String ("Efekt"), juce::String::fromUTF8 ("Chorus, ensemble, flanger, phaser, vibrato ve dönen hoparlör tek eklentide. 41 hazır ayar."), juce::String ("Velvet Chorus.vst3"), 0xffc78bff, mb (5), juce::String (""), juce::String ("Velvet Lagoon"), juce::String::fromUTF8 ("Sese genişlik ve hafif dalgalanma katar."), juce::String::fromUTF8 ("6|efekt tek eklentide;41|hazır ayar") },
        { "sidechain", juce::String ("Velvet SidePump"), juce::String ("Efekt"), juce::String::fromUTF8 ("Kick her vurduğunda bası ve diğer sesleri kısa süreliğine kısar (sidechain). Kısılma eğrisi ayarlanabilir: gecikmesiz Sync, MIDI (velocity, nota filtresi) ve Audio tetikleme, swing, çok bantlı mod, frekansa göre ducking, 33 hazır ayar."), juce::String ("Velvet Sidechain.vst3"), 0xfff07ae0, mb (5), juce::String ("Velvet Sidechain"), juce::String ("Velvet Tide"), juce::String::fromUTF8 ("Kick vurunca diğer sesleri kısar."), juce::String::fromUTF8 ("33|hazır ayar;3|tetikleme: Sync, MIDI, Audio;Çok|bantlı mod") },
        { "halftime", juce::String ("Velvet SlowMo"), juce::String ("Efekt"), juce::String::fromUTF8 ("Tempoya kilitli yarı hız, ters, bant durdurma ve stutter efekti: perdeyi koruyan modlar, 35 hazır ayar."), juce::String ("Velvet HalfTime.vst3"), 0xffffb35e, mb (5), juce::String ("Velvet HalfTime"), juce::String ("Velvet Syrup"), juce::String::fromUTF8 ("Sesi yarı hıza düşürür."), juce::String::fromUTF8 ("35|hazır ayar;Tempoya|kilitli;Perde|koruyan modlar") },
        { "layer", juce::String ("Velvet Harmonizer"), juce::String ("Efekt"), juce::String::fromUTF8 ("Melodine kilitli armonik katmanlar: oktav, beşli, doğal double, formant korumalı perde, bloom, pad ve shimmer. 33 hazır ses."), juce::String ("Velvet Layer.vst3"), 0xff6fe0a4, mb (5), juce::String ("Velvet Layer"), juce::String ("Velvet Hale"), juce::String::fromUTF8 ("Melodiye oktav ve beşli sesler ekler."), juce::String::fromUTF8 ("33|hazır ses;Oktav|beşli ve double;Formant|koruması") },
        // END GENERATED catalogue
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
// The capture pack is a folder of files. AmpRig up to 2.1.0 installed the same files itself, so the files decide
// whether the pack is there; whoever has them from an old AmpRig needs no download.
inline juce::File capturesFolder() { return juce::File::getSpecialLocation (juce::File::commonApplicationDataDirectory).getChildFile ("Velvet Audio/Velvet Amp/Captures"); }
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
   #if JUCE_WINDOWS || JUCE_MAC
    if (p.id == "ampcaps")
    {
        if (! capturesFolder().getChildFile ("index.json").existsAsFile()) { p.installed = {}; p.hasUninstaller = false; }
        else if (p.installed.isEmpty()) p.installed = "1.0.0";
    }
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
    if (p.id == "amp") { paths.add ("/Library/Velvet Audio/Velvet Amp"); paths.add (macVersionFile ("ampcaps").getFullPathName()); }
    if (p.id == "ampcaps") paths.add ("/Library/Velvet Audio/Velvet Amp/Captures");
    paths.add ("/Library/Application Support/Velvet Audio/Licenses/" + p.id + ".txt");
    paths.add (macVersionFile (p.id).getFullPathName());
    juce::String cmd = "rm -rf";
    for (auto& s : paths) cmd << " " << shellQuote (s);
    cmd << "; pkgutil --forget com.velvetaudio." << p.id << " >/dev/null 2>&1";
    if (p.id == "amp") cmd << "; pkgutil --forget com.velvetaudio.ampcaps >/dev/null 2>&1";
    cmd << "; true";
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
    juce::String error, release, hubLatest, hubUrl, hubSha256, hubNotes, guideUrl, guidePdf;
    juce::int64 hubSize = 0;
    struct Entry { juce::String version, url, sha256; juce::int64 size = 0; };   // for this platform
    std::map<juce::String, Entry> entries;
    // display data (manifest 1.5+): lets a release rename a product or add a new one without a Hub update
    struct Meta { juce::String name, category, tagline, vst3, formerName, aliases, notes, shortText, facts, addonOf; juce::uint32 colour = 0; juce::int64 approxSize = 0; };
    std::map<juce::String, Meta> meta;
    std::vector<juce::String> order;   // product ids in manifest order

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
            m.hubNotes = h->getProperty ("notes").toString();
           #if JUCE_MAC
            m.hubUrl = h->getProperty ("macUrl").toString();
            m.hubSha256 = h->getProperty ("macSha256").toString().toLowerCase();
            m.hubSize = (juce::int64) h->getProperty ("macSize");
           #else
            m.hubUrl = h->getProperty ("url").toString();
            m.hubSha256 = h->getProperty ("sha256").toString().toLowerCase();
            m.hubSize = (juce::int64) h->getProperty ("size");
           #endif
        }
        if (auto* gd = o->getProperty ("guide").getDynamicObject())
        {
            m.guideUrl = gd->getProperty ("url").toString();
            m.guidePdf = gd->getProperty ("pdf").toString();
        }
        if (auto* arr = o->getProperty ("products").getArray())
            for (auto& e : *arr)
                if (auto* po = e.getDynamicObject())
                {
                    const auto pid = po->getProperty ("id").toString();
                    if (pid.isEmpty()) continue;
                    Meta md;
                    md.name = po->getProperty ("name").toString();
                    md.category = po->getProperty ("category").toString();
                    md.tagline = po->getProperty ("tagline").toString();
                    md.vst3 = po->getProperty ("vst3").toString();
                    md.formerName = po->getProperty ("formerName").toString();
                    if (auto* al = po->getProperty ("aliases").getArray())
                        for (auto& a : *al) md.aliases << a.toString() << " ";
                    md.notes = po->getProperty ("notes").toString();
                    md.shortText = po->getProperty ("short").toString();
                    md.facts = po->getProperty ("facts").toString();
                    md.addonOf = po->getProperty ("addonOf").toString();
                    const auto col = po->getProperty ("colour").toString();
                    if (col.startsWithChar ('#') && col.length() == 7) md.colour = 0xff000000u | (juce::uint32) col.substring (1).getHexValue32();
                    md.approxSize = (juce::int64) (double) po->getProperty ("approxMB") * 1024 * 1024;
                    m.meta[pid] = md;
                    m.order.push_back (pid);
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

// One download attempt into `part`, resuming from its current size when the server allows it (HTTP 206).
// Returns an error message or {} on success.
inline juce::String downloadOnce (const juce::String& url, const juce::File& part, juce::int64 expectedSize,
                                  std::atomic<float>& progress, const std::atomic<bool>& cancel)
{
    const juce::int64 have = part.existsAsFile() ? part.getSize() : 0;
    if (expectedSize > 0 && have == expectedSize) { progress.store (1.0f); return {}; }
    if (expectedSize > 0 && have > expectedSize) part.deleteFile();
    const juce::int64 from = part.existsAsFile() ? part.getSize() : 0;

    int status = 0;
    juce::StringPairArray headers;
    juce::String extra = "User-Agent: VelvetHub/" + hubVersion();
    if (from > 0) extra << "\r\nRange: bytes=" << juce::String (from) << "-";
    auto opts = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                    .withConnectionTimeoutMs (20000).withNumRedirectsToFollow (10)
                    .withStatusCode (&status).withResponseHeaders (&headers)
                    .withExtraHeaders (extra);
    auto in = juce::URL (url).createInputStream (opts);
    if (in == nullptr) return juce::String::fromUTF8 ("bağlantı kurulamadı");
    if (status == 404) return juce::String::fromUTF8 ("dosya sunucuda yok (404)");
    if (status == 416) { part.deleteFile(); return juce::String::fromUTF8 ("yeniden başlatılıyor"); }
    if (status != 0 && status >= 400) return juce::String::fromUTF8 ("sunucu hatası (") + juce::String (status) + ")";
    const bool resumed = from > 0 && status == 206;
    if (! resumed) part.deleteFile();                 // the server sent the whole file again

    juce::FileOutputStream out (part);                // appends to an existing file
    if (! out.openedOk()) return juce::String::fromUTF8 ("dosya yazılamadı (izin ya da disk)");
    juce::int64 done = resumed ? from : 0;
    const auto streamLen = in->getTotalLength();
    const juce::int64 total = expectedSize > 0 ? expectedSize : (streamLen > 0 ? done + streamLen : -1);
    juce::HeapBlock<char> buf (1 << 16);
    int idle = 0;
    for (;;)
    {
        if (cancel.load()) return "iptal edildi";
        const int n = in->read (buf.get(), 1 << 16);
        if (n < 0) return "indirme kesildi";
        if (n == 0)
        {
            if (in->isExhausted() || (total > 0 && done >= total)) break;
            if (++idle > 6000) return juce::String::fromUTF8 ("bağlantı durdu");   // ~30 s without data
            juce::Thread::sleep (5);
            continue;
        }
        idle = 0;
        if (! out.write (buf.get(), (size_t) n)) return "disk dolu olabilir";
        done += n;
        if (total > 0) progress.store ((float) juce::jlimit (0.0, 1.0, (double) done / (double) total));
    }
    out.flush();
    if (total > 0 && done < total) return juce::String::fromUTF8 ("indirme yarım kaldı");
    return {};
}

// Download with up to 4 tries; a broken connection resumes where it stopped. The file is written as
// <dest>.part and renamed only when complete, so a half file is never mistaken for a finished one.
inline juce::String download (const juce::String& url, const juce::File& dest, std::atomic<float>& progress,
                              const std::atomic<bool>& cancel, juce::int64 expectedSize = 0)
{
    const auto part = dest.getSiblingFile (dest.getFileName() + ".part");
    juce::String err;
    for (int attempt = 0; attempt < 4; ++attempt)
    {
        if (cancel.load()) return "iptal edildi";
        if (attempt > 0) for (int i = 0; i < attempt * 20 && ! cancel.load(); ++i) juce::Thread::sleep (100);   // 2 s, 4 s, 6 s
        err = downloadOnce (url, part, expectedSize, progress, cancel);
        if (err.isEmpty())
        {
            dest.deleteFile();
            if (! part.moveFileTo (dest)) return juce::String::fromUTF8 ("dosya yazılamadı");
            return {};
        }
        if (err == "iptal edildi" || err.contains ("404") || err.contains ("disk") || err.contains (juce::String::fromUTF8 ("yazılamadı"))) break;
    }
    return err;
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
        juce::ignoreUnused (error);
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
    // /NOCLOSEAPPLICATIONS: never let the installer close a DAW that has the plugin loaded (it could lose
    // an unsaved project). The hub asks the user to close it instead (runningDaws).
    return "/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /SP- /NOCLOSEAPPLICATIONS"
         #if ! JUCE_WINDOWS
           + juce::String (" VER=") + p.latest
         #endif
        ;
}

// Music programs that may have Velvet plugins loaded. Installing over a loaded plugin fails on Windows
// (the file is locked) and can confuse the host on macOS, so the hub asks to close them first.
inline juce::StringArray runningDaws()
{
    struct Known { const char* exe; const char* name; };
    static const Known known[] = {
        { "fl64", "FL Studio" }, { "fl", "FL Studio" }, { "fl studio", "FL Studio" },
        { "ableton live", "Ableton Live" }, { "live", "Ableton Live" },
        { "cubase", "Cubase" }, { "nuendo", "Nuendo" }, { "reaper", "REAPER" },
        { "studio one", "Studio One" }, { "bitwig studio", "Bitwig Studio" }, { "logic pro", "Logic Pro" },
        { "logic pro x", "Logic Pro" }, { "garageband", "GarageBand" }, { "protools", "Pro Tools" }, { "pro tools", "Pro Tools" },
        { "reason", "Reason" }, { "cakewalk", "Cakewalk" }, { "waveform", "Waveform" }, { "mainstage", "MainStage" },
        { "velvet amp", "Velvet Amp" }, { "velvet drummer", "Velvet Drummer" }, { "velvet lens", "Velvet Lens" },
    };
    juce::StringArray procs;
   #if JUCE_WINDOWS
    auto snap = CreateToolhelp32Snapshot (TH32CS_SNAPPROCESS, 0);
    if (snap != INVALID_HANDLE_VALUE)
    {
        PROCESSENTRY32W e {}; e.dwSize = sizeof (e);
        for (BOOL ok = Process32FirstW (snap, &e); ok; ok = Process32NextW (snap, &e))
            procs.add (juce::String (e.szExeFile).upToLastOccurrenceOf (".exe", false, true).toLowerCase());
        CloseHandle (snap);
    }
   #elif JUCE_MAC
    juce::ChildProcess ps;
    if (ps.start (juce::StringArray { "/bin/ps", "-axco", "command" }))
        procs = juce::StringArray::fromLines (ps.readAllProcessOutput().toLowerCase());
   #endif
    juce::StringArray found;
    for (auto& pr : procs)
        for (auto& k : known)
            if (pr.trim() == k.exe) found.addIfNotAlreadyThere (k.name);
    return found;
}

// Turns an installer exit code into advice. Windows: Inno Setup codes; macOS: /usr/sbin/installer.
inline juce::String explainInstallerCode (int code)
{
   #if JUCE_WINDOWS
    switch (code)
    {
        case 2: case 5: return juce::String::fromUTF8 ("Kurulum iptal edildi.");
        case 7: case 4: return juce::String::fromUTF8 ("Dosyalar kullanımda olabilir: müzik programını (FL Studio vb.) kapatıp tekrar dene.");
        case 8: return juce::String::fromUTF8 ("Bilgisayarı yeniden başlatıp tekrar dene.");
        case -1: return juce::String::fromUTF8 ("Kurulum dosyası açılamadı (antivirüs engellemiş olabilir).");
        default: break;
    }
   #else
    if (code == -1) return juce::String::fromUTF8 ("Kurulum başlatılamadı.");
   #endif
    return "Kurulum hata verdi (kod " + juce::String (code) + juce::String::fromUTF8 ("). Müzik programını kapatıp tekrar dene.");
}

// The licences of everything the plugins and this hub are built from, opened in the computer's text viewer.
inline void openLicences()
{
    const auto f = dataDir().getChildFile ("Velvet Audio - Lisanslar.txt");
    if (f.replaceWithData (HubAssets::LICENCES_txt, (size_t) HubAssets::LICENCES_txtSize)) f.startAsProcess();
}

inline void openFolder (const juce::File& f) { if (f.exists()) f.startAsProcess(); else f.getParentDirectory().startAsProcess(); }
} // namespace hub
