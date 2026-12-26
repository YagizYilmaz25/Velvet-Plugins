#pragma once

// Velvet design system
// --------------------
// One visual language for every Velvet plugin and app: typography (Inter, embedded),
// colour tokens, a refined LookAndFeel for all standard JUCE widgets, a machined knob,
// animated segmented control / power switch, and paint helpers for backgrounds, panels,
// screens and the Velvet wordmark.
//
// Animation runs on ONE shared 60 Hz timer that only ticks while something is actually
// moving, so an idle editor costs no CPU. Nothing here touches audio or parameters
// except through the usual attachments.

#include <juce_gui_basics/juce_gui_basics.h>
#if JUCE_MODULE_AVAILABLE_juce_audio_processors
 #include <juce_audio_processors/juce_audio_processors.h>
#endif
#include <cmath>
#include "VelvetFonts.h"

namespace velvet::design
{

//==============================================================================
// Tokens
//==============================================================================
namespace ink
{
    inline juce::Colour primary()   { return juce::Colour (0xfff3f4f8); }
    inline juce::Colour secondary() { return juce::Colour (0xfff3f4f8).withAlpha (0.66f); }
    inline juce::Colour muted()     { return juce::Colour (0xfff3f4f8).withAlpha (0.44f); }
    inline juce::Colour faint()     { return juce::Colour (0xfff3f4f8).withAlpha (0.24f); }
    inline juce::Colour onAccent()  { return juce::Colour (0xff0b0c12); }
}

namespace radius
{
    inline constexpr float large  = 14.0f;
    inline constexpr float medium = 10.0f;
    inline constexpr float compact = 7.0f;
}

struct Palette
{
    juce::Colour bgTop      { 0xff191b26 };
    juce::Colour bgBottom   { 0xff07080c };
    juce::Colour panel      { 0xff12131b };
    juce::Colour knobTop    { 0xff3a3d4c };
    juce::Colour knobBottom { 0xff111219 };
    juce::Colour accent     { 0xff8fc9ff };
    juce::Colour accent2    { 0xffb7a6ff };
};

//==============================================================================
// Fonts
//==============================================================================
enum class Weight { regular, medium, semibold, bold };

struct FontSet
{
    FontSet()
    {
        regular  = juce::Typeface::createSystemTypefaceFor (fontdata::interRegular,  (size_t) fontdata::interRegularSize);
        medium   = juce::Typeface::createSystemTypefaceFor (fontdata::interMedium,   (size_t) fontdata::interMediumSize);
        semibold = juce::Typeface::createSystemTypefaceFor (fontdata::interSemiBold, (size_t) fontdata::interSemiBoldSize);
        bold     = juce::Typeface::createSystemTypefaceFor (fontdata::interBold,     (size_t) fontdata::interBoldSize);
    }

    juce::Typeface::Ptr get (Weight w) const
    {
        switch (w)
        {
            case Weight::medium:   return medium;
            case Weight::semibold: return semibold;
            case Weight::bold:     return bold;
            case Weight::regular:  break;
        }
        return regular;
    }

    juce::Typeface::Ptr regular, medium, semibold, bold;
};

// A font in the Velvet type scale. `tracking` is letter spacing as a fraction of the height.
inline juce::Font font (float height, Weight w = Weight::regular, float tracking = 0.0f)
{
    juce::SharedResourcePointer<FontSet> fonts;
    return juce::Font (juce::FontOptions (fonts->get (w)).withHeight (height).withKerningFactor (tracking));
}

// Small uppercase caption style used for section and control labels.
inline juce::Font captionFont (float height = 10.5f) { return font (height, Weight::semibold, 0.09f); }

//==============================================================================
// Animation
//==============================================================================
struct Animated;

// One timer for every animated thing in the process; it sleeps when nothing moves.
class AnimationHub : private juce::Timer
{
public:
    ~AnimationHub() override { stopTimer(); }

    void wake (Animated* a)
    {
        if (! active.contains (a))
            active.add (a);
        if (! isTimerRunning())
        {
            lastTick = juce::Time::getMillisecondCounterHiRes();
            startTimerHz (60);
        }
    }

    void sleep (Animated* a) { active.removeAllInstancesOf (a); }

private:
    void timerCallback() override;

    juce::Array<Animated*> active;
    double lastTick = 0.0;
};

struct Animated
{
    virtual ~Animated() { hub->sleep (this); }

    // Advance by dt seconds. Return true while still moving.
    virtual bool animate (float dt) = 0;

    void wakeAnimation() { hub->wake (this); }

private:
    juce::SharedResourcePointer<AnimationHub> hub;
};

inline void AnimationHub::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    const float dt = (float) juce::jlimit (0.001, 0.1, (now - lastTick) * 0.001);
    lastTick = now;

    for (int i = active.size(); --i >= 0;)
    {
        if (i >= active.size())
            continue;
        if (! active.getUnchecked (i)->animate (dt))
            active.removeAllInstancesOf (active.getUnchecked (i));
    }

    if (active.isEmpty())
        stopTimer();
}

// Critically-damped-ish exponential approach; frame-rate independent.
struct Smoothed
{
    float value = 0.0f, target = 0.0f;

    void snap (float v) { value = target = v; }

    // returns true while moving
    bool step (float dt, float speed = 14.0f)
    {
        const float k = 1.0f - std::exp (-speed * dt);
        value += (target - value) * k;
        if (std::abs (target - value) < 0.0015f) { value = target; return false; }
        return true;
    }
};

// Spring with a little overshoot, for things that slide (segment pills, switches).
struct Spring
{
    float value = 0.0f, velocity = 0.0f, target = 0.0f;

    void snap (float v) { value = target = v; velocity = 0.0f; }

    bool step (float dt, float stiffness = 420.0f, float damping = 30.0f)
    {
        // a couple of sub-steps keeps it stable at low frame rates
        for (int i = 0; i < 2; ++i)
        {
            const float h = dt * 0.5f;
            const float force = stiffness * (target - value) - damping * velocity;
            velocity += force * h;
            value += velocity * h;
        }
        if (std::abs (target - value) < 0.001f && std::abs (velocity) < 0.01f)
        {
            value = target; velocity = 0.0f;
            return false;
        }
        return true;
    }
};

//==============================================================================
// Paint helpers
//==============================================================================
namespace detail
{
    // A 160 px tile of very fine film grain, made once.
    struct Grain
    {
        Grain() : image (juce::Image::ARGB, 160, 160, true)
        {
            juce::Random r (0x5eed);
            juce::Image::BitmapData bd (image, juce::Image::BitmapData::writeOnly);
            for (int y = 0; y < 160; ++y)
                for (int x = 0; x < 160; ++x)
                {
                    const float v = r.nextFloat();
                    const auto c = v > 0.5f ? juce::Colours::white.withAlpha ((v - 0.5f) * 0.10f)
                                            : juce::Colours::black.withAlpha ((0.5f - v) * 0.16f);
                    bd.setPixelColour (x, y, c);
                }
        }
        juce::Image image;
    };
}

inline void paintGrain (juce::Graphics& g, juce::Rectangle<float> area, float opacity = 1.0f)
{
    juce::SharedResourcePointer<detail::Grain> grain;
    juce::Graphics::ScopedSaveState s (g);
    g.reduceClipRegion (area.toNearestInt());
    g.setOpacity (opacity);
    g.setTiledImageFill (grain->image, 0, 0, opacity);
    g.fillRect (area);
}

// Editor background: deep vertical gradient, two soft accent glows, vignette and grain.
inline void renderBackdrop (juce::Graphics& g, juce::Rectangle<float> b, const Palette& p)
{
    g.setGradientFill (juce::ColourGradient (p.bgTop, b.getX(), b.getY(), p.bgBottom, b.getX(), b.getBottom(), false));
    g.fillRect (b);

    juce::ColourGradient glowA (p.accent.withAlpha (0.13f), b.getX() + b.getWidth() * 0.12f, b.getY() - 40.0f,
                                p.accent.withAlpha (0.0f),  b.getX() + b.getWidth() * 0.12f + b.getWidth() * 0.55f, b.getY() - 40.0f, true);
    g.setGradientFill (glowA);
    g.fillRect (b);

    juce::ColourGradient glowB (p.accent2.withAlpha (0.07f), b.getRight(), b.getBottom(),
                                p.accent2.withAlpha (0.0f),  b.getRight() - b.getWidth() * 0.5f, b.getBottom(), true);
    g.setGradientFill (glowB);
    g.fillRect (b);

    juce::ColourGradient vignette (juce::Colours::transparentBlack, b.getCentreX(), b.getCentreY(),
                                   juce::Colours::black.withAlpha (0.38f), b.getX(), b.getY(), true);
    vignette.addColour (0.55, juce::Colours::transparentBlack);
    g.setGradientFill (vignette);
    g.fillRect (b);

    paintGrain (g, b, 0.55f);

    // hairline under the window edge
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.fillRect (b.withHeight (1.0f));
}

namespace detail
{
    // The backdrop is the costliest thing an editor draws, and it never changes for a given size and palette,
    // so it is rendered once at the screen's real pixel size and then only copied.
    struct BackdropCache
    {
        struct Entry { juce::Image image; juce::int64 key = 0; juce::uint32 lastUse = 0; };
        Entry entries[4];
        juce::uint32 counter = 0;

        const juce::Image& get (int w, int h, float scale, const Palette& p)
        {
            juce::int64 key = (juce::int64) w * 73856093 ^ (juce::int64) h * 19349663 ^ (juce::int64) juce::roundToInt (scale * 100.0f) * 83492791;
            for (auto c : { p.bgTop, p.bgBottom, p.accent, p.accent2 })
                key = key * 31 + (juce::int64) c.getARGB();

            for (auto& e : entries)
                if (e.key == key && e.image.isValid()) { e.lastUse = ++counter; return e.image; }

            auto* slot = &entries[0];
            for (auto& e : entries)
                if (e.lastUse < slot->lastUse) slot = &e;

            slot->image = {};
            slot->image = juce::Image (juce::Image::RGB, juce::jmax (1, juce::roundToInt ((float) w * scale)),
                                       juce::jmax (1, juce::roundToInt ((float) h * scale)), false);
            {
                juce::Graphics ig (slot->image);
                ig.addTransform (juce::AffineTransform::scale (scale));
                renderBackdrop (ig, { 0.0f, 0.0f, (float) w, (float) h }, p);
            }
            slot->key = key;
            slot->lastUse = ++counter;
            return slot->image;
        }
    };
}

inline void paintBackdrop (juce::Graphics& g, juce::Rectangle<float> b, const Palette& p)
{
    const float scale = juce::jlimit (0.5f, 4.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    juce::SharedResourcePointer<detail::BackdropCache> cache;
    const auto& img = cache->get (juce::roundToInt (b.getWidth()), juce::roundToInt (b.getHeight()), scale, p);
    g.drawImageTransformed (img, juce::AffineTransform::scale (1.0f / scale).translated (b.getX(), b.getY()));
}

// Raised card. `emphasis` 0..1 lights the rim with the accent (e.g. when selected/hovered).
inline void paintPanel (juce::Graphics& g, juce::Rectangle<float> r, const Palette& p,
                        float cornerRadius = radius::large, float emphasis = 0.0f)
{
    // soft drop shadow
    for (int i = 3; i >= 1; --i)
    {
        g.setColour (juce::Colours::black.withAlpha (0.07f));
        g.fillRoundedRectangle (r.translated (0.0f, (float) i * 1.5f).expanded ((float) i * 1.2f), cornerRadius + (float) i);
    }

    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.050f), r.getX(), r.getY(),
                                             juce::Colours::white.withAlpha (0.018f), r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, cornerRadius);
    g.setColour (p.panel.withAlpha (0.35f));
    g.fillRoundedRectangle (r, cornerRadius);

    // rim: brighter on top, like light falling from above
    juce::ColourGradient rim (juce::Colours::white.withAlpha (0.13f), r.getX(), r.getY(),
                              juce::Colours::white.withAlpha (0.035f), r.getX(), r.getY() + juce::jmin (60.0f, r.getHeight()), false);
    g.setGradientFill (rim);
    g.drawRoundedRectangle (r.reduced (0.5f), cornerRadius, 1.0f);

    if (emphasis > 0.001f)
    {
        g.setColour (p.accent.withAlpha (0.45f * emphasis));
        g.drawRoundedRectangle (r.reduced (0.5f), cornerRadius, 1.2f);
        g.setColour (p.accent.withAlpha (0.10f * emphasis));
        g.drawRoundedRectangle (r.expanded (2.0f), cornerRadius + 2.0f, 3.0f);
    }
}

// Recessed screen for graphs, waveforms and meters.
inline void paintScreen (juce::Graphics& g, juce::Rectangle<float> r, const Palette& p, float cornerRadius = radius::medium)
{
    g.setColour (juce::Colours::black.withAlpha (0.42f));
    g.fillRoundedRectangle (r, cornerRadius);
    g.setColour (p.panel.withAlpha (0.55f));
    g.fillRoundedRectangle (r.reduced (1.0f), cornerRadius - 1.0f);

    // inner shadow along the top edge
    {
        juce::Graphics::ScopedSaveState s (g);
        juce::Path clip; clip.addRoundedRectangle (r, cornerRadius);
        g.reduceClipRegion (clip);
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.35f), r.getX(), r.getY(),
                                                 juce::Colours::transparentBlack, r.getX(), r.getY() + 14.0f, false));
        g.fillRect (r.withHeight (14.0f));
    }

    g.setColour (juce::Colours::white.withAlpha (0.05f));
    g.drawRoundedRectangle (r.reduced (0.5f), cornerRadius, 1.0f);
    // light catching the lower lip
    g.setGradientFill (juce::ColourGradient (juce::Colours::transparentWhite, r.getX(), r.getBottom() - 12.0f,
                                             juce::Colours::white.withAlpha (0.06f), r.getX(), r.getBottom(), false));
    g.drawRoundedRectangle (r.reduced (0.5f), cornerRadius, 1.0f);
}

// Draws a fine grid inside a screen.
inline void paintScreenGrid (juce::Graphics& g, juce::Rectangle<float> r, int cols, int rows, float alpha = 0.045f)
{
    g.setColour (juce::Colours::white.withAlpha (alpha));
    for (int i = 1; i < cols; ++i)
        g.fillRect (juce::Rectangle<float> (r.getX() + r.getWidth() * (float) i / (float) cols, r.getY(), 1.0f, r.getHeight()));
    for (int i = 1; i < rows; ++i)
        g.fillRect (juce::Rectangle<float> (r.getX(), r.getY() + r.getHeight() * (float) i / (float) rows, r.getWidth(), 1.0f));
}

// Uppercase tracked caption.
inline void paintCaption (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> r,
                          juce::Justification j = juce::Justification::centredLeft,
                          juce::Colour c = ink::muted(), float height = 10.5f)
{
    g.setFont (captionFont (height));
    g.setColour (c);
    g.drawText (text.toUpperCase(), r, j, false);
}

// The Velvet mark: a rounded tile with a folded "V" ribbon.
inline void paintLogoMark (juce::Graphics& g, juce::Rectangle<float> r, const Palette& p)
{
    const auto tile = r.withSizeKeepingCentre (juce::jmin (r.getWidth(), r.getHeight()), juce::jmin (r.getWidth(), r.getHeight()));
    const float cr = tile.getWidth() * 0.28f;

    g.setColour (p.accent.withAlpha (0.18f));
    g.fillRoundedRectangle (tile.expanded (2.0f), cr + 2.0f);
    g.setGradientFill (juce::ColourGradient (p.accent, tile.getX(), tile.getY(), p.accent2, tile.getRight(), tile.getBottom(), false));
    g.fillRoundedRectangle (tile, cr);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.35f), tile.getX(), tile.getY(),
                                             juce::Colours::transparentWhite, tile.getX(), tile.getCentreY(), false));
    g.fillRoundedRectangle (tile.reduced (1.0f), cr - 1.0f);

    const float w = tile.getWidth();
    const auto o = tile.getTopLeft();
    juce::Path v;
    v.startNewSubPath (o.x + w * 0.24f, o.y + w * 0.30f);
    v.lineTo (o.x + w * 0.50f, o.y + w * 0.74f);
    v.lineTo (o.x + w * 0.76f, o.y + w * 0.30f);
    g.setColour (ink::onAccent().withAlpha (0.88f));
    g.strokePath (v, juce::PathStrokeType (w * 0.12f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

// "REVERB" -> "Reverb", "HALFTIME" -> "HalfTime"; EQ and names with digits (808) stay as they are.
inline juce::String productDisplayName (const juce::String& word)
{
    const auto w = word.trim();
    if (w == "EQ" || w.containsAnyOf ("0123456789") || w != w.toUpperCase()) return w;
    if (w == "HALFTIME") return "HalfTime";
    return w.substring (0, 1) + w.substring (1).toLowerCase();
}

// Wordmark: mark + tracked "VELVET" + product name. Returns the width used.
inline float paintWordmark (juce::Graphics& g, juce::Rectangle<float> area, const juce::String& productWord, const Palette& p)
{
    const auto product = productDisplayName (productWord);
    const float h = juce::jmin (area.getHeight(), 44.0f);
    const auto row = area.withSizeKeepingCentre (area.getWidth(), h);
    const float markSize = juce::jmin (30.0f, h * 0.72f);
    paintLogoMark (g, row.withWidth (markSize), p);

    const float x = row.getX() + markSize + 11.0f;
    const auto textArea = juce::Rectangle<float> (x, row.getY(), area.getRight() - x, h);

    auto brand = font (10.0f, Weight::bold, 0.32f);
    auto name  = font (21.0f, Weight::semibold, -0.01f);

    g.setFont (brand);
    g.setColour (p.accent.interpolatedWith (juce::Colours::white, 0.25f));
    g.drawText ("VELVET", textArea.withTrimmedBottom (h * 0.52f).withTrimmedTop (1.0f), juce::Justification::bottomLeft, false);

    g.setFont (name);
    g.setColour (ink::primary());
    g.drawText (product, textArea.withTrimmedTop (h * 0.46f).translated (-1.0f, -2.0f), juce::Justification::topLeft, false);

    juce::GlyphArrangement ga;
    ga.addLineOfText (name, product, 0.0f, 0.0f);
    return markSize + 11.0f + ga.getBoundingBox (0, -1, true).getWidth();
}

// Preset selector field: recessed pill, chevrons, name that slides in when it changes.
// `change` runs 0 -> 1 after a preset switch, `dir` is -1/+1 for the slide direction.
inline void paintPresetField (juce::Graphics& g, juce::Rectangle<float> bounds, const juce::String& name,
                              const juce::String& previousName, float change, int dir,
                              float hover, int hoverZone, juce::Colour a, juce::Colour a2)
{
    const auto b = bounds.reduced (1.0f);
    const float r = juce::jmin (b.getHeight() * 0.5f, 10.0f);

    g.setColour (juce::Colours::black.withAlpha (0.36f));
    g.fillRoundedRectangle (b, r);
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.28f), 0.0f, b.getY(),
                                             juce::Colours::transparentBlack, 0.0f, b.getY() + 7.0f, false));
    g.fillRoundedRectangle (b, r);
    g.setColour (juce::Colours::white.withAlpha (0.07f).interpolatedWith (a.withAlpha (0.45f), hover));
    g.drawRoundedRectangle (b.reduced (0.5f), r, 1.0f);

    auto chevron = [&] (juce::Rectangle<float> zone, bool left, bool hot)
    {
        const auto c = zone.getCentre();
        if (hot)
        {
            g.setColour (a.withAlpha (0.16f));
            g.fillRoundedRectangle (juce::Rectangle<float> (zone.getHeight() - 8.0f, zone.getHeight() - 8.0f).withCentre (c), r - 3.0f);
        }
        juce::Path p;
        const float s = 4.0f;
        if (left) { p.startNewSubPath (c.x + s * 0.5f, c.y - s); p.lineTo (c.x - s * 0.5f, c.y); p.lineTo (c.x + s * 0.5f, c.y + s); }
        else      { p.startNewSubPath (c.x - s * 0.5f, c.y - s); p.lineTo (c.x + s * 0.5f, c.y); p.lineTo (c.x - s * 0.5f, c.y + s); }
        g.setColour (hot ? a2.interpolatedWith (juce::Colours::white, 0.3f) : ink::muted());
        g.strokePath (p, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };
    chevron (b.withWidth (34.0f), true, hoverZone == 0);
    chevron (b.withLeft (b.getRight() - 34.0f), false, hoverZone == 2);

    // hairline separators next to the chevrons
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.fillRect (juce::Rectangle<float> (b.getX() + 34.0f, b.getY() + 7.0f, 1.0f, b.getHeight() - 14.0f));
    g.fillRect (juce::Rectangle<float> (b.getRight() - 35.0f, b.getY() + 7.0f, 1.0f, b.getHeight() - 14.0f));

    const auto textArea = b.reduced (40.0f, 0.0f);
    juce::Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (textArea.toNearestInt());
    g.setFont (font (13.5f, Weight::semibold));
    const float ease = 1.0f - std::pow (1.0f - juce::jlimit (0.0f, 1.0f, change), 3.0f);
    const float shift = 18.0f * (float) dir;
    if (ease < 1.0f && previousName.isNotEmpty())
    {
        g.setColour (ink::primary().withAlpha (0.9f * (1.0f - ease)));
        g.drawText (previousName, textArea.translated (-shift * ease, 0.0f), juce::Justification::centred, true);
    }
    g.setColour (ink::primary().withAlpha (0.92f * ease));
    g.drawText (name, textArea.translated (shift * (1.0f - ease), 0.0f), juce::Justification::centred, true);
}

// Soft light-on-dark "LED" dot.
inline void paintLed (juce::Graphics& g, juce::Point<float> c, float r, juce::Colour col, float amount)
{
    if (amount > 0.01f)
    {
        g.setColour (col.withAlpha (0.25f * amount));
        g.fillEllipse (juce::Rectangle<float> (r * 4.0f, r * 4.0f).withCentre (c));
    }
    g.setColour (juce::Colour (0xff1a1b22).interpolatedWith (col, amount));
    g.fillEllipse (juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c));
    g.setColour (juce::Colours::white.withAlpha (0.12f + 0.4f * amount));
    g.fillEllipse (juce::Rectangle<float> (r * 0.8f, r * 0.8f).withCentre (c.translated (-r * 0.25f, -r * 0.3f)));
}

// Vertical level meter with peak cap. level/peak in 0..1.
inline void paintMeterBar (juce::Graphics& g, juce::Rectangle<float> r, float level, float peak, const Palette& p)
{
    const float cr = juce::jmin (3.0f, r.getWidth() * 0.5f);
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillRoundedRectangle (r, cr);
    g.setColour (juce::Colours::white.withAlpha (0.04f));
    g.drawRoundedRectangle (r.reduced (0.5f), cr, 1.0f);

    level = juce::jlimit (0.0f, 1.0f, level);
    if (level > 0.0f)
    {
        auto fill = r.reduced (1.5f);
        fill = fill.withTop (fill.getBottom() - fill.getHeight() * level);
        juce::ColourGradient cg (p.accent2, r.getX(), r.getBottom(), p.accent, r.getX(), r.getY(), false);
        cg.addColour (0.86, p.accent);
        cg.addColour (0.97, juce::Colour (0xffff6b5e));
        g.setGradientFill (cg);
        g.fillRoundedRectangle (fill, juce::jmax (1.0f, cr - 1.0f));
    }
    if (peak > 0.01f)
    {
        const float y = r.getBottom() - 1.5f - (r.getHeight() - 3.0f) * juce::jlimit (0.0f, 1.0f, peak);
        g.setColour (juce::Colours::white.withAlpha (0.85f));
        g.fillRect (juce::Rectangle<float> (r.getX() + 1.5f, y - 1.0f, r.getWidth() - 3.0f, 1.5f));
    }
}

//==============================================================================
// Knob drawing (shared by the LookAndFeel and custom components)
//==============================================================================
struct KnobStyle
{
    juce::Colour accent, accent2, top, bottom;
    float hover = 0.0f;       // 0..1
    float press = 0.0f;       // 0..1
    bool  bipolar = false;
    bool  enabled = true;
    bool  ticks = true;
};

inline void paintKnob (juce::Graphics& g, juce::Rectangle<float> area, float pos,
                       float startAngle, float endAngle, const KnobStyle& s)
{
    const float size   = juce::jmin (area.getWidth(), area.getHeight());
    const float radius = size * 0.5f - 4.0f;
    if (radius < 7.0f)
        return;

    const auto  c      = area.getCentre();
    const float angle  = startAngle + juce::jlimit (0.0f, 1.0f, pos) * (endAngle - startAngle);
    const float alpha  = s.enabled ? 1.0f : 0.38f;
    const float arcW   = juce::jlimit (2.5f, 4.0f, radius * 0.085f);
    const float arcR   = radius - arcW * 0.5f;

    // ticks around the outside
    if (s.ticks && radius > 18.0f)
    {
        const int n = 11;
        for (int i = 0; i < n; ++i)
        {
            const float t = (float) i / (float) (n - 1);
            const float a = startAngle + t * (endAngle - startAngle);
            const bool major = (i == 0 || i == n - 1 || i == n / 2);
            const auto p1 = c.getPointOnCircumference (radius + 1.5f, a);
            const auto p2 = c.getPointOnCircumference (radius + (major ? 4.5f : 3.0f), a);
            g.setColour (juce::Colours::white.withAlpha ((major ? 0.26f : 0.12f) * alpha));
            g.drawLine ({ p1, p2 }, 1.0f);
        }
    }

    // track
    juce::Path track;
    track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (juce::Colours::black.withAlpha (0.45f * alpha));
    g.strokePath (track, juce::PathStrokeType (arcW + 1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (juce::Colours::white.withAlpha (0.075f * alpha));
    g.strokePath (track, juce::PathStrokeType (arcW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // value arc with glow
    const float from = s.bipolar ? (startAngle + endAngle) * 0.5f : startAngle;
    if (std::abs (angle - from) > 0.001f)
    {
        juce::Path value;
        value.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, juce::jmin (from, angle), juce::jmax (from, angle), true);

        g.setColour (s.accent.withAlpha ((0.10f + 0.10f * s.hover) * alpha));
        g.strokePath (value, juce::PathStrokeType (arcW + 6.0f + 3.0f * s.hover, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (s.accent.withAlpha ((0.16f + 0.10f * s.hover) * alpha));
        g.strokePath (value, juce::PathStrokeType (arcW + 2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const auto pa = c.getPointOnCircumference (arcR, juce::jmin (from, angle));
        const auto pb = c.getPointOnCircumference (arcR, juce::jmax (from, angle));
        g.setGradientFill (juce::ColourGradient (s.accent2.withMultipliedAlpha (alpha), pa.x, pa.y,
                                                 s.accent.withMultipliedAlpha (alpha), pb.x, pb.y, false));
        g.strokePath (value, juce::PathStrokeType (arcW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // knob body
    const float bodyR = (radius - arcW - juce::jmax (4.0f, radius * 0.13f)) * (1.0f - 0.025f * s.press);
    const auto body = juce::Rectangle<float> (bodyR * 2.0f, bodyR * 2.0f).withCentre (c);

    // shadow
    g.setColour (juce::Colours::black.withAlpha (0.30f * alpha));
    g.fillEllipse (body.translated (0.0f, bodyR * 0.12f + 1.0f).expanded (1.5f));
    g.setColour (juce::Colours::black.withAlpha (0.18f * alpha));
    g.fillEllipse (body.translated (0.0f, bodyR * 0.22f + 2.0f).expanded (2.5f));

    // skirt (bevel ring)
    g.setGradientFill (juce::ColourGradient (s.top.brighter (0.55f).withMultipliedAlpha (alpha), c.x, body.getY(),
                                             s.bottom.darker (0.4f).withMultipliedAlpha (alpha), c.x, body.getBottom(), false));
    g.fillEllipse (body);

    // cap
    const auto cap = body.reduced (juce::jmax (1.6f, bodyR * 0.075f));
    juce::ColourGradient capFill (s.top.brighter (0.08f + 0.10f * s.hover), cap.getCentreX() - cap.getWidth() * 0.2f, cap.getY(),
                                  s.bottom, cap.getCentreX() + cap.getWidth() * 0.2f, cap.getBottom(), false);
    capFill.multiplyOpacity (alpha);
    g.setGradientFill (capFill);
    g.fillEllipse (cap);

    // specular sheen
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha ((0.11f + 0.05f * s.hover) * alpha), cap.getCentreX(), cap.getY(),
                                             juce::Colours::transparentWhite, cap.getCentreX(), cap.getCentreY(), false));
    g.fillEllipse (cap.reduced (cap.getWidth() * 0.08f, 0.0f).withHeight (cap.getHeight() * 0.55f).translated (0.0f, cap.getHeight() * 0.02f));

    // concentric machining rings (very subtle)
    if (bodyR > 14.0f)
    {
        g.setColour (juce::Colours::white.withAlpha (0.025f * alpha));
        for (float k = 0.35f; k < 0.95f; k += 0.18f)
            g.drawEllipse (cap.reduced (cap.getWidth() * 0.5f * (1.0f - k)), 0.8f);
    }

    g.setColour (juce::Colours::white.withAlpha ((0.05f + 0.10f * s.hover) * alpha));
    g.drawEllipse (cap.reduced (0.5f), 0.8f);

    // pointer
    const auto p1 = c.getPointOnCircumference (bodyR * 0.30f, angle);
    const auto p2 = c.getPointOnCircumference (bodyR * 0.80f, angle);
    g.setColour (s.accent.withAlpha ((0.30f + 0.30f * s.hover) * alpha));
    g.drawLine ({ p1, p2 }, juce::jmax (4.0f, bodyR * 0.16f));
    g.setColour (juce::Colours::white.withAlpha (0.95f * alpha));
    g.drawLine ({ p1, p2 }, juce::jmax (1.8f, bodyR * 0.075f));

    // end-of-arc bead
    const auto bead = c.getPointOnCircumference (arcR, angle);
    g.setColour (s.accent.withAlpha ((0.30f + 0.25f * s.hover) * alpha));
    g.fillEllipse (juce::Rectangle<float> (arcW * 3.2f, arcW * 3.2f).withCentre (bead));
    g.setColour (juce::Colours::white.withAlpha (alpha));
    g.fillEllipse (juce::Rectangle<float> (arcW * 1.5f, arcW * 1.5f).withCentre (bead));
}

//==============================================================================
// Installs Inter as the process-wide UI font while any Velvet editor is open.
//==============================================================================
class TypeLookAndFeel : public juce::LookAndFeel_V4
{
public:
    juce::Typeface::Ptr getTypefaceForFont (const juce::Font& f) override
    {
        const auto name = f.getTypefaceName();
        if (name == juce::Font::getDefaultSansSerifFontName() || name.isEmpty() || name == "Inter")
        {
            const auto style = f.getTypefaceStyle();
            if (style.containsIgnoreCase ("semibold")) return fonts->semibold;
            if (style.containsIgnoreCase ("medium"))   return fonts->medium;
            if (style.containsIgnoreCase ("black") || style.containsIgnoreCase ("heavy")) return fonts->bold;
            if (f.isBold() || style.containsIgnoreCase ("bold")) return fonts->semibold;
            return fonts->regular;
        }
        return LookAndFeel_V4::getTypefaceForFont (f);
    }

    juce::SharedResourcePointer<FontSet> fonts;
};

struct DefaultTypeInstaller
{
    DefaultTypeInstaller()
    {
        previous = &juce::LookAndFeel::getDefaultLookAndFeel();
        juce::LookAndFeel::setDefaultLookAndFeel (&lnf);
        juce::Typeface::clearTypefaceCache();
    }

    ~DefaultTypeInstaller()
    {
        if (&juce::LookAndFeel::getDefaultLookAndFeel() == &lnf)
            juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        juce::Typeface::clearTypefaceCache();
    }

    TypeLookAndFeel lnf;
    juce::LookAndFeel* previous = nullptr;
};

//==============================================================================
// The LookAndFeel every Velvet editor derives from.
//==============================================================================
class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    // Public so plugins can retint at runtime (e.g. colour modes).
    juce::Colour accent { 0xff8fc9ff }, accent2 { 0xffb7a6ff };
    juce::Colour panel { 0xff12131b }, bgTop { 0xff191b26 }, bgBottom { 0xff07080c };
    juce::Colour knobTop { 0xff3a3d4c }, knobBottom { 0xff111219 };

    LookAndFeel() { applyColours(); }

    explicit LookAndFeel (const Palette& p) { setPalette (p); }

    void setPalette (const Palette& p)
    {
        bgTop = p.bgTop; bgBottom = p.bgBottom; panel = p.panel;
        knobTop = p.knobTop; knobBottom = p.knobBottom;
        accent = p.accent; accent2 = p.accent2;
        applyColours();
    }

    Palette palette() const { return { bgTop, bgBottom, panel, knobTop, knobBottom, accent, accent2 }; }

    void applyColours()
    {
        namespace C = juce::Colours;
        setColour (juce::ResizableWindow::backgroundColourId, bgBottom);
        setColour (juce::DocumentWindow::backgroundColourId, bgBottom);

        setColour (juce::Slider::textBoxTextColourId,        ink::primary().withAlpha (0.86f));
        setColour (juce::Slider::textBoxOutlineColourId,     C::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId,  C::transparentBlack);
        setColour (juce::Slider::textBoxHighlightColourId,   accent.withAlpha (0.30f));
        setColour (juce::Slider::thumbColourId,              accent);
        setColour (juce::Slider::trackColourId,              accent);
        setColour (juce::Slider::backgroundColourId,         C::white.withAlpha (0.08f));
        setColour (juce::Slider::rotarySliderFillColourId,   accent);
        setColour (juce::Slider::rotarySliderOutlineColourId, C::white.withAlpha (0.08f));

        setColour (juce::Label::textColourId,                ink::secondary());
        setColour (juce::Label::textWhenEditingColourId,     ink::primary());
        setColour (juce::Label::backgroundWhenEditingColourId, panel.brighter (0.1f));
        setColour (juce::Label::outlineWhenEditingColourId,  accent.withAlpha (0.5f));

        setColour (juce::TextEditor::backgroundColourId,     C::black.withAlpha (0.30f));
        setColour (juce::TextEditor::textColourId,           ink::primary());
        setColour (juce::TextEditor::highlightColourId,      accent.withAlpha (0.30f));
        setColour (juce::TextEditor::highlightedTextColourId, ink::primary());
        setColour (juce::TextEditor::outlineColourId,        C::white.withAlpha (0.08f));
        setColour (juce::TextEditor::focusedOutlineColourId, accent.withAlpha (0.6f));
        setColour (juce::CaretComponent::caretColourId,      accent);

        setColour (juce::TextButton::buttonColourId,         C::white.withAlpha (0.045f));
        setColour (juce::TextButton::buttonOnColourId,       accent);
        setColour (juce::TextButton::textColourOffId,        ink::secondary().withAlpha (0.85f));
        setColour (juce::TextButton::textColourOnId,         ink::onAccent());
        setColour (juce::ToggleButton::textColourId,         ink::secondary());
        setColour (juce::ToggleButton::tickColourId,         accent);
        setColour (juce::ToggleButton::tickDisabledColourId, C::white.withAlpha (0.2f));

        setColour (juce::ComboBox::backgroundColourId,       C::black.withAlpha (0.25f));
        setColour (juce::ComboBox::textColourId,             ink::primary().withAlpha (0.9f));
        setColour (juce::ComboBox::outlineColourId,          C::white.withAlpha (0.08f));
        setColour (juce::ComboBox::arrowColourId,            ink::muted());
        setColour (juce::ComboBox::focusedOutlineColourId,   accent.withAlpha (0.5f));

        setColour (juce::PopupMenu::backgroundColourId,            panel.brighter (0.10f).withAlpha (0.98f));
        setColour (juce::PopupMenu::textColourId,                  ink::primary().withAlpha (0.86f));
        setColour (juce::PopupMenu::highlightedBackgroundColourId, accent.withAlpha (0.20f));
        setColour (juce::PopupMenu::highlightedTextColourId,       ink::primary());
        setColour (juce::PopupMenu::headerTextColourId,            accent.interpolatedWith (C::white, 0.3f).withAlpha (0.8f));

        setColour (juce::ScrollBar::thumbColourId,           C::white.withAlpha (0.22f));
        setColour (juce::ListBox::backgroundColourId,        C::transparentBlack);
        setColour (juce::ListBox::outlineColourId,           C::transparentBlack);
        setColour (juce::TooltipWindow::backgroundColourId,  panel.brighter (0.15f));
        setColour (juce::TooltipWindow::textColourId,        ink::primary());
        setColour (juce::TooltipWindow::outlineColourId,     C::white.withAlpha (0.1f));
        setColour (juce::GroupComponent::outlineColourId,    C::white.withAlpha (0.08f));
        setColour (juce::GroupComponent::textColourId,       ink::muted());
        setColour (juce::AlertWindow::backgroundColourId,    panel.brighter (0.08f));
        setColour (juce::AlertWindow::textColourId,          ink::primary());
        setColour (juce::AlertWindow::outlineColourId,       C::white.withAlpha (0.1f));
        setColour (juce::HyperlinkButton::textColourId,      accent);
        setColour (juce::ProgressBar::backgroundColourId,    C::black.withAlpha (0.35f));
        setColour (juce::ProgressBar::foregroundColourId,    accent);

        getCurrentColourScheme().setUIColour (ColourScheme::windowBackground, bgBottom);
        getCurrentColourScheme().setUIColour (ColourScheme::widgetBackground, panel);
        getCurrentColourScheme().setUIColour (ColourScheme::menuBackground, panel.brighter (0.1f));
        getCurrentColourScheme().setUIColour (ColourScheme::outline, C::white.withAlpha (0.1f));
        getCurrentColourScheme().setUIColour (ColourScheme::defaultText, ink::primary());
        getCurrentColourScheme().setUIColour (ColourScheme::highlightedFill, accent.withAlpha (0.3f));
        getCurrentColourScheme().setUIColour (ColourScheme::menuText, ink::primary());
    }

    juce::Typeface::Ptr getTypefaceForFont (const juce::Font& f) override { return typeLnf->lnf.getTypefaceForFont (f); }

    //==========================================================================
    // Sliders
    juce::Label* createSliderTextBox (juce::Slider& s) override
    {
        auto* l = LookAndFeel_V4::createSliderTextBox (s);
        l->setFont (font (12.5f, Weight::semibold, 0.01f));
        l->setColour (juce::Label::textColourId, s.findColour (juce::Slider::textBoxTextColourId));
        l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
        l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
        l->setColour (juce::Label::backgroundWhenEditingColourId, juce::Colours::black.withAlpha (0.4f));
        l->setColour (juce::Label::outlineWhenEditingColourId, accent.withAlpha (0.5f));
        return l;
    }

    juce::Slider::SliderLayout getSliderLayout (juce::Slider& s) override
    {
        auto layout = LookAndFeel_V4::getSliderLayout (s);
        if (s.isRotary() && s.getTextBoxPosition() == juce::Slider::TextBoxBelow)
            layout.textBoxBounds = layout.textBoxBounds.translated (0, -2);
        return layout;
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider& slider) override
    {
        const auto& props = slider.getProperties();
        KnobStyle st;
        st.accent  = props.contains ("accent")  ? juce::Colour ((juce::uint32) (juce::int64) props["accent"])
                   : slider.isColourSpecified (juce::Slider::rotarySliderFillColourId) ? slider.findColour (juce::Slider::rotarySliderFillColourId)
                   : accent;
        st.accent2 = props.contains ("accent2") ? juce::Colour ((juce::uint32) (juce::int64) props["accent2"]) : accent2;
        st.top     = props.contains ("knobTop") ? juce::Colour ((juce::uint32) (juce::int64) props["knobTop"]) : knobTop;
        st.bottom  = props.contains ("knobBottom") ? juce::Colour ((juce::uint32) (juce::int64) props["knobBottom"]) : knobBottom;
        st.hover   = (float) props.getWithDefault ("hover", slider.isMouseOverOrDragging() ? 0.7f : 0.0f);
        st.press   = (float) props.getWithDefault ("press", 0.0f);
        st.bipolar = (bool) props.getWithDefault ("bipolar", false);
        st.ticks   = ! (bool) props.getWithDefault ("noTicks", false);
        st.enabled = slider.isEnabled();
        paintKnob (g, juce::Rectangle<int> (x, y, w, h).toFloat(), pos, startAngle, endAngle, st);
    }

    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float sliderPos, float minPos, float maxPos,
                           juce::Slider::SliderStyle style, juce::Slider& s) override
    {
        if (style == juce::Slider::LinearBar || style == juce::Slider::LinearBarVertical)
        {
            const auto r = juce::Rectangle<int> (x, y, w, h).toFloat();
            g.setColour (juce::Colours::black.withAlpha (0.3f));
            g.fillRoundedRectangle (r, radius::compact);
            auto fill = style == juce::Slider::LinearBar ? r.withRight (sliderPos) : r.withTop (sliderPos);
            g.setGradientFill (juce::ColourGradient (accent2.withAlpha (0.7f), r.getX(), r.getY(), accent.withAlpha (0.8f), r.getRight(), r.getY(), false));
            g.fillRoundedRectangle (fill, radius::compact);
            return;
        }

        const bool vertical = s.isVertical();
        const float hover = (float) s.getProperties().getWithDefault ("hover", s.isMouseOverOrDragging() ? 0.7f : 0.0f);
        const float alpha = s.isEnabled() ? 1.0f : 0.4f;
        const auto r = juce::Rectangle<int> (x, y, w, h).toFloat();
        const float tw = 4.0f;

        const auto trackR = vertical ? juce::Rectangle<float> (r.getCentreX() - tw * 0.5f, r.getY(), tw, r.getHeight())
                                     : juce::Rectangle<float> (r.getX(), r.getCentreY() - tw * 0.5f, r.getWidth(), tw);
        g.setColour (juce::Colours::black.withAlpha (0.5f * alpha));
        g.fillRoundedRectangle (trackR.expanded (1.0f), tw);
        g.setColour (juce::Colours::white.withAlpha (0.07f * alpha));
        g.fillRoundedRectangle (trackR, tw * 0.5f);

        const bool bipolar = (bool) s.getProperties().getWithDefault ("bipolar", false);
        const float origin = bipolar ? (vertical ? trackR.getCentreY() : trackR.getCentreX())
                                     : (vertical ? trackR.getBottom() : trackR.getX());
        auto fill = vertical ? juce::Rectangle<float> (trackR.getX(), juce::jmin (origin, sliderPos), tw, std::abs (origin - sliderPos))
                             : juce::Rectangle<float> (juce::jmin (origin, sliderPos), trackR.getY(), std::abs (origin - sliderPos), tw);
        g.setColour (accent.withAlpha (0.18f * alpha));
        g.fillRoundedRectangle (fill.expanded (2.5f), tw);
        g.setGradientFill (juce::ColourGradient (accent2.withMultipliedAlpha (alpha), trackR.getX(), trackR.getBottom(),
                                                 accent.withMultipliedAlpha (alpha), trackR.getRight(), trackR.getY(), false));
        g.fillRoundedRectangle (fill, tw * 0.5f);

        // thumb: fader cap when vertical, bead when horizontal
        if (vertical)
        {
            const auto cap = juce::Rectangle<float> (juce::jmin (26.0f, r.getWidth() - 2.0f), 14.0f).withCentre ({ r.getCentreX(), sliderPos });
            g.setColour (juce::Colours::black.withAlpha (0.4f * alpha));
            g.fillRoundedRectangle (cap.translated (0.0f, 2.0f), 4.0f);
            g.setGradientFill (juce::ColourGradient (knobTop.brighter (0.4f + 0.2f * hover), cap.getX(), cap.getY(),
                                                     knobBottom, cap.getX(), cap.getBottom(), false));
            g.fillRoundedRectangle (cap, 4.0f);
            g.setColour (juce::Colours::white.withAlpha (0.12f));
            g.drawRoundedRectangle (cap.reduced (0.5f), 4.0f, 1.0f);
            g.setColour (accent.withMultipliedAlpha (alpha));
            g.fillRect (cap.withSizeKeepingCentre (cap.getWidth() - 8.0f, 1.6f));
        }
        else
        {
            const float d = 14.0f + 2.0f * hover;
            const auto bead = juce::Rectangle<float> (d, d).withCentre ({ sliderPos, r.getCentreY() });
            g.setColour (accent.withAlpha ((0.2f + 0.2f * hover) * alpha));
            g.fillEllipse (bead.expanded (3.0f));
            g.setGradientFill (juce::ColourGradient (juce::Colours::white, bead.getX(), bead.getY(),
                                                     juce::Colour (0xffc9ccd8), bead.getX(), bead.getBottom(), false));
            g.fillEllipse (bead);
            g.setColour (accent.withMultipliedAlpha (alpha));
            g.fillEllipse (bead.reduced (d * 0.34f));
        }
        juce::ignoreUnused (minPos, maxPos);
    }

    //==========================================================================
    // Buttons
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override
    {
        return font (juce::jlimit (11.0f, 14.0f, (float) buttonHeight * 0.42f), Weight::semibold, 0.01f);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& bg, bool over, bool down) override
    {
        const auto r = b.getLocalBounds().toFloat().reduced (1.0f);
        const float cr = juce::jmin (radius::compact + 1.0f, r.getHeight() * 0.5f);
        const bool on = b.getToggleState() || (bool) b.getProperties()["primary"];
        const float a = b.isEnabled() ? 1.0f : 0.45f;

        if (on)
        {
            g.setColour (accent.withAlpha (0.20f * a));
            g.fillRoundedRectangle (r.expanded (1.5f), cr + 1.5f);
            g.setGradientFill (juce::ColourGradient (accent.brighter (down ? 0.0f : 0.12f).withMultipliedAlpha (a), r.getX(), r.getY(),
                                                     accent2.withMultipliedAlpha (a), r.getRight(), r.getBottom(), false));
            g.fillRoundedRectangle (r, cr);
            g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.28f), r.getX(), r.getY(),
                                                     juce::Colours::transparentWhite, r.getX(), r.getCentreY(), false));
            g.fillRoundedRectangle (r.reduced (1.0f), cr - 1.0f);
            return;
        }

        const bool customBg = bg != findColour (juce::TextButton::buttonColourId);
        g.setColour (juce::Colours::black.withAlpha (0.25f * a));
        g.fillRoundedRectangle (r.translated (0.0f, 1.0f), cr);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha ((over ? 0.10f : 0.065f) * a), r.getX(), r.getY(),
                                                 juce::Colours::white.withAlpha ((over ? 0.05f : 0.025f) * a), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, cr);
        if (customBg)
        {
            g.setColour (bg.withMultipliedAlpha (0.55f * a));
            g.fillRoundedRectangle (r, cr);
        }
        if (down)
        {
            g.setColour (juce::Colours::black.withAlpha (0.18f));
            g.fillRoundedRectangle (r, cr);
        }
        g.setColour ((over ? accent.withAlpha (0.45f) : juce::Colours::white.withAlpha (0.09f)).withMultipliedAlpha (a));
        g.drawRoundedRectangle (r.reduced (0.5f), cr, 1.0f);
    }

    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool over, bool) override
    {
        const auto f = getTextButtonFont (b, b.getHeight());
        g.setFont (f);
        const bool on = b.getToggleState() || (bool) b.getProperties()["primary"];
        auto col = b.findColour (on ? juce::TextButton::textColourOnId : juce::TextButton::textColourOffId);
        if (over && ! on) col = ink::primary();
        g.setColour (col.withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.5f));
        g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (8, 2), juce::Justification::centred, 2, 0.8f);
    }

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool) override
    {
        const auto r = b.getLocalBounds().toFloat();
        const float h = juce::jmin (18.0f, r.getHeight() - 4.0f);
        const auto track = juce::Rectangle<float> (h * 1.8f, h).withPosition (r.getX() + 2.0f, r.getCentreY() - h * 0.5f);
        const float on = b.getToggleState() ? 1.0f : 0.0f;
        const float a = b.isEnabled() ? 1.0f : 0.45f;

        g.setColour (juce::Colours::black.withAlpha (0.45f * a));
        g.fillRoundedRectangle (track, h * 0.5f);
        if (on > 0.0f)
        {
            g.setGradientFill (juce::ColourGradient (accent2.withMultipliedAlpha (a), track.getX(), 0.0f, accent.withMultipliedAlpha (a), track.getRight(), 0.0f, false));
            g.fillRoundedRectangle (track, h * 0.5f);
        }
        g.setColour (juce::Colours::white.withAlpha ((over ? 0.16f : 0.08f) * a));
        g.drawRoundedRectangle (track.reduced (0.5f), h * 0.5f, 1.0f);

        const float d = h - 4.0f;
        const auto thumb = juce::Rectangle<float> (d, d).withPosition (track.getX() + 2.0f + on * (track.getWidth() - d - 4.0f), track.getY() + 2.0f);
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillEllipse (thumb.translated (0.0f, 1.0f));
        g.setColour (juce::Colours::white.withAlpha (a));
        g.fillEllipse (thumb);

        if (b.getButtonText().isNotEmpty())
        {
            g.setFont (font (juce::jlimit (11.0f, 14.0f, r.getHeight() * 0.5f), Weight::medium));
            g.setColour (b.findColour (juce::ToggleButton::textColourId).withMultipliedAlpha (a));
            g.drawFittedText (b.getButtonText(), r.withTrimmedLeft (track.getWidth() + 10.0f).toNearestInt(),
                              juce::Justification::centredLeft, 1);
        }
    }

    void drawTickBox (juce::Graphics& g, juce::Component& c, float x, float y, float w, float h,
                      bool ticked, bool enabled, bool over, bool) override
    {
        const auto r = juce::Rectangle<float> (x, y, w, h).reduced (1.0f);
        g.setColour (ticked ? accent : juce::Colours::black.withAlpha (0.4f));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (juce::Colours::white.withAlpha (over ? 0.25f : 0.12f));
        g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);
        if (ticked)
        {
            juce::Path t;
            t.startNewSubPath (r.getX() + r.getWidth() * 0.25f, r.getCentreY());
            t.lineTo (r.getX() + r.getWidth() * 0.43f, r.getBottom() - r.getHeight() * 0.28f);
            t.lineTo (r.getRight() - r.getWidth() * 0.22f, r.getY() + r.getHeight() * 0.27f);
            g.setColour (ink::onAccent());
            g.strokePath (t, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        juce::ignoreUnused (c, enabled);
    }

    //==========================================================================
    // Combo boxes and menus
    juce::Font getComboBoxFont (juce::ComboBox& box) override
    {
        return font (juce::jlimit (11.0f, 14.0f, (float) box.getHeight() * 0.46f), Weight::medium);
    }

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
    {
        const auto r = juce::Rectangle<int> (0, 0, w, h).toFloat().reduced (0.5f);
        const float cr = juce::jmin (radius::compact + 1.0f, r.getHeight() * 0.5f);
        const bool over = box.isMouseOver (true);
        g.setColour (juce::Colours::black.withAlpha (0.28f));
        g.fillRoundedRectangle (r, cr);
        g.setColour (juce::Colours::white.withAlpha (over ? 0.06f : 0.03f));
        g.fillRoundedRectangle (r, cr);
        g.setColour (box.hasKeyboardFocus (true) ? accent.withAlpha (0.55f)
                                                 : juce::Colours::white.withAlpha (over ? 0.16f : 0.08f));
        g.drawRoundedRectangle (r, cr, 1.0f);

        const auto arrowZone = juce::Rectangle<float> ((float) w - 24.0f, 0.0f, 16.0f, (float) h);
        juce::Path chevron;
        const auto c = arrowZone.getCentre();
        chevron.startNewSubPath (c.x - 4.0f, c.y - 2.0f);
        chevron.lineTo (c.x, c.y + 2.0f);
        chevron.lineTo (c.x + 4.0f, c.y - 2.0f);
        g.setColour (over ? accent : ink::muted());
        g.strokePath (chevron, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (10, 1, box.getWidth() - 34, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
    }

    juce::Font getPopupMenuFont() override { return font (13.5f, Weight::medium); }

    void drawPopupMenuBackgroundWithOptions (juce::Graphics& g, int w, int h, const juce::PopupMenu::Options&) override
    {
        const auto r = juce::Rectangle<int> (0, 0, w, h).toFloat();
        g.setColour (findColour (juce::PopupMenu::backgroundColourId));
        g.fillRect (r);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.04f), 0.0f, 0.0f,
                                                 juce::Colours::transparentWhite, 0.0f, 80.0f, false));
        g.fillRect (r);
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        g.drawRect (r, 1.0f);
    }

    void drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area, bool isSeparator, bool isActive,
                            bool isHighlighted, bool isTicked, bool hasSubMenu, const juce::String& text,
                            const juce::String& shortcutKeyText, const juce::Drawable* icon, const juce::Colour* textColour) override
    {
        if (isSeparator)
        {
            g.setColour (juce::Colours::white.withAlpha (0.07f));
            g.fillRect (area.reduced (10, 0).withSizeKeepingCentre (area.getWidth() - 20, 1));
            return;
        }

        auto r = area.reduced (4, 1).toFloat();
        if (isHighlighted && isActive)
        {
            g.setColour (accent.withAlpha (0.18f));
            g.fillRoundedRectangle (r, 6.0f);
            g.setColour (accent.withAlpha (0.9f));
            g.fillRoundedRectangle (r.withWidth (3.0f).reduced (0.0f, 5.0f), 1.5f);
        }

        auto textArea = r.reduced (14.0f, 0.0f);
        if (isTicked)
        {
            const auto dot = juce::Rectangle<float> (6.0f, 6.0f).withCentre ({ r.getX() + 10.0f, r.getCentreY() });
            g.setColour (accent);
            g.fillEllipse (dot);
            g.setColour (accent.withAlpha (0.25f));
            g.fillEllipse (dot.expanded (3.0f));
        }
        if (icon != nullptr)
        {
            icon->drawWithin (g, textArea.removeFromLeft (r.getHeight()).reduced (4.0f), juce::RectanglePlacement::centred, 1.0f);
            textArea.removeFromLeft (4.0f);
        }

        auto col = textColour != nullptr ? *textColour : findColour (juce::PopupMenu::textColourId);
        if (isTicked) col = ink::primary();
        if (isHighlighted) col = findColour (juce::PopupMenu::highlightedTextColourId);
        g.setColour (col.withMultipliedAlpha (isActive ? 1.0f : 0.4f));
        g.setFont (isTicked ? font (13.5f, Weight::semibold) : getPopupMenuFont());
        g.drawFittedText (text, textArea.toNearestInt(), juce::Justification::centredLeft, 1);

        if (shortcutKeyText.isNotEmpty())
        {
            g.setFont (font (11.5f, Weight::medium));
            g.setColour (ink::faint());
            g.drawText (shortcutKeyText, textArea, juce::Justification::centredRight);
        }
        if (hasSubMenu)
        {
            const auto c = juce::Point<float> (r.getRight() - 10.0f, r.getCentreY());
            juce::Path p;
            p.startNewSubPath (c.x - 2.0f, c.y - 4.0f); p.lineTo (c.x + 2.0f, c.y); p.lineTo (c.x - 2.0f, c.y + 4.0f);
            g.setColour (ink::muted());
            g.strokePath (p, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }

    void drawPopupMenuSectionHeaderWithOptions (juce::Graphics& g, const juce::Rectangle<int>& area,
                                                const juce::String& text, const juce::PopupMenu::Options&) override
    {
        g.setFont (captionFont (10.5f));
        g.setColour (findColour (juce::PopupMenu::headerTextColourId));
        g.drawText (text.toUpperCase(), area.reduced (14, 0).withTrimmedTop (4), juce::Justification::centredLeft);
    }

    void getIdealPopupMenuItemSize (const juce::String& text, bool isSeparator, int standardHeight, int& w, int& h) override
    {
        if (isSeparator) { w = 50; h = 9; return; }
        juce::GlyphArrangement ga;
        ga.addLineOfText (font (13.5f, Weight::semibold), text, 0.0f, 0.0f);
        w = (int) ga.getBoundingBox (0, -1, true).getWidth() + 48;
        h = standardHeight > 0 ? juce::jmax (standardHeight, 28) : 28;
    }

    int getPopupMenuBorderSize() override { return 5; }

    //==========================================================================
    // Scrollbars, text fields, tooltips, misc
    void drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int w, int h, bool vertical,
                        int thumbStart, int thumbSize, bool over, bool down) override
    {
        const float t = over || down ? 6.0f : 4.0f;
        juce::Rectangle<float> thumb = vertical
            ? juce::Rectangle<float> ((float) x + (float) w - t - 2.0f, (float) thumbStart + 2.0f, t, (float) thumbSize - 4.0f)
            : juce::Rectangle<float> ((float) thumbStart + 2.0f, (float) y + (float) h - t - 2.0f, (float) thumbSize - 4.0f, t);
        g.setColour (down ? accent.withAlpha (0.8f) : juce::Colours::white.withAlpha (over ? 0.32f : 0.18f));
        g.fillRoundedRectangle (thumb, t * 0.5f);
    }

    int getDefaultScrollbarWidth() override { return 10; }

    void fillTextEditorBackground (juce::Graphics& g, int w, int h, juce::TextEditor& te) override
    {
        const auto r = juce::Rectangle<int> (0, 0, w, h).toFloat();
        g.setColour (te.findColour (juce::TextEditor::backgroundColourId));
        g.fillRoundedRectangle (r, radius::compact + 1.0f);
    }

    void drawTextEditorOutline (juce::Graphics& g, int w, int h, juce::TextEditor& te) override
    {
        if (! te.isEnabled()) return;
        const auto r = juce::Rectangle<int> (0, 0, w, h).toFloat().reduced (0.5f);
        g.setColour (te.hasKeyboardFocus (true) ? te.findColour (juce::TextEditor::focusedOutlineColourId)
                                                : te.findColour (juce::TextEditor::outlineColourId));
        g.drawRoundedRectangle (r, radius::compact + 1.0f, te.hasKeyboardFocus (true) ? 1.4f : 1.0f);
    }

    juce::Rectangle<int> getTooltipBounds (const juce::String& tipText, juce::Point<int> screenPos, juce::Rectangle<int> parentArea) override
    {
        juce::GlyphArrangement ga;
        ga.addLineOfText (font (12.5f, Weight::medium), tipText, 0.0f, 0.0f);
        const int w = (int) ga.getBoundingBox (0, -1, true).getWidth() + 22, h = 28;
        return juce::Rectangle<int> (screenPos.x > parentArea.getCentreX() ? screenPos.x - (w + 12) : screenPos.x + 24,
                                     screenPos.y > parentArea.getCentreY() ? screenPos.y - (h + 6) : screenPos.y + 6, w, h)
                   .constrainedWithin (parentArea);
    }

    void drawTooltip (juce::Graphics& g, const juce::String& text, int w, int h) override
    {
        const auto r = juce::Rectangle<int> (0, 0, w, h).toFloat();
        g.setColour (findColour (juce::TooltipWindow::backgroundColourId));
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (findColour (juce::TooltipWindow::outlineColourId));
        g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
        g.setFont (font (12.5f, Weight::medium));
        g.setColour (ink::primary());
        g.drawText (text, r, juce::Justification::centred);
    }

    void drawLabel (juce::Graphics& g, juce::Label& l) override
    {
        if (l.isBeingEdited()) { LookAndFeel_V4::drawLabel (g, l); return; }
        g.fillAll (l.findColour (juce::Label::backgroundColourId));
        const auto f = getLabelFont (l);
        g.setFont (f);
        g.setColour (l.findColour (juce::Label::textColourId).withMultipliedAlpha (l.isEnabled() ? 1.0f : 0.5f));
        const auto area = getLabelBorderSize (l).subtractedFrom (l.getLocalBounds());
        g.drawFittedText (l.getText(), area, l.getJustificationType(),
                          juce::jmax (1, (int) ((float) area.getHeight() / f.getHeight())), l.getMinimumHorizontalScale());
    }

    void drawCornerResizer (juce::Graphics& g, int w, int h, bool over, bool down) override
    {
        g.setColour (juce::Colours::white.withAlpha (over || down ? 0.35f : 0.15f));
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j <= i; ++j)
                g.fillEllipse ((float) w - 5.0f - (float) j * 5.0f, (float) h - 5.0f - (float) (i - j) * 5.0f, 2.0f, 2.0f);
    }

    void drawGroupComponentOutline (juce::Graphics& g, int w, int h, const juce::String& text,
                                    const juce::Justification&, juce::GroupComponent&) override
    {
        const auto r = juce::Rectangle<int> (0, 0, w, h).toFloat().withTrimmedTop (8.0f);
        paintPanel (g, r.reduced (1.0f), palette(), radius::medium);
        if (text.isNotEmpty())
            paintCaption (g, text, r.withHeight (22.0f).reduced (12.0f, 0.0f));
    }

    void drawProgressBar (juce::Graphics& g, juce::ProgressBar& bar, int w, int h, double progress, const juce::String& text) override
    {
        const auto r = juce::Rectangle<int> (0, 0, w, h).toFloat();
        const float cr = juce::jmin (r.getHeight() * 0.5f, 6.0f);
        g.setColour (bar.findColour (juce::ProgressBar::backgroundColourId));
        g.fillRoundedRectangle (r, cr);
        if (progress >= 0.0 && progress <= 1.0)
        {
            g.setGradientFill (juce::ColourGradient (accent2, r.getX(), 0.0f, accent, r.getRight(), 0.0f, false));
            g.fillRoundedRectangle (r.withWidth (r.getWidth() * (float) progress), cr);
        }
        if (text.isNotEmpty())
        {
            g.setFont (font (12.0f, Weight::semibold));
            g.setColour (ink::primary());
            g.drawText (text, r, juce::Justification::centred);
        }
    }

    void drawAlertBox (juce::Graphics& g, juce::AlertWindow& alert, const juce::Rectangle<int>& textArea, juce::TextLayout& layout) override
    {
        const auto r = alert.getLocalBounds().toFloat();
        g.setColour (findColour (juce::AlertWindow::backgroundColourId));
        g.fillRoundedRectangle (r, radius::large);
        g.setColour (juce::Colours::white.withAlpha (0.1f));
        g.drawRoundedRectangle (r.reduced (0.5f), radius::large, 1.0f);
        layout.draw (g, textArea.toFloat());
    }

    juce::Font getAlertWindowTitleFont() override   { return font (17.0f, Weight::semibold); }
    juce::Font getAlertWindowMessageFont() override { return font (13.5f); }
    juce::Font getAlertWindowFont() override        { return font (13.0f); }

private:
    juce::SharedResourcePointer<DefaultTypeInstaller> typeLnf;
    // keep the shared caches alive while any Velvet window is open
    juce::SharedResourcePointer<FontSet> fontSet;
    juce::SharedResourcePointer<detail::Grain> grain;
    juce::SharedResourcePointer<detail::BackdropCache> backdrops;
};

//==============================================================================
// Widgets
//==============================================================================

// Rotary knob with hover/press animation. Compatible with the older AnimatedKnob API.
class Knob : public juce::Slider, private Animated
{
public:
    Knob()
    {
        setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        setTextBoxStyle (juce::Slider::TextBoxBelow, false, 90, 20);
        setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        setMouseDragSensitivity (220);
        setVelocityBasedMode (false);
        setColour (juce::Slider::textBoxOutlineColourId,    juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        getProperties().set ("hover", 0.0f);
        getProperties().set ("press", 0.0f);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void setAccent (juce::Colour a, juce::Colour b)
    {
        getProperties().set ("accent",  (juce::int64) a.getARGB());
        getProperties().set ("accent2", (juce::int64) b.getARGB());
        repaint();
    }

    void mouseEnter (const juce::MouseEvent& e) override { juce::Slider::mouseEnter (e); retarget(); }
    void mouseExit  (const juce::MouseEvent& e) override { juce::Slider::mouseExit (e);  retarget(); }
    // Shift + drag = fine adjustment (5x slower), as in most pro plugins. Double-click resets to the
    // default (SliderParameterAttachment sets that), the mouse wheel and typing a value work as usual.
    void mouseDown  (const juce::MouseEvent& e) override { setMouseDragSensitivity (e.mods.isShiftDown() ? 1100 : 220); juce::Slider::mouseDown (e); retarget(); }
    void mouseDrag  (const juce::MouseEvent& e) override
    {
        const int want = e.mods.isShiftDown() ? 1100 : 220;
        if (getMouseDragSensitivity() != want)
        {
            // changing the sensitivity mid-drag would jump; restart the drag from here instead
            setMouseDragSensitivity (want);
            juce::Slider::mouseUp (e);
            juce::Slider::mouseDown (e);
        }
        juce::Slider::mouseDrag (e);
    }
    void mouseUp    (const juce::MouseEvent& e) override { juce::Slider::mouseUp (e);    retarget(); }

private:
    void retarget()
    {
        hover.target = isMouseOverOrDragging() ? 1.0f : 0.0f;
        press.target = isMouseButtonDown() ? 1.0f : 0.0f;
        wakeAnimation();
    }

    bool animate (float dt) override
    {
        const bool a = hover.step (dt, 16.0f);
        const bool b = press.step (dt, 22.0f);
        getProperties().set ("hover", hover.value);
        getProperties().set ("press", press.value);
        repaint();
        return a || b;
    }

    Smoothed hover, press;
};

#if JUCE_MODULE_AVAILABLE_juce_audio_processors
// Segmented selector bound to a choice/int parameter.
class Segmented : public juce::Component, private Animated
{
public:
    Segmented (juce::RangedAudioParameter& param, const juce::StringArray& itemNames)
        : items (itemNames),
          attachment (param, [this] (float v) { setSelected (juce::roundToInt (v)); }, nullptr)
    {
        attachment.sendInitialUpdate();
        pill.snap ((float) selected);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void setColours (juce::Colour a, juce::Colour b) { colA = a; colB = b; repaint(); }
    void setFontSize (float s) { fontSize = s; repaint(); }

    // Take the accent colours from a LookAndFeel on every paint (for plugins with colour modes).
    void followTheme (const LookAndFeel* l) { themeSource = l; repaint(); }

    void paint (juce::Graphics& g) override
    {
        if (themeSource != nullptr) { colA = themeSource->accent; colB = themeSource->accent2; }
        const auto b = getLocalBounds().toFloat().reduced (0.5f);
        const float r = juce::jmin (b.getHeight() * 0.5f, 10.0f);
        const int n = juce::jmax (1, items.size());
        const float segW = b.getWidth() / (float) n;
        const float alpha = isEnabled() ? 1.0f : 0.45f;

        // recessed track
        g.setColour (juce::Colours::black.withAlpha (0.38f * alpha));
        g.fillRoundedRectangle (b, r);
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.25f), 0.0f, b.getY(),
                                                 juce::Colours::transparentBlack, 0.0f, b.getY() + 6.0f, false));
        g.fillRoundedRectangle (b, r);
        g.setColour (juce::Colours::white.withAlpha (0.06f * alpha));
        g.drawRoundedRectangle (b, r, 1.0f);

        // dividers
        for (int i = 1; i < n; ++i)
        {
            const float x = b.getX() + segW * (float) i;
            const float closeness = juce::jmin (std::abs ((float) i - pill.value), std::abs ((float) i - (pill.value + 1.0f)));
            g.setColour (juce::Colours::white.withAlpha (0.06f * juce::jlimit (0.0f, 1.0f, closeness * 2.0f) * alpha));
            g.fillRect (juce::Rectangle<float> (x, b.getY() + b.getHeight() * 0.28f, 1.0f, b.getHeight() * 0.44f));
        }

        if (hoverIdx >= 0 && hoverIdx != selected)
        {
            g.setColour (juce::Colours::white.withAlpha (0.05f * hoverAmt.value));
            g.fillRoundedRectangle (juce::Rectangle<float> (b.getX() + (float) hoverIdx * segW, b.getY(), segW, b.getHeight()).reduced (3.0f), r - 2.0f);
        }

        // sliding pill
        const auto p = juce::Rectangle<float> (b.getX() + pill.value * segW, b.getY(), segW, b.getHeight()).reduced (2.5f);
        const float pr = juce::jmin (p.getHeight() * 0.5f, r - 2.0f);
        g.setColour (colA.withAlpha (0.22f * alpha));
        g.fillRoundedRectangle (p.expanded (2.0f), pr + 2.0f);
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (p.translated (0.0f, 1.0f), pr);
        g.setGradientFill (juce::ColourGradient (colA.withMultipliedAlpha (alpha), p.getX(), p.getY(),
                                                 colB.withMultipliedAlpha (alpha), p.getRight(), p.getBottom(), false));
        g.fillRoundedRectangle (p, pr);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.30f), p.getX(), p.getY(),
                                                 juce::Colours::transparentWhite, p.getX(), p.getCentreY() + 2.0f, false));
        g.fillRoundedRectangle (p.reduced (1.0f), pr - 1.0f);

        g.setFont (font (fontSize, Weight::semibold, 0.01f));
        for (int i = 0; i < n; ++i)
        {
            const float onPill = juce::jlimit (0.0f, 1.0f, 1.0f - std::abs ((float) i - pill.value) * 1.6f);
            const auto base = juce::Colours::white.withAlpha (i == hoverIdx ? 0.92f : 0.58f);
            g.setColour (base.interpolatedWith (ink::onAccent(), onPill).withMultipliedAlpha (alpha));
            g.drawFittedText (items[i], juce::Rectangle<float> (b.getX() + (float) i * segW, b.getY(), segW, b.getHeight()).reduced (4.0f, 0.0f).toNearestInt(),
                              juce::Justification::centred, 1, 0.75f);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (isEnabled())
            attachment.setValueAsCompleteGesture ((float) indexAt (e.position.x));
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const int idx = indexAt (e.position.x);
        if (idx != hoverIdx) { hoverIdx = idx; hoverAmt.value = 0.0f; hoverAmt.target = 1.0f; wakeAnimation(); }
    }

    void mouseExit (const juce::MouseEvent&) override { hoverIdx = -1; repaint(); }

    int getSelected() const noexcept { return selected; }

protected:
    void setSelected (int s)
    {
        selected = s;
        pill.target = (float) s;
        wakeAnimation();
    }

private:
    int indexAt (float x) const
    {
        const int n = juce::jmax (1, items.size());
        return juce::jlimit (0, n - 1, (int) (x / (float) juce::jmax (1, getWidth()) * (float) n));
    }

    bool animate (float dt) override
    {
        const bool a = pill.step (dt, 520.0f, 38.0f);
        const bool b = hoverAmt.step (dt, 18.0f);
        repaint();
        return a || b;
    }

    juce::StringArray items;
    const LookAndFeel* themeSource = nullptr;
    juce::Colour colA { 0xff8fc9ff }, colB { 0xffb7a6ff };
    float fontSize = 13.0f;
    int selected = 0, hoverIdx = -1;
    Spring pill;
    Smoothed hoverAmt;
    juce::ParameterAttachment attachment;
};

#endif // JUCE_MODULE_AVAILABLE_juce_audio_processors

// Round power switch with a glowing ring.
class PowerSwitch : public juce::ToggleButton, private Animated
{
public:
    PowerSwitch() { setMouseCursor (juce::MouseCursor::PointingHandCursor); }

    void setPowerColour (juce::Colour c) { colour = c; repaint(); }

    void paintButton (juce::Graphics& g, bool isOver, bool isDown) override
    {
        const auto b = getLocalBounds().toFloat().reduced (3.0f);
        const float d = juce::jmin (b.getWidth(), b.getHeight()) * (isDown ? 0.95f : 1.0f);
        const auto circle = juce::Rectangle<float> (d, d).withCentre (b.getCentre());
        const float wanted = getToggleState() ? 1.0f : 0.0f;
        if (wanted != amount.target) { amount.target = wanted; wakeAnimation(); }
        const float on = amount.value;

        if (on > 0.01f)
        {
            g.setColour (colour.withAlpha (0.16f * on));
            g.fillEllipse (circle.expanded (5.0f * on));
            g.setColour (colour.withAlpha (0.22f * on));
            g.fillEllipse (circle.expanded (2.5f * on));
        }

        g.setColour (juce::Colours::black.withAlpha (0.4f));
        g.fillEllipse (circle.translated (0.0f, 1.5f));
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2b2d38).interpolatedWith (colour.darker (0.2f), on), circle.getX(), circle.getY(),
                                                 juce::Colour (0xff121319).interpolatedWith (colour.darker (0.9f), on), circle.getX(), circle.getBottom(), false));
        g.fillEllipse (circle);
        g.setColour (juce::Colours::white.withAlpha (0.10f + 0.10f * (isOver ? 1.0f : 0.0f)).interpolatedWith (colour, on * 0.8f));
        g.drawEllipse (circle.reduced (0.5f), 1.1f);

        const auto c = circle.getCentre();
        const float r = d * 0.23f;
        juce::Path arc;
        arc.addCentredArc (c.x, c.y, r, r, 0.0f, 0.72f, juce::MathConstants<float>::twoPi - 0.72f, true);
        arc.startNewSubPath (c.x, c.y - r * 1.25f);
        arc.lineTo (c.x, c.y - r * 0.15f);
        g.setColour (juce::Colours::white.withAlpha (0.45f + 0.55f * on));
        g.strokePath (arc, juce::PathStrokeType (juce::jmax (1.5f, d * 0.065f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

private:
    void parentHierarchyChanged() override { amount.snap (getToggleState() ? 1.0f : 0.0f); }

    bool animate (float dt) override
    {
        amount.target = getToggleState() ? 1.0f : 0.0f;
        const bool m = amount.step (dt, 14.0f);
        repaint();
        return m;
    }

    juce::Colour colour { 0xff8fc9ff };
    Smoothed amount;
};

} // namespace velvet::design
