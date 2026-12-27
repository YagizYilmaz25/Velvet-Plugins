#pragma once
// Velvet Hub – everything that is drawn rather than written: one solid mark per product on its icon, the Velvet
// ribbon, the button icons and the plain surfaces. Marks live in a 100 x 100 box around 0,0. No glow anywhere:
// shape, weight and one soft light from above do the work.
#include "HubStyle.h"

namespace hubui
{
//==============================================================================
// A mark is a few filled shapes. A second tone (alpha below 1) is used sparingly; holes are cut with even-odd filling.
struct Pen
{
    struct Shape { juce::Path p; float alpha; };
    std::vector<Shape> shapes;

    void fill (juce::Path p, float alpha = 1.0f) { p.setUsingNonZeroWinding (false); shapes.push_back ({ std::move (p), alpha }); }
    void line (const juce::Path& p, float width, float alpha = 1.0f) { juce::Path o; juce::PathStrokeType (width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded).createStrokedPath (o, p, {}, 4.0f); shapes.push_back ({ std::move (o), alpha }); }
    void dot (float x, float y, float r, float alpha = 1.0f) { juce::Path p; p.addEllipse (x - r, y - r, r * 2.0f, r * 2.0f); fill (p, alpha); }
    void box (float x, float y, float w, float h, float r, float alpha = 1.0f) { juce::Path p; p.addRoundedRectangle (x, y, w, h, r); fill (p, alpha); }
};

template <typename F> inline juce::Path curve (float x0, float x1, int n, F&& f)
{
    juce::Path p;
    for (int i = 0; i <= n; ++i) { const float k = (float) i / (float) n, x = x0 + (x1 - x0) * k, y = f (k); i == 0 ? p.startNewSubPath (x, y) : p.lineTo (x, y); }
    return p;
}

inline void drawGlyph (Pen& pen, const juce::String& id)
{
    constexpr float tau = juce::MathConstants<float>::twoPi, pi = juce::MathConstants<float>::pi;
    const auto ring = [] (juce::Path& p, float x, float y, float r) { p.addEllipse (x - r, y - r, r * 2.0f, r * 2.0f); };
    juce::Path p;

    if (id == "reverb")                    // a room inside a room
    {
        const auto frame = [&] (float r, float w, float c, float a) { juce::Path f; f.addRoundedRectangle (-r, -r, r * 2.0f, r * 2.0f, c); f.addRoundedRectangle (-r + w, -r + w, (r - w) * 2.0f, (r - w) * 2.0f, juce::jmax (1.0f, c - w * 0.7f)); pen.fill (f, a); };
        frame (42.0f, 6.5f, 13.0f, 0.36f); frame (28.5f, 6.5f, 9.0f, 0.64f); pen.box (-15.0f, -15.0f, 30.0f, 30.0f, 5.5f);
    }
    else if (id == "delay")                // a hit and its repeats
    {
        static const float r[] = { 18, 12.5f, 8.5f, 5.5f }, a[] = { 1.0f, 0.72f, 0.5f, 0.34f }; float x = -46.0f;
        for (int i = 0; i < 4; ++i) { pen.dot (x + r[i], 0.0f, r[i], a[i]); x += r[i] * 2.0f + 5.5f; }
    }
    else if (id == "chorus")               // the same voice twice, a little apart
    {
        const auto w = [&] (float dy, float dx) { return curve (-42.0f, 42.0f, 60, [=] (float k) { return dy + 14.0f * std::sin ((k + dx) * tau * 1.25f); }); };
        pen.line (w (13.0f, 0.10f), 8.5f, 0.42f); pen.line (w (-11.0f, 0.0f), 8.5f);
    }
    else if (id == "eq")                   // three faders
    {
        static const float y[] = { 14, -18, 4 };
        for (int i = 0; i < 3; ++i)
        {
            const float x = -30.0f + 30.0f * (float) i;
            pen.box (x - 3.0f, -42.0f, 6.0f, y[i] + 42.0f - 15.0f, 3.0f, 0.45f); pen.box (x - 3.0f, y[i] + 15.0f, 6.0f, 42.0f - y[i] - 15.0f, 3.0f, 0.45f);
            pen.dot (x, y[i], 11.0f);
        }
    }
    else if (id == "comp")                 // pressed together
    {
        pen.box (-38.0f, -4.5f, 76.0f, 9.0f, 4.5f);
        for (float s : { -1.0f, 1.0f }) { p.clear(); p.startNewSubPath (-21.0f, s * 39.0f); p.lineTo (21.0f, s * 39.0f); p.lineTo (0.0f, s * 14.5f); p.closeSubPath(); pen.fill (p.createPathWithRoundedCorners (5.0f), 0.62f); }
    }
    else if (id == "limit")                // nothing passes the ceiling
    {
        pen.box (-42.0f, -38.0f, 84.0f, 9.0f, 4.5f);
        static const float h[] = { 38, 63, 50, 63, 29 };
        for (int i = 0; i < 5; ++i) pen.box (-39.0f + 16.5f * (float) i, 40.0f - h[i], 12.0f, h[i], 4.5f, h[i] > 60.0f ? 0.92f : 0.5f);
    }
    else if (id == "rewind")               // sound that swells into the note
    {
        static const float h[] = { 5, 10, 17, 26 };
        for (int i = 0; i < 4; ++i) pen.box (-43.0f + 16.5f * (float) i, -h[i], 10.0f, h[i] * 2.0f, 5.0f, 0.34f + 0.16f * (float) i);
        pen.box (26.0f, -41.0f, 14.0f, 82.0f, 7.0f);
    }
    else if (id == "tune")                 // every note on its line
    {
        static const float y[] = { 26, 5, -28, -11 };
        for (int i = 0; i < 4; ++i) pen.box (-44.0f + 22.0f * (float) i, y[i] - 6.5f, 22.0f, 13.0f, 4.0f, i == 2 ? 1.0f : 0.66f);
    }
    else if (id == "vox")                  // a microphone
    {
        pen.box (-15.0f, -45.0f, 30.0f, 54.0f, 15.0f);
        p.addCentredArc (0.0f, -5.0f, 27.0f, 27.0f, 0.0f, pi * 0.5f, pi * 1.5f, true); pen.line (p, 6.5f, 0.62f);
        pen.box (-3.25f, 25.0f, 6.5f, 15.0f, 0.0f, 0.62f); pen.box (-17.0f, 36.0f, 34.0f, 6.5f, 3.25f, 0.62f);
    }
    else if (id == "halftime")             // half
    {
        p.addPieSegment (-40.0f, -40.0f, 80.0f, 80.0f, 0.0f, pi, 0.0f); pen.fill (p);
        p.clear(); p.addPieSegment (-40.0f, -40.0f, 80.0f, 80.0f, pi, tau, 0.0f); pen.fill (p, 0.36f);
    }
    else if (id == "sidechain")            // out of the way, then back
        for (int i = 0; i < 3; ++i)
        {
            const float x = -44.0f + 30.5f * (float) i; p.clear(); p.startNewSubPath (x, 32.0f); p.cubicTo (x + 5.0f, 2.0f, x + 12.0f, -26.0f, x + 26.5f, -29.0f); p.lineTo (x + 26.5f, 32.0f); p.closeSubPath();
            pen.fill (p.createPathWithRoundedCorners (3.0f), i == 0 ? 1.0f : i == 1 ? 0.7f : 0.45f);
        }
    else if (id == "layer")                // sheets on top of each other
        for (int i = 2; i >= 0; --i)
        {
            const float y = -17.0f + 17.0f * (float) i; p.clear(); p.startNewSubPath (0.0f, y - 22.0f); p.lineTo (43.0f, y); p.lineTo (0.0f, y + 22.0f); p.lineTo (-43.0f, y); p.closeSubPath();
            if (i > 0) { juce::Path c; c.startNewSubPath (-43.0f, y); c.lineTo (-31.0f, y - 6.0f); c.lineTo (0.0f, y + 10.0f); c.lineTo (31.0f, y - 6.0f); c.lineTo (43.0f, y); c.lineTo (0.0f, y + 22.0f); c.closeSubPath(); p = c; }
            pen.fill (p.createPathWithRoundedCorners (3.0f), i == 0 ? 1.0f : i == 1 ? 0.66f : 0.4f);
        }
    else if (id == "lofi")                 // a cassette
    {
        p.addRoundedRectangle (-44.0f, -30.0f, 88.0f, 60.0f, 9.0f); p.addRoundedRectangle (-32.0f, -17.0f, 64.0f, 25.0f, 12.5f);
        juce::Path foot; foot.startNewSubPath (-22.0f, 30.0f); foot.lineTo (-17.0f, 19.0f); foot.lineTo (17.0f, 19.0f); foot.lineTo (22.0f, 30.0f); foot.closeSubPath(); p.addPath (foot);
        pen.fill (p); pen.dot (-19.5f, -4.5f, 7.0f); pen.dot (19.5f, -4.5f, 7.0f);
    }
    else if (id == "piano")
    {
        for (int i = 0; i < 4; ++i)
        {
            const float x = -43.0f + 22.0f * (float) i; juce::Path key; key.addRoundedRectangle (x, -36.0f, 20.0f, 72.0f, 4.0f);
            const float cutL = i == 0 ? 0.0f : 6.0f, cutR = i == 3 ? 0.0f : 6.0f;   // room for the black keys
            juce::Path k; k.startNewSubPath (x + cutL, -36.0f); k.lineTo (x + 20.0f - cutR, -36.0f); k.lineTo (x + 20.0f - cutR, 6.0f); k.lineTo (x + 20.0f, 6.0f); k.lineTo (x + 20.0f, 36.0f); k.lineTo (x, 36.0f); k.lineTo (x, 6.0f); k.lineTo (x + cutL, 6.0f); k.closeSubPath();
            pen.fill (k.createPathWithRoundedCorners (2.2f));
        }
    }
    else if (id == "synth")                // a knob
    {
        ring (p, 0.0f, 3.0f, 25.0f); { juce::Path n; n.addRoundedRectangle (-3.2f, -18.0f, 6.4f, 17.0f, 3.2f); n.applyTransform (juce::AffineTransform::translation (0.0f, 0.0f).rotated (0.7f, 0.0f, 3.0f)); p.addPath (n); } pen.fill (p);
        for (int i = 0; i < 9; ++i) { const float a = -2.3f + 4.6f * (float) i / 8.0f; pen.dot (38.0f * std::sin (a), 3.0f - 38.0f * std::cos (a), 4.2f, i < 6 ? 1.0f : 0.4f); }
    }
    else if (id == "bass808")              // a hit that falls into a long, low tail
        pen.line (curve (-42.0f, 42.0f, 160, [&] (float k) { const float ph = 1.55f * std::pow (k, 0.62f); return -34.0f * std::exp (-0.95f * k) * std::sin (tau * ph); }), 10.0f);
    else if (id == "sampler")              // pads
        for (int i = 0; i < 9; ++i) pen.box (-41.0f + 29.0f * (float) (i % 3), -41.0f + 29.0f * (float) (i / 3), 24.0f, 24.0f, 6.0f, i == 0 || i == 4 || i == 5 || i == 6 ? 1.0f : 0.4f);
    else if (id == "amp")                  // a combo amplifier: handle, controls, grille
    {
        p.addRoundedRectangle (-45.0f, -29.0f, 90.0f, 68.0f, 10.0f); p.addRoundedRectangle (-36.0f, -7.0f, 72.0f, 37.0f, 5.0f);
        for (int i = 0; i < 5; ++i) ring (p, -31.0f + 11.5f * (float) i, -18.0f, 3.4f);
        ring (p, 31.0f, -18.0f, 3.4f); pen.fill (p);
        for (int i = 0; i < 4; ++i) pen.box (-30.0f, -1.8f + 7.8f * (float) i, 60.0f, 3.6f, 1.8f, 0.6f);
        p.clear(); p.startNewSubPath (-16.0f, -33.0f); p.quadraticTo (-15.0f, -41.0f, -8.0f, -41.0f); p.lineTo (8.0f, -41.0f); p.quadraticTo (15.0f, -41.0f, 16.0f, -33.0f); pen.line (p, 6.0f, 0.62f);
    }
    else if (id == "ampcaps")              // a stack of recordings, one on top
    {
        pen.box (-30.0f, -43.0f, 60.0f, 9.0f, 4.5f, 0.36f); pen.box (-37.0f, -29.0f, 74.0f, 9.0f, 4.5f, 0.6f);
        p.addRoundedRectangle (-45.0f, -14.0f, 90.0f, 54.0f, 9.0f);
        static const float h[] = { 7, 14, 20, 11, 17, 9, 5 };
        for (int i = 0; i < 7; ++i) p.addRoundedRectangle (-31.5f + 9.4f * (float) i, 13.0f - h[i], 6.0f, h[i] * 2.0f, 3.0f);
        pen.fill (p);
    }
    else if (id == "drive")                // a pedal: three knobs, a lamp and the plate you step on
    {
        p.addRoundedRectangle (-31.0f, -45.0f, 62.0f, 90.0f, 11.0f); for (int i = -1; i <= 1; ++i) ring (p, 17.5f * (float) i, -29.0f, 6.6f);
        p.addRoundedRectangle (-23.0f, -10.0f, 46.0f, 47.0f, 6.0f); pen.fill (p);
        pen.box (-17.5f, -4.5f, 35.0f, 36.0f, 3.5f, 0.6f);
        for (float x : { -39.0f, 33.0f }) pen.box (x, -20.0f, 6.0f, 15.0f, 2.5f, 0.6f);
    }
    else if (id == "ud")                   // an oud from the front, its pegbox bent back
    {
        const auto tilt = juce::AffineTransform::rotation (0.62f).translated (-2.0f, 1.0f);
        juce::Path b; b.startNewSubPath (-5.0f, -15.0f);
        b.cubicTo (-10.0f, -9.0f, -28.0f, 0.0f, -28.0f, 18.0f); b.cubicTo (-28.0f, 35.0f, -14.0f, 43.0f, 0.0f, 43.0f);
        b.cubicTo (14.0f, 43.0f, 28.0f, 35.0f, 28.0f, 18.0f); b.cubicTo (28.0f, 0.0f, 10.0f, -9.0f, 5.0f, -15.0f); b.lineTo (4.2f, -42.0f); b.lineTo (-4.2f, -42.0f); b.closeSubPath();
        ring (b, 0.0f, 11.0f, 8.6f); b.addRoundedRectangle (-10.0f, 28.0f, 20.0f, 4.4f, 2.2f); b.applyTransform (tilt); pen.fill (b);
        juce::Path s; ring (s, 0.0f, 11.0f, 4.0f); s.applyTransform (tilt); pen.fill (s);
        juce::Path pegs; pegs.startNewSubPath (0.5f, -44.0f); pegs.lineTo (15.0f, -52.0f); pegs.applyTransform (tilt); pen.line (pegs, 7.0f, 0.62f);
    }
    else if (id == "mixdoc")               // checked
    {
        ring (p, 0.0f, 0.0f, 41.0f); juce::Path t, o; t.startNewSubPath (-17.0f, 1.5f); t.lineTo (-5.0f, 14.0f); t.lineTo (18.0f, -12.5f);
        juce::PathStrokeType (8.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded).createStrokedPath (o, t, {}, 4.0f);
        p.addPath (o); p.setUsingNonZeroWinding (false); pen.fill (p);
    }
    else if (id == "drummer")              // a pattern
    {
        static const char* rows[] = { "x-xx", "-x-x", "x-x-" };
        for (int r = 0; r < 3; ++r) for (int c = 0; c < 4; ++c) pen.box (-43.0f + 22.7f * (float) c, -31.5f + 22.7f * (float) r, 18.0f, 18.0f, 5.0f, rows[r][c] == 'x' ? 1.0f : 0.32f);
    }
    else                                   // a product newer than this hub
        for (int i = 0; i < 5; ++i) { static const float h[] = { 16, 32, 42, 26, 12 }; pen.box (-40.0f + 17.5f * (float) i, -h[i], 10.0f, h[i] * 2.0f, 5.0f); }
}

// A product's colour, taken down to a finish: the hue stays, the shine goes.
inline juce::Colour finish (juce::Colour c, float s, float v) { return juce::Colour::fromHSV (c.getHue(), juce::jmin (s, c.getSaturation() * 0.8f), v, 1.0f); }

// Square with continuous corners.
inline juce::Path squircle (juce::Rectangle<float> r)
{
    juce::Path p; const auto c = r.getCentre(); const float a = r.getWidth() * 0.5f, b = r.getHeight() * 0.5f;
    for (int i = 0; i < 96; ++i)
    {
        const float t = juce::MathConstants<float>::twoPi * (float) i / 96.0f, x = std::cos (t), y = std::sin (t);
        const juce::Point<float> q { c.x + a * std::copysign (std::pow (std::abs (x), 0.38f), x), c.y + b * std::copysign (std::pow (std::abs (y), 0.38f), y) };
        i == 0 ? p.startNewSubPath (q) : p.lineTo (q);
    }
    p.closeSubPath(); return p;
}

// The product's icon: a matt, quietly coloured square lit from above, with its mark in solid ivory. size = its side.
inline void paintMark (juce::Graphics& g, const juce::String& id, juce::Point<float> centre, float size, juce::Colour hue, bool shadow = true)
{
    const auto r = juce::Rectangle<float> (size, size).withCentre (centre); const auto shape = squircle (r);
    if (shadow) juce::DropShadow (juce::Colours::black.withAlpha (0.34f), juce::jmax (4, juce::roundToInt (size * 0.16f)), { 0, juce::roundToInt (size * 0.06f) }).drawForPath (g, shape);
    g.setGradientFill (juce::ColourGradient (finish (hue, 0.34f, 0.47f), centre.x, r.getY(), finish (hue, 0.40f, 0.31f), centre.x, r.getBottom(), false)); g.fillPath (shape);
    {
        juce::Graphics::ScopedSaveState ss (g); g.reduceClipRegion (shape);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.22f), centre.x, r.getY(), juce::Colours::white.withAlpha (0.02f), centre.x, r.getY() + size * 0.5f, false));
        g.strokePath (shape, juce::PathStrokeType (juce::jmax (1.0f, size * 0.018f)));
    }
    Pen pen; drawGlyph (pen, id);
    const auto tr = juce::AffineTransform::scale (size * 0.0063f).translated (centre.x, centre.y);
    for (auto& k : pen.shapes)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfffcfaf6).withAlpha (k.alpha), centre.x, centre.y - size * 0.28f, juce::Colour (0xffdedad3).withAlpha (k.alpha), centre.x, centre.y + size * 0.28f, false));
        g.fillPath (k.p, tr);
    }
}

//==============================================================================
// The Velvet ribbon: a folded V. One side catches the light, the other falls away.
inline void paintRibbon (juce::Graphics& g, juce::Rectangle<float> r, float alpha = 1.0f)
{
    const float s = juce::jmin (r.getWidth(), r.getHeight()); const auto c = r.getCentre();
    const float w = s * 0.25f, top = c.y - s * 0.40f, bottom = c.y + s * 0.42f, half = s * 0.46f;
    juce::Path left, right;
    left.startNewSubPath (c.x - half, top); left.lineTo (c.x - half + w * 1.12f, top); left.lineTo (c.x + w * 0.56f, bottom); left.lineTo (c.x - w * 0.56f, bottom); left.closeSubPath();
    right.startNewSubPath (c.x + half, top); right.lineTo (c.x + half - w * 1.12f, top); right.lineTo (c.x - w * 0.56f, bottom); right.lineTo (c.x + w * 0.56f, bottom); right.closeSubPath();
    left = left.createPathWithRoundedCorners (s * 0.05f); right = right.createPathWithRoundedCorners (s * 0.05f);
    g.setGradientFill (juce::ColourGradient (col::gold.withMultipliedAlpha (alpha), c.x + half, top, juce::Colour (0xff8d6426).withMultipliedAlpha (alpha), c.x, bottom, false));
    g.fillPath (right);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfffff6e2).withMultipliedAlpha (alpha), c.x - half, top, col::gold.withMultipliedAlpha (alpha), c.x, bottom, false));
    g.fillPath (left);
}

// Line icons for buttons (drawn, 24-unit box).
enum class Icon { search, more, back, forward, get, update, check, cross, retry, book, folder };
inline void paintIcon (juce::Graphics& g, Icon i, juce::Rectangle<float> r, juce::Colour c, float weight = 1.8f)
{
    juce::Path p;
    const auto L = [&] (std::initializer_list<float> v) { auto it = v.begin(); p.startNewSubPath (it[0], it[1]); for (size_t k = 2; k + 1 < v.size(); k += 2) p.lineTo (it[k], it[k + 1]); };
    if (i == Icon::search)       { p.addEllipse (4.5f, 4.5f, 11.5f, 11.5f); L ({ 14.6f, 14.6f, 19.5f, 19.5f }); }
    else if (i == Icon::back)    L ({ 14.5f, 5.5f, 8.0f, 12.0f, 14.5f, 18.5f });
    else if (i == Icon::forward) L ({ 9.5f, 5.5f, 16.0f, 12.0f, 9.5f, 18.5f });
    else if (i == Icon::get)     { L ({ 12.0f, 5.0f, 12.0f, 17.5f }); L ({ 6.5f, 12.2f, 12.0f, 17.7f, 17.5f, 12.2f }); }
    else if (i == Icon::update)  { L ({ 12.0f, 19.0f, 12.0f, 6.5f }); L ({ 6.5f, 11.8f, 12.0f, 6.3f, 17.5f, 11.8f }); }
    else if (i == Icon::check)   L ({ 5.5f, 12.6f, 10.0f, 17.0f, 18.5f, 7.6f });
    else if (i == Icon::cross)   { L ({ 6.5f, 6.5f, 17.5f, 17.5f }); L ({ 17.5f, 6.5f, 6.5f, 17.5f }); }
    else if (i == Icon::retry)   { p.addCentredArc (12.0f, 12.0f, 6.8f, 6.8f, 0.0f, 0.9f, 6.1f, true); L ({ 18.4f, 4.6f, 18.0f, 8.6f, 14.0f, 8.4f }); }
    else if (i == Icon::book)    { L ({ 12.0f, 7.2f, 12.0f, 19.0f }); L ({ 12.0f, 7.2f, 9.5f, 5.8f, 4.0f, 5.6f, 4.0f, 17.4f, 9.5f, 17.6f, 12.0f, 19.0f, 14.5f, 17.6f, 20.0f, 17.4f, 20.0f, 5.6f, 14.5f, 5.8f, 12.0f, 7.2f }); }
    else if (i == Icon::folder)  L ({ 4.0f, 18.5f, 4.0f, 6.0f, 9.5f, 6.0f, 11.5f, 8.2f, 20.0f, 8.2f, 20.0f, 18.5f, 4.0f, 18.5f });
    const float k = juce::jmin (r.getWidth(), r.getHeight()) / 24.0f;
    const auto tr = juce::AffineTransform::scale (k).translated (r.getCentreX() - 12.0f * k, r.getCentreY() - 12.0f * k);
    g.setColour (c);
    if (i == Icon::more) { for (int d = -1; d <= 1; ++d) g.fillEllipse (juce::Rectangle<float> (3.4f * k, 3.4f * k).withCentre ({ r.getCentreX() + 6.4f * k * (float) d, r.getCentreY() })); return; }
    p.applyTransform (tr);
    g.strokePath (p, juce::PathStrokeType (weight * k, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

// Very fine noise over dark gradients: without it an 8-bit screen shows them as steps.
struct GrainImage
{
    GrainImage() : image (picture (juce::Image::ARGB, 256, 256, true))
    {
        juce::Random r (0x7e17e7); juce::Image::BitmapData d (image, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < 256; ++y) for (int x = 0; x < 256; ++x)
        { const float v = r.nextFloat() + r.nextFloat() - 1.0f; d.setPixelColour (x, y, (v > 0 ? juce::Colours::white : juce::Colours::black).withAlpha (std::abs (v) * (v > 0 ? 0.022f : 0.07f))); }
    }
    juce::Image image;
};
inline void grain (juce::Graphics& g, const juce::Path& shape)
{
    juce::SharedResourcePointer<GrainImage> gi;
    const float s = juce::jmax (0.5f, (float) g.getInternalContext().getPhysicalPixelScaleFactor());
    g.setFillType (juce::FillType (gi->image, juce::AffineTransform::scale (1.0f / s)));
    g.fillPath (shape);
}

// A plain graphite surface, a touch lighter at the top. lift 0..1: under the pointer.
inline void paintTile (juce::Graphics& g, juce::Rectangle<float> r, float corner, float lift = 0.0f)
{
    juce::Path shape; shape.addRoundedRectangle (r, corner);
    g.setGradientFill (juce::ColourGradient (col::tile.brighter (0.035f + 0.05f * lift), r.getCentreX(), r.getY(), col::tile.brighter (0.05f * lift), r.getCentreX(), r.getBottom(), false));
    g.fillPath (shape); grain (g, shape);
}
} // namespace hubui
