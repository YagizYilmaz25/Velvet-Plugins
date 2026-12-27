#pragma once
// Velvet Hub – the pages: library (with its opening picture and the gallery), installed / updates lists, product page.

#include "HubWidgets.h"

namespace hubui
{
struct Host   // what a page may ask the window to do
{
    hub::Controller& ctl;
    std::function<void (const juce::String& id, juce::Component* from)> open;
    std::function<void (const juce::String& id, juce::Component* at)> menu;
    std::function<void()> relayout;

    void act (const juce::String& id, juce::Component* at) const   // the round button
    {
        auto* p = ctl.find (id); if (p == nullptr) return;
        using S = hub::Product::State;
        if (p->stoppable()) ctl.cancel (id);
        else if (p->busy()) return;
        else if (! p->isInstalled() || p->updateAvailable() || p->state == S::failed) ctl.install (id);
        else menu (id, at);
    }
};

inline float pixelScale (juce::Graphics& g) { return juce::jmax (0.5f, (float) g.getInternalContext().getPhysicalPixelScaleFactor()); }

// Renders once at the screen's real pixel size, then only copies.
struct Layer
{
    juce::Image image; juce::String key; float scale = 1.0f;
    template <typename F> void draw (juce::Component& owner, juce::Graphics& g, juce::Rectangle<float> area, const juce::String& k, float opacity, F&& paint, float dy = 0.0f)
    {
        const float s = pixelScale (g); const int w = juce::jmax (1, (int) std::ceil (area.getWidth() * s)), h = juce::jmax (1, (int) std::ceil (area.getHeight() * s));
        if (! image.isValid() || k != key || image.getWidth() != w || image.getHeight() != h)
        {
            image = {}; image = picture (juce::Image::ARGB, w, h, true); key = k; scale = s;
            juce::Graphics ig (image); ig.addTransform (juce::AffineTransform::translation (-area.getX(), -area.getY()).scaled (s)); paint (ig);
        }
        // land on whole screen pixels, so text in the picture stays as sharp as text drawn directly
        const auto o = owner.getTopLevelComponent()->getLocalPoint (&owner, juce::Point<float> (area.getX(), area.getY() + dy)) * s;
        const float nx = (std::round (o.x) - o.x) / s, ny = (std::round (o.y) - o.y) / s;
        g.setOpacity (opacity);
        g.drawImageTransformed (image, juce::AffineTransform::scale (1.0f / s).translated (area.getX() + nx, area.getY() + dy + ny));
        g.setOpacity (1.0f);
    }
    void drop() { image = {}; key = {}; }
};

// A product's screen, floating: soft shadow, rounded corners, a hairline of light on the edge.
inline void paintShot (juce::Graphics& g, const juce::String& id, juce::Rectangle<float> r, float corner)
{
    const auto src = productShot (id);
    juce::Path shape; shape.addRoundedRectangle (r, corner);
    juce::DropShadow (juce::Colours::black.withAlpha (0.55f), 34, { 0, 16 }).drawForPath (g, shape);
    if (! src.isValid()) { g.setColour (col::tile); g.fillPath (shape); return; }
    const float s = pixelScale (g); const int w = juce::roundToInt (r.getWidth() * s), h = juce::roundToInt (r.getHeight() * s);
    const auto img = shrink (src, w, h);
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (shape); g.setOpacity (1.0f);
        g.drawImageTransformed (img, juce::AffineTransform::scale (r.getWidth() / (float) w, r.getHeight() / (float) h).translated (r.getX(), r.getY()));
    }
    g.setColour (juce::Colours::white.withAlpha (0.13f)); g.strokePath (shape, juce::PathStrokeType (1.0f));
}
// Light that fades to nothing inside an oval. Worked out pixel by pixel with a little noise in the rounding,
// so it has no steps and no edge on any system (a drawn gradient shows a dark ring where it is nearly clear).
inline void glowOval (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour hue, float a)
{
    const float s = pixelScale (g); const int w = juce::jmax (2, juce::roundToInt (r.getWidth() * s)), h = juce::jmax (2, juce::roundToInt (r.getHeight() * s));
    juce::Image im (juce::Image::ARGB, w, h, true, juce::SoftwareImageType());
    {
        juce::Image::BitmapData d (im, juce::Image::BitmapData::writeOnly); juce::uint32 seed = 0x9e3779b9u;
        const float cr = hue.getFloatRed(), cg = hue.getFloatGreen(), cb = hue.getFloatBlue();
        for (int y = 0; y < h; ++y)
        {
            const float ny = ((float) y + 0.5f) / (float) h * 2.0f - 1.0f, half = std::sqrt (juce::jmax (0.0f, 1.0f - ny * ny));
            const int x0 = juce::jmax (0, (int) ((1.0f - half) * 0.5f * (float) w)), x1 = juce::jmin (w, w - x0);
            for (int x = x0; x < x1; ++x)
            {
                const float nx = ((float) x + 0.5f) / (float) w * 2.0f - 1.0f, k = std::sqrt (nx * nx + ny * ny); if (k >= 1.0f) continue;
                const float v = 255.0f * a * (0.5f + 0.5f * std::cos (k * juce::MathConstants<float>::pi));
                seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; const float n = (float) (seed >> 8) * (1.0f / 16777216.0f);
                // the same noise for all four keeps every colour at or below its alpha, as premultiplied pixels must be
                reinterpret_cast<juce::PixelARGB*> (d.getPixelPointer (x, y))->setARGB ((juce::uint8) (v + n), (juce::uint8) (v * cr + n), (juce::uint8) (v * cg + n), (juce::uint8) (v * cb + n));
            }
        }
    }
    g.setOpacity (1.0f); g.drawImageTransformed (im, juce::AffineTransform::scale (r.getWidth() / (float) w, r.getHeight() / (float) h).translated (r.getX(), r.getY()));
}
inline float shotRatio (const juce::String& id) { const auto s = productShot (id); return s.isValid() ? (float) s.getHeight() / (float) s.getWidth() : 0.66f; }

//==============================================================================
// Gallery card: the mark on its lit tile, name, one sentence, one round button.
class Card : public HoverButton
{
public:
    explicit Card (Host& h) : HoverButton ("card"), host (h)
    {
        addAndMakeVisible (state);
        state.onClick = [this] { host.act (id, &state); };
        onClick = [this] { host.open (id, this); };
    }
    static int textHeight() { return 74; }
    juce::String id;

    void set (const hub::Product& p)
    {
        id = p.id; name = shortName (p); line = shortLine (p); hue = juce::Colour (p.colour);
        const auto k = name + "|" + line + "|" + juce::String ((juce::int64) p.colour);
        setTitle (name + ". " + line);
        if (k != key) { key = k; layer.drop(); still.drop(); repaint(); }
        state.set (p);
        if (state.isActive()) wakeAnimation();
    }
    juce::Rectangle<float> tileBounds() const { return getLocalBounds().toFloat().withTrimmedBottom ((float) textHeight()); }
    juce::Point<float> glyphCentre() const { const auto t = tileBounds(); return { t.getCentreX(), t.getCentreY() }; }
    float glyphSize() const { const auto t = tileBounds(); return juce::jmin (t.getWidth(), t.getHeight()) * 0.62f; }
    float glyphTime() const { return time; }

    void enter (int order) { if (reducedMotion()) { appear = 1.0f; return; } appear = 0.0f; delay = 0.028f * (float) order; state.setAlpha (0.0f); wakeAnimation(); }
    void visibilityChanged() override { if (! isVisible()) { layer.drop(); still.drop(); } }
    void buttonStateChanged() override { HoverButton::buttonStateChanged(); wakeAnimation(); }
    void resized() override
    {
        const auto t = tileBounds().toNearestInt();
        state.setBounds (t.getRight() - 14 - 34, t.getBottom() - 14 - 34, 34, 34);
    }
    void paintButton (juce::Graphics& g, bool, bool) override
    {
        const float a = ease (appear), dy = (1.0f - a) * 18.0f;
        if ((glow.value > 0.002f && glow.value < 0.998f) || speed > 0.0f) 
        {
            if (glow.value >= 0.998f)   // only the drawing moves: everything around it comes from a picture
            {
                still.draw (*this, g, getLocalBounds().toFloat(), key, 1.0f, [this] (juce::Graphics& ig) { paintFace (ig, false); }, 0.0f);
                paintGlyph (g, id, glyphCentre(), glyphSize(), hue, time);
            }
            else paintFace (g);
        }
        else layer.draw (*this, g, getLocalBounds().toFloat(), key + juce::String (time, 3) + (glow.value > 0.5f ? "+" : ""), a, [this] (juce::Graphics& ig) { paintFace (ig); }, dy);
        if (showsFocus()) focusRing (g, tileBounds(), 22.0f);
    }

private:
    void paintFace (juce::Graphics& g, bool withGlyph = true) const
    {
        const auto t = tileBounds();
        paintTile (g, t, 22.0f, hue, 0.62f + 0.55f * glow.value, { t.getCentreX(), t.getCentreY() + t.getHeight() * 0.06f }, t.getWidth() * 0.62f);
        if (glow.value > 0.0f) { g.setColour (juce::Colours::white.withAlpha (0.05f * glow.value)); g.drawRoundedRectangle (t.reduced (0.5f), 21.5f, 1.0f); }
        if (withGlyph) paintGlyph (g, id, glyphCentre(), glyphSize(), hue, time);
        auto tx = getLocalBounds().toFloat().withTrimmedTop (t.getHeight() + 14.0f).reduced (4.0f, 0.0f);
        drawLine (g, name, inter (16.0f, Weight::semibold), col::ink, tx.removeFromTop (21.0f)); tx.removeFromTop (3.0f);
        drawLine (g, line, inter (13.5f), col::ink2, tx.removeFromTop (19.0f));
    }
    bool tick (float dt) override
    {
        bool busy = false;
        if (appear < 1.0f)
        {
            if (delay > 0.0f) delay -= dt; else appear = juce::jmin (1.0f, appear + dt / 0.55f);
            state.setAlpha (ease (appear)); repaint(); busy = true;
        }
        const bool over = isOver() || state.isOver() || isDown();
        glow.target = over ? 1.0f : 0.0f; state.reveal = glow.value;
        const bool g1 = glow.step (dt, 9.0f);
        resting = over ? resting + dt : 0.0f;   // a pointer left lying on a card does not keep it moving for ever
        const bool move = over && resting < 5.0f && ! reducedMotion();
        speed += ((move ? 1.0f : 0.0f) - speed) * (1.0f - std::exp (-4.0f * dt)); if (! move && speed < 0.01f) speed = 0.0f;
        time += dt * speed;
        if (g1) { repaint(); state.repaint(); }
        else if (speed > 0.0f && (odd = ! odd)) repaint (tileBounds().toNearestInt());   // 30 pictures a second are plenty for the slow drawing
        if (state.isActive())
        {
            if (auto* p = host.ctl.find (id)) state.progress += (p->progress->load() - state.progress) * juce::jmin (1.0f, dt * 7.0f);
            state.spin += dt; state.repaint();
            return true;
        }
        return busy || g1 || move || speed > 0.0f;
    }

    Host& host; StateButton state;
    juce::String key, name, line; juce::Colour hue;
    Layer layer, still; bool odd = false; Smoothed glow; float speed = 0.0f, time = 0.0f, appear = 1.0f, delay = 0.0f, resting = 0.0f;
};

//==============================================================================
// The opening picture. A new computer is greeted with the whole set; otherwise one product a day.
class Hero : public juce::Component
{
public:
    explicit Hero (Host& h) : host (h)
    {
        for (auto* b : { &primary, &more }) addAndMakeVisible (b);
        more.chevron = true;
        primary.onClick = [this] { if (welcome) host.ctl.installMissing(); else if (auto* p = host.ctl.find (id)) { if (p->isInstalled() && ! p->updateAvailable()) host.open (id, nullptr); else host.act (id, &primary); } };
        more.onClick = [this] { if (! welcome) host.open (id, nullptr); };
        setMouseCursor (juce::MouseCursor::NormalCursor);
    }
    static juce::String pickOfTheDay (const hub::Controller& c)
    {
        static const char* set[] = { "reverb", "synth", "amp", "ud", "vox", "piano", "layer", "eq", "delay", "sidechain", "bass808", "limit" };
        const auto env = juce::SystemStats::getEnvironmentVariable ("VELVET_HUB_PICK", {});
        if (env.isNotEmpty()) return env;
        const int day = (int) (juce::Time::getCurrentTime().toMilliseconds() / 86400000);
        for (int i = 0; i < 12; ++i) if (c.find (set[(day + i) % 12]) != nullptr) return set[(day + i) % 12];
        return "reverb";
    }
    void refresh()
    {
        auto& c = host.ctl;
        const bool w = c.numInstalled() == 0 && ! c.batch.active ? true : welcome && c.batch.active;
        if (id.isEmpty()) id = pickOfTheDay (c);
        welcome = w;
        auto* p = c.find (id); if (p == nullptr) return;
        if (welcome)
        {
            title = "Hepsi senin."; sub = juce::String (c.products.size()) + tr (" eklenti, tamamı ücretsiz. Hepsini tek seferde kur.");
            primary.setText (c.batch.active ? "Kuruluyor" : "Hepsini kur"); primary.setEnabled (c.manifest.ok && ! c.batch.active);
            more.setText (sizeText (c.missingSize())); more.chevron = false; more.setInterceptsMouseClicks (false, false); more.setWantsKeyboardFocus (false);
        }
        else
        {
            title = shortName (*p); sub = shortLine (*p);
            const bool fresh = ! p->isInstalled(), upd = p->updateAvailable();
            primary.setText (p->busy() ? (p->state == hub::Product::State::installing ? juce::String ("Kuruluyor") : p->state == hub::Product::State::queued ? tr ("Sırada") : tr ("İndiriliyor")) : fresh ? "Kur" : upd ? tr ("Güncelle") : tr ("İncele"));
            primary.setEnabled (! p->busy());
            more.setText (tr ("İncele")); more.chevron = true; more.setInterceptsMouseClicks (true, true); more.setWantsKeyboardFocus (true);
            more.setVisible (fresh || upd || p->busy());
        }
        if (welcome) more.setVisible (true);
        const auto k = title + sub + (welcome ? "w" : id) + juce::String ((juce::int64) p->colour);
        if (k != key) { key = k; layer.drop(); repaint(); }
        resized();
    }
    void resized() override
    {
        const auto t = textArea();
        titlePx = welcome ? juce::jlimit (38.0f, 80.0f, (float) getWidth() * 0.050f) : juce::jlimit (40.0f, 88.0f, (float) getWidth() * 0.056f);
        while (titlePx > 30.0f && widthOf (display (titlePx), title) > t.getWidth()) titlePx -= 1.0f;
        subH = paragraph (nullptr, sub, inter (17.0f), col::ink2, t, 1.42f, juce::Justification::topLeft, true);
        const float total = titlePx * 1.12f + 12.0f + subH + 28.0f + 44.0f;
        top = t.getCentreY() - total * 0.5f;
        const int by = juce::roundToInt (top + titlePx * 1.12f + 12.0f + subH + 28.0f);
        primary.setBounds (juce::roundToInt (t.getX()), by, juce::jmax (104, primary.idealWidth() + 8), 44);
        more.setBounds (primary.getRight() + 24, by, more.idealWidth(), 44);
    }
    void paint (juce::Graphics& g) override
    {
        layer.draw (*this, g, getLocalBounds().toFloat(), key, 1.0f, [this] (juce::Graphics& ig) { render (ig); });
    }

private:
    juce::Rectangle<float> textArea() const
    {
        const float pad = juce::jlimit (32.0f, 64.0f, (float) getWidth() * 0.05f);
        return { pad, 0.0f, (float) getWidth() * (welcome ? 0.36f : 0.36f), (float) getHeight() };
    }
    void render (juce::Graphics& g) const
    {
        const auto r = getLocalBounds().toFloat(); const auto* p = host.ctl.find (id); if (p == nullptr) return;
        const auto hue = welcome ? juce::Colour (0xffd9a25a) : juce::Colour (p->colour);
        paintTile (g, r, 28.0f, hue, 0.95f, { r.getWidth() * 0.72f, r.getHeight() * 0.62f }, r.getWidth() * 0.56f);
        juce::Path clip; clip.addRoundedRectangle (r, 28.0f);
        {
            juce::Graphics::ScopedSaveState ss (g); g.reduceClipRegion (clip);
            const auto shot = [&] (const juce::String& sid, float x, float y, float w) { paintShot (g, sid, { x, y, w, w * shotRatio (sid) }, 14.0f); };
            const float w = r.getWidth(), h = r.getHeight();
            if (welcome)
            {
                shot ("reverb", w * 0.66f, h * 0.12f, w * 0.40f);
                shot ("vox",    w * 0.56f, h * 0.30f, w * 0.40f);
                shot ("synth",  w * 0.455f, h * 0.48f, w * 0.42f);
            }
            else shot (id, w * 0.44f, h * 0.17f, w * 0.66f);
        }
        const auto t = textArea();
        drawLine (g, title, display (titlePx), col::ink, { t.getX() - titlePx * 0.03f, top, t.getWidth() + 40.0f, titlePx * 1.12f });
        paragraph (&g, sub, inter (17.0f), col::ink2, { t.getX(), top + titlePx * 1.12f + 12.0f, t.getWidth(), subH }, 1.42f, juce::Justification::topLeft, true);
    }
    Host& host; juce::String id, key, title, sub; bool welcome = false;
    float titlePx = 60.0f, subH = 0.0f, top = 0.0f;
    PillButton primary { "Kur", PillButton::Kind::primary, 15.0f }, more { tr ("İncele"), PillButton::Kind::link, 15.0f };
    Layer layer;
};

//==============================================================================
struct Page : juce::Component
{
    explicit Page (Host& h) : host (h) {}
    Host& host;
    virtual void refresh() = 0;            // product data changed
    virtual int layoutFor (int width) = 0; // places the children, returns the height
    virtual void entered() {}
    int side = 40, viewH = 700;
};

class LibraryPage : public Page
{
public:
    explicit LibraryPage (Host& h) : Page (h), hero (h)
    {
        addAndMakeVisible (hero); addAndMakeVisible (tabs); addAndMakeVisible (all);
        tabs.setItems ({ tr ("Tümü"), "Efektler", tr ("Enstrümanlar"), "Gitar", tr ("Araçlar") });
        tabs.onSelect = [this] (int i) { if (i == category) return; category = i; tabs.select (i); filter (true); };
        all.onClick = [this] { host.ctl.installMissing(); };
    }
    void setQuery (const juce::String& q) { if (q != query) { query = q; if (q.isNotEmpty() && category != 0) { category = 0; tabs.select (0); } filter (false); } }
    bool searching() const { return query.isNotEmpty(); }
    Card* cardFor (const juce::String& id) const { for (auto* c : cards) if (c->id == id && c->isVisible()) return c; return nullptr; }
    Card* firstCard() const { for (auto* c : cards) if (c->isVisible()) return c; return nullptr; }

    void refresh() override
    {
        auto& ps = host.ctl.products;
        while (cards.size() < (int) ps.size()) { auto* c = cards.add (new Card (host)); addChildComponent (c); }
        for (int i = 0; i < cards.size(); ++i) cards[i]->set (ps[(size_t) i]);
        hero.refresh();
        const int missing = host.ctl.numMissing(), have = host.ctl.numInstalled();
        offerAll = missing > 0 && have > 0 && host.ctl.manifest.ok;
        all.setText (missing == 1 ? "Kalan 1 eklentiyi kur" : "Kalan " + juce::String (missing) + " eklentiyi kur");
        filter (false);
    }
    void entered() override { int k = 0; for (auto* c : cards) if (c->isVisible()) c->enter (juce::jmin (k++, 12)); }

    int layoutFor (int width) override
    {
        const int x = side, w = width - side * 2; int y = 8;
        const int gap = 22, cols = juce::jlimit (2, 6, (w + gap) / (238 + gap)), cw = (w - gap * (cols - 1)) / cols, ch = juce::roundToInt ((float) cw * 0.74f) + Card::textHeight();
        hero.setVisible (! searching());
        tabs.setVisible (! searching()); all.setVisible (offerAll && ! searching());
        if (hero.isVisible())
        {
            // tall enough to impress, low enough that the first row of cards is seen whole
            const int hh = juce::jlimit (284, 520, juce::jmin (juce::roundToInt ((float) w * 0.36f), viewH - 98 - ch));
            hero.setBounds (x, y, w, hh); y += hh + 44;
            tabs.setBounds (x + 4, y, tabs.idealWidth(), 32);
            all.setBounds (x + w - 4 - all.idealWidth(), y, all.idealWidth(), 32); y += 32 + 22;
        }
        else { headY = (float) y + 14.0f; y += 92; }
        int k = 0;
        for (auto* c : cards)
        {
            if (! c->isVisible()) continue;
            c->setBounds (x + (k % cols) * (cw + gap), y + (k / cols) * (ch + gap), cw, ch); ++k;
        }
        columns = cols;
        return y + ((k + cols - 1) / cols) * (ch + gap) + 60;
    }
    void paint (juce::Graphics& g) override
    {
        if (! searching()) return;
        const auto r = juce::Rectangle<float> ((float) side + 4.0f, headY, (float) (getWidth() - side * 2), 44.0f);
        if (shown > 0) drawLine (g, juce::String (shown) + tr (" sonuç"), display (32.0f), col::ink, r);
        else
        {
            drawLine (g, tr ("Sonuç yok"), display (32.0f), col::ink, r);
            drawLine (g, tr ("“") + query + tr ("” adında ya da işinde bir eklenti bulunamadı. Reverb, gitar ya da vokal gibi bir şey dene."), inter (15.0f), col::ink2, r.translated (0.0f, 44.0f));
        }
    }
    // arrow keys walk the gallery
    bool keyPressed (const juce::KeyPress& k) override
    {
        std::vector<Card*> v; int at = -1;
        for (auto* c : cards) if (c->isVisible()) { if (c->hasKeyboardFocus (false)) at = (int) v.size(); v.push_back (c); }
        if (at < 0) return false;
        const int d = k == juce::KeyPress::leftKey ? -1 : k == juce::KeyPress::rightKey ? 1 : k == juce::KeyPress::upKey ? -columns : k == juce::KeyPress::downKey ? columns : 0;
        if (d == 0) return false;
        const int n = at + d; if (n >= 0 && n < (int) v.size()) { KeyboardUse::active() = true; v[(size_t) n]->grabKeyboardFocus(); }
        return true;
    }

private:
    void filter (bool animated)
    {
        static const char* cats[] = { "", "Efekt", "Enstrüman", "Gitar", "Araç" };
        int n = 0;
        for (int i = 0; i < cards.size(); ++i)
        {
            const auto& p = host.ctl.products[(size_t) i];
            const bool on = (category == 0 || p.category == tr (cats[category])) && hub::Controller::matches (p, query);
            cards[i]->setVisible (on);
            if (on) { if (animated) cards[i]->enter (juce::jmin (n, 12)); ++n; }
        }
        shown = n;
        if (host.relayout) host.relayout();
        repaint();
    }
    Hero hero; Tabs tabs { false };
    PillButton all { "Hepsini kur", PillButton::Kind::link, 15.0f };
    juce::OwnedArray<Card> cards;
    juce::String query; int category = 0, shown = 0, columns = 4; float headY = 0; bool offerAll = false;
};

//==============================================================================
// One line of the Installed / Updates lists.
class Row : public HoverButton
{
public:
    explicit Row (Host& h, bool updates) : HoverButton ("row"), host (h), updateMode (updates)
    {
        addAndMakeVisible (state); addChildComponent (more);
        state.onClick = [this] { if (isHub) host.ctl.updateHub(); else host.act (id, &state); };
        more.onClick = [this] { host.menu (id, &more); };
        onClick = [this] { if (! isHub) host.open (id, this); };
    }
    juce::String id; bool isHub = false;
    static int height() { return 80; }

    void set (const hub::Product& p)
    {
        id = p.id; name = shortName (p); hue = juce::Colour (p.colour);
        using S = hub::Product::State;
        bad = p.state == S::failed;
        const auto ver = p.installed == "?" ? tr ("sürümü bilinmiyor") : p.installed;
        side1 = p.updateAvailable() ? (p.installed == "?" ? p.latest : p.installed + tr ("  →  ") + p.latest) : p.isInstalled() ? tr ("Sürüm ") + ver : juce::String();
        line = bad ? p.message : p.state == S::queued ? tr ("Sırada") : p.state == S::downloading ? tr ("İndiriliyor") : p.state == S::ready ? tr ("İndi, kurulmayı bekliyor") : p.state == S::installing ? "Kuruluyor"
             : p.state == S::uninstalling ? tr ("Kaldırılıyor") : updateMode ? newsLine (p) : shortLine (p);
        setTitle (name + ", " + side1); state.set (p);
        more.setVisible (! updateMode && ! p.busy() && ! p.updateAvailable() && ! bad); state.setVisible (! more.isVisible());
        if (state.isActive()) wakeAnimation();
        repaint();
    }
    void setHub (const hub::Controller& c)
    {
        isHub = true; id = "hub"; name = "Velvet Hub"; side1 = hub::hubVersion() + tr ("  →  ") + c.manifest.hubLatest;
        hub::Product fake; fake.id = "hub"; fake.name = name; fake.installed = hub::hubVersion(); fake.latest = c.manifest.hubLatest; fake.notes = c.manifest.hubNotes; fake.progress = c.hubProgress;
        using H = hub::Controller::HubUpdate;
        fake.state = c.hubState == H::downloading ? hub::Product::State::downloading : c.hubState == H::failed ? hub::Product::State::failed : hub::Product::State::idle;
        bad = c.hubState == H::failed;
        auto n = fake.notes; if (n.startsWith (name)) n = n.fromFirstOccurrenceOf (":", false, false).trim();
        line = bad ? tr ("İndirilemedi. Tekrar dene.") : c.hubState == H::downloading ? tr ("İndiriliyor. Bitince kurulum açılır.") : n.substring (0, 1).toUpperCase() + n.substring (1);
        setTitle (name + ", " + side1); state.set (fake); hubBar = c.hubProgress; if (state.isActive()) wakeAnimation();
        repaint();
    }
    juce::Rectangle<float> tileBounds() const { return juce::Rectangle<float> (58.0f, 58.0f).withPosition (12.0f, ((float) getHeight() - 58.0f) * 0.5f); }
    void resized() override
    {
        const auto r = juce::Rectangle<int> (34, 34).withCentre ({ getWidth() - 12 - 20, getHeight() / 2 });
        state.setBounds (r); more.setBounds (r);
    }
    void paintButton (juce::Graphics& g, bool, bool) override
    {
        const auto r = getLocalBounds().toFloat(); const float h = juce::jmin (1.0f, hover.value);
        if (h > 0.0f && ! isHub) { g.setColour (juce::Colours::white.withAlpha (0.045f * h)); g.fillRoundedRectangle (r.reduced (0.0f, 1.0f), 16.0f); }
        const auto t = tileBounds();
        if (isHub) { g.setColour (col::tile); g.fillRoundedRectangle (t, 15.0f); paintRibbon (g, t.reduced (15.0f)); }
        else { paintTile (g, t, 15.0f, hue, 0.9f, t.getCentre(), 44.0f); paintGlyph (g, id, t.getCentre(), 38.0f, hue, 0.0f); }
        auto tx = r.withTrimmedLeft (t.getRight() + 18.0f).withTrimmedRight (66.0f);
        {
            const float top = r.getCentreY() - 22.0f;
            drawLine (g, name, inter (16.0f, Weight::semibold), col::ink, tx.withY (top).withHeight (21.0f));
            drawLine (g, side1, inter (13.0f), col::ink3, tx.withY (top).withHeight (44.0f), juce::Justification::centredRight);
            drawLine (g, line, inter (13.5f), bad ? col::bad : col::ink2, tx.withY (top + 24.0f).withHeight (20.0f).withTrimmedRight (side1.isEmpty() ? 0.0f : widthOf (inter (13.0f), side1) + 24.0f));
        }
        if (showsFocus()) focusRing (g, r, 16.0f);
    }
private:
    bool tick (float dt) override
    {
        if (! state.isActive()) return false;
        const auto* p = host.ctl.find (id); const float target = isHub ? (hubBar != nullptr ? hubBar->load() : 0.0f) : p != nullptr ? p->progress->load() : 0.0f;
        state.progress += (target - state.progress) * juce::jmin (1.0f, dt * 7.0f); state.spin += dt;
        if (state.state != hub::Product::State::queued) state.repaint();
        return true;
    }
    Host& host; bool updateMode, bad = false;
    juce::String name, line, side1; juce::Colour hue;
    StateButton state; IconButton more { Icon::more, tr ("Diğer seçenekler") };
    std::shared_ptr<std::atomic<float>> hubBar;
};

class ListPage : public Page
{
public:
    ListPage (Host& h, bool updates) : Page (h), updateMode (updates)
    {
        addAndMakeVisible (main); main.onClick = [this] { host.ctl.updateAll(); };
    }
    Row* rowFor (const juce::String& id) const { for (auto* r : rows) if (r->id == id && r->isVisible()) return r; return nullptr; }
    void refresh() override
    {
        auto& c = host.ctl; int k = 0;
        const auto next = [&] { if (k >= rows.size()) { rows.add (new Row (host, updateMode)); addAndMakeVisible (rows.getLast()); } auto* r = rows[k++]; r->setVisible (true); return r; };
        using H = hub::Controller::HubUpdate;
        if (updateMode && c.hubState != H::none) next()->setHub (c);
        for (auto& p : c.products)
        {
            // a product being updated stays in the list until its run is over
            const bool inRun = updateMode && c.batch.active && p.isInstalled() && std::find (c.batch.ids.begin(), c.batch.ids.end(), p.id) != c.batch.ids.end() && p.busy();
            if (updateMode ? p.updateAvailable() || inRun : p.isInstalled() || p.state == hub::Product::State::uninstalling) { auto* r = next(); r->isHub = false; r->set (p); }
        }
        for (int i = k; i < rows.size(); ++i) rows[i]->setVisible (false);
        count = k;
        const int upd = c.numUpdates();
        title = updateMode ? (k > 0 ? tr ("Güncellemeler") : tr ("Her şey güncel.")) : (k > 0 ? juce::String ("Kurulu") : tr ("Henüz kurulu eklenti yok."));
        sub = updateMode ? (k > 0 ? juce::String (k) + tr (k == 1 ? " yenilik hazır" : " yenilik hazır") + (c.updateSize() > 0 ? ", " + sizeText (c.updateSize()) : juce::String())
                                  : c.numInstalled() > 0 ? juce::String (c.numInstalled()) + tr (" eklentinin hepsi son sürümde.") : tr ("Kurduğun eklentilerin yenilikleri burada görünür."))
                         : (k > 0 ? juce::String (k) + " eklenti" : tr ("Kitaplıktan birini seçip kurduğunda burada görünür."));
        main.setVisible (updateMode && upd > 0);
        main.setText (upd == 1 ? tr ("Güncelle") : tr ("Hepsini güncelle")); 
        bool idle = false; for (auto& p : c.products) idle = idle || (p.updateAvailable() && ! p.busy());
        main.setEnabled (idle);
        if (host.relayout) host.relayout();
        repaint();
    }
    int layoutFor (int width) override
    {
        const int w = juce::jmin (900, width - side * 2), x = (width - w) / 2;
        left = (float) x + 12.0f; colW = (float) w - 24.0f;
        int y = 132;
        main.setBounds (x + w - 12 - main.idealWidth(), 50, main.idealWidth(), 40);
        const int h = Row::height();
        for (auto* r : rows) if (r->isVisible()) { r->setBounds (x, y, w, h); y += h; }
        return y + 90;
    }
    void paint (juce::Graphics& g) override
    {
        if (count == 0)
        {
            const auto mid = getLocalBounds().toFloat().getCentre().translated (0.0f, -30.0f);
            paintIcon (g, updateMode ? Icon::check : Icon::get, juce::Rectangle<float> (60.0f, 60.0f).withCentre (mid.translated (0.0f, -66.0f)), col::gold, 1.3f);
            drawLine (g, title, display (36.0f), col::ink, juce::Rectangle<float> ((float) getWidth(), 48.0f).withCentre (mid), juce::Justification::centred);
            drawLine (g, sub, inter (16.0f), col::ink2, juce::Rectangle<float> ((float) getWidth() - 40.0f, 26.0f).withCentre (mid.translated (0.0f, 42.0f)), juce::Justification::centred);
            return;
        }
        drawLine (g, title, display (40.0f), col::ink, { left, 30.0f, colW, 50.0f });
        drawLine (g, sub, inter (15.0f), col::ink2, { left, 82.0f, colW, 22.0f });
        g.setColour (col::line);
        bool first = true;
        for (auto* r : rows) if (r->isVisible()) { if (! first) g.fillRect ((float) r->getX() + 88.0f, (float) r->getY() - 0.5f, (float) r->getWidth() - 100.0f, 1.0f); first = false; }
    }
private:
    bool updateMode; juce::OwnedArray<Row> rows; int count = 0; float left = 0, colW = 0;
    juce::String title, sub; PillButton main { tr ("Hepsini güncelle"), PillButton::Kind::primary };
};

//==============================================================================
// One product: its mark, name and sentence, the one thing to do, then the real screen, three facts and the details.
class ProductPage : public Page, private Animated
{
public:
    explicit ProductPage (Host& h) : Page (h)
    {
        for (juce::Component* b : { (juce::Component*) &main, (juce::Component*) &guide, (juce::Component*) &more, (juce::Component*) &stop }) addChildComponent (b);
        guide.chevron = true;
        main.onClick = [this] { host.act (id, &main); };
        stop.onClick = [this] { host.ctl.cancel (id); };
        guide.onClick = [this] { host.ctl.openGuide (id); };
        more.onClick = [this] { host.menu (id, &more); };
    }
    juce::String id;
    void show (const juce::String& pid, float t) { id = pid; time = t; alive = reducedMotion() ? 0.0f : 3.2f; shotLayer.drop(); refresh(); Animated::wakeAnimation(); }
    juce::Point<float> glyphCentre() const { return { (float) getWidth() * 0.5f, 80.0f }; }
    float glyphSize() const { return 116.0f; }
    float glyphTime() const { return time; }

    void refresh() override
    {
        const auto* p = host.ctl.find (id); if (p == nullptr) return;
        using S = hub::Product::State;
        const bool busy = p->busy(), stoppable = p->stoppable();
        const bool need = ! p->isInstalled() || p->updateAvailable() || p->state == S::failed;
        main.setText (p->state == S::failed ? "Tekrar dene" : ! p->isInstalled() ? "Kur" : tr ("Güncelle"));
        main.setVisible (! busy && need); stop.setVisible (busy && stoppable);
        guide.setVisible (! busy && host.ctl.guideLink().isNotEmpty()); more.setVisible (! busy);
        showInstalled = ! busy && ! need; showBar = busy;
        status = p->state == S::queued ? tr ("Sırada") : p->state == S::downloading ? tr ("İndiriliyor") : p->state == S::ready ? tr ("İndi, bekliyor") : p->state == S::installing ? "Kuruluyor" : tr ("Kaldırılıyor");
        error = p->state == S::failed ? p->message : juce::String();
        juce::StringArray m;
        m.add (p->category); if (p->displaySize() > 0) m.add (sizeText (p->displaySize()));
        if (p->updateAvailable() && p->installed != "?") m.add (p->installed + tr (" → ") + p->latest); else if (p->latest.isNotEmpty()) m.add (tr ("Sürüm ") + p->latest);
        if (! p->isInstalled()) m.add (tr ("Ücretsiz"));
        meta = m.joinIntoString (tr ("   ·   "));
        if (busy) Animated::wakeAnimation();
        if (host.relayout) host.relayout();
        repaint();
    }
    int layoutFor (int width) override
    {
        const auto* p = host.ctl.find (id); if (p == nullptr) return 100;
        namePx = juce::jlimit (46.0f, 76.0f, (float) width * 0.062f);
        while (namePx > 34.0f && widthOf (display (namePx), shortName (*p)) > (float) width - 80.0f) namePx -= 1.0f;
        float y = 146.0f; nameY = y; y += namePx * 1.12f + 8.0f;
        lineY = y; y += 28.0f + 26.0f;
        ctlY = y;
        int total = 0; juce::Array<juce::Component*> v; const int gap = 20;
        const auto add = [&] (juce::Component& c, int w) { if (c.isVisible()) { c.setSize (w, 46); v.add (&c); total += w + gap; } };
        installedW = showInstalled ? widthOf (inter (15.0f, Weight::medium), "Kurulu") + 30.0f : 0.0f; if (showInstalled) total += (int) installedW + gap;
        barW = showBar ? 210.0f : 0.0f; if (showBar) total += (int) barW + gap;
        add (main, juce::jmax (112, main.idealWidth() + 10)); add (stop, stop.idealWidth()); add (guide, guide.idealWidth()); add (more, 38);
        float x = ((float) width - (float) (total - gap)) * 0.5f; leadX = x; x += showInstalled ? installedW + (float) gap : 0.0f; x += showBar ? barW + (float) gap : 0.0f;
        for (auto* c : v) { c->setBounds (juce::roundToInt (x), juce::roundToInt (y) + (46 - (c == &more ? 38 : 46)) / 2, c->getWidth(), c == &more ? 38 : 46); x += (float) (c->getWidth() + gap); }
        y += 46.0f + 18.0f; metaY = y; y += 20.0f;
        if (error.isNotEmpty()) { errY = y + 10.0f; errH = paragraph (nullptr, error, inter (14.0f), col::bad, { 0, 0, 520.0f, 0 }, 1.45f, juce::Justification::centredTop); y = errY + errH; }
        y += 40.0f;
        const float colW = juce::jmin (1040.0f, (float) width - 2.0f * (float) side), cx = ((float) width - colW) * 0.5f;
        hasShot = productShot (id).isValid();
        if (hasShot)
        {
            const float ratio = shotRatio (id), sw = juce::jmin (colW, 800.0f / ratio);
            shot = { ((float) width - sw) * 0.5f, y, sw, sw * ratio }; y = shot.getBottom() + 72.0f;
        }
        // facts
        facts.clear();
        for (auto& f : juce::StringArray::fromTokens (p->facts, ";", "")) if (f.contains ("|")) facts.push_back ({ f.upToFirstOccurrenceOf ("|", false, false), f.fromFirstOccurrenceOf ("|", false, false) });
        body = { cx + (colW - juce::jmin (colW, 880.0f)) * 0.5f, 0, juce::jmin (colW, 880.0f), 0 };
        if (! facts.empty()) { factY = y; y += 100.0f + 56.0f; }
        // details: label on the left, text on the right
        details.clear();
        const auto detail = [&] (const juce::String& k, const juce::String& t) { if (t.isEmpty()) return; const float h = paragraph (nullptr, t, inter (15.5f), col::ink, { 0, 0, body.getWidth() - 190.0f, 0 }, 1.55f); details.push_back ({ k, t, y, h }); y += h + 58.0f; };
        detail (tr ("Ne yapar"), p->tagline); detail (tr ("Yenilikler"), notesText (*p));
        juce::StringArray old; if (p->formerName.isNotEmpty()) old.add (p->formerName);
        for (auto& a : juce::StringArray::fromTokens (p->aliases.replace ("Velvet ", "|"), "|", "")) if (a.trim().isNotEmpty()) old.addIfNotAlreadyThere ("Velvet " + a.trim());
        old.removeString (p->name);
        detail (old.size() > 1 ? tr ("Önceki adları") : tr ("Önceki adı"), old.joinIntoString (", "));
        return juce::roundToInt (y) + 60;
    }
    void paint (juce::Graphics& g) override
    {
        const auto* p = host.ctl.find (id); if (p == nullptr) return;
        const float w = (float) getWidth(); const auto hue = juce::Colour (p->colour); const auto clip = g.getClipBounds().toFloat();
        const auto line = [&] (const juce::String& s, const juce::Font& f, juce::Colour c, float y, float h) { drawLine (g, s, f, c, { 20.0f, y, w - 40.0f, h }, juce::Justification::centred); };
        if (clip.getY() < 440.0f)
            topLayer.draw (*this, g, { w * 0.5f - 480.0f, 0.0f, 960.0f, 440.0f }, juce::String ((juce::int64) p->colour) + juce::String (w), 1.0f, [&] (juce::Graphics& ig) { glowOval (ig, { w * 0.5f - 480.0f, 0.0f, 960.0f, 430.0f }, hue, 0.16f); });
        if (clip.getY() < nameY) paintGlyph (g, id, glyphCentre(), glyphSize(), hue, time);
        if (clip.getY() < metaY + 100.0f)
        {
            line (shortName (*p), display (namePx), col::ink, nameY, namePx * 1.12f);
            line (shortLine (*p), inter (21.0f), col::ink2, lineY, 28.0f);
            line (meta, inter (13.5f), col::ink3, metaY, 20.0f);
            if (error.isNotEmpty()) paragraph (&g, error, inter (14.0f), col::bad, { (w - 520.0f) * 0.5f, errY, 520.0f, errH }, 1.45f, juce::Justification::centredTop);
            if (showInstalled)
            {
                paintIcon (g, Icon::check, { leadX, ctlY + 12.0f, 22.0f, 22.0f }, col::gold, 2.2f);
                drawLine (g, "Kurulu", inter (15.0f, Weight::medium), col::ink, { leadX + 30.0f, ctlY, 100.0f, 46.0f });
            }
            if (showBar)
            {
                const auto r = juce::Rectangle<float> (leadX, ctlY + 8.0f, barW, 30.0f);
                drawLine (g, status, inter (14.0f, Weight::medium), col::ink, r.withHeight (18.0f));
                const bool dl = p->state == hub::Product::State::downloading;
                if (dl) drawLine (g, "%" + juce::String (juce::roundToInt (bar.value * 100.0f)), inter (14.0f), col::ink2, r.withHeight (18.0f), juce::Justification::centredRight);
                auto t = r.withTop (r.getBottom() - 4.0f);
                g.setColour (juce::Colours::white.withAlpha (0.13f)); g.fillRoundedRectangle (t, 2.0f);
                g.setColour (col::ink);
                if (dl) g.fillRoundedRectangle (t.withWidth (juce::jmax (4.0f, t.getWidth() * bar.value)), 2.0f);
                else if (p->state == hub::Product::State::ready) g.fillRoundedRectangle (t, 2.0f);
                else if (p->state != hub::Product::State::queued) { const float ph = 0.5f - 0.5f * std::cos (spin * 2.4f); g.fillRoundedRectangle (t.withWidth (56.0f).translated (ph * (t.getWidth() - 56.0f), 0.0f), 2.0f); }
            }
        }
        if (hasShot)
        {
            const auto area = shot.expanded (110.0f, 70.0f);
            if (area.intersects (clip))
                shotLayer.draw (*this, g, area, id + juce::String ((juce::int64) p->colour), 1.0f, [&] (juce::Graphics& ig)
                {
                    glowOval (ig, area, hue, 0.26f);
                    paintShot (ig, id, shot, 16.0f);
                });
        }
        if (! facts.empty() && clip.getBottom() > factY && clip.getY() < factY + 100.0f)
        {
            const float cw = body.getWidth() / (float) facts.size();
            for (size_t i = 0; i < facts.size(); ++i)
            {
                const auto r = juce::Rectangle<float> (body.getX() + cw * (float) i, factY, cw - 24.0f, 90.0f);
                drawLine (g, facts[i].first, display (46.0f), hue.interpolatedWith (juce::Colours::white, 0.45f), r.withHeight (56.0f));
                drawLine (g, facts[i].second, inter (15.0f), col::ink2, r.withTrimmedTop (60.0f).withHeight (24.0f));
            }
        }
        for (auto& d : details)
        {
            if (d.y > clip.getBottom() || d.y + d.h < clip.getY()) continue;
            g.setColour (col::line); g.fillRect (body.getX(), d.y - 28.0f, body.getWidth(), 1.0f);
            drawLine (g, d.label, inter (15.5f, Weight::medium), col::ink3, { body.getX(), d.y, 180.0f, 24.0f });
            paragraph (&g, d.text, inter (15.5f), col::ink.withAlpha (0.88f), { body.getX() + 190.0f, d.y, body.getWidth() - 190.0f, d.h }, 1.55f);
        }
    }
    void mouseMove (const juce::MouseEvent& e) override
    {
        if (! reducedMotion() && e.position.getDistanceFrom (glyphCentre()) < glyphSize() * 0.6f) { alive = juce::jmax (alive, 1.2f); Animated::wakeAnimation(); }
    }

private:
    bool animate (float dt) override
    {
        bool on = false;
        if (alive > 0.0f && isShowing()) { alive -= dt; time += dt * juce::jmin (1.0f, alive * 1.4f + 0.02f); repaint (glyphCentre().toInt().x - 90, 0, 180, (int) nameY); on = true; }
        if (const auto* p = host.ctl.find (id); p != nullptr && p->busy() && isShowing())
        {
            bar.target = p->progress->load(); bar.step (dt, 7.0f); spin += dt;
            repaint (juce::roundToInt (leadX) - 4, juce::roundToInt (ctlY), (int) barW + 8, 46); on = true;
        }
        else bar.snap (0.0f);
        return on;
    }
    struct Detail { juce::String label, text; float y, h; };
    PillButton main { "Kur", PillButton::Kind::primary, 15.0f }, guide { tr ("Kılavuzu aç"), PillButton::Kind::link, 15.0f }, stop { "Durdur", PillButton::Kind::quiet, 14.0f };
    IconButton more { Icon::more, tr ("Diğer seçenekler") };
    juce::String status, error, meta; bool showInstalled = false, showBar = false, hasShot = false;
    float namePx = 64, nameY = 0, lineY = 0, ctlY = 0, metaY = 0, errY = 0, errH = 0, factY = 0, leadX = 0, installedW = 0, barW = 0, time = 0, alive = 0, spin = 0;
    juce::Rectangle<float> shot, body; std::vector<std::pair<juce::String, juce::String>> facts; std::vector<Detail> details;
    Layer shotLayer, topLayer; Smoothed bar;
};
} // namespace hubui
