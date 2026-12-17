// Velvet Hub – one place to install, update and remove every Velvet Audio plugin (all free).
#include "HubModel.h"
#include "HubViews.h"

#if JUCE_WINDOWS
static const juce::String kUninstallTag;
#else
static const juce::String kUninstallTag (" UNINSTALL");   // lets the development stand-in know what to simulate
#endif

//==============================================================================
class MainComponent : public juce::Component, private juce::Timer
{
public:
    MainComponent()
    {
        products = hub::catalogue();
        for (auto& p : products) hub::detectInstalled (p);
        loadCachedManifest();

        for (int i = 0; i < (int) products.size(); ++i)
        {
            auto* c = cards.add (new hubui::ProductCard());
            c->onAction = [this, i] { primaryAction (i); };
            c->onMenu = [this, i] { showMenu (i); };
            grid.addAndMakeVisible (c);
        }
        viewport.setViewedComponent (&grid, false);
        viewport.setScrollBarsShown (true, false);
        viewport.setScrollBarThickness (8);
        addAndMakeVisible (viewport);

        for (auto& f : filterNames) { auto* b = filters.add (new hubui::SideButton (f)); addAndMakeVisible (b); b->onClick = [this, b] { filter = filters.indexOf (b); refresh(); }; }
        addAndMakeVisible (installAll); installAll.onClick = [this] { installAllMissing(); };
        addAndMakeVisible (updateAll);  updateAll.onClick = [this] { for (int i = 0; i < (int) products.size(); ++i) if (products[(size_t) i].updateAvailable() && ! products[(size_t) i].busy()) enqueueInstall (i); };
        addAndMakeVisible (openVst);    openVst.onClick = [] { hub::openFolder (hub::vst3Folder()); };
        addAndMakeVisible (refreshButton); refreshButton.onClick = [this] { fetchManifest(); };
        addAndMakeVisible (hubUpdate);  hubUpdate.setVisible (false); hubUpdate.onClick = [this] { updateHub(); };

        setOpaque (true);   // the hub paints its whole area, so nothing behind it has to be drawn
        setSize (1240, 800);
        refresh();
        fetchManifest();
        // no timer here: it only runs while something downloads (see refresh)
    }
    ~MainComponent() override
    {
        stopTimer();
        cancel.store (true);
        if (worker != nullptr) worker->stopThread (4000);
        if (fetcher != nullptr) fetcher->stopThread (4000);
    }

    void paint (juce::Graphics& g) override
    {
        // The background is three soft gradients over the whole window, the most expensive thing to draw.
        // It is rendered once per window size (at the screen's real pixel size, so drawing it is a plain copy)
        // and only copied afterwards.
        const float scale = (float) g.getInternalContext().getPhysicalPixelScaleFactor();
        const int bw = juce::jmax (1, juce::roundToInt ((float) getWidth() * scale)), bh = juce::jmax (1, juce::roundToInt ((float) getHeight() * scale));
        if (! backgroundCache.isValid() || backgroundCache.getWidth() != bw || backgroundCache.getHeight() != bh)
        {
            backgroundCache = {};   // free the old size first
            backgroundCache = juce::Image (juce::Image::RGB, bw, bh, false);
            juce::Graphics ig (backgroundCache);
            ig.addTransform (juce::AffineTransform::scale (scale));
            hubui::paintBackground (ig, getLocalBounds().toFloat());
        }
        g.drawImageTransformed (backgroundCache, juce::AffineTransform::scale (1.0f / scale));

        // title, subtitle and sidebar panel: cheap, and the text layout is cached by JUCE
        if (g.clipRegionIntersects (getLocalBounds().removeFromTop (92)))
        {
            auto head = getLocalBounds().removeFromTop (92).reduced (28, 0);
            auto titleRow = head.removeFromTop (60).withTrimmedTop (14).toFloat();
            const juce::Font bold (juce::FontOptions (30.0f, juce::Font::bold));
            const juce::String velvet ("VELVET ");
            g.setFont (bold);
            g.setColour (hubui::accentA);
            g.drawText (velvet, titleRow, juce::Justification::topLeft, false);
            g.setFont (juce::FontOptions (30.0f));
            g.setColour (juce::Colours::white.withAlpha (0.9f));
            g.drawText ("HUB", titleRow.withTrimmedLeft (juce::GlyphArrangement::getStringWidth (bold, velvet)), juce::Justification::topLeft, false);
            g.setFont (juce::FontOptions (13.5f));
            g.setColour (juce::Colours::white.withAlpha (0.55f));
            g.drawText (juce::String::fromUTF8 ("Bütün Velvet Audio eklentileri ücretsiz. İstediğini tek tıkla kur, güncelle ya da kaldır."), head.removeFromTop (22), juce::Justification::centredLeft);
        }
        if (g.clipRegionIntersects (sidebar))
        {
            g.setColour (juce::Colours::white.withAlpha (0.03f));
            g.fillRoundedRectangle (sidebar.toFloat(), 14.0f);
            g.setColour (juce::Colours::white.withAlpha (0.06f));
            g.drawRoundedRectangle (sidebar.toFloat(), 14.0f, 1.0f);
            g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
            g.setColour (hubui::accentA.withAlpha (0.8f));
            g.drawText (juce::String::fromUTF8 ("KÜTÜPHANE"), sidebar.reduced (18, 0).withHeight (40).translated (0, 6), juce::Justification::centredLeft);
        }

        // the few things that change: status line, footer, empty-list note
        g.setFont (juce::FontOptions (12.0f));
        g.setColour (manifest.ok ? juce::Colours::white.withAlpha (0.45f) : juce::Colour (0xffff8a80));
        g.drawText (statusText, statusArea(), juce::Justification::centredRight);

        g.setFont (juce::FontOptions (11.0f));
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.drawFittedText ("Velvet Hub " + hub::hubVersion() + (manifest.release.isNotEmpty() ? juce::String::fromUTF8 ("   |   sürüm ") + manifest.release : juce::String())
                          + juce::String::fromUTF8 ("\nYeni eklentiler çıktıkça burada görünür."), footerArea(), juce::Justification::bottomLeft, 2);
        if (visibleCount == 0)
        {
            g.setFont (juce::FontOptions (15.0f));
            g.setColour (juce::Colours::white.withAlpha (0.45f));
            g.drawText (filter == 6 ? juce::String::fromUTF8 ("Her şey güncel.") : juce::String::fromUTF8 ("Burada henüz bir şey yok."), viewport.getBounds(), juce::Justification::centred);
        }
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (24, 0);
        auto head = area.removeFromTop (92);
        refreshButton.setBounds (head.removeFromRight (110).withSizeKeepingCentre (110, 34).translated (0, 4));
        hubUpdate.setBounds (head.removeFromRight (240).withSizeKeepingCentre (230, 34).translated (-10, 4));
        area.removeFromBottom (24);
        sidebar = area.removeFromLeft (230);
        area.removeFromLeft (20);
        auto sb = sidebar.reduced (12, 0).withTrimmedTop (46);
        for (auto* f : filters) { f->setBounds (sb.removeFromTop (38)); sb.removeFromTop (2); }
        sb.removeFromTop (20);
        installAll.setBounds (sb.removeFromTop (44).reduced (4, 2));
        sb.removeFromTop (6);
        updateAll.setBounds (sb.removeFromTop (40).reduced (4, 2));
        sb.removeFromTop (6);
        openVst.setBounds (sb.removeFromTop (36).reduced (4, 2));
        viewport.setBounds (area);
        layoutGrid();
    }

   #ifdef VELVET_HUB_RENDER
    void testInstallAll() { installAllMissing(); }
    void testUpdateAll() { updateAll.onClick(); }
   #endif

private:
    //==========================================================================
    juce::Rectangle<int> statusArea() const { return getLocalBounds().removeFromTop (92).reduced (28, 0).withTrimmedRight (130).removeFromRight (420).withTrimmedTop (30).removeFromTop (20); }
    juce::Rectangle<int> footerArea() const { return sidebar.reduced (18, 14).removeFromBottom (40); }

    void layoutGrid()
    {
        const int w = viewport.getWidth() - 10, gap = 18;
        const int cols = juce::jmax (1, (w + gap) / (290 + gap));
        const int cw = (w - gap * (cols - 1)) / cols, ch = 250;
        int k = 0;
        for (int i = 0; i < cards.size(); ++i)
        {
            if (! cards[i]->isVisible()) continue;
            cards[i]->setBounds ((k % cols) * (cw + gap), (k / cols) * (ch + gap), cw, ch);
            ++k;
        }
        visibleCount = k;
        grid.setSize (w, juce::jmax (1, ((k + cols - 1) / cols) * (ch + gap)));
    }

    bool passesFilter (const hub::Product& p) const
    {
        switch (filter)
        {
            case 1: return p.category == "Efekt";
            case 2: return p.category == juce::String::fromUTF8 ("Enstrüman");
            case 3: return p.category == "Gitar";
            case 4: return p.category == juce::String::fromUTF8 ("Araç");
            case 5: return p.isInstalled();
            case 6: return p.updateAvailable();
            default: return true;
        }
    }

    void refresh()
    {
        int upd = 0, missing = 0;
        for (int i = 0; i < (int) products.size(); ++i)
        {
            auto& p = products[(size_t) i];
            cards[i]->setProduct (p);
            cards[i]->setVisible (passesFilter (p));
            upd += p.updateAvailable() ? 1 : 0;
            missing += (! p.isInstalled() && ! p.busy()) ? 1 : 0;
        }
        for (int i = 0; i < filters.size(); ++i) filters[i]->setSelected (i == filter);
        if (filters[6]->badge != upd) { filters[6]->badge = upd; filters[6]->repaint(); }
        installAll.setEnabled (missing > 0 && manifest.ok);
        installAll.setButtonText (missing > 0 ? "Hepsini kur (" + juce::String (missing) + ")" : juce::String ("Hepsi kurulu"));
        updateAll.setEnabled (upd > 0);
        updateAll.setButtonText (upd > 0 ? juce::String::fromUTF8 ("Güncellemeleri kur (") + juce::String (upd) + ")" : juce::String (juce::String::fromUTF8 ("Hepsi güncel")));
        hubUpdate.setVisible (manifest.hubLatest.isNotEmpty() && hub::compareVersions (hub::hubVersion(), manifest.hubLatest) < 0);
        hubUpdate.setButtonText ("Velvet Hub " + manifest.hubLatest + juce::String::fromUTF8 (" geldi, güncelle"));
        const int before = visibleCount;
        layoutGrid();
        // only the small text areas of the window itself can change here; the cards repaint themselves when needed
        repaint (statusArea());
        repaint (footerArea());
        // the empty-list note is drawn behind the list and its wording depends on the filter
        if (before == 0 || visibleCount == 0) repaint (viewport.getBounds());

        bool downloading = false;
        for (auto& p : products) downloading = downloading || p.state == hub::Product::State::downloading;
        if (downloading && ! isTimerRunning()) startTimerHz (15);
        else if (! downloading) stopTimer();
    }

    void timerCallback() override
    {
        for (auto* c : cards) c->tickProgress();   // repaints a progress bar only when it moved
    }

    //==========================================================================
    void applyManifest (const hub::Manifest& m)
    {
        manifest = m;
        for (auto& p : products)
        {
            auto it = m.entries.find (p.id);
            if (it == m.entries.end()) continue;
            p.latest = it->second.version; p.url = it->second.url; p.sha256 = it->second.sha256; p.size = it->second.size;
        }
    }
    void loadCachedManifest()
    {
        auto f = hub::dataDir().getChildFile ("manifest.json");
        if (f.existsAsFile()) { auto m = hub::Manifest::parse (f.loadFileAsString()); if (m.ok) { applyManifest (m); statusText = juce::String::fromUTF8 ("Çevrimdışı: son bilinen liste"); } }
    }
    void fetchManifest()
    {
        if (fetcher != nullptr && fetcher->isThreadRunning()) return;
        statusText = juce::String::fromUTF8 ("Liste güncelleniyor...");
        repaint (statusArea());
        juce::Component::SafePointer<MainComponent> safe (this);
        fetcher = std::make_unique<FnThread> ("manifest", [safe]
        {
            int status = 0;
            auto in = juce::URL (hub::manifestUrl()).createInputStream (juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                          .withConnectionTimeoutMs (15000).withNumRedirectsToFollow (10).withStatusCode (&status)
                          .withExtraHeaders ("User-Agent: VelvetHub/" + hub::hubVersion()));
            const juce::String text = in != nullptr && (status == 0 || status < 400) ? in->readEntireStreamAsString() : juce::String();
            juce::MessageManager::callAsync ([safe, text]
            {
                if (safe == nullptr) return;
                auto m = hub::Manifest::parse (text);
                if (m.ok)
                {
                    hub::dataDir().getChildFile ("manifest.json").replaceWithText (text);
                    safe->applyManifest (m);
                    safe->statusText = juce::String::fromUTF8 ("Liste güncel  -  ") + juce::Time::getCurrentTime().toString (false, true, false, true);
                }
                else safe->statusText = safe->manifest.ok ? juce::String::fromUTF8 ("İnternet yok: son bilinen liste gösteriliyor") : juce::String::fromUTF8 ("Liste alınamadı. İnternet bağlantını kontrol edip YENİLE'ye bas.");
                safe->refresh();
            });
        });
        fetcher->startThread();
    }

    //==========================================================================
    void primaryAction (int i)
    {
        auto& p = products[(size_t) i];
        if (p.busy()) { if (p.state == hub::Product::State::queued) { removeFromQueue (p.id); p.state = hub::Product::State::idle; refresh(); } return; }
        if (! p.isInstalled() || p.updateAvailable() || p.state == hub::Product::State::failed) enqueueInstall (i);
        else showMenu (i);
    }

    void showMenu (int i)
    {
        auto& p = products[(size_t) i];
        juce::PopupMenu m;
        m.addSectionHeader (p.name);
        m.addItem (1, p.isInstalled() ? "Yeniden kur" : "Kur", manifest.ok && ! p.busy());
        m.addItem (2, juce::String::fromUTF8 ("Kaldır"), p.isInstalled() && ! p.busy());
        m.addItem (3, juce::String::fromUTF8 ("VST3 klasörünü aç"));
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (cards[i]), [this, i] (int r)
        {
            if (r == 1) enqueueInstall (i);
            else if (r == 2) enqueueUninstall (i);
            else if (r == 3) hub::openFolder (hub::vst3Folder());
        });
    }

    void installAllMissing()
    {
        for (int i = 0; i < (int) products.size(); ++i)
            if (! products[(size_t) i].isInstalled() && ! products[(size_t) i].busy()) enqueueInstall (i);
    }

    struct Job { juce::String id, name, url, sha, version; bool uninstall = false; std::shared_ptr<std::atomic<float>> progress; };

    void enqueueInstall (int i)
    {
        auto& p = products[(size_t) i];
        if (p.url.isEmpty()) { p.state = hub::Product::State::failed; p.message = juce::String::fromUTF8 ("Liste alınamadı, YENİLE'ye bas"); refresh(); return; }
        p.state = hub::Product::State::queued; p.message = {}; p.progress->store (0.0f);
        { const juce::ScopedLock sl (queueLock); queue.push_back ({ p.id, p.name, p.url, p.sha256, p.latest, false, p.progress }); }
        startWorker();
        refresh();
    }
    void enqueueUninstall (int i)
    {
        auto& p = products[(size_t) i];
        p.state = hub::Product::State::queued; p.message = {};
        { const juce::ScopedLock sl (queueLock); queue.push_back ({ p.id, p.name, {}, {}, {}, true, p.progress }); }
        startWorker();
        refresh();
    }
    void removeFromQueue (const juce::String& id)
    {
        const juce::ScopedLock sl (queueLock);
        queue.erase (std::remove_if (queue.begin(), queue.end(), [&] (const Job& j) { return j.id == id; }), queue.end());
    }

    hub::Product* find (const juce::String& id) { for (auto& p : products) if (p.id == id) return &p; return nullptr; }
    static juce::String vst3Of (const juce::String& id) { for (auto& p : hub::catalogue()) if (p.id == id) return p.vst3; return {}; }

    void setState (const juce::String& id, hub::Product::State s, const juce::String& msg = {})
    {
        juce::Component::SafePointer<MainComponent> safe (this);
        juce::MessageManager::callAsync ([safe, id, s, msg]
        {
            if (safe == nullptr) return;
            if (auto* p = safe->find (id)) { p->state = s; p->message = msg; }
            safe->refresh();
        });
    }

    void startWorker()
    {
        if (worker != nullptr && worker->isThreadRunning()) return;
        juce::Component::SafePointer<MainComponent> safe (this);
        worker = std::make_unique<FnThread> ("installer", [this, safe] { workerLoop (safe); });
        worker->startThread();
    }

    // Downloads everything that is queued, then installs/uninstalls the batch with a single UAC prompt.
    void workerLoop (juce::Component::SafePointer<MainComponent> safe)
    {
        for (;;)
        {
            std::vector<Job> batch;
            { const juce::ScopedLock sl (queueLock); batch.assign (queue.begin(), queue.end()); queue.clear(); }
            if (batch.empty() || cancel.load()) break;
            std::vector<hub::ElevatedBatch::Cmd> cmds;
            for (auto& j : batch)
            {
                if (cancel.load()) return;
                if (j.uninstall)
                {
                    hub::Product tmp; tmp.id = j.id;
                    tmp.vst3 = vst3Of (j.id);
                    auto un = hub::uninstallCommand (tmp);
                   #if ! JUCE_WINDOWS && ! JUCE_MAC
                    un = "/bin/true";
                   #endif
                    if (un.isEmpty()) { setState (j.id, hub::Product::State::failed, juce::String::fromUTF8 ("Bu kopya Velvet Plugins Setup ile kurulmuş; Windows Ayarlar > Uygulamalar'dan kaldır")); continue; }
                   #if JUCE_MAC
                    cmds.push_back ({ j.id, "/bin/sh", "-c " + hub::shellQuote (un) });
                   #else
                    cmds.push_back ({ j.id, un, juce::String ("/VERYSILENT /SUPPRESSMSGBOXES /NORESTART") + kUninstallTag });
                   #endif
                    setState (j.id, hub::Product::State::uninstalling);
                    continue;
                }
                setState (j.id, hub::Product::State::downloading);
                auto dest = hub::downloadDir().getChildFile (juce::URL (j.url).getFileName().isNotEmpty() ? juce::URL (j.url).getFileName() : j.id + "-setup.exe");
                const bool cached = dest.existsAsFile() && j.sha.isNotEmpty() && hub::sha256Hex (dest).equalsIgnoreCase (j.sha);
                if (! cached)
                {
                    const auto err = hub::download (j.url, dest, *j.progress, cancel);
                    if (err.isNotEmpty()) { setState (j.id, hub::Product::State::failed, juce::String::fromUTF8 ("İndirilemedi: ") + err); continue; }
                    if (j.sha.isNotEmpty() && ! hub::sha256Hex (dest).equalsIgnoreCase (j.sha))
                    { dest.deleteFile(); setState (j.id, hub::Product::State::failed, "Dosya bozuk indi, tekrar dene"); continue; }
                }
                j.progress->store (1.0f);
                hub::Product tmp; tmp.latest = j.version;
               #if JUCE_MAC
                cmds.push_back ({ j.id, "/usr/sbin/installer", hub::installerArgs (tmp, dest) });
               #else
                cmds.push_back ({ j.id, dest.getFullPathName(), hub::installerArgs (tmp) });
               #endif
                setState (j.id, hub::Product::State::installing);
            }
            if (cmds.empty()) continue;
            juce::String err;
            auto res = hub::ElevatedBatch::run (cmds, err);
            juce::MessageManager::callAsync ([safe, cmds, res, err]
            {
                if (safe == nullptr) return;
                for (auto& c : cmds)
                {
                    auto* p = safe->find (c.id);
                    if (p == nullptr) continue;
                    hub::detectInstalled (*p);
                    auto it = res.find (c.id);
                    if (err.isNotEmpty()) { p->state = hub::Product::State::failed; p->message = juce::String::fromUTF8 ("Olmadı: ") + err; }
                    else if (it == res.end() || it->second != 0) { p->state = hub::Product::State::failed; p->message = "Kurulum hata verdi (kod " + juce::String (it == res.end() ? -1 : it->second) + ")"; }
                    else { p->state = hub::Product::State::idle; p->message = {}; }
                }
                safe->refresh();
            });
        }
    }

    void updateHub()
    {
        if (manifest.hubUrl.isEmpty()) return;
        hubUpdate.setEnabled (false);
        hubUpdate.setButtonText ("Velvet Hub indiriliyor...");
        juce::Component::SafePointer<MainComponent> safe (this);
        auto url = manifest.hubUrl;
        hubThread = std::make_unique<FnThread> ("hubupdate", [safe, url, this]
        {
            std::atomic<float> prog { 0.0f };
           #if JUCE_MAC
            auto dest = hub::downloadDir().getChildFile ("Velvet-Hub-mac.pkg");
           #else
            auto dest = hub::downloadDir().getChildFile ("Velvet-Hub-Setup.exe");
           #endif
            const auto err = hub::download (url, dest, prog, cancel);
            juce::MessageManager::callAsync ([safe, err, dest]
            {
                if (safe == nullptr) return;
                if (err.isNotEmpty()) { safe->hubUpdate.setEnabled (true); safe->hubUpdate.setButtonText (juce::String::fromUTF8 ("Güncelleme indirilemedi, tekrar dene")); return; }
               #if JUCE_MAC
                dest.startAsProcess();   // opens macOS Installer
               #else
                dest.startAsProcess ("/SILENT /SP- /CLOSEAPPLICATIONS");
               #endif
                juce::JUCEApplication::quit();
            });
        });
        hubThread->startThread();
    }

    //==========================================================================
    struct FnThread : juce::Thread
    {
        FnThread (const juce::String& n, std::function<void()> f) : juce::Thread (n), fn (std::move (f)) {}
        void run() override { fn(); }
        std::function<void()> fn;
    };

    std::vector<hub::Product> products;
    hub::Manifest manifest;
    juce::String statusText;
    juce::OwnedArray<hubui::ProductCard> cards;
    juce::Component grid;
    juce::Viewport viewport;
    const juce::String filterNames[7] = { juce::String::fromUTF8 ("Tümü"), "Efektler", juce::String::fromUTF8 ("Enstrümanlar"), "Gitar", juce::String::fromUTF8 ("Araçlar"), "Kurulu olanlar", juce::String::fromUTF8 ("Güncellemeler") };
    juce::OwnedArray<hubui::SideButton> filters;
    hubui::AccentButton installAll { "Hepsini kur" }, hubUpdate { juce::String::fromUTF8 ("Güncelle") };
    hubui::GhostButton updateAll { juce::String::fromUTF8 ("Güncellemeleri kur") }, openVst { juce::String::fromUTF8 ("VST3 klasörünü aç") }, refreshButton { juce::String::fromUTF8 ("YENİLE") };
    juce::Rectangle<int> sidebar;
    juce::Image backgroundCache;
    int filter = 0, visibleCount = 0;

    juce::CriticalSection queueLock;
    std::deque<Job> queue;
    std::atomic<bool> cancel { false };
    std::unique_ptr<FnThread> worker, fetcher, hubThread;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};

//==============================================================================
class VelvetHubApplication : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return "Velvet Hub"; }
    const juce::String getApplicationVersion() override { return hub::hubVersion(); }
    // Only one hub window: starting it again brings the open one to the front instead of running a second copy.
    // The elevated helper (--run-batch) is the one exception, it must run next to the hub.
    bool moreThanOneInstanceAllowed() override { return getCommandLineParameters().contains ("--run-batch"); }
    void anotherInstanceStarted (const juce::String&) override
    {
        if (window == nullptr) return;
        if (window->isMinimised()) window->setMinimised (false);
        window->toFront (true);
    }

    void initialise (const juce::String& commandLine) override
    {
        auto args = juce::StringArray::fromTokens (commandLine, true);
        if (args.size() >= 3 && args[0] == "--run-batch")
        {
            hub::ElevatedBatch::runBatchFile (juce::File (args[1].unquoted()), juce::File (args[2].unquoted()));
            setApplicationReturnValue (0);
            quit();
            return;
        }
        window = std::make_unique<Window>();
    }
    void shutdown() override { window = nullptr; }
    void systemRequestedQuit() override { quit(); }

    struct Window : juce::DocumentWindow
    {
        Window() : juce::DocumentWindow ("Velvet Hub", juce::Colour (0xff10161c), juce::DocumentWindow::allButtons)
        {
            setUsingNativeTitleBar (true);
            setContentOwned (new MainComponent(), true);
            setResizable (true, true);
            setResizeLimits (900, 620, 3000, 2000);
            centreWithSize (getWidth(), getHeight());
            setVisible (true);
           #if JUCE_WINDOWS
            // JUCE 8.0.4's Direct2D renderer keeps a GPU swap chain and resource caches per window and was
            // measurably heavier than needed for a launcher. Every layer of the hub is cached as an image,
            // so the plain software renderer is lighter here. VELVET_HUB_GPU=1 switches Direct2D back on.
            if (auto* peer = getPeer())
                if (juce::SystemStats::getEnvironmentVariable ("VELVET_HUB_GPU", {}) != "1")
                    peer->setCurrentRenderingEngine (0);
           #endif
        }
        void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }
    };
    std::unique_ptr<Window> window;
};

#ifdef VELVET_HUB_RENDER
#include VELVET_HUB_RENDER
#else
START_JUCE_APPLICATION (VelvetHubApplication)
#endif
