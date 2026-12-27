#pragma once
// Velvet Hub – visual components (product cards, sidebar, buttons, procedural product art).

#include "HubModel.h"
#include "../../Shared/VelvetDesign.h"

namespace hubui
{
const juce::Colour bgTop (0xff17212a), bgBottom (0xff0b0f13), accentA (0xfff2b544), accentB (0xff6fd0ff);

inline velvet::design::Palette palette()
{
    velvet::design::Palette p;
    p.bgTop = bgTop; p.bgBottom = bgBottom; p.panel = juce::Colour (0xff111820);
    p.knobTop = juce::Colour (0xff35404c); p.knobBottom = juce::Colour (0xff10151b);
    p.accent = accentA; p.accent2 = accentB;
    return p;
}

inline void paintBackground (juce::Graphics& g, juce::Rectangle<float> b)
{
    velvet::design::renderBackdrop (g, b, palette());   // the hub caches it itself
}

//==============================================================================
struct AccentButton : juce::Button
{
    explicit AccentButton (const juce::String& t) : juce::Button (t) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    juce::Colour colour = accentA;
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        const float a = isEnabled() ? 1.0f : 0.3f;
        g.setGradientFill (juce::ColourGradient (colour.brighter (over ? 0.25f : 0.1f).withMultipliedAlpha (a), r.getX(), r.getY(),
                                                 colour.darker (down ? 0.4f : 0.15f).withMultipliedAlpha (a), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        g.setColour (juce::Colour (0xff111111).withAlpha (a));
        g.setFont (juce::FontOptions (13.5f, juce::Font::bold));
        g.drawText (getButtonText(), r, juce::Justification::centred);
    }
};

struct GhostButton : juce::Button
{
    explicit GhostButton (const juce::String& t) : juce::Button (t) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        const float a = isEnabled() ? 1.0f : 0.35f;
        g.setColour (juce::Colours::white.withAlpha ((down ? 0.12f : over ? 0.08f : 0.04f) * a));
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        g.setColour (juce::Colours::white.withAlpha (0.16f * a));
        g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.85f * a));
        g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
        g.drawText (getButtonText(), r, juce::Justification::centred);
    }
};

struct SideButton : juce::Button
{
    explicit SideButton (const juce::String& t) : juce::Button (t) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    bool selectedFlag = false; int badge = 0;
    void setSelected (bool s) { if (s != selectedFlag) { selectedFlag = s; repaint(); } }
    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        auto r = getLocalBounds().toFloat().reduced (2.0f, 1.0f);
        if (selectedFlag || over)
        {
            g.setColour (selectedFlag ? accentA.withAlpha (0.16f) : juce::Colours::white.withAlpha (0.05f));
            g.fillRoundedRectangle (r, 9.0f);
        }
        if (selectedFlag) { g.setColour (accentA); g.fillRoundedRectangle (r.withWidth (3.5f).reduced (0.0f, 8.0f), 2.0f); }
        g.setColour (juce::Colours::white.withAlpha (selectedFlag ? 0.95f : 0.7f));
        g.setFont (juce::FontOptions (14.0f, selectedFlag ? juce::Font::bold : juce::Font::plain));
        g.drawText (getButtonText(), r.withTrimmedLeft (16.0f), juce::Justification::centredLeft);
        if (badge > 0)
        {
            auto bb = juce::Rectangle<float> (26.0f, 20.0f).withCentre ({ r.getRight() - 22.0f, r.getCentreY() });
            g.setColour (accentB);
            g.fillRoundedRectangle (bb, 10.0f);
            g.setColour (juce::Colour (0xff0b1015));
            g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
            g.drawText (juce::String (badge), bb, juce::Justification::centred);
        }
    }
};

//==============================================================================
// Simple procedural artwork per product (no copyrighted imagery).
inline void drawArt (juce::Graphics& g, const juce::String& id, juce::Rectangle<float> r, juce::Colour c)
{
    const auto cx = r.getCentreX(), cy = r.getCentreY();
    const float s = juce::jmin (r.getWidth(), r.getHeight());
    const auto ink = juce::Colours::white.withAlpha (0.9f);
    auto stroke = [&] (const juce::Path& p, float w, juce::Colour col) { g.setColour (col); g.strokePath (p, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); };

    if (id == "reverb")
    {
        for (int i = 0; i < 5; ++i)
        {
            juce::Path p; const float rr = s * (0.1f + 0.08f * (float) i);
            p.addCentredArc (cx, cy, rr, rr, 0.0f, -2.2f, 2.2f, true);
            stroke (p, 3.0f, ink.withAlpha (0.9f - 0.15f * (float) i));
        }
        g.setColour (ink); g.fillEllipse (juce::Rectangle<float> (10, 10).withCentre ({ cx, cy }));
    }
    else if (id == "lofi")
    {
        // cassette: shell, window with two reels, tape between them
        auto body = juce::Rectangle<float> (s * 0.78f, s * 0.5f).withCentre ({ cx, cy });
        stroke ([&] { juce::Path p; p.addRoundedRectangle (body, s * 0.06f); return p; }(), 2.5f, ink);
        auto win = juce::Rectangle<float> (s * 0.5f, s * 0.16f).withCentre ({ cx, cy - s * 0.04f });
        stroke ([&] { juce::Path p; p.addRoundedRectangle (win, s * 0.08f); return p; }(), 2.0f, ink.withAlpha (0.8f));
        for (int k = -1; k <= 1; k += 2)
        {
            const juce::Point<float> c (cx + (float) k * s * 0.16f, cy - s * 0.04f);
            g.setColour (ink); g.fillEllipse (juce::Rectangle<float> (s * 0.11f, s * 0.11f).withCentre (c));
        }
        juce::Path base; base.startNewSubPath (cx - s * 0.22f, body.getBottom()); base.lineTo (cx - s * 0.17f, body.getBottom() - s * 0.1f);
        base.lineTo (cx + s * 0.17f, body.getBottom() - s * 0.1f); base.lineTo (cx + s * 0.22f, body.getBottom());
        stroke (base, 2.0f, ink.withAlpha (0.7f));
    }
    else if (id == "comp")
    {
        // transfer curve with a knee (input -> output) and a gain-reduction bar
        juce::Path d; d.startNewSubPath (cx - s * 0.34f, cy + s * 0.3f); d.lineTo (cx + s * 0.22f, cy - s * 0.26f);
        stroke (d, 2.0f, ink.withAlpha (0.25f));
        juce::Path c; c.startNewSubPath (cx - s * 0.34f, cy + s * 0.3f); c.lineTo (cx - s * 0.06f, cy + s * 0.02f);
        c.quadraticTo (cx + s * 0.02f, cy - s * 0.06f, cx + s * 0.22f, cy - s * 0.1f);
        stroke (c, 3.5f, ink);
        g.setColour (ink.withAlpha (0.3f)); g.fillRoundedRectangle (juce::Rectangle<float> (s * 0.08f, s * 0.6f).withCentre ({ cx + s * 0.36f, cy }), 3.0f);
        g.setColour (ink); g.fillRoundedRectangle (juce::Rectangle<float> (s * 0.08f, s * 0.24f).withPosition (cx + s * 0.32f, cy - s * 0.3f), 3.0f);
    }
    else if (id == "limit")
    {
        // a loud waveform flattened under a ceiling line, with a LUFS bar
        juce::Path w;
        for (int i = 0; i <= 48; ++i)
        {
            const float t = (float) i / 48.0f, x = cx - s * 0.36f + s * 0.6f * t;
            const float a = std::min (s * 0.24f, s * 0.34f * std::abs (std::sin (t * 23.0f)) * (0.6f + 0.4f * std::sin (t * 5.0f + 1.0f)));
            if (i == 0) w.startNewSubPath (x, cy - a); else w.lineTo (x, cy - a);
            w.lineTo (x, cy + a);
        }
        stroke (w, 1.6f, ink.withAlpha (0.85f));
        juce::Path c; c.startNewSubPath (cx - s * 0.4f, cy - s * 0.26f); c.lineTo (cx + s * 0.28f, cy - s * 0.26f);
        stroke (c, 2.5f, ink);
        g.setColour (ink.withAlpha (0.3f)); g.fillRoundedRectangle (juce::Rectangle<float> (s * 0.08f, s * 0.6f).withCentre ({ cx + s * 0.38f, cy }), 3.0f);
        g.setColour (ink); g.fillRoundedRectangle (juce::Rectangle<float> (s * 0.08f, s * 0.42f).withPosition (cx + s * 0.34f, cy - s * 0.12f), 3.0f);
    }
    else if (id == "rewind")
    {
        // reverb arcs growing towards the note (a bar on the right), with a rewind mark
        for (int i = 0; i < 5; ++i)
        {
            juce::Path p; const float rr = s * (0.1f + 0.07f * (float) i);
            p.addCentredArc (cx + s * 0.12f, cy, rr, rr, 0.0f, -juce::MathConstants<float>::pi - 0.9f, -juce::MathConstants<float>::pi + 0.9f, true);
            stroke (p, 3.0f, ink.withAlpha (0.25f + 0.15f * (float) (4 - i)));
        }
        g.setColour (ink); g.fillRoundedRectangle (juce::Rectangle<float> (5.0f, s * 0.42f).withCentre ({ cx + s * 0.18f, cy }), 2.5f);
        for (int k = 0; k < 2; ++k)
        {
            juce::Path t; const float x = cx - s * 0.36f + (float) k * s * 0.1f;
            t.addTriangle (x, cy + s * 0.26f, x + s * 0.1f, cy + s * 0.2f, x + s * 0.1f, cy + s * 0.32f);
            g.setColour (ink.withAlpha (0.8f)); g.fillPath (t);
        }
    }
    else if (id == "bass808")
    {
        // 808 note: a sine that slides down into a long, fat tail, with a speaker cone behind
        for (int i = 0; i < 3; ++i)
        {
            const float rr = s * (0.16f + 0.1f * (float) i);
            g.setColour (ink.withAlpha (0.12f + 0.08f * (float) (2 - i)));
            g.drawEllipse (juce::Rectangle<float> (rr * 2.0f, rr * 2.0f).withCentre ({ cx, cy }), 2.0f);
        }
        g.setColour (ink); g.fillEllipse (juce::Rectangle<float> (s * 0.12f, s * 0.12f).withCentre ({ cx, cy }));
        juce::Path w;
        for (int i = 0; i <= 80; ++i)
        {
            const float t = (float) i / 80.0f;
            const float x = cx - s * 0.4f + s * 0.8f * t;
            const float cyc = 2.0f + 9.0f * t;                    // pitch drop: cycles stretch out
            const float env = std::exp (-2.2f * t);
            const float y = cy + s * 0.22f * env * std::sin (cyc * t * 6.2832f);
            i == 0 ? w.startNewSubPath (x, y) : w.lineTo (x, y);
        }
        stroke (w, 2.6f, ink);
    }
    else if (id == "vox")
    {
        // microphone with a vocal waveform running through the chain
        auto cap = juce::Rectangle<float> (s * 0.2f, s * 0.36f).withCentre ({ cx, cy - s * 0.08f });
        g.setColour (ink); g.fillRoundedRectangle (cap, s * 0.1f);
        juce::Path u; u.addCentredArc (cx, cap.getBottom() - s * 0.1f, s * 0.17f, s * 0.17f, 0.0f, juce::MathConstants<float>::pi * 0.5f, juce::MathConstants<float>::pi * 1.5f, true);
        stroke (u, 2.5f, ink);
        juce::Path st; st.startNewSubPath (cx, cap.getBottom() + s * 0.07f); st.lineTo (cx, cy + s * 0.3f);
        stroke (st, 2.5f, ink);
        for (int side = -1; side <= 1; side += 2)
        {
            juce::Path w;
            for (int i = 0; i <= 40; ++i)
            {
                const float t = (float) i / 40.0f, x = cx + (float) side * s * (0.22f + 0.4f * t);
                const float y = cy - s * 0.08f + s * 0.12f * std::sin (t * 14.0f) * (1.0f - t);
                i == 0 ? w.startNewSubPath (x, y) : w.lineTo (x, y);
            }
            stroke (w, 2.0f, ink.withAlpha (0.7f));
        }
    }
    else if (id == "tune")
    {
        // a wobbly sung line snapping onto note steps
        juce::Path sung, steps;
        const float x0 = r.getX() + r.getWidth() * 0.12f, x1 = r.getX() + r.getWidth() * 0.88f;
        const float lv[4] = { 0.18f, 0.02f, -0.16f, -0.04f };
        for (int i = 0; i <= 60; ++i)
        {
            const float t = (float) i / 60.0f, x = x0 + (x1 - x0) * t;
            const int seg = juce::jmin (3, (int) (t * 4.0f));
            const float y = cy + s * lv[seg] + s * 0.05f * std::sin (t * 40.0f);
            i == 0 ? sung.startNewSubPath (x, y) : sung.lineTo (x, y);
        }
        stroke (sung, 2.0f, ink.withAlpha (0.45f));
        for (int k = 0; k < 4; ++k)
        {
            const float xa = x0 + (x1 - x0) * (float) k / 4.0f, xb = x0 + (x1 - x0) * (float) (k + 1) / 4.0f, y = cy + s * lv[k];
            k == 0 ? steps.startNewSubPath (xa, y) : steps.lineTo (xa, y);
            steps.lineTo (xb, y);
        }
        stroke (steps, 3.5f, ink);
    }
    else if (id == "eq")
    {
        juce::Path p;
        for (int i = 0; i <= 80; ++i)
        {
            const float t = (float) i / 80.0f, x = r.getX() + r.getWidth() * (0.1f + 0.8f * t);
            const float y = cy - s * 0.22f * std::exp (-std::pow ((t - 0.3f) * 7.0f, 2.0f)) + s * 0.16f * std::exp (-std::pow ((t - 0.72f) * 9.0f, 2.0f));
            i == 0 ? p.startNewSubPath (x, y) : p.lineTo (x, y);
        }
        stroke (p, 3.5f, ink);
        for (float t : { 0.3f, 0.72f }) { const float x = r.getX() + r.getWidth() * (0.1f + 0.8f * t); g.setColour (ink); g.fillEllipse (juce::Rectangle<float> (12, 12).withCentre ({ x, t < 0.5f ? cy - s * 0.22f : cy + s * 0.16f })); }
    }
    else if (id == "delay")
    {
        for (int i = 0; i < 6; ++i)
        {
            const float d = s * 0.22f * std::pow (0.78f, (float) i);
            g.setColour (ink.withAlpha (0.95f * std::pow (0.75f, (float) i)));
            g.fillEllipse (juce::Rectangle<float> (d, d).withCentre ({ r.getX() + r.getWidth() * (0.2f + 0.13f * (float) i), cy }));
        }
    }
    else if (id == "chorus")
    {
        for (int k = 0; k < 3; ++k)
        {
            juce::Path p;
            for (int i = 0; i <= 80; ++i)
            {
                const float t = (float) i / 80.0f, x = r.getX() + r.getWidth() * (0.1f + 0.8f * t);
                const float y = cy + s * 0.18f * std::sin (t * 12.0f + (float) k * 0.7f);
                i == 0 ? p.startNewSubPath (x, y) : p.lineTo (x, y);
            }
            stroke (p, 2.5f, ink.withAlpha (0.9f - 0.25f * (float) k));
        }
    }
    else if (id == "sidechain")
    {
        juce::Path p;
        for (int i = 0; i <= 120; ++i)
        {
            const float t = (float) i / 120.0f, x = r.getX() + r.getWidth() * (0.1f + 0.8f * t);
            const float ph = std::fmod (t * 4.0f, 1.0f);
            const float y = cy + s * 0.2f - s * 0.4f * (1.0f - std::exp (-ph * 6.0f));
            i == 0 ? p.startNewSubPath (x, y) : p.lineTo (x, y);
        }
        stroke (p, 3.0f, ink);
    }
    else if (id == "halftime")
    {
        juce::Path full; full.addCentredArc (cx, cy, s * 0.3f, s * 0.3f, 0.0f, 0.0f, juce::MathConstants<float>::twoPi, true);
        stroke (full, 2.0f, ink.withAlpha (0.35f));
        juce::Path half; half.addPieSegment (juce::Rectangle<float> (s * 0.6f, s * 0.6f).withCentre ({ cx, cy }), 0.0f, juce::MathConstants<float>::pi, 0.0f);
        g.setColour (ink); g.fillPath (half);
    }
    else if (id == "layer")
    {
        for (int i = 0; i < 4; ++i)
        {
            auto rr = juce::Rectangle<float> (s * (0.7f - 0.1f * (float) i), s * 0.1f).withCentre ({ cx, cy + s * 0.2f - s * 0.14f * (float) i });
            g.setColour (ink.withAlpha (0.35f + 0.18f * (float) i));
            g.fillRoundedRectangle (rr, s * 0.05f);
        }
    }
    else if (id == "sampler")
    {
        juce::Random rnd (7);
        const int n = 34;
        for (int i = 0; i < n; ++i)
        {
            const float t = (float) i / (float) (n - 1);
            const float h = s * (0.08f + 0.5f * std::abs (std::sin (t * 9.0f)) * std::exp (-t * 1.4f) + 0.06f * rnd.nextFloat());
            g.setColour (ink.withAlpha (i % 9 == 0 ? 1.0f : 0.75f));
            g.fillRoundedRectangle (juce::Rectangle<float> (3.0f, h).withCentre ({ r.getX() + r.getWidth() * (0.12f + 0.76f * t), cy }), 1.5f);
        }
    }
    else if (id == "piano")
    {
        auto kb = juce::Rectangle<float> (s * 1.2f, s * 0.5f).withCentre ({ cx, cy });
        const int nw = 10; const float w = kb.getWidth() / nw;
        for (int i = 0; i < nw; ++i) { g.setColour (juce::Colours::white.withAlpha (0.95f)); g.fillRoundedRectangle (kb.getX() + w * (float) i + 1.0f, kb.getY(), w - 2.0f, kb.getHeight(), 3.0f); }
        for (int i = 0; i < nw - 1; ++i) { if (i % 7 == 2 || i % 7 == 6) continue; g.setColour (juce::Colour (0xff141414)); g.fillRoundedRectangle (kb.getX() + w * ((float) i + 0.68f), kb.getY(), w * 0.64f, kb.getHeight() * 0.6f, 2.0f); }
    }
    else if (id == "synth")
    {
        // a raw saw on the left that turns into a resonant, filtered wave on the right
        juce::Path p;
        const int n = 160;
        for (int i = 0; i <= n; ++i)
        {
            const float t = (float) i / (float) n, x = r.getX() + r.getWidth() * (0.08f + 0.84f * t);
            const float ph = std::fmod (t * 5.0f, 1.0f);
            const float saw = 1.0f - 2.0f * ph;
            const float smooth = std::sin (t * 5.0f * juce::MathConstants<float>::twoPi) * 0.8f
                               + 0.25f * std::sin (t * 20.0f * juce::MathConstants<float>::twoPi) * std::exp (-ph * 3.0f);
            const float mixT = juce::jlimit (0.0f, 1.0f, (t - 0.25f) * 2.0f);
            const float y = cy - s * 0.2f * (saw * (1.0f - mixT) + smooth * mixT);
            i == 0 ? p.startNewSubPath (x, y) : p.lineTo (x, y);
        }
        stroke (p, 3.0f, ink);
        for (int k = 0; k < 4; ++k)
        {
            const auto dot = juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ r.getX() + r.getWidth() * (0.38f + 0.08f * (float) k), cy + s * 0.34f });
            g.setColour (ink.withAlpha (0.45f + 0.15f * (float) k));
            g.fillEllipse (dot);
        }
    }
    else if (id == "drive")
    {
        auto body = juce::Rectangle<float> (s * 0.42f, s * 0.62f).withCentre ({ cx, cy });
        g.setColour (juce::Colours::black.withAlpha (0.3f)); g.fillRoundedRectangle (body.translated (0, 3), 8.0f);
        g.setColour (ink); g.fillRoundedRectangle (body, 8.0f);
        for (int k = 0; k < 3; ++k) { g.setColour (c.darker (0.6f)); g.fillEllipse (juce::Rectangle<float> (s * 0.09f, s * 0.09f).withCentre ({ body.getX() + body.getWidth() * (0.22f + 0.28f * (float) k), body.getY() + s * 0.1f })); }
        g.setColour (juce::Colour (0xffff4a3d)); g.fillEllipse (juce::Rectangle<float> (6, 6).withCentre ({ cx, body.getCentreY() + s * 0.02f }));
        g.setColour (c.darker (0.5f)); g.fillEllipse (juce::Rectangle<float> (s * 0.14f, s * 0.14f).withCentre ({ cx, body.getBottom() - s * 0.12f }));
    }
    else if (id == "mixdoc")
    {
        // spectrum bars with a target line and a tick
        const int nb = 12;
        for (int k = 0; k < nb; ++k)
        {
            const float t = (float) k / (nb - 1);
            const float h = s * (0.18f + 0.38f * std::exp (-std::pow ((t - 0.25f) * 3.0f, 2.0f)) + 0.12f * std::sin (k * 1.7f) * 0.5f + 0.06f);
            g.setColour (ink.withAlpha (0.55f + 0.4f * t));
            g.fillRoundedRectangle (juce::Rectangle<float> (s * 0.05f, h).withPosition (cx - s * 0.62f + k * s * 0.085f, cy + s * 0.3f - h), 2.0f);
        }
        juce::Path tgt; tgt.startNewSubPath (cx - s * 0.64f, cy - s * 0.02f); tgt.quadraticTo (cx - s * 0.3f, cy - s * 0.32f, cx + s * 0.4f, cy + s * 0.12f);
        stroke (tgt, 2.5f, juce::Colour (0xfff2b544));
        auto ring = juce::Rectangle<float> (s * 0.34f, s * 0.34f).withCentre ({ cx + s * 0.62f, cy - s * 0.12f });
        g.setColour (ink); g.fillEllipse (ring);
        juce::Path tick; tick.startNewSubPath (ring.getX() + ring.getWidth() * 0.27f, ring.getCentreY()); tick.lineTo (ring.getX() + ring.getWidth() * 0.45f, ring.getBottom() - ring.getHeight() * 0.28f); tick.lineTo (ring.getRight() - ring.getWidth() * 0.24f, ring.getY() + ring.getHeight() * 0.3f);
        stroke (tick, 3.0f, c.darker (0.8f));
    }
    else if (id == "drummer")
    {
        // bass drum front + two sticks + a row of hits
        auto drum = juce::Rectangle<float> (s * 0.55f, s * 0.55f).withCentre ({ cx - s * 0.25f, cy + s * 0.02f });
        g.setColour (juce::Colours::black.withAlpha (0.3f)); g.fillEllipse (drum.translated (0, 3));
        g.setColour (ink); g.fillEllipse (drum);
        g.setColour (c.darker (0.6f)); g.drawEllipse (drum.reduced (s * 0.05f), 3.0f);
        g.fillEllipse (juce::Rectangle<float> (s * 0.12f, s * 0.12f).withCentre (drum.getCentre()));
        for (int k = 0; k < 8; ++k)
        {
            const float h = s * (k % 4 == 0 ? 0.42f : k % 2 == 0 ? 0.28f : 0.16f);
            g.setColour (ink.withAlpha (k % 4 == 0 ? 1.0f : 0.7f));
            g.fillRoundedRectangle (juce::Rectangle<float> (s * 0.045f, h).withCentre ({ cx + s * 0.12f + k * s * 0.085f, cy }), 2.0f);
        }
    }
    else if (id == "amp")
    {
        auto body = juce::Rectangle<float> (s * 1.1f, s * 0.66f).withCentre ({ cx, cy });
        g.setColour (juce::Colours::black.withAlpha (0.3f)); g.fillRoundedRectangle (body.translated (0, 3), 8.0f);
        g.setColour (juce::Colour (0xff1a1a1a)); g.fillRoundedRectangle (body, 8.0f);
        auto panel = body.removeFromTop (body.getHeight() * 0.28f).reduced (6.0f, 5.0f);
        g.setColour (ink.withAlpha (0.9f)); g.fillRoundedRectangle (panel, 3.0f);
        for (int k = 0; k < 6; ++k) { g.setColour (juce::Colour (0xff222222)); g.fillEllipse (juce::Rectangle<float> (panel.getHeight() * 0.6f, panel.getHeight() * 0.6f).withCentre ({ panel.getX() + panel.getWidth() * (0.12f + 0.15f * (float) k), panel.getCentreY() })); }
        auto grille = body.reduced (8.0f, 6.0f);
        g.setColour (c.withAlpha (0.55f)); g.fillRoundedRectangle (grille, 4.0f);
        g.setColour (juce::Colours::black.withAlpha (0.25f));
        for (float x = grille.getX() + 4.0f; x < grille.getRight(); x += 5.0f) g.drawVerticalLine ((int) x, grille.getY(), grille.getBottom());
    }
    else if (id == "ud")
    {
        // oud: round bowl, rose (sound hole), short neck and the pegbox bent back
        auto bowl = juce::Rectangle<float> (s * 0.78f, s * 0.78f).withCentre ({ cx - s * 0.18f, cy + s * 0.04f });
        g.setColour (juce::Colours::black.withAlpha (0.25f)); g.fillEllipse (bowl.translated (0, 3));
        g.setColour (ink.withAlpha (0.92f)); g.fillEllipse (bowl);
        g.setColour (c.darker (0.6f)); g.fillEllipse (bowl.withSizeKeepingCentre (s * 0.16f, s * 0.16f).translated (s * 0.06f, -s * 0.05f));
        juce::Path neck; neck.startNewSubPath (bowl.getCentreX() + s * 0.3f, bowl.getCentreY() - s * 0.1f);
        neck.lineTo (bowl.getCentreX() + s * 0.72f, bowl.getCentreY() - s * 0.3f);
        stroke (neck, s * 0.09f, ink.withAlpha (0.92f));
        juce::Path box; box.startNewSubPath (bowl.getCentreX() + s * 0.72f, bowl.getCentreY() - s * 0.3f);
        box.lineTo (bowl.getCentreX() + s * 0.8f, bowl.getCentreY() - s * 0.12f);
        stroke (box, s * 0.07f, ink.withAlpha (0.92f));
        for (int k = 0; k < 4; ++k)
        {
            juce::Path str; str.startNewSubPath (bowl.getCentreX() - s * 0.12f, bowl.getCentreY() + s * 0.12f + (float) k * 2.0f - 3.0f);
            str.lineTo (bowl.getCentreX() + s * 0.72f, bowl.getCentreY() - s * 0.3f + (float) k * 1.2f - 2.0f);
            stroke (str, 0.8f, juce::Colours::black.withAlpha (0.35f));
        }
    }
    else
    {
        // a product added later by the manifest: a simple wave mark
        juce::Path w;
        for (int i = 0; i <= 60; ++i)
        {
            const float t = (float) i / 60.0f, x = r.getX() + r.getWidth() * t;
            const float y = cy - std::sin (t * juce::MathConstants<float>::twoPi * 2.0f) * s * 0.25f * (1.0f - std::abs (t - 0.5f));
            if (i == 0) w.startNewSubPath (x, y); else w.lineTo (x, y);
        }
        stroke (w, 3.0f, ink);
    }
}

//==============================================================================
// One product card, built to stay light:
//  - the art header (gradients, clipped corners, drawn shapes: the expensive part) is rendered once into a
//    small image and only copied afterwards; it is redrawn only when the card's size, colour or screen scale changes,
//  - the bottom status text / progress bar is its own small component, so a download only repaints that strip,
//  - the card repaints only when something it shows really changed.
class ProductCard : public juce::Component
{
public:
    std::function<void()> onAction, onMenu;

    ProductCard()
    {
        status.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (status);
        addAndMakeVisible (action);
        addAndMakeVisible (more);
        action.onClick = [this] { if (onAction) onAction(); };
        more.onClick = [this] { if (onMenu) onMenu(); };
        setMouseCursor (juce::MouseCursor::NormalCursor);
    }

    void setProduct (const hub::Product& prod)
    {
        p = prod;
        using S = hub::Product::State;
        juce::String text; bool primary = true;
        switch (p.state)
        {
            case S::queued:       text = juce::String::fromUTF8 ("Sırada  -  iptal"); primary = false; break;
            case S::downloading:  text = juce::String::fromUTF8 ("İndiriliyor"); primary = false; break;
            case S::installing:   text = "Kuruluyor..."; primary = false; break;
            case S::uninstalling: text = juce::String::fromUTF8 ("Kaldırılıyor..."); primary = false; break;
            case S::failed:       text = "Tekrar dene"; break;
            case S::idle:
            default:
                if (! p.isInstalled()) text = "Kur";
                else if (p.updateAvailable()) text = juce::String::fromUTF8 ("Güncelle");
                else { text = "Kurulu"; primary = false; }
        }
        action.setButtonText (text);   // repaints only if the text changed
        const auto col = p.updateAvailable() ? accentB : accentA;
        if (action.colour != col || action.ghost == primary) { action.colour = col; action.ghost = ! primary; action.repaint(); }
        action.setEnabled (p.state != S::downloading && p.state != S::installing && p.state != S::uninstalling);

        // redraw only the layers whose content really changed
        const auto fk = faceKey();
        if (fk != lastFaceKey) { lastFaceKey = fk; repaint(); }
        const auto sk = statusKey();
        if (sk != lastStatusKey) { lastStatusKey = sk; status.repaint(); }
    }

    // called by the hub's timer while something downloads: repaints the progress bar only when it moved
    void tickProgress()
    {
        if (p.state != hub::Product::State::downloading) return;
        const auto sk = statusKey();
        if (sk != lastStatusKey) { lastStatusKey = sk; status.repaint(); }
    }

    // a card hidden by the sidebar filter gives its cached image back
    void visibilityChanged() override { if (! isVisible()) artCache = {}; }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat().reduced (1.0f);
        const juce::Colour c (p.colour);
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (b.translated (0.0f, 4.0f), 16.0f);
        g.setColour (juce::Colour (0xff141b22));
        g.fillRoundedRectangle (b, 16.0f);

        // art header, from the cache
        auto art = b.withHeight (112.0f);
        if (g.clipRegionIntersects (art.getSmallestIntegerContainer()))
        {
            const float scale = (float) g.getInternalContext().getPhysicalPixelScaleFactor();
            const int iw = (int) std::ceil (art.getWidth() * scale), ih = (int) std::ceil (art.getHeight() * scale);
            if (! artCache.isValid() || artCache.getWidth() != iw || artCache.getHeight() != ih || artCacheId != p.id || artCacheColour != p.colour)
            {
                artCache = juce::Image (juce::Image::ARGB, juce::jmax (1, iw), juce::jmax (1, ih), true);
                juce::Graphics ig (artCache);
                ig.addTransform (juce::AffineTransform::translation (-art.getX(), -art.getY()).scaled (scale));
                paintArtHeader (ig, art, c);
                artCacheId = p.id; artCacheColour = p.colour;
            }
            g.drawImageTransformed (artCache, juce::AffineTransform::scale (1.0f / scale).translated (art.getX(), art.getY()));
        }

        if (p.isInstalled())
        {
            auto pill = juce::Rectangle<float> (p.updateAvailable() ? 92.0f : 70.0f, 22.0f).withPosition (art.getRight() - (p.updateAvailable() ? 102.0f : 80.0f), art.getY() + 10.0f);
            g.setColour (juce::Colours::black.withAlpha (0.45f)); g.fillRoundedRectangle (pill, 11.0f);
            g.setColour (p.updateAvailable() ? accentB : juce::Colour (0xff7ee2a8));
            g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
            g.drawText (p.updateAvailable() ? juce::String::fromUTF8 ("GÜNCELLEME") : "KURULU", pill, juce::Justification::centred);
        }
        auto body = b.withTrimmedTop (122.0f).reduced (18.0f, 0.0f);
        g.setColour (juce::Colours::white);
        g.setFont (juce::FontOptions (18.0f, juce::Font::bold));
        g.drawText (p.name, body.removeFromTop (24.0f), juce::Justification::centredLeft);
        g.setFont (juce::FontOptions (11.5f));
        g.setColour (c.brighter (0.3f).withAlpha (0.9f));
        g.drawText (metaLine(), body.removeFromTop (18.0f), juce::Justification::centredLeft);
        body.removeFromTop (4.0f);
        g.setColour (juce::Colours::white.withAlpha (0.6f));
        g.setFont (juce::FontOptions (12.5f));
        // "Eski adı X." in front, unless the description already says it
        const bool saysOld = p.tagline.containsIgnoreCase (juce::String::fromUTF8 ("eski adı")) || p.tagline.containsIgnoreCase (p.formerName);
        const auto tag = p.formerName.isNotEmpty() && ! saysOld ? juce::String::fromUTF8 ("Eski adı ") + p.formerName + ". " + p.tagline : p.tagline;
        g.drawFittedText (tag, body.removeFromTop (36.0f).toNearestInt(), juce::Justification::topLeft, 2, 1.0f);
    }

    void resized() override
    {
        auto row = getLocalBounds().removeFromBottom (54).reduced (16, 11);
        more.setBounds (row.removeFromRight (32));
        row.removeFromRight (6);
        action.setBounds (row.removeFromRight (juce::jmin (128, row.getWidth() / 2)));

        // same rectangle the old single-layer paint used, plus room above it for the "% / Kuruluyor" label
        auto b = getLocalBounds().toFloat().reduced (1.0f);
        auto r = b.removeFromBottom (54.0f).reduced (18.0f, 12.0f);
        r.removeFromRight ((float) action.getWidth() + (float) more.getWidth() + 8.0f);
        statusRect = r;
        status.setBounds (r.withTop (r.getCentreY() - 20.0f).getSmallestIntegerContainer());
    }

private:
    juce::String faceKey() const
    {
        juce::String k;
        k << p.id << "|" << p.name << "|" << p.formerName << "|" << p.category << "|" << p.tagline << "|" << (int) p.colour << "|" << p.displaySize() << "|" << p.latest
          << "|" << (p.isInstalled() ? 1 : 0) << (p.updateAvailable() ? 1 : 0);
        return k;
    }
    juce::String statusKey() const
    {
        using S = hub::Product::State;
        juce::String k;
        k << (int) p.state << "|" << p.message << "|" << p.installed << "|" << p.latest << "|" << (p.updateAvailable() ? 1 : 0);
        if (p.state == S::downloading) k << "|" << juce::roundToInt (p.progress->load() * 200.0f);   // 0.5 % steps
        return k;
    }

    //==========================================================================
    static void paintArtHeader (juce::Graphics& g, juce::Rectangle<float> art, juce::Colour c, const juce::String& id)
    {
        juce::Path clip; clip.addRoundedRectangle (art.getX(), art.getY(), art.getWidth(), art.getHeight(), 16.0f, 16.0f, true, true, false, false);
        g.reduceClipRegion (clip);
        g.setGradientFill (juce::ColourGradient (c.withMultipliedSaturation (0.9f).darker (0.15f), art.getX(), art.getY(), c.darker (1.4f), art.getRight(), art.getBottom(), false));
        g.fillRect (art);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.18f), art.getRight() - 40.0f, art.getY(), juce::Colours::transparentWhite, art.getRight() - 200.0f, art.getBottom(), true));
        g.fillRect (art);
        drawArt (g, id, art.reduced (20.0f, 14.0f), c);
    }
    void paintArtHeader (juce::Graphics& g, juce::Rectangle<float> art, juce::Colour c) const { paintArtHeader (g, art, c, p.id); }

    juce::String metaLine() const
    {
        juce::String meta = p.category == juce::String::fromUTF8 ("Enstrüman") ? juce::String::fromUTF8 ("ENSTRÜMAN") : p.category == "Gitar" ? juce::String::fromUTF8 ("GİTAR")
                          : p.category == juce::String::fromUTF8 ("Araç") ? juce::String::fromUTF8 ("ARAÇ") : p.category.toUpperCase();
        if (p.displaySize() > 0) meta << "   " << hub::formatSize (p.displaySize());
        if (p.latest.isNotEmpty()) meta << "   v" << p.latest;
        return meta;
    }

    struct StatusRow : juce::Component
    {
        explicit StatusRow (ProductCard& o) : owner (o) {}
        ProductCard& owner;
        void paint (juce::Graphics& g) override
        {
            const auto& p = owner.p;
            g.setOrigin (-getPosition());   // draw in card coordinates
            auto row = owner.statusRect;
            using S = hub::Product::State;
            if (p.state == S::downloading || p.state == S::installing)
            {
                const float prog = p.state == S::installing ? 1.0f : p.progress->load();
                auto bar = row.withSizeKeepingCentre (row.getWidth() - 8.0f, 6.0f).withX (row.getX());
                g.setColour (juce::Colours::white.withAlpha (0.08f)); g.fillRoundedRectangle (bar, 3.0f);
                g.setColour (juce::Colour (p.colour)); g.fillRoundedRectangle (bar.withWidth (juce::jmax (6.0f, bar.getWidth() * prog)), 3.0f);
                g.setColour (juce::Colours::white.withAlpha (0.55f));
                g.setFont (juce::FontOptions (11.0f));
                g.drawText (p.state == S::installing ? juce::String ("Kuruluyor") : juce::String (juce::roundToInt (prog * 100.0f)) + " %", bar.translated (0.0f, -14.0f).withHeight (12.0f), juce::Justification::centredLeft);
            }
            else
            {
                juce::String st; juce::Colour col = juce::Colours::white.withAlpha (0.45f);
                if (p.state == S::failed) { st = p.message; col = juce::Colour (0xffff8a80); }
                else if (p.updateAvailable()) st = p.installed == "?" ? juce::String (juce::String::fromUTF8 ("Yeni sürüm: ")) + p.latest : p.installed + "  >  " + p.latest;
                else if (p.isInstalled()) st = juce::String::fromUTF8 ("Sürüm ") + (p.installed == "?" ? juce::String ("bilinmiyor") : p.installed);
                else st = juce::String::fromUTF8 ("Ücretsiz");
                g.setColour (col);
                g.setFont (juce::FontOptions (12.0f));
                g.drawFittedText (st, row.toNearestInt(), juce::Justification::centredLeft, 2, 0.9f);
            }
        }
    };

    struct ActionButton : juce::Button
    {
        ActionButton() : juce::Button ("action") { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        juce::Colour colour = accentA; bool ghost = false;
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            auto r = getLocalBounds().toFloat().reduced (1.0f);
            if (ghost)
            {
                g.setColour (juce::Colours::white.withAlpha (over ? 0.1f : 0.05f)); g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
                g.setColour (juce::Colours::white.withAlpha (0.18f)); g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f);
                g.setColour (juce::Colours::white.withAlpha (0.8f));
            }
            else
            {
                g.setGradientFill (juce::ColourGradient (colour.brighter (over ? 0.25f : 0.1f), r.getX(), r.getY(), colour.darker (down ? 0.4f : 0.15f), r.getX(), r.getBottom(), false));
                g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
                g.setColour (juce::Colour (0xff111111));
            }
            g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
            g.drawText (getButtonText(), r, juce::Justification::centred);
        }
    };
    struct MoreButton : juce::Button
    {
        MoreButton() : juce::Button ("more") { setMouseCursor (juce::MouseCursor::PointingHandCursor); setTooltip (juce::String::fromUTF8 ("Diğer seçenekler")); }
        void paintButton (juce::Graphics& g, bool over, bool) override
        {
            auto r = getLocalBounds().toFloat().reduced (1.0f);
            g.setColour (juce::Colours::white.withAlpha (over ? 0.12f : 0.05f)); g.fillEllipse (r);
            g.setColour (juce::Colours::white.withAlpha (0.8f));
            for (int i = -1; i <= 1; ++i) g.fillEllipse (juce::Rectangle<float> (3.5f, 3.5f).withCentre ({ r.getCentreX() + 6.0f * (float) i, r.getCentreY() }));
        }
    };

    hub::Product p;
    juce::Rectangle<float> statusRect;
    juce::String lastFaceKey, lastStatusKey;
    juce::Image artCache;
    juce::String artCacheId;
    juce::uint32 artCacheColour = 0;
    StatusRow status { *this };
    ActionButton action;
    MoreButton more;
};
} // namespace hubui
