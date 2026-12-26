#pragma once

// Velvet Hale (Velvet Layer) – layer spectrum view, roll button, module headers, capture chip

#include "PluginProcessor.h"
#include "UI.h"

namespace lyv
{
using namespace velvet::ui;

//==============================================================================
// Layer view: the input spectrum (thin line), the harmony layers built on it (gold) and the
// bloom pad (soft glow), on a log frequency axis. Chips on top show which layers are active.
class LayerView : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit LayerView (VelvetLayerAudioProcessor& p) : proc (p) { startTimerHz (40); }
    ~LayerView() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        g.setColour (panelDark.withAlpha (0.92f));
        g.fillRoundedRectangle (b, 14.0f);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawRoundedRectangle (b.reduced (0.5f), 14.0f, 1.0f);

        const auto r = b.reduced (18.0f, 14.0f).withTrimmedTop (30.0f).withTrimmedBottom (14.0f);
        // frequency grid
        g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
        for (float hz : { 100.0f, 1000.0f, 10000.0f })
        {
            const float x = xFor (hz, r);
            g.setColour (juce::Colours::white.withAlpha (0.05f));
            g.drawVerticalLine (juce::roundToInt (x), r.getY(), r.getBottom());
            g.setColour (juce::Colours::white.withAlpha (0.22f));
            g.drawText (hz >= 1000.0f ? juce::String ((int) (hz / 1000.0f)) + "k" : juce::String ((int) hz), juce::Rectangle<float> (x + 3.0f, r.getBottom() + 1.0f, 30.0f, 12.0f), juce::Justification::centredLeft);
        }

        auto path = [&] (const std::array<float, ly::kUiBands>& v, bool close)
        {
            juce::Path p;
            for (int i = 0; i < ly::kUiBands; ++i)
            {
                const float x = r.getX() + r.getWidth() * (float) i / (float) (ly::kUiBands - 1);
                const float y = r.getBottom() - v[(size_t) i] * r.getHeight();
                if (i == 0) p.startNewSubPath (x, close ? r.getBottom() : y);
                if (i == 0 && close) p.lineTo (x, y); else p.lineTo (x, y);
            }
            if (close) { p.lineTo (r.getRight(), r.getBottom()); p.closeSubPath(); }
            return p;
        };
        // bloom glow
        {
            auto p = path (bloom, true);
            g.setGradientFill (juce::ColourGradient (accentB.withAlpha (0.38f), 0.0f, r.getY(), accentB.withAlpha (0.02f), 0.0f, r.getBottom(), false));
            g.fillPath (p);
        }
        // layers
        {
            auto p = path (layer, true);
            g.setGradientFill (juce::ColourGradient (accentA.withAlpha (0.55f), 0.0f, r.getY(), accentA.withAlpha (0.05f), 0.0f, r.getBottom(), false));
            g.fillPath (p);
            g.setColour (accentA.withAlpha (0.9f));
            g.strokePath (path (layer, false), juce::PathStrokeType (1.6f, juce::PathStrokeType::curved));
        }
        // input
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.strokePath (path (input, false), juce::PathStrokeType (1.1f, juce::PathStrokeType::curved));

        // chips
        struct Chip { const char* label; const char* id; const char* onId; };
        static const Chip chips[] = { { "SUB", "sub", "harmon" }, { "OCT", "up", "harmon" }, { "AIR", "air", "harmon" }, { "INT", "inter", "harmon" },
                                      { "DOUBLE", "double", "harmon" }, { "BLOOM", "bloom", "bloomon" } };
        float x = b.getX() + 16.0f;
        g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        for (const auto& c : chips)
        {
            const float lv = proc.getParam (c.onId) > 0.5f ? proc.getParam (c.id) / 100.0f : 0.0f;
            juce::String label (c.label);
            if (juce::String (c.id) == "inter") label = VelvetLayerAudioProcessor::intervalNames[(int) proc.getParam ("interval")].toUpperCase();
            if (juce::String (c.id) == "bloom" && (int) proc.getParam ("bloommode") == 1) label = "FROZEN";
            const float w = juce::GlyphArrangement::getStringWidth (juce::FontOptions (10.5f, juce::Font::bold), label) + 18.0f;
            auto cr = juce::Rectangle<float> (x, b.getY() + 10.0f, w, 18.0f);
            const auto col = juce::String (c.id) == "bloom" ? accentB : accentA;
            g.setColour (col.withAlpha (0.08f + 0.35f * lv));
            g.fillRoundedRectangle (cr, 9.0f);
            g.setColour (col.withAlpha (lv > 0.001f ? 0.6f + 0.4f * lv : 0.18f));
            g.drawRoundedRectangle (cr, 9.0f, 1.0f);
            g.setColour (juce::Colours::white.withAlpha (lv > 0.001f ? 0.9f : 0.3f));
            g.drawText (label, cr, juce::Justification::centred);
            x += w + 6.0f;
        }
        g.setColour (juce::Colours::white.withAlpha (0.4f));
        const float bright = proc.getEngine().uiBrightness.load();
        g.drawText ("INPUT TONE  " + juce::String (bright > 0.55f ? "BRIGHT" : (bright > 0.3f ? "BALANCED" : "WARM")),
                    juce::Rectangle<float> (b.getRight() - 200.0f, b.getY() + 10.0f, 184.0f, 18.0f), juce::Justification::centredRight);
    }

private:
    static float xFor (float hz, juce::Rectangle<float> r)
    {
        const float t = std::log (hz / 40.0f) / std::log (16000.0f / 40.0f);
        return r.getX() + t * r.getWidth();
    }
    void timerCallback() override
    {
        auto& s = proc.getEngine().spectral();
        for (int i = 0; i < ly::kUiBands; ++i)
        {
            auto follow = [] (float& v, float t) { v += (t - v) * (t > v ? 0.5f : 0.12f); };
            follow (input[(size_t) i], s.uiIn[(size_t) i].load());
            follow (layer[(size_t) i], s.uiLayer[(size_t) i].load());
            follow (bloom[(size_t) i], s.uiBloom[(size_t) i].load());
        }
        repaint();
    }
    VelvetLayerAudioProcessor& proc;
    std::array<float, ly::kUiBands> input {}, layer {}, bloom {};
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
class CaptureChip : public juce::Component, public juce::SettableTooltipClient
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
        g.drawText ("drag into your DAW  |  double-click: show file", b.withTrimmedLeft (78.0f).withTrimmedTop (b.getHeight() * 0.55f), juce::Justification::topLeft);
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
