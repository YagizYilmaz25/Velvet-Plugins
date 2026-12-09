#pragma once

// Velvet Delay – animated echo timeline and freeze button

#include "PluginProcessor.h"
#include "UI.h"

namespace dlv
{
using namespace velvet::ui;

//==============================================================================
// Shows every repeat as a glowing bar on a time line (L above, R below). Each input hit
// launches a pulse that travels along the line and lights the taps as it passes them.
class EchoView : public juce::Component, private juce::Timer
{
public:
    explicit EchoView (VelvetDelayAudioProcessor& p) : proc (p) { startTimerHz (60); }
    ~EchoView() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        g.setColour (panelDark.withAlpha (0.92f));
        g.fillRoundedRectangle (b, 14.0f);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawRoundedRectangle (b.reduced (0.5f), 14.0f, 1.0f);

        const auto r = b.reduced (22.0f, 26.0f);
        const float mid = r.getCentreY();
        auto& eng = proc.getEngine();
        const float tL = juce::jmax (0.001f, eng.uiTimeL.load()), tR = juce::jmax (0.001f, eng.uiTimeR.load());
        const int stereo = (int) proc.getParam ("stereo");
        const bool freeze = proc.getParam ("freeze") > 0.5f;
        const float fb = freeze ? 1.0f : proc.getParam ("feedback") / 100.0f;
        const int mode = (int) proc.getParam ("mode");
        const float hc = proc.getParam ("highcut");
        const float darken = (mode == 1 ? 0.12f : (mode == 2 ? 0.2f : 0.0f)) + (hc < 19900.0f ? 0.25f * (1.0f - std::log (hc / 800.0f) / std::log (25.0f)) : 0.0f);
        const float view = juce::jlimit (0.25f, 8.0f, juce::jmax (tL, tR) * 8.5f);

        // time grid (every delay time) and centre line
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawHorizontalLine (juce::roundToInt (mid), r.getX(), r.getRight());
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        for (float s = 0.0f; s <= view + 1.0e-3f; s += niceStep (view))
        {
            const float x = r.getX() + s / view * r.getWidth();
            g.setColour (juce::Colours::white.withAlpha (0.04f));
            g.drawVerticalLine (juce::roundToInt (x), r.getY(), r.getBottom());
            g.setColour (juce::Colours::white.withAlpha (0.3f));
            g.drawText (s < 1.0f ? juce::String (juce::roundToInt (s * 1000.0f)) + " ms" : juce::String (s, 2) + " s",
                        juce::Rectangle<float> (x + 3.0f, r.getBottom() + 4.0f, 70.0f, 12.0f), juce::Justification::centredLeft);
        }

        // dry hit at t = 0
        drawTap (g, r, mid, 0.0f, view, 1.0f, true, 0.0f, true);
        drawTap (g, r, mid, 0.0f, view, 1.0f, false, 0.0f, true);

        // repeats
        for (int k = 1; k <= 24; ++k)
        {
            const float lvl = std::pow (juce::jmin (1.0f, fb), (float) (k - 1)) * (stereo == 1 && k == 1 ? 1.0f : 1.0f);
            if (lvl < 0.015f) break;
            if (stereo == 1)
            {
                const float t = tL * (float) k;
                if (t > view) break;
                drawTap (g, r, mid, t, view, lvl, k % 2 == 1, darken * (float) k, false);
            }
            else
            {
                const float t1 = tL * (float) k, t2 = tR * (float) k;
                if (t1 <= view) drawTap (g, r, mid, t1, view, lvl, true, darken * (float) k, false);
                if (t2 <= view) drawTap (g, r, mid, t2, view, lvl, false, darken * (float) k, false);
                if (t1 > view && t2 > view) break;
            }
        }

        // travelling pulses
        for (const auto& pu : pulses)
        {
            const float x = r.getX() + pu.age / view * r.getWidth();
            if (x > r.getRight()) continue;
            const float a = juce::jlimit (0.0f, 1.0f, pu.strength) * (1.0f - pu.age / view);
            g.setGradientFill (juce::ColourGradient (accentB.withAlpha (0.0f), x - 60.0f, 0.0f, accentB.withAlpha (0.25f * a), x, 0.0f, false));
            g.fillRect (juce::Rectangle<float> (x - 60.0f, r.getY(), 60.0f, r.getHeight()));
            g.setColour (juce::Colours::white.withAlpha (0.7f * a));
            g.drawVerticalLine (juce::roundToInt (x), r.getY(), r.getBottom());
        }

        // labels
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (0.4f));
        g.drawText ("L", juce::Rectangle<float> (b.getX() + 6.0f, r.getY(), 14.0f, 14.0f), juce::Justification::centred);
        g.drawText ("R", juce::Rectangle<float> (b.getX() + 6.0f, r.getBottom() - 14.0f, 14.0f, 14.0f), juce::Justification::centred);
        juce::String info = fmtTime (tL) + (stereo == 1 ? juce::String (" ping-pong") : "  |  " + fmtTime (tR));
        g.setColour (accentB.withAlpha (0.85f));
        g.drawText (info, juce::Rectangle<float> (r.getRight() - 300.0f, b.getY() + 6.0f, 296.0f, 16.0f), juce::Justification::centredRight);
        if (freeze)
        {
            g.setColour (accentB.withAlpha (0.6f + 0.4f * std::sin (time * 4.0f)));
            g.drawText ("FROZEN", juce::Rectangle<float> (r.getX() + 24.0f, b.getY() + 6.0f, 120.0f, 16.0f), juce::Justification::centredLeft);
        }
        // duck meter
        const float duck = eng.uiDuck.load();
        if (proc.getParam ("duck") > 0.5f)
        {
            const auto m = juce::Rectangle<float> (r.getRight() - 120.0f, b.getBottom() - 18.0f, 110.0f, 5.0f);
            g.setColour (juce::Colours::white.withAlpha (0.08f)); g.fillRoundedRectangle (m, 2.5f);
            g.setColour (accentA); g.fillRoundedRectangle (m.withWidth (m.getWidth() * duck), 2.5f);
        }
    }

private:
    static float niceStep (float view)
    {
        for (float s : { 0.025f, 0.05f, 0.1f, 0.25f, 0.5f, 1.0f, 2.0f })
            if (view / s <= 10.0f) return s;
        return 2.0f;
    }

    static juce::String fmtTime (float s) { return s < 1.0f ? juce::String (juce::roundToInt (s * 1000.0f)) + " ms" : juce::String (s, 2) + " s"; }

    void drawTap (juce::Graphics& g, juce::Rectangle<float> r, float mid, float t, float view, float lvl, bool left, float darken, bool dry)
    {
        const float x = r.getX() + t / view * r.getWidth();
        const float h = (r.getHeight() * 0.5f - 6.0f) * lvl;
        // glow when a pulse passes
        float lit = 0.0f;
        for (const auto& pu : pulses)
            lit = juce::jmax (lit, pu.strength * juce::jlimit (0.0f, 1.0f, 1.0f - std::abs (pu.age - t) * 14.0f));
        const juce::Colour base = dry ? juce::Colours::white.withAlpha (0.5f)
                                      : (left ? accentA : accentB).interpolatedWith (juce::Colour (0xff3a3456), juce::jlimit (0.0f, 0.8f, darken));
        const auto bar = left ? juce::Rectangle<float> (x - 3.0f, mid - h, 6.0f, h) : juce::Rectangle<float> (x - 3.0f, mid, 6.0f, h);
        if (lit > 0.02f)
        {
            g.setColour (base.withAlpha (0.35f * lit));
            g.fillRoundedRectangle (bar.expanded (5.0f, 3.0f), 6.0f);
        }
        g.setColour (base.withAlpha (0.55f + 0.45f * lit));
        g.fillRoundedRectangle (bar, 3.0f);
        g.setColour (juce::Colours::white.withAlpha (0.5f + 0.5f * lit));
        g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ x, left ? mid - h : mid + h }));
    }

    void timerCallback() override
    {
        const float dt = 1.0f / 60.0f;
        time += dt;
        auto& eng = proc.getEngine();
        const float in = eng.uiInput.load();
        env = juce::jmax (in, env * 0.9f);
        if (in > 0.05f && in > lastIn * 1.8f && time - lastPulse > 0.12f)
        {
            pulses.push_back ({ 0.0f, juce::jlimit (0.3f, 1.0f, in * 2.0f) });
            lastPulse = time;
        }
        lastIn = juce::jmax (in, lastIn * 0.85f);
        for (auto& pu : pulses) pu.age += dt;
        pulses.erase (std::remove_if (pulses.begin(), pulses.end(), [] (const Pulse& p) { return p.age > 8.5f; }), pulses.end());
        if (pulses.size() > 24) pulses.erase (pulses.begin());
        repaint();
    }

    struct Pulse { float age, strength; };
    VelvetDelayAudioProcessor& proc;
    std::vector<Pulse> pulses;
    float time = 0.0f, env = 0.0f, lastIn = 0.0f, lastPulse = -1.0f;
};

//==============================================================================
class FreezeButton : public juce::ToggleButton, private juce::Timer
{
public:
    FreezeButton() { setMouseCursor (juce::MouseCursor::PointingHandCursor); startTimerHz (60); }
    ~FreezeButton() override { stopTimer(); }

    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        const auto b = getLocalBounds().toFloat().reduced (2.0f);
        const float r = b.getHeight() * 0.5f;
        if (on > 0.01f)
        {
            g.setColour (accentB.withAlpha (0.25f * on * (0.7f + 0.3f * std::sin (t * 4.0f))));
            g.fillRoundedRectangle (b.expanded (3.0f), r + 3.0f);
        }
        g.setColour (panelDark.interpolatedWith (accentB.darker (0.6f), on));
        g.fillRoundedRectangle (b, r);
        g.setColour (accentB.withAlpha (0.3f + 0.6f * on + (over ? 0.1f : 0.0f)));
        g.drawRoundedRectangle (b, r, 1.2f);

        // snowflake
        const auto c = juce::Point<float> (b.getX() + r + 4.0f, b.getCentreY());
        g.setColour (juce::Colours::white.withAlpha (0.6f + 0.4f * on));
        for (int i = 0; i < 3; ++i)
        {
            const float a = juce::MathConstants<float>::pi * (float) i / 3.0f + t * on * 0.5f;
            g.drawLine (c.x - 6.0f * std::cos (a), c.y - 6.0f * std::sin (a), c.x + 6.0f * std::cos (a), c.y + 6.0f * std::sin (a), 1.6f);
        }
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText ("FREEZE", b.withTrimmedLeft (r + 14.0f), juce::Justification::centredLeft);
    }

private:
    void timerCallback() override
    {
        t += 1.0f / 60.0f;
        const float target = getToggleState() ? 1.0f : 0.0f;
        on += (target - on) * 0.18f;
        if (on > 0.01f || std::abs (target - on) > 0.002f) repaint();
    }
    float on = 0.0f, t = 0.0f;
};

} // namespace dlv
