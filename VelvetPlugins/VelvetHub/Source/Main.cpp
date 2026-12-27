// Velvet Hub – one place to install, update and remove every Velvet Audio plugin (all free).
//   HubModel.h       products, online list, downloads, installers
//   HubController.h  state and job queue, no drawing
//   HubStyle.h / HubGlyphs.h / HubWidgets.h / HubPages.h   how it looks and moves
#include "HubPages.h"
#include "HubChrome.h"

using namespace hubui;

//==============================================================================
// Page changes. Both pages are pictures while they move, so even a large window stays smooth.
class Stage : public juce::Component, private Animated
{
public:
    enum class Move { swap, open, close };
    Stage() { setInterceptsMouseClicks (true, false); setOpaque (true); setVisible (false); }

    struct Shared { juce::Rectangle<float> tile; float corner = 22.0f; juce::Point<float> a, b; float sa = 0, sb = 0, time = 0; juce::String id; juce::Colour hue; };

    void run (Move m, juce::Image f, juce::Image t, Shared s, std::function<void()> finished)
    {
        move = m; from = f; to = t; shared = s; done = std::move (finished); p = 0.0f; skip = 2;
        setVisible (true); toFront (false); repaint(); wakeAnimation();
    }
    bool running() const { return isVisible(); }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (col::bg);
        const auto r = getLocalBounds().toFloat();
        const auto pic = [&] (const juce::Image& im, float alpha, float dy)
        {
            if (! im.isValid() || alpha <= 0.003f) return;
            g.setOpacity (juce::jmin (1.0f, alpha));
            g.drawImageTransformed (im, juce::AffineTransform::scale (r.getWidth() / (float) im.getWidth(), r.getHeight() / (float) im.getHeight()).translated (0.0f, dy));
            g.setOpacity (1.0f);
        };
        if (move == Move::swap)
        {
            pic (from, 1.0f - ramp (p, 0.0f, 0.32f), 0.0f);
            const float k = ease (ramp (p, 0.14f, 1.0f)); pic (to, k, (1.0f - k) * 14.0f);
            return;
        }
        // The tile of a card grows until it is the page, its mark travels to its new place.
        const float q = move == Move::open ? p : 1.0f - p, grow = easeBoth (ramp (q, 0.0f, 0.86f));
        const auto tile = mix (shared.tile, r, grow);
        const auto c = juce::Point<float> (mix (shared.a.x, shared.b.x, grow), mix (shared.a.y, shared.b.y, grow));
        const float size = mix (shared.sa, shared.sb, grow), fade = 1.0f - ramp (q, 0.55f, 0.92f);
        {
            // what the growing tile hides needs no drawing
            juce::Graphics::ScopedSaveState ss (g); const float edge = shared.corner * (1.0f - grow) + 1.0f;
            g.excludeClipRegion (tile.reduced (edge).toNearestInt());
            pic (move == Move::open ? from : to, 1.0f, 0.0f);
            g.fillAll (col::bg.withAlpha (ramp (q, 0.05f, 0.62f)));
        }
        {
            juce::Path shape; shape.addRoundedRectangle (tile, shared.corner * (1.0f - grow));
            g.setColour (col::tile.interpolatedWith (col::bg, ramp (q, 0.25f, 0.85f))); g.fillPath (shape);
            const float reach = juce::jlimit (6.0f, 400.0f, tile.getWidth() * 0.62f);
            juce::ColourGradient gr (shared.hue.withAlpha (0.24f * fade), c.x, c.y, shared.hue.withAlpha (0.0f), c.x + reach, c.y, true);
            gr.addColour (0.4, shared.hue.withAlpha (0.09f * fade));
            if (fade > 0.01f) { juce::Graphics::ScopedSaveState ss (g); g.reduceClipRegion (juce::Rectangle<float> (reach * 2.0f, reach * 2.0f).withCentre (c).getSmallestIntegerContainer()); g.setGradientFill (gr); g.fillPath (shape); }
        }
        const float k = ease (ramp (q, 0.52f, 1.0f));
        if (k < 0.995f) paintGlyph (g, shared.id, c, size, shared.hue, shared.time);
        pic (move == Move::open ? to : from, k, (1.0f - k) * 16.0f);
    }
private:
    bool animate (float dt) override
    {
        if (skip > 0) { --skip; return true; }   // the pictures were just taken; do not count that time
        p = juce::jmin (1.0f, p + juce::jmin (dt, 0.050f) / (move == Move::swap ? 0.42f : 0.62f));
        repaint();
        if (p < 1.0f) return true;
        setVisible (false); from = to = {};
        if (auto d = std::exchange (done, nullptr)) d();
        return false;
    }
    Move move = Move::swap; juce::Image from, to; Shared shared; std::function<void()> done; float p = 0.0f; int skip = 0;
};

//==============================================================================
class MainComponent : public juce::Component, public juce::KeyListener
{
public:
    enum View { library, installed, updates, product };

    MainComponent()
    {
        setLookAndFeel (&lnf);
        setTitle ("Velvet Hub");
        host.open = [this] (const juce::String& id, juce::Component* from) { openProduct (id, from); };
        host.menu = [this] (const juce::String& id, juce::Component* at) { productMenu (id, at); };
        host.relayout = [this] { layoutPages(); };

        for (int i = 0; i < 4; ++i)
        {
            scroll[i].setViewedComponent (pages[i], false); scroll[i].setLookAndFeel (&lnf);
            addChildComponent (scroll[i]);
        }
        nav.setItems ({ tr ("Kitaplık"), "Kurulu", tr ("Güncellemeler") });
        nav.onSelect = [this] (int i) { search.reset(); go ((View) i); };
        nav.onLayoutChange = [this] { resized(); };
        addAndMakeVisible (nav); addAndMakeVisible (search); addAndMakeVisible (more); addAndMakeVisible (home); addChildComponent (back); addChildComponent (notice); addChildComponent (retry);
        home.onClick = [this] { search.reset(); if (view == library) scroll[library].glideTo (0.0f); else go (library); };
        back.onClick = [this] { goBack(); };
        more.onClick = [this] { hubMenu(); };
        retry.onClick = [this] { ctl.refreshList(); };
        search.onChange = [this] { searchChanged(); };
        search.edit.addKeyListener (this);   // shortcuts come before the text field
        search.onEscape = [this] { nav.grabKeyboardFocus(); };
        search.edit.onReturnKey = [this] { if (search.query().isNotEmpty()) if (auto* c = libraryPage.firstCard()) openProduct (c->id, c); };
        capsule.onShowFailed = [this] { showFailed(); };
        addChildComponent (fade); addChildComponent (stage); addChildComponent (capsule);
        for (auto& s : scroll) s.onScroll = [this] { updateFade(); }; addChildComponent (sheet);
        sheet.onClosed = [this] { grabKeyboardFocus(); };

        ctl.onChange = [this] { refresh(); };
        ctl.askDaws = [this] (const juce::StringArray& daws, std::function<void()> go)
        {
            sheet.open (daws.joinIntoString (", ") + tr (" açık"), tr ("Velvet eklentilerini kullanıyor olabilir. Önce projeni kaydedip programı kapat, sonra devam et. Velvet Hub hiçbir programı kendisi kapatmaz."),
                        { { tr ("Vazgeç"), {} }, { "Yine de devam et", go }, { tr ("Kapattım"), go } });
        };

        setWantsKeyboardFocus (true); setOpaque (true); addKeyListener (this);
        scroll[library].setVisible (true);
        setSize (1240, 820);
        refresh();
        if (! juce::SystemStats::getEnvironmentVariable ("VELVET_HUB_STILL", {}).isNotEmpty()) libraryPage.entered();
        ctl.refreshList();
    }
    ~MainComponent() override { search.edit.removeKeyListener (this); ctl.onChange = nullptr; for (auto& s : scroll) s.setLookAndFeel (nullptr); setLookAndFeel (nullptr); }

    bool isBusy() const { return ctl.isBusy(); }
    void askQuit()
    {
        sheet.open (tr ("Kurulum sürüyor"), tr ("Şimdi kapatırsan yarım kalır. İnen dosyalar silinmez, sonra kaldığı yerden devam eder."),
                    { { "Yine de kapat", [] { juce::JUCEApplication::quit(); } }, { "Bekle", {} } }, 1);
    }
    hub::Controller& controller() { return ctl; }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (col::bg);
        if (notice.isVisible()) return;
    }
    void resized() override
    {
        const int w = getWidth(), side = w < 1040 ? 24 : 40;
        for (auto* p : pages) p->side = side;
        const int cy = barH / 2;
        const int navW = nav.idealWidth();
        nav.setBounds (juce::Rectangle<int> (navW, 38).withCentre ({ w / 2, cy }));
        home.setBounds (side - 6, cy - 19, home.idealWidth(), 38);
        back.setBounds (home.getBounds().withWidth (104));
        more.setBounds (w - side - 36, cy - 18, 36, 36);
        const int sw = juce::jlimit (140, 216, more.getX() - 12 - nav.getRight() - 20);
        search.setBounds (more.getX() - 12 - sw, cy - 18, sw, 36);
        const auto content = getLocalBounds().withTrimmedTop (barH + (notice.isVisible() ? noticeH : 0));
        const int nw = juce::roundToInt (widthOf (inter (13.5f), notice.getText()));
        const int nx = (w - nw - 18 - retry.idealWidth()) / 2;
        notice.setBounds (nx, barH - 2, nw + 14, noticeH - 8); retry.setBounds (nx + nw + 18, barH - 2, retry.idealWidth() + 4, noticeH - 8);
        for (auto& s : scroll) s.setBounds (content);
        fade.setBounds (content.withHeight (26)); stage.setBounds (content); sheet.setBounds (getLocalBounds()); capsule.place (getLocalBounds());
        layoutPages();
    }

    void refresh()
    {
        for (auto* p : pages) p->refresh();
        nav.setBadge (updates, ctl.numUpdates() + (ctl.hubState != hub::Controller::HubUpdate::none ? 1 : 0));
        capsule.refresh();
        if (sheet.isOpen() && sheet.about == tr ("Kurulum sürüyor") && ! ctl.isBusy()) sheet.close();   // it finished while the question was up
        const bool off = ctl.net == hub::Controller::Net::offline;
        notice.setText (ctl.manifest.ok ? tr ("Çevrimdışısın. Son bilinen liste gösteriliyor.") : tr ("Liste alınamadı. İnternet bağlantını kontrol et."), juce::dontSendNotification);
        if (off != notice.isVisible()) { notice.setVisible (off); retry.setVisible (off); resized(); }
    }

    //==========================================================================
    void go (View v, bool animated = true)
    {
        if (stage.running() || (v == view && v != product)) { nav.select (view == product ? cameFrom : view); return; }
        change (v, Stage::Move::swap, {}, animated);
    }
    void openProduct (const juce::String& id, juce::Component* from)
    {
        if (stage.running() || ctl.find (id) == nullptr) return;
        if (view != product) cameFrom = view;
        openedFrom = id;
        Stage::Shared s; s.id = id; s.hue = juce::Colour (ctl.find (id)->colour);
        auto* card = dynamic_cast<Card*> (from); auto* row = dynamic_cast<Row*> (from);
        const bool sharedMove = card != nullptr || row != nullptr;
        if (card != nullptr) { s.tile = stage.getLocalArea (card, card->tileBounds()); s.a = stage.getLocalPoint (card, card->glyphCentre()); s.sa = card->glyphSize(); s.time = card->glyphTime(); }
        if (row != nullptr) { s.tile = stage.getLocalArea (row, row->tileBounds()); s.a = s.tile.getCentre(); s.sa = 38.0f; s.corner = 15.0f; }
        productPage.show (id, s.time);
        scroll[product].jump (0); layoutPages();
        s.b = productPage.glyphCentre(); s.sb = productPage.glyphSize();
        change (product, sharedMove ? Stage::Move::open : Stage::Move::swap, s, true);
    }
    void goBack()
    {
        if (view != product || stage.running()) return;
        Stage::Shared s; bool sharedMove = false;
        const auto back2 = cameFrom;
        if (auto* p = ctl.find (openedFrom)) { s.id = openedFrom; s.hue = juce::Colour (p->colour); }
        scroll[back2].setVisible (true); layoutPages();
        auto* list = back2 == installed ? &installedPage : &updatesPage;
        const auto inView = [&] (juce::Rectangle<float> t) { return t.getBottom() > 0.0f && t.getY() < (float) stage.getHeight(); };
        if (back2 == library) { if (auto* c = libraryPage.cardFor (openedFrom)) { s.tile = stage.getLocalArea (c, c->tileBounds()); s.a = stage.getLocalPoint (c, c->glyphCentre()); s.sa = c->glyphSize(); sharedMove = inView (s.tile); } }
        else if (auto* r = list->rowFor (openedFrom)) { s.tile = stage.getLocalArea (r, r->tileBounds()); s.a = s.tile.getCentre(); s.sa = 38.0f; s.corner = 15.0f; sharedMove = inView (s.tile); }
        s.b = productPage.glyphCentre().translated (0.0f, (float) -scroll[product].getViewPositionY()); s.sb = productPage.glyphSize(); s.time = productPage.glyphTime();
        sharedMove = sharedMove && scroll[product].getViewPositionY() < 80;
        change (back2, sharedMove ? Stage::Move::close : Stage::Move::swap, s, true);
    }

    View currentView() const { return view; }

private:
    void layoutPages()
    {
        if (scroll[0].getWidth() == 0) return;
        for (int i = 0; i < 4; ++i)
        {
            pages[i]->viewH = scroll[i].getHeight();
            const int w = scroll[i].getWidth(), h = pages[i]->layoutFor (w);
            pages[i]->setSize (w, juce::jmax (h, scroll[i].getHeight()));
        }
    }
    void updateFade() { fade.setVisible (scroll[view].getViewPositionY() > 4); }
    float pictureScale() const { const auto* d = juce::Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds()); return d != nullptr ? (float) d->scale : 1.0f; }

    void change (View v, Stage::Move m, Stage::Shared s, bool animated)
    {
        const auto old = view; view = v;
        nav.select (v == product ? (cameFrom == product ? library : cameFrom) : v);
        back.setVisible (v == product); home.setVisible (v != product);
        const auto finish = [this, v] { for (int i = 0; i < 4; ++i) scroll[i].setVisible (i == v); updateFade(); };
        if (! animated || reducedMotion() || ! isShowing()) { finish(); return; }
        const float k = pictureScale();
        const auto picture = [&] (juce::Component& c)   // solid, so drawing it is a plain copy
        {
            juce::Image im (solidFormat, juce::jmax (1, juce::roundToInt ((float) c.getWidth() * k)), juce::jmax (1, juce::roundToInt ((float) c.getHeight() * k)), false);
            juce::Graphics g (im); g.fillAll (col::bg); g.addTransform (juce::AffineTransform::scale (k)); c.paintEntireComponent (g, true);
            return im;
        };
        const auto a = picture (scroll[old]);
        scroll[v].setVisible (true);
        const auto b = picture (scroll[v]);
        for (auto& each : scroll) each.setVisible (false);   // the pictures stand in for them
        stage.run (m, a, b, s, finish);
        capsule.toFront (false); sheet.toFront (false);
    }

    void searchChanged()
    {
        const auto q = search.query();
        if (view != library) { if (q.isEmpty()) return; view = library; nav.select (library); back.setVisible (false); home.setVisible (true); for (int i = 0; i < 4; ++i) scroll[i].setVisible (i == library); }
        libraryPage.setQuery (q); scroll[library].jump (0);
    }
    void showFailed()
    {
        juce::StringArray lines; std::vector<juce::String> ids;
        for (auto& p : ctl.products) if (p.state == hub::Product::State::failed) { lines.add (shortName (p) + ": " + p.message); ids.push_back (p.id); }
        if (lines.isEmpty()) return;
        const int n = lines.size(); if (n > 5) { lines.removeRange (5, n); lines.add ("ve " + juce::String (n - 5) + tr (" eklenti daha")); }
        sheet.open (n == 1 ? tr ("Bir eklenti tamamlanmadı") : juce::String (n) + tr (" eklenti tamamlanmadı"), lines.joinIntoString ("\n"),
                    { { "Kapat", {} }, { "Tekrar dene", [this, ids] { for (auto& i : ids) ctl.install (i); } } });
    }
    void askRemove (const juce::String& id)
    {
        const auto* p = ctl.find (id); if (p == nullptr) return;
        sheet.open (shortName (*p) + tr (" kaldırılsın mı?"), tr ("Bu eklentiyi kullanan projelerin onu bulamaz. İstediğin zaman buradan yeniden kurabilirsin."),
                    { { tr ("Vazgeç"), {} }, { tr ("Kaldır"), [this, id] { ctl.uninstall (id); } } });
    }
    void productMenu (const juce::String& id, juce::Component* at)
    {
        const auto* p = ctl.find (id); if (p == nullptr) return;
        juce::PopupMenu m; m.setLookAndFeel (&lnf);
        m.addItem (1, p->isInstalled() ? "Yeniden kur" : "Kur", ctl.manifest.ok && ! p->busy());
        if (p->isInstalled()) m.addItem (2, tr ("Kaldır"), ! p->busy());
        m.addSeparator();
        if (view != product) m.addItem (6, tr ("Ayrıntılar ve yenilikler"));
        m.addItem (5, tr ("Kullanım kılavuzu"), ctl.guideLink().isNotEmpty());
        m.addItem (3, tr ("VST3 klasörünü aç"));
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (at).withParentComponent (this).withMinimumWidth (210), [this, id] (int r)
        {
            if (r == 1) ctl.install (id); else if (r == 2) askRemove (id); else if (r == 3) hub::openFolder (hub::vst3Folder());
            else if (r == 5) ctl.openGuide (id); else if (r == 6) openProduct (id, nullptr);
        });
    }
    void hubMenu()
    {
        juce::PopupMenu m; m.setLookAndFeel (&lnf);
        m.addItem (1, tr ("Kullanım kılavuzu"), ctl.guideLink().isNotEmpty());
        m.addItem (2, tr ("VST3 klasörünü aç"));
        m.addItem (3, tr ("Listeyi yenile"), ctl.net != hub::Controller::Net::fetching);
        m.addSeparator();
        m.addItem (9, "Velvet Hub " + hub::hubVersion(), false);
        m.addItem (9, ctl.net == hub::Controller::Net::fetching ? tr ("Liste yenileniyor") : ctl.net == hub::Controller::Net::online ? "Liste " + ctl.listTime.toString (false, true, false, true) + tr (" itibarıyla güncel") : tr ("Çevrimdışı"), false);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&more).withParentComponent (this).withMinimumWidth (230), [this] (int r)
        { if (r == 1) ctl.openGuide(); else if (r == 2) hub::openFolder (hub::vst3Folder()); else if (r == 3) ctl.refreshList(); });
    }

    bool keyPressed (const juce::KeyPress& k, juce::Component* from) override
    {
        if (from == &search.edit && ! k.getModifiers().isCommandDown()) return false;   // plain typing stays in the field
        if (sheet.isOpen()) return sheet.keyPressed (k);
        const auto cmd = k.getModifiers().isCommandDown(); int c = k.getKeyCode();
        if (c == juce::KeyPress::numberPad1 || c == juce::KeyPress::numberPad2 || c == juce::KeyPress::numberPad3) c = '1' + (c == juce::KeyPress::numberPad2 ? 1 : c == juce::KeyPress::numberPad3 ? 2 : 0);
        if (cmd && (c == 6 || c == 11)) c += 64;   // some tools and remote desktops send ctrl F as the bare control character
        if (c >= 'a' && c <= 'z') c -= 32;   // Linux hands over the lower case key
        if (k == juce::KeyPress::tabKey || k == juce::KeyPress (juce::KeyPress::tabKey, juce::ModifierKeys::shiftModifier, 0)) KeyboardUse::active() = true;
        if (cmd && (c == 'F' || c == 'K')) { search.edit.grabKeyboardFocus(); search.edit.selectAll(); return true; }
        if (cmd && c >= '1' && c <= '3') { search.reset(); grabKeyboardFocus(); go ((View) (c - '1')); return true; }
        if ((cmd && c == 'R') || k == juce::KeyPress::F5Key) { ctl.refreshList(); return true; }
        if (k == juce::KeyPress::escapeKey) { if (view == product) { goBack(); return true; } if (search.query().isNotEmpty()) { search.reset(); return true; } }
        const auto f = juce::Component::getCurrentlyFocusedComponent();
        if (dynamic_cast<juce::TextEditor*> (f) == nullptr && dynamic_cast<Card*> (f) == nullptr)
        {
            const float page = (float) scroll[view].getHeight() * 0.86f, y = (float) scroll[view].getViewPositionY();
            if (k == juce::KeyPress::downKey) { scroll[view].glideTo (y + 90.0f); return true; }
            if (k == juce::KeyPress::upKey)   { scroll[view].glideTo (y - 90.0f); return true; }
            if (k == juce::KeyPress::pageDownKey) { scroll[view].glideTo (y + page); return true; }
            if (k == juce::KeyPress::pageUpKey)   { scroll[view].glideTo (y - page); return true; }
            if (k == juce::KeyPress::homeKey) { scroll[view].glideTo (0.0f); return true; }
            if (k == juce::KeyPress::endKey)  { scroll[view].glideTo (1.0e6f); return true; }
        }
        return false;
    }
    void mouseDown (const juce::MouseEvent&) override { KeyboardUse::active() = false; grabKeyboardFocus(); }
    void focusOfChildComponentChanged (FocusChangeType t) override
    {
        if (t != focusChangedByTabKey && ! KeyboardUse::active()) return;
        if (auto* f = juce::Component::getCurrentlyFocusedComponent()) if (scroll[view].isParentOf (f)) scroll[view].reveal (*f);
    }

    struct HomeButton : HoverButton
    {
        HomeButton() : HoverButton ("Velvet Hub") { setTitle (tr ("Velvet Hub, kitaplığın başı")); }
        int idealWidth() const { return 38 + juce::roundToInt (widthOf (display (16.0f), "Velvet Hub")) + 8; }
        void paintButton (juce::Graphics& g, bool, bool) override
        {
            auto r = getLocalBounds().toFloat();
            paintRibbon (g, r.removeFromLeft (36.0f).withSizeKeepingCentre (22.0f, 22.0f));
            drawLine (g, "Velvet Hub", display (16.0f), col::ink, r);
            if (showsFocus()) focusRing (g, getLocalBounds().toFloat(), 10.0f);
        }
    };
    struct BackButton : HoverButton
    {
        BackButton() : HoverButton ("Geri") { setTitle ("Geri"); }
        void paintButton (juce::Graphics& g, bool, bool) override
        {
            const auto c = col::ink2.interpolatedWith (col::ink, juce::jmin (1.0f, hover.value)); auto r = getLocalBounds().toFloat();
            paintIcon (g, Icon::back, r.removeFromLeft (30.0f).withSizeKeepingCentre (20.0f, 20.0f).translated (-1.5f * hover.value, 0.0f), c, 2.2f);
            drawLine (g, "Geri", inter (15.0f, Weight::medium), c, r);
            if (showsFocus()) focusRing (g, getLocalBounds().toFloat(), 10.0f);
        }
    };
    // Pages slip under the top bar through a short fade instead of a hard cut.
    struct Fade : juce::Component
    {
        Fade() { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override { g.setGradientFill (juce::ColourGradient (col::bg, 0.0f, 0.0f, col::bg.withAlpha (0.0f), 0.0f, (float) getHeight(), false)); g.fillRect (getLocalBounds()); }
    };
    struct Notice : juce::Label { Notice() { setFont (inter (13.5f)); setColour (textColourId, col::ink2); setBorderSize ({}); setMinimumHorizontalScale (1.0f); } };

    static constexpr int barH = 68, noticeH = 36;
    HubLookAndFeel lnf;   // must outlive the children
    hub::Controller ctl;
    Host host { ctl, {}, {}, {} };
    LibraryPage libraryPage { host }; ListPage installedPage { host, false }, updatesPage { host, true }; ProductPage productPage { host };
    Page* pages[4] { &libraryPage, &installedPage, &updatesPage, &productPage };
    Scroller scroll[4];
    View view = library, cameFrom = library; juce::String openedFrom;
    HomeButton home; BackButton back; Tabs nav { true }; SearchField search; IconButton more { Icon::more, tr ("Kılavuz ve ayarlar") };
    Fade fade; Notice notice; PillButton retry { "Yeniden dene", PillButton::Kind::link, 13.5f };
    Stage stage; Capsule capsule { ctl }; Sheet sheet;
    juce::TooltipWindow tips { this, 600 };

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
    void systemRequestedQuit() override
    {
        auto* mc = window != nullptr ? dynamic_cast<MainComponent*> (window->getContentComponent()) : nullptr;
        if (mc == nullptr || ! mc->isBusy()) { quit(); return; }
        mc->askQuit();
    }

    struct Window : juce::DocumentWindow
    {
        Window() : juce::DocumentWindow ("Velvet Hub", col::bg, juce::DocumentWindow::allButtons)
        {
            setUsingNativeTitleBar (true);
            auto* mc = new MainComponent(); setContentOwned (mc, true);
            addKeyListener (mc);   // shortcuts keep working when nothing inside holds the focus
            setResizable (true, true);
            setResizeLimits (860, 600, 4000, 3000);
            // a small screen gets a window that fits it
            if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
                setSize (juce::jmin (getWidth(), d->userArea.getWidth() - 40), juce::jmin (getHeight(), d->userArea.getHeight() - 60));
            centreWithSize (getWidth(), getHeight());
            setVisible (true);
            if (auto* peer = getPeer())
            {
                blendTitleBar (*peer, col::bg);
               #if JUCE_WINDOWS
                // JUCE 8.0.4's Direct2D renderer keeps a GPU swap chain and resource caches per window and was
                // measurably heavier than needed for a launcher. Everything large is cached as an image,
                // so the plain software renderer is lighter here. VELVET_HUB_GPU=1 switches Direct2D back on.
                if (juce::SystemStats::getEnvironmentVariable ("VELVET_HUB_GPU", {}) != "1") peer->setCurrentRenderingEngine (0);
               #endif
            }
            getContentComponent()->grabKeyboardFocus();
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
