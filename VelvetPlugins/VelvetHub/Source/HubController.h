#pragma once
// Velvet Hub – what the hub does, without how it looks: product states, the online list,
// the download / install queue and the hub's own update. Lives on the message thread; the
// worker threads talk back through callAsync.

#include "HubModel.h"
#include <set>

namespace hub
{
struct FnThread : juce::Thread
{
    FnThread (const juce::String& n, std::function<void()> f) : juce::Thread (n), fn (std::move (f)) {}
    void run() override { fn(); }
    std::function<void()> fn;
};

class Controller
{
public:
    enum class Net { fetching, online, offline };
    enum class HubUpdate { none, available, downloading, failed };

    std::vector<Product> products;
    Manifest manifest;
    Net net = Net::fetching;
    juce::Time listTime;
    HubUpdate hubState = HubUpdate::none;
    std::shared_ptr<std::atomic<float>> hubProgress = std::make_shared<std::atomic<float>> (0.0f);

    std::function<void()> onChange;                                                        // something the screen shows has changed
    std::function<void (const juce::StringArray& daws, std::function<void()> go)> askDaws;  // a music program is open: ask, then go on

    // the run of jobs shown in the capsule at the bottom of the window
    struct Batch { std::vector<juce::String> ids; int removed = 0, failed = 0, serial = 0; bool active = false; } batch;

    Controller()
    {
        products = catalogue();
        for (auto& p : products) detectInstalled (p);
        loadCachedManifest();
    }
    ~Controller()
    {
        quitting->store (true);
        { const juce::ScopedLock sl (lock); for (auto& c : cancels) c.second->store (true); }
        for (auto* t : { worker.get(), fetcher.get(), hubThread.get() }) if (t != nullptr) t->stopThread (4000);
    }

    //==========================================================================
    Product* find (const juce::String& id) { for (auto& p : products) if (p.id == id) return &p; return nullptr; }
    const Product* find (const juce::String& id) const { for (auto& p : products) if (p.id == id) return &p; return nullptr; }
    bool isBusy() const { for (auto& p : products) if (p.busy()) return true; return false; }
    bool isDownloading() const { for (auto& p : products) if (p.state == Product::State::downloading) return true; return hubState == HubUpdate::downloading; }
    int numInstalled() const { int n = 0; for (auto& p : products) n += p.isInstalled() ? 1 : 0; return n; }
    int numPlugins() const { int n = 0; for (auto& p : products) n += p.isAddon() ? 0 : 1; return n; }
    int numUpdates() const { int n = 0; for (auto& p : products) n += p.updateAvailable() ? 1 : 0; return n; }
    int numMissing() const { int n = 0; for (auto& p : products) n += ! p.isInstalled() && ! p.busy() && ! p.isAddon() ? 1 : 0; return n; }
    juce::int64 missingSize() const { juce::int64 n = 0; for (auto& p : products) n += ! p.isInstalled() && ! p.isAddon() ? p.displaySize() : 0; return n; }
    juce::int64 updateSize() const { juce::int64 n = 0; for (auto& p : products) n += p.updateAvailable() ? p.displaySize() : 0; return n; }

    // Lower case without Turkish accents, so "sarki" finds "Şarkı" and "I" / "ı" / "İ" are all "i".
    static juce::String fold (const juce::String& s)
    {
        return s.replaceCharacters (juce::String::fromUTF8 ("İIıŞşĞğÜüÖöÇçÂâÎîÛû"), juce::String::fromUTF8 ("iiissgguuooccaaiiuu")).toLowerCase();
    }
    // Every word has to appear somewhere: name, earlier names, category, description.
    static bool matches (const Product& p, const juce::String& query)
    {
        const auto hay = fold (p.name + " " + p.formerName + " " + p.aliases + " " + p.category + " " + p.tagline + " " + p.shortText + " " + p.id);
        for (auto& w : juce::StringArray::fromTokens (fold (query.trim()), " ", ""))
            if (w.isNotEmpty() && ! hay.contains (w)) return false;
        return true;
    }

    //==========================================================================
    void install (const juce::String& id)   { guarded ([this, id] { enqueueInstall (id); settleBatch(); changed(); }); }
    void uninstall (const juce::String& id) { guarded ([this, id] { enqueueUninstall (id); changed(); }); }
    void installMissing() { guarded ([this] { for (auto& id : idsWhere ([] (auto& p) { return ! p.isInstalled() && ! p.busy() && ! p.isAddon(); })) enqueueInstall (id); settleBatch(); changed(); }); }
    void updateAll()      { guarded ([this] { for (auto& id : idsWhere ([] (auto& p) { return p.updateAvailable() && ! p.busy(); })) enqueueInstall (id); settleBatch(); changed(); }); }

    // Stops a waiting or downloading product. Once its installer runs it is left to finish.
    void cancel (const juce::String& id)
    {
        auto* p = find (id);
        if (p == nullptr || ! p->stoppable()) return;
        {
            const juce::ScopedLock sl (lock);
            queue.erase (std::remove_if (queue.begin(), queue.end(), [&] (const Job& j) { return j.id == id; }), queue.end());
            if (auto it = cancels.find (id); it != cancels.end()) it->second->store (true);
        }
        p->state = Product::State::idle; p->message = {};
        batch.ids.erase (std::remove (batch.ids.begin(), batch.ids.end(), id), batch.ids.end());
        settleBatch();
        changed();
    }
    void cancelAll() { for (auto& id : idsWhere ([] (auto& p) { return p.stoppable(); })) cancel (id); }

    // 0..1 over all jobs of the current run, weighted by size
    float batchProgress() const
    {
        double done = 0, all = 0;
        for (auto& id : batch.ids)
            if (auto* p = find (id))
            {
                const double w = (double) juce::jmax<juce::int64> (1 << 20, p->displaySize());
                all += w;
                done += w * (p->state == Product::State::queued ? 0.0 : p->state == Product::State::downloading ? 0.92 * p->progress->load()
                             : p->busy() ? 0.94 : 1.0);
            }
        return all > 0 ? (float) (done / all) : 0.0f;
    }
    int batchDone() const { int n = 0; for (auto& id : batch.ids) if (auto* p = find (id)) n += p->busy() ? 0 : 1; return n; }

    //==========================================================================
    void refreshList()
    {
        if (fetcher != nullptr && fetcher->isThreadRunning()) return;
        net = Net::fetching;
        changed();
        const auto me = alive; const auto quit = quitting;
        fetcher = std::make_unique<FnThread> ("manifest", [this, me, quit]
        {
            juce::String text;
            for (int attempt = 0; attempt < 3 && text.isEmpty() && ! quit->load(); ++attempt)
            {
                for (int i = 0; i < attempt * 15 && ! quit->load(); ++i) juce::Thread::sleep (100);
                int status = 0;
                auto in = juce::URL (manifestUrl()).createInputStream (juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                              .withConnectionTimeoutMs (15000).withNumRedirectsToFollow (10).withStatusCode (&status)
                              .withExtraHeaders ("User-Agent: VelvetHub/" + hubVersion()));
                if (in != nullptr && (status == 0 || status < 400)) text = in->readEntireStreamAsString();
                if (! Manifest::parse (text).ok) text = {};
            }
            juce::MessageManager::callAsync ([this, me, text]
            {
                if (! *me) return;
                auto m = Manifest::parse (text);
                if (m.ok)
                {
                    dataDir().getChildFile ("manifest.json").replaceWithText (text);
                    apply (m);
                    net = Net::online; listTime = juce::Time::getCurrentTime();
                }
                else net = Net::offline;
                changed();
            });
        });
        fetcher->startThread();
    }

    juce::String guideLink (const juce::String& id = {}) const
    {
        auto u = manifest.guideUrl.isNotEmpty() ? manifest.guideUrl : manifest.guidePdf;
        if (! u.startsWith ("https://")) return {};
        return id.isNotEmpty() && ! u.endsWithIgnoreCase (".pdf") ? u + "#" + id : u;
    }
    void openGuide (const juce::String& id = {}) const { auto* p = find (id); const auto u = guideLink (p != nullptr && p->isAddon() ? p->addonOf : id); if (u.isNotEmpty()) juce::URL (u).launchInDefaultBrowser(); }

    //==========================================================================
    void updateHub()
    {
        if (manifest.hubUrl.isEmpty() || hubState == HubUpdate::downloading) return;
        hubState = HubUpdate::downloading; hubProgress->store (0.0f);
        changed();
        const auto me = alive; const auto quit = quitting; const auto prog = hubProgress;
        const auto url = manifest.hubUrl, sha = manifest.hubSha256; const auto size = manifest.hubSize;
        hubThread = std::make_unique<FnThread> ("hubupdate", [this, me, quit, prog, url, sha, size]
        {
           #if JUCE_MAC
            const auto dest = downloadDir().getChildFile ("Velvet-Hub-mac.pkg");
           #else
            const auto dest = downloadDir().getChildFile ("Velvet-Hub-Setup.exe");
           #endif
            auto err = download (url, dest, *prog, *quit, size);
            if (err.isEmpty() && sha.isNotEmpty() && ! sha256Hex (dest).equalsIgnoreCase (sha)) { dest.deleteFile(); err = "dosya bozuk indi"; }
            juce::MessageManager::callAsync ([this, me, err, dest]
            {
                if (! *me) return;
                if (err.isNotEmpty()) { hubState = HubUpdate::failed; changed(); return; }
               #if JUCE_MAC
                dest.startAsProcess();   // opens macOS Installer
               #else
                dest.startAsProcess ("/SILENT /SP- /NOCLOSEAPPLICATIONS");
               #endif
                juce::JUCEApplicationBase::quit();
            });
        });
        hubThread->startThread();
    }

    void apply (const Manifest& m)
    {
        manifest = m;
        // products the list knows but this hub build does not (released after it): add them
        for (auto& id : m.order)
        {
            if (find (id) != nullptr) continue;
            auto mt = m.meta.find (id);
            if (mt == m.meta.end() || mt->second.name.isEmpty()) continue;
            Product np; np.id = id;
            products.push_back (np);
        }
        for (auto& p : products)
        {
            if (auto mt = m.meta.find (p.id); mt != m.meta.end())
            {
                const auto& md = mt->second;
                if (md.name.isNotEmpty()) p.name = md.name;
                if (md.category.isNotEmpty()) p.category = md.category;
                if (md.tagline.isNotEmpty()) p.tagline = md.tagline;
                if (md.shortText.isNotEmpty()) p.shortText = md.shortText;
                if (md.facts.isNotEmpty()) p.facts = md.facts;
                if (md.addonOf.isNotEmpty()) p.addonOf = md.addonOf;
                if (md.colour != 0) p.colour = md.colour;
                if (md.approxSize > 0) p.approxSize = md.approxSize;
                p.formerName = md.formerName;
                if (md.aliases.isNotEmpty()) p.aliases = md.aliases;
                p.notes = md.notes;
                if (md.vst3.isNotEmpty() && md.vst3 != p.vst3) { p.vst3 = md.vst3; if (! p.busy()) detectInstalled (p); }
                else if (p.installed.isEmpty() && ! p.busy()) detectInstalled (p);
            }
            if (auto it = m.entries.find (p.id); it != m.entries.end())
            { p.latest = it->second.version; p.url = it->second.url; p.sha256 = it->second.sha256; p.size = it->second.size; }
        }
        if (hubState != HubUpdate::downloading)
            hubState = m.hubLatest.isNotEmpty() && compareVersions (hubVersion(), m.hubLatest) < 0 ? HubUpdate::available : HubUpdate::none;
    }

private:
    struct Job { juce::String id, url, sha, version, vst3; bool uninstall = false; juce::int64 size = 0; std::shared_ptr<std::atomic<float>> progress; };

    void changed() { if (onChange) onChange(); }

    template <typename Pred> std::vector<juce::String> idsWhere (Pred&& pred) const
    {
        std::vector<juce::String> v;
        for (auto& p : products) if (pred (p)) v.push_back (p.id);
        return v;
    }

    // Installing over a plugin that a DAW has loaded fails (Windows) or confuses the DAW (macOS), and the hub
    // never closes programs itself (an unsaved project could be lost). So: ask, then go on.
    void guarded (std::function<void()> go)
    {
        const auto daws = isBusy() ? juce::StringArray() : runningDaws();   // already asked for this run
        if (daws.isEmpty() || ! askDaws) go(); else askDaws (daws, go);
    }

    void beginBatch (const juce::String& id, bool removing)
    {
        if (! batch.active) { const int n = batch.serial; batch = {}; batch.active = true; batch.serial = n + 1; }
        if (std::find (batch.ids.begin(), batch.ids.end(), id) == batch.ids.end()) batch.ids.push_back (id);
        batch.removed += removing ? 1 : 0;
    }
    void settleBatch()
    {
        if (! batch.active || isBusy()) return;
        batch.active = false; batch.failed = 0;
        for (auto& id : batch.ids) if (auto* p = find (id)) batch.failed += p->state == Product::State::failed ? 1 : 0;
    }

    void enqueueInstall (const juce::String& id)
    {
        auto* p = find (id);
        if (p == nullptr || p->busy()) return;
        if (p->isAddon())       // an add-on is no use without the product it belongs to
            if (auto* parent = find (p->addonOf); parent != nullptr && ! parent->isInstalled()) enqueueInstall (parent->id);
        beginBatch (id, false);
        if (p->url.isEmpty())
        {
            p->state = Product::State::failed;
            p->message = manifest.ok ? juce::String::fromUTF8 ("Bu bilgisayar için henüz hazır değil.") : juce::String::fromUTF8 ("Liste alınamadı. İnternet bağlantını kontrol et.");
            return;
        }
        p->state = Product::State::queued; p->message = {}; p->progress = std::make_shared<std::atomic<float>> (0.0f);
        push ({ p->id, p->url, p->sha256, p->latest, p->vst3, false, p->size, p->progress });
    }
    void enqueueUninstall (const juce::String& id)
    {
        auto* p = find (id);
        if (p == nullptr || p->busy()) return;
        p->state = Product::State::queued; p->message = {};
        beginBatch (id, true);
        push ({ p->id, {}, {}, {}, p->vst3, true, 0, p->progress });
    }
    void push (Job j)
    {
        bool start = false;
        {
            const juce::ScopedLock sl (lock);
            cancels[j.id] = std::make_shared<std::atomic<bool>> (false);
            queue.push_back (std::move (j));
            start = ! workerActive;
            workerActive = true;
        }
        if (! start) return;
        if (worker != nullptr) worker->stopThread (4000);   // it has already left its loop
        const auto me = alive;
        worker = std::make_unique<FnThread> ("installer", [this, me] { workerLoop (me); });
        worker->startThread();
    }

    void setState (std::shared_ptr<bool> me, const juce::String& id, Product::State s, const juce::String& msg = {}, std::shared_ptr<std::atomic<bool>> cancelled = {})
    {
        juce::MessageManager::callAsync ([this, me, id, s, msg, cancelled]
        {
            if (! *me || (cancelled != nullptr && cancelled->load())) return;   // the person stopped it meanwhile
            if (auto* p = find (id)) { p->state = s; p->message = msg; }
            settleBatch();
            changed();
        });
    }

    // Downloads everything that waits, one by one, then installs / removes the lot with a single admin prompt.
    void workerLoop (std::shared_ptr<bool> me)
    {
        using S = Product::State;
        const auto u8 = [] (const char* s) { return juce::String::fromUTF8 (s); };
        for (;;)
        {
            std::vector<ElevatedBatch::Cmd> cmds; std::set<juce::String> removing;
            for (;;)
            {
                Job j; std::shared_ptr<std::atomic<bool>> stop;
                {
                    const juce::ScopedLock sl (lock);
                    if (quitting->load()) { workerActive = false; return; }
                    if (queue.empty()) { if (cmds.empty()) { workerActive = false; return; } break; }
                    j = queue.front(); queue.pop_front(); stop = cancels[j.id];
                }
                if (j.uninstall)
                {
                    removing.insert (j.id);
                    Product tmp; tmp.id = j.id; tmp.vst3 = j.vst3;
                    auto un = uninstallCommand (tmp);
                   #if ! JUCE_WINDOWS && ! JUCE_MAC
                    un = "/bin/true";
                   #endif
                    if (un.isEmpty() && j.id == "ampcaps") { setState (me, j.id, S::failed, u8 ("Bu kayıtlar AmpRig'in eski sürümüyle gelmiş. Önce menüden yeniden kur, sonra kaldırabilirsin.")); continue; }
                    if (un.isEmpty()) { setState (me, j.id, S::failed, u8 ("Bu kopya toplu kurulumla yüklenmiş. Windows Ayarlar > Uygulamalar'dan kaldırabilirsin.")); continue; }
                   #if JUCE_MAC
                    cmds.push_back ({ j.id, "/bin/sh", "-c " + shellQuote (un) });
                   #elif JUCE_WINDOWS
                    cmds.push_back ({ j.id, un, "/VERYSILENT /SUPPRESSMSGBOXES /NORESTART" });
                   #else
                    cmds.push_back ({ j.id, un, "/VERYSILENT UNINSTALL" });   // lets the development stand-in know what to simulate
                   #endif
                    setState (me, j.id, S::uninstalling);
                    continue;
                }
                setState (me, j.id, S::downloading, {}, stop);
                const auto fileName = juce::URL (j.url).getFileName();
                const auto dest = downloadDir().getChildFile (fileName.isNotEmpty() ? fileName : j.id + "-setup.exe");
                const bool cached = dest.existsAsFile() && j.sha.isNotEmpty() && sha256Hex (dest).equalsIgnoreCase (j.sha);
                if (! cached)
                {
                    const auto err = download (j.url, dest, *j.progress, *stop, j.size);
                    if (stop->load()) continue;
                    if (err.isNotEmpty()) { setState (me, j.id, S::failed, u8 ("İndirilemedi: ") + err + "."); continue; }
                    if (j.sha.isNotEmpty() && ! sha256Hex (dest).equalsIgnoreCase (j.sha))
                    { dest.deleteFile(); setState (me, j.id, S::failed, "Dosya bozuk indi. Tekrar dene."); continue; }
                }
                if (stop->load()) continue;
                j.progress->store (1.0f);
                Product tmp; tmp.latest = j.version;
               #if JUCE_MAC
                cmds.push_back ({ j.id, "/usr/sbin/installer", installerArgs (tmp, dest) });
               #else
                cmds.push_back ({ j.id, dest.getFullPathName(), installerArgs (tmp) });
               #endif
                setState (me, j.id, S::ready, {}, stop);
            }

            // someone may have stopped a product while the others were still downloading
            { const juce::ScopedLock sl (lock); cmds.erase (std::remove_if (cmds.begin(), cmds.end(), [this] (const auto& c) { return cancels[c.id]->load(); }), cmds.end()); }
            if (cmds.empty()) continue;
            for (auto& c : cmds) if (! removing.count (c.id)) setState (me, c.id, S::installing);

            juce::String err;
            const auto res = ElevatedBatch::run (cmds, err);
            juce::MessageManager::callAsync ([this, me, cmds, res, err]
            {
                if (! *me) return;
                for (auto& c : cmds)
                {
                    auto* p = find (c.id);
                    if (p == nullptr) continue;
                    detectInstalled (*p);
                    auto it = res.find (c.id);
                    if (err.isNotEmpty()) { p->state = Product::State::failed; p->message = juce::String::fromUTF8 ("Tamamlanmadı: ") + err + "."; }
                    else if (it == res.end() || it->second != 0) { p->state = Product::State::failed; p->message = explainInstallerCode (it == res.end() ? -1 : it->second); }
                    else { p->state = Product::State::idle; p->message = {}; }
                }
                for (auto& p : products) if (p.isAddon() && ! p.busy()) detectInstalled (p);   // removing AmpRig removes its pack too
                settleBatch();
                changed();
            });
        }
    }

    void loadCachedManifest()
    {
        const auto f = dataDir().getChildFile ("manifest.json");
        if (f.existsAsFile()) { auto m = Manifest::parse (f.loadFileAsString()); if (m.ok) apply (m); }
    }

    std::shared_ptr<bool> alive { new bool (true), [] (bool* b) { delete b; } };
    std::shared_ptr<std::atomic<bool>> quitting = std::make_shared<std::atomic<bool>> (false);
    juce::CriticalSection lock;
    std::deque<Job> queue;
    std::map<juce::String, std::shared_ptr<std::atomic<bool>>> cancels;
    bool workerActive = false;
    std::unique_ptr<FnThread> worker, fetcher, hubThread;

    struct AliveGuard { std::shared_ptr<bool>& a; ~AliveGuard() { *a = false; } } aliveGuard { alive };

    JUCE_DECLARE_NON_COPYABLE (Controller)
};
} // namespace hub
