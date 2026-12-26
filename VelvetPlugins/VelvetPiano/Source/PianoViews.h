#pragma once

// Velvet Sedef (formerly Velvet Piano) – mode cards and the animated 88-key keyboard

#include "PluginProcessor.h"
#include "UI.h"

namespace pv
{

inline juce::Colour modeColour (int mode)
{
    static const juce::uint32 c[4] = { 0xffe3c48d, 0xffd9935a, 0xffe8a7b5, 0xff8fd3c1 };
    return juce::Colour (c[juce::jlimit (0, 3, mode)]);
}

//==============================================================================
// Four instrument cards; the selected one glows. Each card draws a small picture of its piano.
class ModeCards : public juce::Component, private juce::Timer
{
public:
    explicit ModeCards (VelvetPianoAudioProcessor& p) : proc (p)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        startTimerHz (30);
    }

    void paint (juce::Graphics& g) override
    {
        const int sel = (int) proc.getParam ("mode");
        for (int i = 0; i < 4; ++i)
        {
            const auto r = card (i).toFloat();
            const auto col = modeColour (i);
            const float on = glow[(size_t) i], hv = hoverAmt[(size_t) i];
            g.setGradientFill (juce::ColourGradient (col.withAlpha (0.05f + 0.16f * on), r.getX(), r.getY(),
                                                     juce::Colours::black.withAlpha (0.3f), r.getX(), r.getBottom(), false));
            g.fillRoundedRectangle (r, 14.0f);
            g.setColour (col.withAlpha (0.12f + 0.6f * on + 0.15f * hv));
            g.drawRoundedRectangle (r.reduced (0.5f), 14.0f, 1.0f + on);

            auto pic = r.reduced (18.0f, 14.0f).withTrimmedBottom (40.0f);
            drawPiano (g, i, pic, col.withAlpha (0.35f + 0.65f * juce::jmax (on, 0.4f * hv)));

            g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
            g.setColour (juce::Colours::white.withAlpha (0.55f + 0.45f * on));
            g.drawText (titles[i], r.withTrimmedTop (r.getHeight() - 46.0f).withHeight (22.0f), juce::Justification::centred);
            g.setFont (juce::FontOptions (11.0f));
            g.setColour (col.withAlpha (0.45f + 0.4f * on));
            g.drawText (subs[i], r.withTrimmedTop (r.getHeight() - 24.0f).withHeight (16.0f), juce::Justification::centred);

            // loading bar for the sample set behind this card
            auto& lib = proc.getLibrary();
            const int set = pn::setForMode (i);
            if (i == sel && ! lib.isReady (set))
            {
                auto bar = r.reduced (20.0f, 0.0f).withTrimmedTop (r.getHeight() - 7.0f).withHeight (3.0f);
                g.setColour (juce::Colours::white.withAlpha (0.1f));
                g.fillRoundedRectangle (bar, 1.5f);
                g.setColour (col);
                g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * lib.progress (set)), 1.5f);
            }
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        for (int i = 0; i < 4; ++i)
            if (card (i).contains (e.getPosition()))
                if (auto* p = proc.apvts.getParameter ("mode"))
                {
                    p->beginChangeGesture();
                    p->setValueNotifyingHost (p->convertTo0to1 ((float) i));
                    p->endChangeGesture();
                }
    }
    void mouseMove (const juce::MouseEvent& e) override { hover = -1; for (int i = 0; i < 4; ++i) if (card (i).contains (e.getPosition())) hover = i; }
    void mouseExit (const juce::MouseEvent&) override { hover = -1; }

private:
    juce::Rectangle<int> card (int i) const
    {
        const int gap = 14, w = (getWidth() - 3 * gap) / 4;
        return { i * (w + gap), 0, w, getHeight() };
    }

    void timerCallback() override
    {
        const int sel = (int) proc.getParam ("mode");
        bool moving = false;
        for (int i = 0; i < 4; ++i)
        {
            const float tg = i == sel ? 1.0f : 0.0f, th = i == hover ? 1.0f : 0.0f;
            glow[(size_t) i] += (tg - glow[(size_t) i]) * 0.2f;
            hoverAmt[(size_t) i] += (th - hoverAmt[(size_t) i]) * 0.25f;
            moving |= std::abs (tg - glow[(size_t) i]) > 0.002f || std::abs (th - hoverAmt[(size_t) i]) > 0.002f;
        }
        ++tick;
        if (moving || ! proc.getLibrary().isReady (pn::setForMode (sel)) || (sel == 3 && tick % 2 == 0)) repaint();
    }

    void drawPiano (juce::Graphics& g, int mode, juce::Rectangle<float> a, juce::Colour c)
    {
        const float s = juce::jmin (a.getWidth() / 1.6f, a.getHeight());
        auto b = a.withSizeKeepingCentre (s * 1.6f, s);
        g.setColour (c);
        const juce::PathStrokeType st (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        if (mode == 0 || mode == 2)
        {
            // grand seen from above: curved rim, open lid, strings
            juce::Path rim;
            const float x0 = b.getX() + b.getWidth() * 0.18f, x1 = b.getRight() - b.getWidth() * 0.18f;
            const float y0 = b.getY() + 4.0f, y1 = b.getBottom() - 4.0f;
            rim.startNewSubPath (x0, y1);
            rim.lineTo (x0, y0 + 8.0f);
            rim.quadraticTo (x0, y0, x0 + 10.0f, y0);
            rim.lineTo (x0 + (x1 - x0) * 0.35f, y0);
            rim.cubicTo (x1 - 4.0f, y0, x1 - (x1 - x0) * 0.35f, y1 - (y1 - y0) * 0.4f, x1, y1);
            rim.closeSubPath();
            g.strokePath (rim, st);
            g.setColour (c.withAlpha (c.getFloatAlpha() * 0.35f));
            for (int k = 0; k < 9; ++k)
            {
                const float t = (float) k / 8.0f;
                const float sx = x0 + 6.0f + t * (x1 - x0 - 12.0f);
                g.drawLine (sx, y1 - 10.0f, x0 + 6.0f + t * (x1 - x0) * 0.45f, y0 + 6.0f, 0.8f);
            }
            g.setColour (c);
            auto kb = juce::Rectangle<float> (x0, y1 - 8.0f, x1 - x0, 8.0f);
            g.drawRect (kb, 1.0f);
            if (mode == 2)
            {
                // felt strip over the strings
                g.setColour (c.withAlpha (c.getFloatAlpha() * 0.6f));
                g.fillRoundedRectangle (juce::Rectangle<float> (x0 + 4.0f, y1 - 22.0f, x1 - x0 - 8.0f, 6.0f), 3.0f);
            }
        }
        else
        {
            // upright front view
            const auto body = b.reduced (b.getWidth() * 0.16f, 2.0f);
            g.strokePath ([&] { juce::Path p; p.addRoundedRectangle (body, 4.0f); return p; }(), st);
            const float ky = body.getY() + body.getHeight() * 0.58f;
            g.drawLine (body.getX(), ky, body.getRight(), ky, 1.4f);
            g.setColour (c.withAlpha (c.getFloatAlpha() * 0.5f));
            for (int k = 1; k < 14; ++k)
            {
                const float x = body.getX() + body.getWidth() * (float) k / 14.0f;
                g.drawLine (x, ky, x, ky + 8.0f, 0.8f);
            }
            g.setColour (c);
            g.drawRect (juce::Rectangle<float> (body.getX() + 10.0f, body.getY() + 8.0f, body.getWidth() - 20.0f, body.getHeight() * 0.42f), 0.9f);
            if (mode == 3)
            {
                // little cassette in the corner, reels turning
                auto cas = juce::Rectangle<float> (b.getRight() - b.getWidth() * 0.3f, b.getBottom() - b.getHeight() * 0.36f, b.getWidth() * 0.3f, b.getHeight() * 0.36f);
                g.setColour (juce::Colours::black.withAlpha (0.7f));
                g.fillRoundedRectangle (cas, 3.0f);
                g.setColour (c);
                g.drawRoundedRectangle (cas, 3.0f, 1.2f);
                const float rr = cas.getHeight() * 0.18f, ang = (float) tick * 0.12f;
                for (int k = 0; k < 2; ++k)
                {
                    const auto cc = juce::Point<float> (cas.getX() + cas.getWidth() * (k == 0 ? 0.3f : 0.7f), cas.getCentreY());
                    g.drawEllipse (juce::Rectangle<float> (rr * 2, rr * 2).withCentre (cc), 1.0f);
                    for (int sp = 0; sp < 3; ++sp)
                    {
                        const float aa = ang + (float) sp * 2.094f;
                        g.drawLine (cc.x, cc.y, cc.x + std::cos (aa) * rr, cc.y + std::sin (aa) * rr, 0.8f);
                    }
                }
            }
        }
    }

    VelvetPianoAudioProcessor& proc;
    std::array<float, 4> glow {}, hoverAmt {};
    int hover = -1, tick = 0;
    const char* titles[4] = { "GRAND", "UPRIGHT", "SOFT", "LO-FI" };
    const char* subs[4] = { "Concert grand, 10 layers", "Warm upright", "Felt piano, close & quiet", "Tape, vinyl & dust" };
};

//==============================================================================
// 88 keys, A0..C8, lit by the engine; click / drag to play.
class Keyboard : public juce::Component, private juce::Timer
{
public:
    explicit Keyboard (VelvetPianoAudioProcessor& p) : proc (p) { startTimerHz (60); }

    void paint (juce::Graphics& g) override
    {
        const auto col = modeColour ((int) proc.getParam ("mode"));
        const auto b = getLocalBounds().toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillRoundedRectangle (b, 10.0f);
        const auto kb = keyArea();
        // felt strip above keys
        g.setColour (juce::Colour (0xff5a1620).withAlpha (0.9f));
        g.fillRect (kb.withHeight (4.0f).translated (0.0f, -4.0f));

        for (int pass = 0; pass < 2; ++pass)
            for (int n = 21; n <= 108; ++n)
            {
                const bool black = isBlack (n);
                if ((pass == 0) == black) continue;
                const auto r = keyRect (n);
                const float lv = lit[(size_t) n];
                if (! black)
                {
                    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff7f2e8), r.getX(), r.getY(), juce::Colour (0xffd9d2c4), r.getX(), r.getBottom(), false));
                    g.fillRoundedRectangle (r.reduced (0.6f, 0.0f), 2.0f);
                    if (lv > 0.01f)
                    {
                        g.setColour (col.withAlpha (0.75f * lv));
                        g.fillRoundedRectangle (r.reduced (0.6f, 0.0f), 2.0f);
                    }
                }
                else
                {
                    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2a2725), r.getX(), r.getY(), juce::Colour (0xff050505), r.getX(), r.getBottom(), false));
                    g.fillRoundedRectangle (r, 1.8f);
                    g.setColour (juce::Colours::white.withAlpha (0.12f));
                    g.fillRect (r.reduced (2.0f, 0.0f).withTrimmedTop (r.getHeight() - 5.0f).withHeight (2.0f));
                    if (lv > 0.01f)
                    {
                        g.setColour (col.withAlpha (0.85f * lv));
                        g.fillRoundedRectangle (r.reduced (1.0f), 1.8f);
                    }
                }
                if (n == 60 && ! black)
                {
                    g.setColour (juce::Colours::black.withAlpha (0.35f));
                    g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
                    g.drawText ("C4", r.withTrimmedTop (r.getHeight() - 14.0f), juce::Justification::centred);
                }
            }

        // glow rising above lit keys
        for (int n = 21; n <= 108; ++n)
            if (lit[(size_t) n] > 0.02f)
            {
                const auto r = keyRect (n);
                juce::ColourGradient cg (col.withAlpha (0.55f * lit[(size_t) n]), r.getCentreX(), kb.getY(), col.withAlpha (0.0f), r.getCentreX(), kb.getY() - 26.0f, false);
                g.setGradientFill (cg);
                g.fillRect (juce::Rectangle<float> (r.getX() - 2.0f, kb.getY() - 26.0f, r.getWidth() + 4.0f, 22.0f));
            }

        // header line: status / pedal / voices
        auto info = b.reduced (14.0f, 0.0f).withHeight (kb.getY() - b.getY() - 30.0f + 22.0f).withTrimmedTop (6.0f);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        auto& lib = proc.getLibrary();
        const int set = pn::setForMode ((int) proc.getParam ("mode"));
        juce::String status;
        if (lib.isReady (set)) status = juce::String (proc.getEngine().uiVoices.load()) + " VOICES";
        else if (lib.isLoading (set)) status = "LOADING SAMPLES  " + juce::String (juce::roundToInt (lib.progress (set) * 100.0f)) + " %";
        else status = lib.error().isNotEmpty() ? lib.error() : "LOADING...";
        g.setColour ((lib.isReady (set) ? juce::Colours::white.withAlpha (0.45f) : col));
        g.drawText (status, info, juce::Justification::topLeft);
        // pedals: una corda, sostenuto, sustain (with the half-pedal amount as a bar)
        auto& eng = proc.getEngine();
        auto pedalLamp = [&] (const char* name, bool on, float amount)
        {
            auto pr = info.removeFromRight (104.0f).withHeight (16.0f);
            info.removeFromRight (8.0f);
            g.setColour (on ? col : juce::Colours::white.withAlpha (0.18f));
            g.fillEllipse (pr.removeFromLeft (16.0f).reduced (4.0f));
            g.drawText (name, pr.withTrimmedLeft (6.0f), juce::Justification::centredLeft);
            if (amount > 0.01f && amount < 0.99f)
            {
                g.setColour (col.withAlpha (0.7f));
                g.fillRect (pr.withTrimmedLeft (6.0f).withTop (pr.getBottom() + 1.0f).withHeight (2.0f).withWidth ((pr.getWidth() - 10.0f) * amount));
            }
        };
        pedalLamp ("SUSTAIN", eng.uiPedal.load(), eng.uiPedalAmount.load());
        pedalLamp ("SOSTENUTO", eng.uiSostenuto.load(), 0.0f);
        pedalLamp ("UNA CORDA", eng.uiUnaCorda.load(), 0.0f);
    }

    void mouseDown (const juce::MouseEvent& e) override { press (e); }
    void mouseDrag (const juce::MouseEvent& e) override { press (e); }
    void mouseUp (const juce::MouseEvent&) override { release(); }

private:
    static bool isBlack (int n) { const int k = n % 12; return k == 1 || k == 3 || k == 6 || k == 8 || k == 10; }
    static int whiteIndex (int n) { int c = 0; for (int i = 21; i < n; ++i) if (! isBlack (i)) ++c; return c; }

    juce::Rectangle<float> keyArea() const { return getLocalBounds().toFloat().reduced (12.0f, 10.0f).withTrimmedTop (34.0f); }

    juce::Rectangle<float> keyRect (int n) const
    {
        const auto kb = keyArea();
        const float ww = kb.getWidth() / 52.0f;
        if (! isBlack (n)) return { kb.getX() + (float) whiteIndex (n) * ww, kb.getY(), ww, kb.getHeight() };
        const float x = kb.getX() + (float) whiteIndex (n) * ww - ww * 0.32f;
        return { x, kb.getY(), ww * 0.64f, kb.getHeight() * 0.62f };
    }

    int noteAt (juce::Point<float> p) const
    {
        for (int n = 21; n <= 108; ++n) if (isBlack (n) && keyRect (n).contains (p)) return n;
        for (int n = 21; n <= 108; ++n) if (! isBlack (n) && keyRect (n).contains (p)) return n;
        return -1;
    }

    void press (const juce::MouseEvent& e)
    {
        const int n = noteAt (e.position);
        if (n == held) return;
        release();
        if (n >= 0)
        {
            const auto r = keyRect (n);
            const float vel = juce::jlimit (0.15f, 1.0f, 0.25f + 0.8f * (e.position.y - r.getY()) / r.getHeight());
            proc.keyboardState.noteOn (1, n, vel);
            held = n;
        }
    }
    void release() { if (held >= 0) proc.keyboardState.noteOff (1, held, 0.0f); held = -1; }

    void timerCallback() override
    {
        bool changed = false;
        for (int n = 21; n <= 108; ++n)
        {
            const float tg = proc.getEngine().uiKeyLevel[(size_t) n].load();
            const float k = tg > lit[(size_t) n] ? 0.6f : 0.12f;
            const float nv = lit[(size_t) n] + (tg - lit[(size_t) n]) * k;
            if (std::abs (nv - lit[(size_t) n]) > 0.003f) changed = true;
            lit[(size_t) n] = nv;
        }
        if (changed || ++idle % 15 == 0) repaint();
    }

    VelvetPianoAudioProcessor& proc;
    std::array<float, 128> lit {};
    int held = -1, idle = 0;
};

} // namespace pv
