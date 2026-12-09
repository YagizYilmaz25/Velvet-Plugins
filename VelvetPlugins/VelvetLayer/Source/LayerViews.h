#pragma once

// Velvet Layer – grain cloud, roll button, module headers, capture chip

#include "PluginProcessor.h"
#include "UI.h"

namespace lyv
{
using namespace velvet::ui;

//==============================================================================
// Grain cloud: every live grain is a glowing particle (x = where in the buffer, y = its pitch,
// size/brightness = its window). A soft core breathes with the output level.
class CloudView : public juce::Component, private juce::Timer
{
public:
    explicit CloudView (VelvetLayerAudioProcessor& p) : proc (p) { startTimerHz (60); }
    ~CloudView() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        g.setColour (panelDark.withAlpha (0.92f));
        g.fillRoundedRectangle (b, 14.0f);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawRoundedRectangle (b.reduced (0.5f), 14.0f, 1.0f);

        const auto r = b.reduced (20.0f, 22.0f);
        g.saveState();
        g.reduceClipRegion (b.reduced (2.0f).toNearestInt());

        // pitch guide lines (octaves)
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        for (int o = -1; o <= 1; ++o)
        {
            const float y = r.getCentreY() - (float) o * r.getHeight() * 0.5f * 0.92f;
            g.setColour (juce::Colours::white.withAlpha (o == 0 ? 0.07f : 0.04f));
            g.drawHorizontalLine (juce::roundToInt (y), r.getX(), r.getRight());
            g.setColour (juce::Colours::white.withAlpha (0.25f));
            g.drawText (o == 0 ? "0" : (o > 0 ? "+12" : "-12"), juce::Rectangle<float> (r.getX(), y - 13.0f, 40.0f, 12.0f), juce::Justification::centredLeft);
        }

        // breathing core
        const float lvl = juce::jlimit (0.0f, 1.0f, level * 2.0f);
        const auto c = r.getCentre().translated (pan * r.getWidth() * 0.25f, 0.0f);
        g.setGradientFill (juce::ColourGradient (accentA.withAlpha (0.10f + 0.25f * lvl), c.x, c.y,
                                                 accentA.withAlpha (0.0f), c.x + r.getWidth() * (0.25f + 0.2f * lvl), c.y, true));
        g.fillRect (r);
        g.setGradientFill (juce::ColourGradient (accentB.withAlpha (0.06f + 0.18f * lvl), c.x, c.y,
                                                 accentB.withAlpha (0.0f), c.x + r.getWidth() * 0.12f, c.y, true));
        g.fillRect (r);

        // trails (older particle positions)
        for (const auto& t : trails)
        {
            if (t.a <= 0.01f) continue;
            const float x = r.getX() + t.x * r.getWidth(), y = r.getBottom() - t.y * r.getHeight();
            g.setColour ((t.hue > 0.5f ? accentB : accentA).withAlpha (t.a * 0.35f));
            const float rr = 1.5f + 2.5f * t.a;
            g.fillEllipse (x - rr, y - rr, rr * 2.0f, rr * 2.0f);
        }

        // live grains
        auto& e = proc.getEngine();
        juce::Point<float> prev; bool havePrev = false;
        for (auto& u : e.uiGrains)
        {
            const float life = u.life.load();
            if (life < 0.0f) continue;
            const float w = std::sin (juce::MathConstants<float>::pi * life);
            const float x = r.getX() + u.x.load() * r.getWidth();
            const float y = r.getBottom() - u.y.load() * r.getHeight();
            const juce::Colour col = u.pan.load() > 0.0f ? accentB : accentA;
            const float rad = 3.0f + 9.0f * w;
            g.setColour (col.withAlpha (0.12f * w));
            g.fillEllipse (x - rad * 2.0f, y - rad * 2.0f, rad * 4.0f, rad * 4.0f);
            g.setColour (col.withAlpha (0.35f + 0.5f * w));
            g.fillEllipse (x - rad * 0.5f, y - rad * 0.5f, rad, rad);
            g.setColour (juce::Colours::white.withAlpha (0.8f * w));
            g.fillEllipse (x - 1.5f, y - 1.5f, 3.0f, 3.0f);
            if (havePrev && prev.getDistanceFrom ({ x, y }) < r.getWidth() * 0.18f)
            {
                g.setColour (juce::Colours::white.withAlpha (0.05f * w));
                g.drawLine ({ prev, { x, y } }, 1.0f);
            }
            prev = { x, y }; havePrev = true;
        }
        g.restoreState();

        // labels
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (0.4f));
        const int speed = (int) proc.getParam ("speed");
        juce::String info = juce::String ("GRAIN CLOUD  |  ") + VelvetLayerAudioProcessor::speedNames[speed];
        if (proc.getParam ("grainon") < 0.5f) info = "GRAIN OFF";
        g.drawText (info, juce::Rectangle<float> (b.getX() + 18.0f, b.getY() + 6.0f, 300.0f, 14.0f), juce::Justification::centredLeft);
        const float bright = e.uiBrightness.load();
        g.drawText ("INPUT TONE  " + juce::String (bright > 0.55f ? "BRIGHT" : (bright > 0.3f ? "BALANCED" : "WARM")),
                    juce::Rectangle<float> (b.getRight() - 220.0f, b.getY() + 6.0f, 202.0f, 14.0f), juce::Justification::centredRight);
    }

private:
    void timerCallback() override
    {
        auto& e = proc.getEngine();
        level += (e.uiOutLevel.load() - level) * 0.2f;
        pan += (e.uiPanPos.load() - pan) * 0.2f;
        for (auto& t : trails) { t.a *= 0.965f; t.x += t.vx; t.y += t.vy; }
        for (auto& u : e.uiGrains)
            if (u.life.load() >= 0.0f && rng.nextFloat() < 0.6f)
            {
                auto& t = trails[(size_t) (trailPos++ % trails.size())];
                t = { u.x.load() + (rng.nextFloat() - 0.5f) * 0.02f, u.y.load() + (rng.nextFloat() - 0.5f) * 0.03f, 1.0f, u.pan.load() > 0.0f ? 1.0f : 0.0f,
                      (rng.nextFloat() - 0.5f) * 0.0015f, (rng.nextFloat() - 0.3f) * 0.0015f };
            }
        repaint();
    }

    struct Trail { float x = 0, y = 0, a = 0, hue = 0, vx = 0, vy = 0; };
    VelvetLayerAudioProcessor& proc;
    std::array<Trail, 400> trails {};
    int trailPos = 0;
    float level = 0.0f, pan = 0.0f;
    juce::Random rng;
};

//==============================================================================
class RollButton : public juce::Button, private juce::Timer
{
public:
    RollButton() : juce::Button ("ROLL") { setMouseCursor (juce::MouseCursor::PointingHandCursor); startTimerHz (60); }
    ~RollButton() override { stopTimer(); }
    void kick() { spin = 1.0f; }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto b = getLocalBounds().toFloat().reduced (2.0f);
        const float r = b.getHeight() * 0.5f;
        g.setColour (accentA.withAlpha (0.25f + 0.2f * spin + (over ? 0.1f : 0.0f)));
        g.fillRoundedRectangle (b.expanded (2.0f + 3.0f * spin), r + 3.0f);
        g.setGradientFill (juce::ColourGradient (accentA, b.getX(), 0.0f, accentB, b.getRight(), 0.0f, false));
        g.fillRoundedRectangle (down ? b.reduced (1.0f) : b, r);

        // die
        const float s = b.getHeight() * 0.52f;
        const auto c = juce::Point<float> (b.getX() + r + 6.0f, b.getCentreY());
        juce::Path die; die.addRoundedRectangle (-s * 0.5f, -s * 0.5f, s, s, s * 0.22f);
        const float ang = spin * juce::MathConstants<float>::twoPi * 0.75f;
        die.applyTransform (juce::AffineTransform::rotation (ang).translated (c));
        g.setColour (panelDark.withAlpha (0.85f));
        g.fillPath (die);
        const int face = 1 + (int) (spin * 50.0f) % 6;
        auto pip = [&] (float px, float py)
        {
            auto p = juce::Point<float> (px * s * 0.26f, py * s * 0.26f).rotatedAboutOrigin (ang) + c;
            g.setColour (juce::Colours::white);
            g.fillEllipse (p.x - s * 0.07f, p.y - s * 0.07f, s * 0.14f, s * 0.14f);
        };
        if (face % 2 == 1) pip (0, 0);
        if (face >= 2) { pip (-1, -1); pip (1, 1); }
        if (face >= 4) { pip (1, -1); pip (-1, 1); }
        if (face == 6) { pip (-1, 0); pip (1, 0); }

        g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
        g.setColour (panelDark);
        g.drawText ("ROLL", b.withTrimmedLeft (r * 2.0f + 6.0f), juce::Justification::centredLeft);
    }

private:
    void timerCallback() override { if (spin > 0.001f) { spin *= 0.93f; repaint(); } }
    float spin = 0.0f;
};

//==============================================================================
// Small icon toggles for module headers: power (parameter) and lock (processor state).
class IconToggle : public juce::ToggleButton
{
public:
    enum Kind { Power, Lock };
    explicit IconToggle (Kind k) : kind (k) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        const auto b = getLocalBounds().toFloat().reduced (2.0f);
        const bool on = getToggleState();
        const auto col = kind == Power ? accentB : accentA;
        g.setColour (on ? col.withAlpha (0.25f) : juce::Colours::white.withAlpha (over ? 0.08f : 0.03f));
        g.fillEllipse (b);
        g.setColour (on ? col : juce::Colours::white.withAlpha (0.35f));
        const auto c = b.getCentre(); const float r = b.getWidth() * 0.26f;
        if (kind == Power)
        {
            juce::Path arc; arc.addCentredArc (c.x, c.y, r, r, 0.0f, 0.75f, juce::MathConstants<float>::twoPi - 0.75f, true);
            g.strokePath (arc, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.drawLine (c.x, c.y - r * 1.25f, c.x, c.y - r * 0.15f, 1.6f);
        }
        else
        {
            g.fillRoundedRectangle (c.x - r, c.y - r * 0.1f, r * 2.0f, r * 1.4f, 1.5f);
            juce::Path shackle;
            shackle.addCentredArc (c.x, c.y - r * 0.1f, r * 0.65f, r * 0.8f, 0.0f, -juce::MathConstants<float>::halfPi,
                                   on ? juce::MathConstants<float>::halfPi : juce::MathConstants<float>::halfPi * 0.2f, true);
            g.strokePath (shackle, juce::PathStrokeType (1.5f));
        }
    }
private:
    Kind kind;
};

//==============================================================================
// Shows the last capture; drag it into the DAW.
class CaptureChip : public juce::Component
{
public:
    void setFile (const juce::File& f) { file = f; repaint(); }
    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (1.0f);
        if (! file.existsAsFile())
        {
            g.setColour (juce::Colours::white.withAlpha (0.04f));
            g.fillRoundedRectangle (b, 10.0f);
            g.setFont (juce::FontOptions (11.5f));
            g.setColour (juce::Colours::white.withAlpha (0.35f));
            g.drawText ("Captured layers appear here", b, juce::Justification::centred);
            return;
        }
        g.setGradientFill (juce::ColourGradient (accentA.withAlpha (0.35f), b.getX(), 0.0f, accentB.withAlpha (0.25f), b.getRight(), 0.0f, false));
        g.fillRoundedRectangle (b, 10.0f);
        g.setColour (accentB.withAlpha (hover ? 1.0f : 0.6f));
        g.drawRoundedRectangle (b, 10.0f, 1.2f);
        // mini waveform glyph
        g.setColour (juce::Colours::white.withAlpha (0.8f));
        for (int i = 0; i < 14; ++i)
        {
            const float h = 4.0f + 10.0f * std::abs (std::sin ((float) i * 1.7f));
            g.fillRoundedRectangle (b.getX() + 12.0f + (float) i * 4.0f, b.getCentreY() - h * 0.5f, 2.0f, h, 1.0f);
        }
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText (file.getFileNameWithoutExtension(), b.withTrimmedLeft (78.0f).withTrimmedBottom (b.getHeight() * 0.45f), juce::Justification::bottomLeft);
        g.setFont (juce::FontOptions (10.5f));
        g.setColour (juce::Colours::white.withAlpha (0.6f));
        g.drawText ("drag into FL Studio  |  double-click: show file", b.withTrimmedLeft (78.0f).withTrimmedTop (b.getHeight() * 0.55f), juce::Justification::topLeft);
    }
    void mouseEnter (const juce::MouseEvent&) override { hover = true; setMouseCursor (file.existsAsFile() ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor); repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragging && file.existsAsFile() && e.getDistanceFromDragStart() > 4)
        {
            dragging = true;
            juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this, [this] { dragging = false; });
        }
    }
    void mouseDoubleClick (const juce::MouseEvent&) override { if (file.existsAsFile()) file.revealToUser(); }
private:
    juce::File file;
    bool hover = false, dragging = false;
};

} // namespace lyv
