#pragma once
// Velvet Hub – small building blocks: buttons, tabs, search field, smooth scrolling, the job capsule, sheets.

#include "HubGlyphs.h"
#include "HubController.h"

namespace hubui
{
using velvet::design::Animated;
using velvet::design::Smoothed;

inline void focusRing (juce::Graphics& g, juce::Rectangle<float> r, float corner)
{
    g.setColour (col::gold); g.drawRoundedRectangle (r.reduced (1.0f), corner, 2.0f);
}

// Keyboard focus is shown only to people who use the keyboard, never after a mouse click.
inline void focusLine (juce::Graphics& g, float x, float w, float baseY) { g.setColour (col::gold); g.fillRoundedRectangle (x, baseY, w, 2.0f, 1.0f); }   // for text without a shape
struct KeyboardUse { static bool& active() { static bool a = false; return a; } };

//==============================================================================
struct HoverButton : juce::Button, protected Animated
{
    explicit HoverButton (const juce::String& t) : juce::Button (t) { setMouseCursor (juce::MouseCursor::PointingHandCursor); setWantsKeyboardFocus (true); setMouseClickGrabsKeyboardFocus (false); }
    void buttonStateChanged() override { hover.target = isDown() ? 1.5f : isOver() ? 1.0f : 0.0f; wakeAnimation(); }
    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override { repaint(); }
    bool showsFocus() const { return hasKeyboardFocus (false) && KeyboardUse::active(); }
    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k == juce::KeyPress::spaceKey) { triggerClick(); return true; }
        return juce::Button::keyPressed (k);
    }
protected:
    virtual bool tick (float) { return false; }   // extra motion of a subclass; true while it moves
    Smoothed hover;
private:
    bool animate (float dt) override
    {
        const float before = hover.value; const bool m = hover.step (dt, 18.0f);
        if (before != hover.value) repaint();
        return tick (dt) || m;
    }
};

// primary = light pill (one per view), quiet = grey pill, link = text only
struct PillButton : HoverButton
{
    enum class Kind { primary, quiet, link };
    PillButton (const juce::String& t, Kind k, float px = 14.0f) : HoverButton (t), kind (k), size (px) { setTitle (t); }
    Kind kind; float size; bool chevron = false;
    void setText (const juce::String& t) { if (t != getButtonText()) { setButtonText (t); setTitle (t); if (onResize) onResize(); } }
    std::function<void()> onResize;
    juce::Font face() const { return inter (size, Weight::medium); }
    int idealWidth() const { return juce::roundToInt (widthOf (face(), getButtonText()) + (kind == Kind::link ? (chevron ? 20.0f : 6.0f) : size * 2.9f)); }
    void paintButton (juce::Graphics& g, bool, bool) override
    {
        auto r = getLocalBounds().toFloat();
        const float a = isEnabled() ? 1.0f : 0.38f, h = juce::jmin (1.0f, hover.value), press = juce::jmax (0.0f, hover.value - 1.0f) * 2.0f;
        if (kind == Kind::link)
        {
            const auto c = col::ink2.interpolatedWith (col::ink, h).withMultipliedAlpha (a);
            drawLine (g, getButtonText(), face(), c, r.withTrimmedRight (chevron ? 14.0f : 0.0f), juce::Justification::centredLeft);
            if (chevron) paintIcon (g, Icon::forward, juce::Rectangle<float> (16.0f, 16.0f).withCentre ({ r.getRight() - 7.0f + 2.0f * h, r.getCentreY() + 0.5f }), c, 2.2f);
        }
        else
        {
            r = r.reduced (press * 0.8f);
            const bool lit = kind == Kind::primary && isEnabled();   // a waiting main button turns grey, not muddy
            const auto fill = lit ? col::ink.interpolatedWith (juce::Colours::white, h) : juce::Colours::white.withAlpha (0.10f + 0.07f * h);
            g.setColour (fill); g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
            drawLine (g, getButtonText(), face(), lit ? juce::Colour (0xff111113) : isEnabled() ? col::ink : col::ink2, r, juce::Justification::centred);
        }
        if (showsFocus()) { if (kind == Kind::link) focusLine (g, 0.0f, widthOf (face(), getButtonText()), (float) getHeight() * 0.5f + size * 0.72f); else focusRing (g, getLocalBounds().toFloat(), getHeight() * 0.5f); }
    }
};

struct IconButton : HoverButton
{
    IconButton (Icon i, const juce::String& title) : HoverButton (title), icon (i) { setTitle (title); setTooltip (title); }
    Icon icon; bool plain = false;
    void paintButton (juce::Graphics& g, bool, bool) override
    {
        auto r = getLocalBounds().toFloat();
        const float h = juce::jmin (1.0f, hover.value);
        g.setColour (juce::Colours::white.withAlpha ((plain ? 0.0f : 0.07f) + 0.08f * h)); g.fillEllipse (r.reduced (0.5f));
        paintIcon (g, icon, r.withSizeKeepingCentre (18.0f, 18.0f), col::ink2.interpolatedWith (col::ink, h));
        if (showsFocus()) focusRing (g, r, r.getHeight() * 0.5f);
    }
};

//==============================================================================
inline juce::Path arc (juce::Point<float> c, float r, float a, float b) { juce::Path p; p.addCentredArc (c.x, c.y, r, r, 0.0f, a, b, true); return p; }

// Progress as a ring: fills while downloading, turns while an installer runs.
inline void paintRing (juce::Graphics& g, juce::Rectangle<float> r, float progress, bool turning, float spin, juce::Colour c, float weight = 2.4f)
{
    const auto o = r.getCentre(); const float rad = juce::jmin (r.getWidth(), r.getHeight()) * 0.5f - weight;
    const juce::PathStrokeType st (weight, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    g.setColour (juce::Colours::white.withAlpha (0.14f)); g.drawEllipse (juce::Rectangle<float> (rad * 2.0f, rad * 2.0f).withCentre (o), weight);
    g.setColour (c);
    if (turning) g.strokePath (arc (o, rad, spin * 5.2f, spin * 5.2f + 1.7f), st);
    else if (progress > 0.004f) g.strokePath (arc (o, rad, 0.0f, juce::MathConstants<float>::twoPi * juce::jlimit (0.01f, 1.0f, progress)), st);
}

// The one round control of a product: get, update, stop, try again; a plain tick when it is installed.
struct StateButton : HoverButton
{
    StateButton() : HoverButton ("state") {}
    hub::Product::State state = hub::Product::State::idle;
    bool installed = false, update = false;
    float progress = 0.0f, spin = 0.0f, reveal = 0.0f;   // reveal: 1 while the card under it is hovered

    bool set (const hub::Product& p)
    {
        const bool chg = state != p.state || installed != p.isInstalled() || update != p.updateAvailable();
        state = p.state; installed = p.isInstalled(); update = p.updateAvailable(); progress = p.progress->load();
        if (chg || getTitle().isEmpty())
        {
            const auto n = shortName (p);
            using S = hub::Product::State;
            const auto t = state == S::queued ? n + tr (": sırada, durdur") : state == S::downloading ? n + tr (": indiriliyor, durdur") : state == S::ready ? n + tr (": indi, kurulmayı bekliyor, durdur")
                         : state == S::installing ? n + tr (" kuruluyor") : state == S::uninstalling ? n + tr (" kaldırılıyor")
                         : state == S::failed ? n + tr (": tekrar dene") : update ? tr ("Güncelle: ") + n : installed ? n + " kurulu" : "Kur: " + n;
            setTitle (t); setTooltip (t); repaint();
        }
        setEnabled (state != hub::Product::State::installing && state != hub::Product::State::uninstalling);
        return chg;
    }
    bool isActive() const { using S = hub::Product::State; return state == S::queued || state == S::downloading || state == S::ready || state == S::installing || state == S::uninstalling; }

    void paintButton (juce::Graphics& g, bool, bool) override
    {
        using S = hub::Product::State;
        const auto r = getLocalBounds().toFloat(); const auto ic = r.withSizeKeepingCentre (18.0f, 18.0f);
        const float h = juce::jmin (1.0f, hover.value);
        if (isActive())
        {
            paintRing (g, r.reduced (2.0f), state == S::queued ? 0.0f : state == S::ready ? 1.0f : progress, state == S::installing || state == S::uninstalling, spin, state == S::ready ? col::ink2 : col::ink);
            if (state == S::downloading || state == S::queued || state == S::ready)
            { g.setColour (col::ink.withAlpha (0.55f + 0.45f * h)); g.fillRoundedRectangle (r.withSizeKeepingCentre (8.5f, 8.5f), 2.0f); }
        }
        else if (installed && ! update && state != S::failed)
            paintIcon (g, Icon::check, ic, col::ink3.interpolatedWith (col::ink, h), 2.0f);
        else
        {
            const auto base = update ? col::gold : col::ink;
            const float solid = state == S::failed ? h : juce::jmax (h, update ? 1.0f : reveal);
            g.setColour (juce::Colours::white.withAlpha (0.09f).interpolatedWith (base, solid)); g.fillEllipse (r.reduced (1.0f));
            paintIcon (g, state == S::failed ? Icon::retry : update ? Icon::update : Icon::get, ic,
                       (state == S::failed ? col::bad : col::ink).interpolatedWith (juce::Colour (0xff111113), solid), 2.1f);
        }
        if (showsFocus()) focusRing (g, r, r.getHeight() * 0.5f);
    }
};

//==============================================================================
// Text tabs with a pill that slides to the chosen one.
class Tabs : public juce::Component, private Animated
{
public:
    explicit Tabs (bool pill) : pillStyle (pill) {}
    std::function<void (int)> onSelect;

    void setItems (const juce::StringArray& names)
    {
        items.clear();
        for (auto& n : names) { auto* b = items.add (new Item (*this, n)); addAndMakeVisible (b); const int i = items.size() - 1; b->onClick = [this, i] { if (onSelect) onSelect (i); }; }
    }
    void setBadge (int i, int n) { if (items[i]->badge != n) { items[i]->badge = n; items[i]->setTitle (n > 0 ? items[i]->getButtonText() + ", " + juce::String (n) : items[i]->getButtonText()); layout (true); if (onLayoutChange) onLayoutChange(); } }
    void select (int i, bool animated = true)
    {
        if (i == current && placed) return;
        current = i;
        for (int k = 0; k < items.size(); ++k) items[k]->repaint();
        moveTo (animated);
    }
    int selected() const { return current; }
    int idealWidth() const { int w = 0; for (auto* i : items) w += i->ideal(); return w + (pillStyle ? 8 : 0); }
    std::function<void()> onLayoutChange;
    void resized() override { layout (false); }
    void paint (juce::Graphics& g) override
    {
        if (! pillStyle) return;
        g.setColour (juce::Colours::white.withAlpha (0.055f)); g.fillRoundedRectangle (getLocalBounds().toFloat(), getHeight() * 0.5f);
        if (current < 0) return;
        g.setColour (juce::Colours::white.withAlpha (0.13f));
        g.fillRoundedRectangle (juce::Rectangle<float> (x.value, 3.0f, w.value, (float) getHeight() - 6.0f), (float) getHeight() * 0.5f - 3.0f);
    }

private:
    struct Item : HoverButton
    {
        Item (Tabs& t, const juce::String& n) : HoverButton (n), owner (t) { setTitle (n); }
        Tabs& owner; int badge = 0;
        juce::Font face() const { return inter (owner.pillStyle ? 13.5f : 15.0f, Weight::medium); }
        int ideal() const { return juce::roundToInt (widthOf (face(), getButtonText()) + (owner.pillStyle ? 36.0f : 30.0f) + (badge > 0 ? 24.0f : 0.0f)); }
        void paintButton (juce::Graphics& g, bool, bool) override
        {
            const bool on = owner.items[owner.current] == this;
            auto r = getLocalBounds().toFloat();
            auto tx = owner.pillStyle ? r.withTrimmedLeft (18.0f) : r;
            drawLine (g, getButtonText(), face(), on ? col::ink : col::ink2.interpolatedWith (col::ink, juce::jmin (1.0f, hover.value)), tx);
            if (badge > 0)
            {
                const auto t = juce::String (badge); const auto f = inter (11.0f, Weight::semibold);
                auto b = juce::Rectangle<float> (juce::jmax (18.0f, widthOf (f, t) + 11.0f), 18.0f).withCentre ({ 0, r.getCentreY() }).withX (tx.getX() + widthOf (face(), getButtonText()) + 7.0f);
                g.setColour (col::gold); g.fillRoundedRectangle (b, 9.0f);
                drawLine (g, t, f, juce::Colour (0xff17120a), b, juce::Justification::centred);
            }
            if (showsFocus()) { if (owner.pillStyle) focusRing (g, r.reduced (3.0f), r.getHeight() * 0.5f - 3.0f); else focusLine (g, 0.0f, widthOf (face(), getButtonText()), r.getCentreY() + 11.0f); }
        }
    };
    void layout (bool animated)
    {
        int px = pillStyle ? 4 : 0;
        for (auto* i : items) { const int iw = i->ideal(); i->setBounds (px, 0, iw, getHeight()); px += iw; }
        moveTo (animated && placed);
    }
    void moveTo (bool animated)
    {
        if (current < 0 || current >= items.size() || getHeight() == 0) { repaint(); return; }
        const auto b = items[current]->getBounds().toFloat();
        x.target = b.getX(); w.target = b.getWidth();
        if (! animated || ! placed || reducedMotion()) { x.snap (x.target); w.snap (w.target); placed = true; repaint(); }
        else wakeAnimation();
    }
    bool animate (float dt) override { const bool a = x.step (dt, 16.0f), b = w.step (dt, 16.0f); repaint(); return a || b; }

    juce::OwnedArray<Item> items;
    bool pillStyle, placed = false;
    int current = 0;
    Smoothed x, w;
};

//==============================================================================
struct SearchField : juce::Component
{
    SearchField()
    {
        edit.setFont (inter (13.5f));
        edit.setTextToShowWhenEmpty (tr ("Ara"), col::ink3);
        edit.setIndents (0, 0); edit.setBorder ({}); edit.setJustification (juce::Justification::centredLeft);
        edit.setEscapeAndReturnKeysConsumed (false);
        edit.setTitle ("Eklenti ara");
        edit.onTextChange = [this] { clear.setVisible (edit.getText().isNotEmpty()); if (onChange) onChange(); };
        edit.onEscapeKey = [this] { reset(); if (onEscape) onEscape(); };
        edit.onFocusLost = [this] { repaint(); };
        clear.plain = true; clear.onClick = [this] { reset(); };
        addAndMakeVisible (edit); addChildComponent (clear);
    }
    std::function<void()> onChange, onEscape;
    juce::TextEditor edit;
    void reset() { if (edit.getText().isNotEmpty()) edit.setText ({}, true); }
    juce::String query() const { return edit.getText().trim(); }
    void resized() override
    {
        auto r = getLocalBounds();
        clear.setBounds (r.removeFromRight (30).withSizeKeepingCentre (22, 22));
        edit.setBounds (r.withTrimmedLeft (36).withSizeKeepingCentre (r.getWidth() - 36, 20));
    }
    void mouseDown (const juce::MouseEvent&) override { edit.grabKeyboardFocus(); }
    void focusOfChildComponentChanged (FocusChangeType) override { repaint(); }
    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat(); const bool on = edit.hasKeyboardFocus (true);
        g.setColour (juce::Colours::white.withAlpha (on ? 0.10f : 0.055f)); g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        if (on) { g.setColour (juce::Colours::white.withAlpha (0.22f)); g.drawRoundedRectangle (r.reduced (0.5f), r.getHeight() * 0.5f, 1.0f); }
        paintIcon (g, Icon::search, juce::Rectangle<float> (16.0f, 16.0f).withCentre ({ 21.0f, r.getCentreY() }), on ? col::ink : col::ink3, 2.0f);
    }
private:
    IconButton clear { Icon::cross, "Temizle" };
};

//==============================================================================
// A page that scrolls with a glide on a mouse wheel; trackpads already glide by themselves.
class Scroller : public juce::Viewport, private Animated
{
public:
    Scroller() { setScrollBarsShown (true, false); setScrollBarThickness (11); setScrollOnDragMode (ScrollOnDragMode::never); setWantsKeyboardFocus (false); }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (e.mods.isAnyModifierKeyDown() || getViewedComponent() == nullptr) return;
        if (w.isSmooth || reducedMotion()) { gliding = false; setViewPosition (0, clampY ((float) getViewPositionY() - w.deltaY * (w.isSmooth ? 260.0f : 420.0f))); return; }
        glideTo ((gliding ? pos.target : (float) getViewPositionY()) - w.deltaY * 420.0f);
    }
    void glideTo (float y)
    {
        if (reducedMotion()) { setViewPosition (0, clampY (y)); return; }
        if (! gliding) pos.snap ((float) getViewPositionY());
        pos.target = (float) clampY (y); gliding = true; wakeAnimation();
    }
    // scrolls just enough to show a focused child
    void reveal (juce::Component& c)
    {
        if (auto* v = getViewedComponent())
        {
            const auto r = v->getLocalArea (&c, c.getLocalBounds()).expanded (0, 24); const int y = getViewPositionY();
            if (r.getY() < y) glideTo ((float) r.getY()); else if (r.getBottom() > y + getHeight()) glideTo ((float) (r.getBottom() - getHeight()));
        }
    }
    void jump (int y) { gliding = false; setViewPosition (0, y); }
    std::function<void()> onScroll;
    void visibleAreaChanged (const juce::Rectangle<int>&) override { if (onScroll) onScroll(); }
private:
    int clampY (float y) const { return juce::roundToInt (juce::jlimit (0.0f, (float) juce::jmax (0, getViewedComponent()->getHeight() - getHeight()), y)); }
    bool animate (float dt) override
    {
        if (! gliding) return false;
        const bool m = pos.step (dt, 13.0f); setViewPosition (0, juce::roundToInt (pos.value));
        if (! m || std::abs (pos.target - pos.value) < 0.4f) { gliding = false; return false; }
        return true;
    }
    Smoothed pos; bool gliding = false;
};

//==============================================================================
// The floating capsule: what is being done now, how far along everything is, and a way to stop it.
class Capsule : public juce::Component, private Animated
{
public:
    explicit Capsule (hub::Controller& c) : ctl (c)
    {
        addAndMakeVisible (stop); stop.onClick = [this] { if (failedMode) { dismiss(); if (onShowFailed) onShowFailed(); } else ctl.cancelAll(); };
        setInterceptsMouseClicks (true, true);
        setVisible (false);
    }
    std::function<void()> onShowFailed;

    void refresh()
    {
        const auto& b = ctl.batch;
        if (b.active)
        {
            failedMode = false; holdUntil = 0;
            juce::String now;
            using S = hub::Product::State;
            const hub::Product* cur = nullptr;
            for (auto want : { S::downloading, S::installing, S::uninstalling, S::queued, S::ready })
                if (cur == nullptr) for (auto& id : b.ids) if (auto* p = ctl.find (id)) if (p->state == want) { cur = p; break; }
            if (cur != nullptr) now = shortName (*cur) + (cur->state == S::installing ? " kuruluyor" : cur->state == S::uninstalling ? tr (" kaldırılıyor") : tr (" indiriliyor"));
            int installing = 0, stoppable = 0, ready = 0;
            for (auto& id : b.ids) if (auto* p = ctl.find (id)) { installing += p->state == S::installing ? 1 : 0; stoppable += p->stoppable() ? 1 : 0; ready += p->state == S::ready ? 1 : 0; }
            if (cur != nullptr && cur->state == S::installing && installing > 1) now = juce::String (installing) + " eklenti kuruluyor";
            turning = cur != nullptr && (cur->state == S::installing || cur->state == S::uninstalling);
            const int total = (int) b.ids.size();
            setTexts (now, total > 1 && ! turning ? juce::String (juce::jmin (total, ctl.batchDone() + ready + 1)) + " / " + juce::String (total) : juce::String());
            stop.setText ("Durdur"); stop.setVisible (stoppable > 0);
            show (true);
        }
        else if (b.serial != shownSerial)
        {
            shownSerial = b.serial; turning = false;
            const int total = (int) b.ids.size(), ok = total - b.failed;
            if (total == 0) { show (false); return; }
            failedMode = b.failed > 0;
            const auto one = total == 1 && ctl.find (b.ids[0]) != nullptr ? shortName (*ctl.find (b.ids[0])) : juce::String();
            if (failedMode) setTexts (one.isNotEmpty() ? one + tr (" tamamlanmadı") : juce::String (b.failed) + tr (" eklenti tamamlanmadı"), {});
            else setTexts (one.isNotEmpty() ? one + (b.removed > 0 ? tr (" kaldırıldı") : juce::String (" haz") + tr ("ır")) : juce::String (ok) + (b.removed == total ? tr (" eklenti kaldırıldı") : tr (" eklenti hazır")), {});
            stop.setText (tr ("Göster")); stop.setVisible (failedMode);
            holdUntil = juce::Time::getMillisecondCounterHiRes() + (failedMode ? 9000.0 : 3600.0);
            show (true);
        }
    }
    void place (juce::Rectangle<int> window) { area = window; layout(); }
    void dismiss() { holdUntil = 0; show (false); }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (18.0f, 18.0f); const float k = ease (vis.value);
        g.setOpacity (1.0f);
        if (! shadow.isValid() || shadow.getWidth() != getWidth() || shadow.getHeight() != getHeight())
        {
            shadow = juce::Image (juce::Image::ARGB, juce::jmax (1, getWidth()), juce::jmax (1, getHeight()), true);
            juce::Graphics sg (shadow); juce::Path p; p.addRoundedRectangle (r, r.getHeight() * 0.5f);
            juce::DropShadow (juce::Colours::black.withAlpha (0.55f), 18, { 0, 5 }).drawForPath (sg, p);
        }
        g.setOpacity (k); g.drawImageAt (shadow, 0, 0); g.setOpacity (1.0f);
        g.setColour (col::raised.withAlpha (k)); g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        g.setColour (juce::Colours::white.withAlpha (0.10f * k)); g.drawRoundedRectangle (r.reduced (0.5f), r.getHeight() * 0.5f, 1.0f);
        const auto ring = juce::Rectangle<float> (24.0f, 24.0f).withCentre ({ r.getX() + 28.0f, r.getCentreY() });
        if (ctl.batch.active) paintRing (g, ring, prog.value, turning, spin, col::gold.withAlpha (k));
        else paintIcon (g, failedMode ? Icon::retry : Icon::check, ring.reduced (1.0f), (failedMode ? col::bad : col::gold).withAlpha (k), 2.4f);
        auto tx = r.withTrimmedLeft (52.0f);
        drawLine (g, main, inter (14.0f, Weight::medium), col::ink.withAlpha (k), tx);
        if (count.isNotEmpty()) drawLine (g, count, inter (13.0f), col::ink2.withAlpha (k), tx.withTrimmedLeft (widthOf (inter (14.0f, Weight::medium), main) + 12.0f));
    }

private:
    void setTexts (const juce::String& m, const juce::String& c) { if (m != main || c != count) { main = m; count = c; layout(); repaint(); } }
    void layout()
    {
        if (area.isEmpty()) return;
        const float tw = widthOf (inter (14.0f, Weight::medium), main) + (count.isNotEmpty() ? 12.0f + widthOf (inter (13.0f), "22 / 22") : 0.0f);
        const int w = juce::roundToInt (52.0f + tw + (stop.isVisible() ? 26.0f + (float) stop.idealWidth() + 22.0f : 26.0f)) + 36, h = 52 + 36;
        setBounds (juce::Rectangle<int> (w, h).withCentre ({ area.getCentreX(), 0 }).withBottomY (area.getBottom() - 4 + juce::roundToInt ((1.0f - ease (vis.value)) * 40.0f)));
        stop.setBounds (getWidth() - 18 - 22 - stop.idealWidth(), 18, stop.idealWidth(), 52);
    }
    void show (bool s)
    {
        layout();
        if (s) { setVisible (true); toFront (false); }
        vis.target = s ? 1.0f : 0.0f; if (reducedMotion()) vis.snap (vis.target);
        wakeAnimation();
    }
    bool animate (float dt) override
    {
        const bool moving = vis.step (dt, 9.0f);
        if (moving || lastVis != vis.value) { lastVis = vis.value; layout(); stop.setAlpha (vis.value); repaint(); }
        if (ctl.batch.active)
        {
            if (vis.target < 0.5f) { vis.target = 1.0f; }
            prog.target = ctl.batchProgress(); const float before = prog.value; prog.step (dt, 7.0f);
            if (turning) spin += dt;
            if (turning || std::abs (before - prog.value) > 0.0008f) repaint (18, 18, 56, 52);
            return true;
        }
        prog.snap (0.0f);
        if (holdUntil > 0) { if (juce::Time::getMillisecondCounterHiRes() > holdUntil) { holdUntil = 0; vis.target = 0.0f; } return true; }
        if (! moving && vis.value < 0.01f) setVisible (false);
        return moving;
    }

    hub::Controller& ctl;
    PillButton stop { "Durdur", PillButton::Kind::link };
    juce::Rectangle<int> area;
    juce::String main, count;
    Smoothed vis, prog; float spin = 0.0f, lastVis = -1.0f; double holdUntil = 0;
    int shownSerial = 0; bool failedMode = false, turning = false;
    juce::Image shadow;
};

//==============================================================================
// A question over the dimmed window. The last button is the light one; Esc takes `onCancel`.
class Sheet : public juce::Component, private Animated
{
public:
    struct Choice { juce::String text; std::function<void()> action; };

    Sheet()
    {
        setVisible (false); setWantsKeyboardFocus (true); setFocusContainerType (FocusContainerType::keyboardFocusContainer);
        setAccessible (true);
    }
    bool isOpen() const { return isVisible() && vis.target > 0.5f; }
    // escape: which choice the Escape key stands for (always the one that changes nothing)
    void open (const juce::String& t, const juce::String& b, std::vector<Choice> choices, size_t escape = 0)
    {
        about = t;
        title = t; body = b; buttons.clear();
        setTitle (t); setDescription (b);
        for (size_t i = 0; i < choices.size(); ++i)
        {
            auto* pb = buttons.add (new PillButton (choices[i].text, i + 1 == choices.size() ? PillButton::Kind::primary : PillButton::Kind::quiet));
            addAndMakeVisible (pb);
            pb->onClick = [this, act = choices[i].action] { close(); if (act) act(); };
        }
        cancel = escape < choices.size() ? choices[escape].action : std::function<void()>();
        setVisible (true); toFront (true); resized();
        if (reducedMotion()) vis.snap (1.0f); else vis.target = 1.0f;
        wakeAnimation(); grabKeyboardFocus();
    }
    void close() { vis.target = 0.0f; if (reducedMotion()) vis.snap (0.0f); wakeAnimation(); if (onClosed) onClosed(); }
    std::function<void()> onClosed; juce::String about;
    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k == juce::KeyPress::escapeKey) { const auto c = cancel; close(); if (c) c(); return true; }
        if (k == juce::KeyPress::returnKey && ! buttons.isEmpty()) { buttons.getLast()->triggerClick(); return true; }
        return false;
    }
    void resized() override
    {
        const float w = juce::jmin (440.0f, (float) getWidth() - 48.0f), inner = w - 64.0f;
        titleH = paragraph (nullptr, title, display (22.0f), col::ink, { 0, 0, inner, 0 }, 1.25f);
        bodyH = paragraph (nullptr, body, inter (14.5f), col::ink2, { 0, 0, inner, 0 }, 1.5f);
        int total = 0; for (auto* b : buttons) total += b->idealWidth() + 10;
        const bool stacked = total > (int) inner + 10;
        const float h = 30.0f + titleH + 12.0f + bodyH + 26.0f + (stacked ? 48.0f * (float) buttons.size() - 8.0f : 40.0f) + 28.0f;
        card = juce::Rectangle<float> (w, h).withCentre (getLocalBounds().toFloat().getCentre()).toNearestInt().toFloat();
        auto row = card.toNearestInt().reduced (32, 0); row = row.withTop (row.getBottom() - 28 - (stacked ? 48 * buttons.size() - 8 : 40)).withTrimmedBottom (28);
        if (stacked) for (int i = buttons.size(); --i >= 0;) { buttons[i]->setBounds (row.removeFromTop (40)); row.removeFromTop (8); }
        else for (int i = buttons.size(); --i >= 0;) { buttons[i]->setBounds (row.removeFromRight (buttons[i]->idealWidth())); row.removeFromRight (10); }
    }
    void paint (juce::Graphics& g) override
    {
        const float k = ease (vis.value);
        g.fillAll (juce::Colours::black.withAlpha (0.62f * k));
        g.setColour (col::raised.withAlpha (k)); g.fillRoundedRectangle (card, 22.0f);
        g.setColour (juce::Colours::white.withAlpha (0.09f * k)); g.drawRoundedRectangle (card.reduced (0.5f), 22.0f, 1.0f);
        auto in = card.reduced (32.0f, 30.0f);
        paragraph (&g, title, display (22.0f), col::ink.withAlpha (k), in.removeFromTop (titleH), 1.25f); in.removeFromTop (12.0f);
        paragraph (&g, body, inter (14.5f), col::ink2.withAlpha (k), in.removeFromTop (bodyH), 1.5f);
    }
private:
    bool animate (float dt) override
    {
        const bool m = vis.step (dt, 16.0f);
        for (auto* b : buttons) b->setAlpha (ease (vis.value));
        repaint();
        if (! m && vis.value < 0.01f) setVisible (false);
        return m;
    }
    juce::String title, body; std::function<void()> cancel;
    juce::OwnedArray<PillButton> buttons;
    juce::Rectangle<float> card; float titleH = 0, bodyH = 0;
    Smoothed vis;
};
} // namespace hubui
