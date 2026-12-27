#pragma once
// Velvet Hub – the marks. Every product is one drawing made of light: thin round-ended lines that
// show what the product does to a sound. They are drawn, not pictures, so they stay sharp at any
// size, and `t` (seconds) moves them. Any value of t is a good still picture.

#include "HubStyle.h"

namespace hubui
{
// Collects the strokes of a drawing; paintGlyph then lays a real, blurred glow under them.
struct Pen
{
    struct Stroke { juce::Path p; float width, alpha; };   // width 0 = filled
    std::vector<Stroke> strokes;

    void line (const juce::Path& p, float width = 2.6f, float alpha = 1.0f) { strokes.push_back ({ p, width, alpha }); }
    void dot (float x, float y, float r, float alpha = 1.0f) { juce::Path p; p.addEllipse (x - r, y - r, r * 2.0f, r * 2.0f); strokes.push_back ({ p, 0.0f, alpha }); }
    void bar (float x, float y0, float y1, float width = 2.6f, float alpha = 1.0f) { juce::Path p; p.startNewSubPath (x, y0); p.lineTo (x, y1 + 0.01f); line (p, width, alpha); }

    void draw (juce::Graphics& g, const juce::AffineTransform& tr, float s, juce::Colour c, float minWidth) const
    {
        for (auto& k : strokes)
        {
            g.setColour (c.withMultipliedAlpha (juce::jlimit (0.0f, 1.0f, k.alpha)));
            if (k.width <= 0.0f) { g.fillPath (k.p, tr); continue; }
            auto q = k.p; q.applyTransform (tr);
            g.strokePath (q, juce::PathStrokeType (juce::jmax (minWidth, k.width * s), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }
};

// Three box passes, close to a Gaussian. Works on the premultiplied pixels of a small ARGB image.
inline void blur (juce::Image& im, int radius)
{
    const int w = im.getWidth(), h = im.getHeight();
    juce::Image::BitmapData d (im, juce::Image::BitmapData::readWrite);
    std::vector<juce::uint8> line ((size_t) juce::jmax (w, h) * 4);
    const auto pass = [&] (int count, int other, int step, int jump)
    {
        const int span = radius * 2 + 1;
        for (int o = 0; o < other; ++o)
        {
            auto* row = d.data + o * jump;
            for (int i = 0; i < count; ++i) for (int c = 0; c < 4; ++c) line[(size_t) (i * 4 + c)] = row[i * step + c];
            for (int c = 0; c < 4; ++c)
            {
                int sum = 0; const auto px = [&] (int i) { return i < 0 || i >= count ? 0 : (int) line[(size_t) (i * 4 + c)]; };
                for (int i = -radius; i <= radius; ++i) sum += px (i);
                for (int i = 0; i < count; ++i) { row[i * step + c] = (juce::uint8) (sum / span); sum += px (i + radius + 1) - px (i - radius); }
            }
        }
    };
    for (int k = 0; k < 3; ++k) { pass (w, h, d.pixelStride, d.lineStride); pass (h, w, d.lineStride, d.pixelStride); }
}

template <typename F> inline juce::Path curve (float x0, float x1, int n, F&& f)
{
    juce::Path p;
    for (int i = 0; i <= n; ++i)
    {
        const float k = (float) i / (float) n, x = mix (x0, x1, k), y = f (k);
        i == 0 ? p.startNewSubPath (x, y) : p.lineTo (x, y);
    }
    return p;
}

inline void drawGlyph (Pen& pen, const juce::String& id, float t)
{
    constexpr float tau = juce::MathConstants<float>::twoPi, pi = juce::MathConstants<float>::pi;
    const auto frac = [] (float v) { return v - std::floor (v); };
    juce::Path p;

    if (id == "reverb")                    // rings spreading over a surface
    {
        for (int i = 0; i < 6; ++i)
        {
            const float k = frac (((float) i + 0.55f) / 6.0f + t * 0.10f), r = 5.0f + 45.0f * k;
            p.clear(); p.addEllipse (-r, -r * 0.42f + 4.0f, r * 2.0f, r * 0.84f);
            pen.line (p, 2.3f, std::pow (1.0f - k, 1.15f) * ramp (k, 0.0f, 0.10f));
        }
        const float b = std::abs (std::sin (t * 0.9f + 0.9f));
        pen.dot (0.0f, 4.0f - 30.0f * b, 3.2f);
    }
    else if (id == "delay")                // one hit and its repeats
    {
        for (int i = 0; i < 7; ++i)
        {
            const float d = std::pow (0.72f, (float) i), pulse = std::exp (-6.0f * frac (t * 0.5f - (float) i * 0.09f)) * (t > 0.0f ? 0.22f : 0.0f);
            const float h = 36.0f * d * (1.0f + pulse);
            pen.bar (-42.0f + 14.0f * (float) i, -h, h, 3.4f, juce::jmin (1.0f, 0.12f + 0.88f * std::pow (0.76f, (float) i) + pulse));
        }
    }
    else if (id == "chorus")               // the same voice three times, never quite together
    {
        for (int k = 2; k >= 0; --k)
            pen.line (curve (-46.0f, 46.0f, 72, [&] (float x) { return std::sin (x * tau * 1.5f + (float) k * (0.75f + 0.25f * std::sin (t * 0.8f)) + t * 1.2f) * 19.0f * std::sin (x * pi) + (float) (k - 1) * 3.0f; }),
                      2.4f, k == 0 ? 1.0f : k == 1 ? 0.5f : 0.25f);
    }
    else if (id == "eq")
    {
        const float a = 22.0f + 5.0f * std::sin (t * 1.4f), b = 15.0f + 4.0f * std::sin (t * 1.1f + 1.0f);
        const auto f = [&] (float x) { return 2.0f - a * std::exp (-std::pow ((x - 0.34f) * 7.5f, 2.0f)) + b * std::exp (-std::pow ((x - 0.70f) * 9.0f, 2.0f)) + 34.0f * std::pow (juce::jmax (0.0f, 1.0f - x * 9.0f), 2.0f); };
        p.startNewSubPath (-46.0f, 2.0f); p.lineTo (46.0f, 2.0f); pen.line (p, 1.4f, 0.22f);
        pen.line (curve (-46.0f, 46.0f, 90, f), 2.8f);
        pen.dot (mix (-46.0f, 46.0f, 0.34f), f (0.34f), 4.6f);
        pen.dot (mix (-46.0f, 46.0f, 0.70f), f (0.70f), 4.6f);
    }
    else if (id == "comp")                 // the knee: what goes in, what comes out
    {
        const auto knee = [] (float x) { const float d = x - 0.52f; return x < 0.36f ? x : x > 0.68f ? 0.52f + d * 0.22f : x - 0.78f * std::pow (x - 0.36f, 2.0f) / 0.64f; };
        p.startNewSubPath (-36.0f, 36.0f); p.lineTo (36.0f, -36.0f); pen.line (p, 1.4f, 0.24f);
        pen.line (curve (-36.0f, 36.0f, 60, [&] (float x) { return 36.0f - 72.0f * knee (x); }), 2.9f);
        const float x = 0.62f + 0.24f * std::sin (t * 1.7f);
        pen.bar (mix (-36.0f, 36.0f, x), 36.0f - 72.0f * x, 36.0f - 72.0f * knee (x), 1.4f, 0.45f);
        pen.dot (mix (-36.0f, 36.0f, x), 36.0f - 72.0f * knee (x), 4.6f);
    }
    else if (id == "limit")                // peaks meeting a ceiling
    {
        const auto w = [&] (float x) { return 27.0f - 64.0f * std::pow (std::abs (std::sin (x * pi * 3.0f)), 0.8f) * (0.93f + 0.07f * std::sin (t * 3.0f + x * 6.0f)); };
        pen.line (curve (-42.0f, 42.0f, 150, [&] (float x) { return juce::jmin (-21.0f, w (x)); }), 1.5f, 0.30f);
        pen.line (curve (-42.0f, 42.0f, 150, [&] (float x) { return juce::jmax (-13.0f, w (x)); }), 2.6f);
        p.startNewSubPath (-46.0f, -21.0f); p.lineTo (46.0f, -21.0f); pen.line (p, 2.6f);
    }
    else if (id == "rewind")               // sound growing towards the note
    {
        for (int i = 0; i < 12; ++i)
        {
            const float x = (float) i / 11.0f, h = 3.0f + 27.0f * x * x * (1.0f + (t > 0.0f ? 0.14f * std::sin (t * 4.0f - x * 7.0f) : 0.0f));
            pen.bar (-44.0f + 66.0f * x, -h, h, 2.4f, 0.16f + 0.62f * x);
        }
        pen.bar (34.0f, -38.0f, 38.0f, 4.2f);
    }
    else if (id == "tune")                 // a wandering voice settling on its notes
    {
        static const float notes[] = { 16.0f, 0.0f, -18.0f, -6.0f };
        pen.line (curve (-46.0f, 46.0f, 110, [&] (float x)
        {
            const float u = juce::jlimit (0.0f, 3.0f, x * 4.0f - 0.5f); const int i = juce::jmin (2, (int) u);
            const float s = u - (float) i, sm = s * s * (3.0f - 2.0f * s);
            return mix (notes[i], notes[i + 1], sm) + 5.0f * std::sin (x * 34.0f + t * 3.0f);
        }), 1.7f, 0.42f);
        for (int i = 0; i < 4; ++i) { p.clear(); p.startNewSubPath (-43.0f + 23.0f * (float) i, notes[i]); p.lineTo (-26.0f + 23.0f * (float) i, notes[i]); pen.line (p, 4.4f); }
    }
    else if (id == "vox")                  // a voice
    {
        static const float h[] = { 5, 11, 20, 13, 28, 38, 24, 33, 17, 25, 12, 7 };
        for (int i = 0; i < 12; ++i)
        {
            const float k = h[i] * (1.0f + (t > 0.0f ? 0.28f * std::sin (t * 5.0f + (float) i * 1.9f) : 0.0f)) * 0.92f;
            pen.bar (-41.0f + 7.45f * (float) i, -k, k, 3.2f, 0.45f + 0.55f * h[i] / 38.0f);
        }
    }
    else if (id == "halftime")             // time stretching out
        pen.line (curve (-46.0f, 46.0f, 200, [&] (float x) { const float ph = 7.5f * (1.0f - std::pow (1.0f - x, 2.4f)); return 25.0f * std::sin (tau * ph * 0.93f - t * 1.6f) * ramp (x, -0.35f, 0.25f); }), 2.6f);
    else if (id == "sidechain")            // the pump
    {
        const auto duck = [] (float ph) { return 1.0f - std::pow (juce::jmin (1.0f, ph * 1.35f), 0.55f); };
        pen.line (curve (-46.0f, 46.0f, 240, [&] (float x) { const float ph = frac (x * 3.0f + t * 0.45f); const float edge = ph > 0.955f ? (ph - 0.955f) / 0.045f : 0.0f; return mix (duck (ph), 1.0f, edge) * 46.0f - 23.0f; }), 2.8f);
        p.startNewSubPath (-46.0f, 33.0f); p.lineTo (46.0f, 33.0f); pen.line (p, 1.4f, 0.22f);
    }
    else if (id == "layer")                // one melody, sung in thirds
    {
        for (int k = 3; k >= 0; --k)
            pen.line (curve (-46.0f, 46.0f, 72, [&] (float x) { return 24.0f - 15.5f * (float) k - 9.0f * std::sin (x * 4.6f + 0.4f + t * 0.9f + (float) k * 0.05f) - 4.0f * std::sin (x * 9.0f + t * 0.6f); }),
                      k == 0 ? 3.2f : 2.3f, k == 0 ? 1.0f : 0.72f - 0.18f * (float) k);
    }
    else if (id == "lofi")                 // a cassette
    {
        p.addRoundedRectangle (-44.0f, -28.0f, 88.0f, 56.0f, 8.0f); pen.line (p, 2.4f);
        for (int side = -1; side <= 1; side += 2)
        {
            const float cx = 19.0f * (float) side;
            p.clear(); p.addEllipse (cx - 10.0f, -13.0f, 20.0f, 20.0f); pen.line (p, 2.2f);
            for (int k = 0; k < 3; ++k)
            {
                const float a = t * 1.8f + tau * (float) k / 3.0f + 0.5f;
                p.clear(); p.startNewSubPath (cx + 3.2f * std::cos (a), -3.0f + 3.2f * std::sin (a)); p.lineTo (cx + 6.0f * std::cos (a), -3.0f + 6.0f * std::sin (a)); pen.line (p, 2.0f, 0.9f);
            }
        }
        p.clear(); p.startNewSubPath (-9.0f, -13.0f); p.lineTo (9.0f, -13.0f); pen.line (p, 1.6f, 0.45f);
        p.clear(); p.startNewSubPath (-24.0f, 28.0f); p.lineTo (-19.0f, 16.0f); p.lineTo (19.0f, 16.0f); p.lineTo (24.0f, 28.0f); pen.line (p, 1.8f, 0.55f);
    }
    else if (id == "piano")
    {
        const float x0 = -44.0f, w = 88.0f / 7.0f;
        p.addRoundedRectangle (x0, -28.0f, 88.0f, 56.0f, 5.0f); pen.line (p, 2.4f);
        const int press = t > 0.0f ? (int) (t * 3.0f) % 7 : -1;
        for (int i = 1; i < 7; ++i) pen.bar (x0 + w * (float) i, i == 3 ? -28.0f : 7.0f, 28.0f, 1.8f, 0.6f);
        for (int i = 1; i < 7; ++i) if (i != 3) { p.clear(); p.addRoundedRectangle (x0 + w * (float) i - 3.7f, -28.0f, 7.4f, 34.0f, 1.6f); pen.line (p, 1.8f); }
        if (press >= 0) { static const int walk[] = { 0, 2, 4, 6, 4, 2, 1 }; pen.dot (x0 + w * ((float) walk[press] + 0.5f), 18.0f, 2.5f, 1.0f - frac (t * 3.0f) * 0.7f); }
        else pen.dot (x0 + w * 2.5f, 18.0f, 2.5f);
    }
    else if (id == "synth")                // a wavetable: one wave turning into another
    {
        for (int k = 6; k >= 0; --k)
        {
            const float m = (float) k / 6.0f, morph = 0.5f + 0.5f * std::sin (m * 2.6f + t * 0.7f);
            pen.line (curve (-38.0f + 9.0f * m - 4.0f, 30.0f + 9.0f * m, 64, [&] (float x)
            {
                const float env = std::pow (juce::jmax (0.0f, std::sin (x * pi)), 1.4f);
                const float a = std::sin (x * tau * 2.0f), b = std::sin (x * tau * 3.0f + 1.0f) * 0.55f + std::sin (x * tau * 5.0f) * 0.35f;
                return 25.0f - 50.0f * m * 0.98f - env * 13.0f * mix (a, b, morph);
            }), k == 0 ? 2.8f : 2.0f, k == 0 ? 1.0f : 0.78f - 0.62f * m);
        }
    }
    else if (id == "bass808")              // a kick that falls into a long, low tail
        pen.line (curve (-46.0f, 46.0f, 200, [&] (float x) { const float ph = 3.4f * (1.0f - std::exp (-x * 3.0f)) + 0.6f * x; return -34.0f * std::exp (-1.5f * x) * std::sin (tau * ph + (t > 0.0f ? std::sin (t * 2.0f) * 0.5f : 0.0f)) * ramp (x, -0.02f, 0.03f); }), 3.8f);
    else if (id == "sampler")              // a loop cut into slices
    {
        const int lit = t > 0.0f ? (int) (t * 2.2f) % 4 : 0;
        static const float h[] = { 27, 20, 12, 7, 17, 11, 7, 4, 24, 18, 13, 6, 15, 22, 10, 5 };
        for (int i = 0; i < 16; ++i)
        {
            const int slice = i / 4; const float x = -45.0f + 5.2f * (float) i + 4.0f * (float) slice;
            pen.bar (x, -h[i], h[i], 2.7f, slice == lit ? 1.0f : 0.40f);
        }
        const float x0 = -48.0f + 24.8f * (float) lit; p.startNewSubPath (x0 + 2.0f, 37.0f); p.lineTo (x0 + 19.5f, 37.0f); pen.line (p, 2.6f);
    }
    else if (id == "amp")                  // a cabinet
    {
        p.addRoundedRectangle (-38.0f, -40.0f, 76.0f, 80.0f, 9.0f); pen.line (p, 2.5f);
        p.clear(); p.startNewSubPath (-38.0f, -21.0f); p.lineTo (38.0f, -21.0f); pen.line (p, 1.7f, 0.5f);
        for (int i = 0; i < 4; ++i) pen.dot (-24.0f + 11.0f * (float) i, -30.5f, 2.3f, 0.9f);
        pen.dot (25.0f, -30.5f, 2.6f, t > 0.0f ? 0.6f + 0.4f * std::sin (t * 3.0f) : 1.0f);
        const float beat = t > 0.0f ? 1.2f * std::exp (-5.0f * frac (t * 1.6f)) : 0.0f;
        for (float r : { 24.0f, 15.5f, 5.5f }) { const float q = r + beat; p.clear(); p.addEllipse (-q, 9.5f - q, q * 2.0f, q * 2.0f); pen.line (p, r > 20.0f ? 2.3f : 2.0f, r > 20.0f ? 1.0f : r > 10.0f ? 0.45f : 0.9f); }
    }
    else if (id == "drive")                // a pedal
    {
        p.addRoundedRectangle (-27.0f, -42.0f, 54.0f, 84.0f, 9.0f); pen.line (p, 2.5f);
        for (int side = -1; side <= 1; side += 2)
        {
            const float cx = 12.0f * (float) side, a = -2.2f + (float) (side + 1) * 1.1f + 0.5f * std::sin (t * 1.3f + (float) side);
            p.clear(); p.addEllipse (cx - 7.6f, -31.6f, 15.2f, 15.2f); pen.line (p, 2.1f);
            p.clear(); p.startNewSubPath (cx, -24.0f); p.lineTo (cx + 4.8f * std::sin (a), -24.0f - 4.8f * std::cos (a)); pen.line (p, 2.0f);
        }
        pen.dot (0.0f, -3.0f, 2.5f, t > 0.0f ? 0.65f + 0.35f * std::sin (t * 6.0f) : 1.0f);
        p.clear(); p.addEllipse (-9.5f, 13.0f, 19.0f, 19.0f); pen.line (p, 2.3f);
        p.clear(); p.addEllipse (-4.5f, 18.0f, 9.0f, 9.0f); pen.line (p, 1.6f, 0.45f);
    }
    else if (id == "ud")                   // an oud seen from the front: pear body, rosette, short neck, pegbox bent back
    {
        const auto tilt = juce::AffineTransform::rotation (0.62f);
        juce::Path body; body.startNewSubPath (-4.0f, -17.0f);
        body.cubicTo (-9.0f, -11.0f, -26.0f, 0.0f, -26.0f, 18.0f); body.cubicTo (-26.0f, 34.0f, -13.0f, 42.0f, 0.0f, 42.0f);
        body.cubicTo (13.0f, 42.0f, 26.0f, 34.0f, 26.0f, 18.0f); body.cubicTo (26.0f, 0.0f, 9.0f, -11.0f, 4.0f, -17.0f);
        body.lineTo (3.2f, -39.0f); body.lineTo (-3.2f, -39.0f); body.closeSubPath();
        body.applyTransform (tilt); pen.line (body, 2.5f);
        juce::Path rose; rose.addEllipse (-7.6f, 4.4f, 15.2f, 15.2f); rose.applyTransform (tilt); pen.line (rose, 1.9f);
        juce::Path star; star.addStar ({ 0.0f, 12.0f }, 6, 1.6f, 4.8f, t * 0.4f); star.applyTransform (tilt); pen.line (star, 1.1f, 0.7f);
        juce::Path pegs; pegs.startNewSubPath (0.0f, -40.0f); pegs.lineTo (13.0f, -49.0f); pegs.applyTransform (tilt); pen.line (pegs, 4.0f);
        juce::Path bridge; bridge.startNewSubPath (-8.0f, 31.0f); bridge.lineTo (8.0f, 31.0f); bridge.applyTransform (tilt); pen.line (bridge, 2.4f);
        for (int i = -1; i <= 1; ++i)
        {
            juce::Path str; const float wob = t > 0.0f ? 0.9f * std::sin (t * 22.0f + (float) i) * std::exp (-1.4f * frac (t * 0.45f + 0.3f * (float) i)) : 0.0f;
            str.startNewSubPath ((float) i * 1.4f, -37.0f); str.quadraticTo ((float) i * 2.6f + wob * 2.0f, -3.0f, (float) i * 3.8f, 31.0f);
            str.applyTransform (tilt); pen.line (str, 0.9f, 0.5f);
        }
    }
    else if (id == "mixdoc")               // a score, and a tick
    {
        const float a0 = -2.35f, a1 = 2.35f, v = 0.74f + (t > 0.0f ? 0.10f * std::sin (t * 1.6f) : 0.0f);
        p.addCentredArc (0.0f, 3.0f, 38.0f, 38.0f, 0.0f, a0, a1, true); pen.line (p, 3.0f, 0.22f);
        p.clear(); p.addCentredArc (0.0f, 3.0f, 38.0f, 38.0f, 0.0f, a0, mix (a0, a1, v), true); pen.line (p, 3.8f);
        p.clear(); p.startNewSubPath (-13.0f, 4.0f); p.lineTo (-3.5f, 13.5f); p.lineTo (15.0f, -8.0f); pen.line (p, 3.6f);
    }
    else if (id == "drummer")              // a pattern
    {
        static const char* rows[] = { "x-x-x-xx", "--x---x-", "x--x-x--" };
        const int step = t > 0.0f ? (int) (t * 6.0f) % 8 : 0;
        for (int r = 0; r < 3; ++r)
            for (int c = 0; c < 8; ++c)
            {
                const bool on = rows[r][c] == 'x', now = c == step;
                pen.dot (-40.6f + 11.6f * (float) c, -21.0f + 21.0f * (float) r, on ? (now ? 5.0f : 4.1f) : 2.0f, on ? (now ? 1.0f : 0.78f) : (now ? 0.5f : 0.24f));
            }
    }
    else                                   // a product newer than this hub
        pen.line (curve (-44.0f, 44.0f, 90, [&] (float x) { return 24.0f * std::sin (x * tau * 2.0f + t) * std::sin (x * pi); }), 2.8f);
}

inline void paintGlyph (juce::Graphics& g, const juce::String& id, juce::Point<float> centre, float size, juce::Colour hue, float t, float light = 1.0f)
{
    Pen pen; drawGlyph (pen, id, t);
    // the glow, drawn small and blurred: soft at every size and cheap enough for every frame
    constexpr int n = 84; constexpr float span = 1.75f;
    const float s = (float) n / (size * span);
    const auto toSmall = juce::AffineTransform::scale (size / 100.0f * s).translated (n * 0.5f, n * 0.5f);
    juce::Image near1 (juce::Image::ARGB, n, n, true, juce::SoftwareImageType());
    { juce::Graphics ig (near1); pen.draw (ig, toSmall, size / 100.0f * s, hue, 1.1f); }
    juce::Image wide = near1.createCopy();
    blur (near1, 1); blur (wide, 4);
    const auto back = juce::AffineTransform::translation (-n * 0.5f, -n * 0.5f).scaled (1.0f / s).translated (centre.x, centre.y);
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.setOpacity (0.85f * light); g.drawImageTransformed (wide, back);
        g.setOpacity (0.40f * light); g.drawImageTransformed (near1, back);
    }
    pen.draw (g, juce::AffineTransform::scale (size / 100.0f).translated (centre.x, centre.y), size / 100.0f, hue.interpolatedWith (juce::Colours::white, 0.45f), 1.1f);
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

// A dark tile lit from inside by the product's colour. glow 0..1
inline void paintTile (juce::Graphics& g, juce::Rectangle<float> r, float corner, juce::Colour hue, float glow, juce::Point<float> light, float reach)
{
    juce::Path shape; shape.addRoundedRectangle (r, corner);
    g.setColour (col::tile); g.fillPath (shape);
    juce::ColourGradient gr (hue.withAlpha (0.20f * glow), light.x, light.y, hue.withAlpha (0.0f), light.x + reach, light.y, true);
    gr.addColour (0.35, hue.withAlpha (0.105f * glow)); gr.addColour (0.68, hue.withAlpha (0.028f * glow));
    g.setGradientFill (gr); g.fillPath (shape);
    grain (g, shape);
}
} // namespace hubui
