#pragma once

// Velvet Ud – oud-specific animated views

#include "PluginProcessor.h"
#include "UI.h"

inline juce::String T (const char* utf8) { return juce::String::fromUTF8 (utf8); }

//==============================================================================
// Grid of pills bound to a choice parameter, with a highlight that glides in 2D.
class GridSelector : public juce::Component, private juce::Timer
{
public:
    GridSelector (juce::RangedAudioParameter& param, const juce::StringArray& itemNames, int columns)
        : items (itemNames), cols (columns),
          attachment (param, [this] (float v) { selected = juce::roundToInt (v); startTimerHz (60); }, nullptr)
    {
        attachment.sendInitialUpdate();
        pos = cellCentre (selected);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    ~GridSelector() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        const int rows = (items.size() + cols - 1) / cols;
        const float cw = (float) getWidth() / (float) cols, ch = (float) getHeight() / (float) rows;

        for (int i = 0; i < items.size(); ++i)
        {
            const auto cell = cellRect (i).reduced (3.0f);
            g.setColour (velvet::ui::panelDark);
            g.fillRoundedRectangle (cell, cell.getHeight() * 0.5f);
            g.setColour (juce::Colours::white.withAlpha (i == hover ? 0.14f : 0.06f));
            g.drawRoundedRectangle (cell.reduced (0.5f), cell.getHeight() * 0.5f, 1.0f);
        }

        // Gliding highlight
        const auto pill = juce::Rectangle<float> (cw, ch).withCentre (pos).reduced (3.0f);
        g.setColour (velvet::ui::accentA.withAlpha (0.25f));
        g.fillRoundedRectangle (pill.expanded (3.0f), pill.getHeight() * 0.5f + 3.0f);
        g.setGradientFill (juce::ColourGradient (velvet::ui::accentA, pill.getX(), 0.0f, velvet::ui::accentB, pill.getRight(), 0.0f, false));
        g.fillRoundedRectangle (pill, pill.getHeight() * 0.5f);

        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        for (int i = 0; i < items.size(); ++i)
        {
            const auto c = cellRect (i);
            const float dx = std::abs (c.getCentreX() - pos.x) / cw, dy = std::abs (c.getCentreY() - pos.y) / ch;
            const float overlap = juce::jlimit (0.0f, 1.0f, 1.0f - 2.0f * juce::jmax (dx, dy));
            g.setColour (juce::Colours::white.withAlpha (i == hover ? 0.95f : 0.65f).interpolatedWith (juce::Colour (0xff1a1008), overlap));
            g.drawText (items[i], c, juce::Justification::centred);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int i = indexAt (e.position);
        if (i >= 0) attachment.setValueAsCompleteGesture ((float) i);
    }
    void mouseMove (const juce::MouseEvent& e) override { const int i = indexAt (e.position); if (i != hover) { hover = i; repaint(); } }
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    void resized() override { pos = cellCentre (selected); }

private:
    juce::Rectangle<float> cellRect (int i) const
    {
        const int rows = (items.size() + cols - 1) / cols;
        const float cw = (float) getWidth() / (float) cols, ch = (float) getHeight() / (float) rows;
        return { (float) (i % cols) * cw, (float) (i / cols) * ch, cw, ch };
    }
    juce::Point<float> cellCentre (int i) const { return cellRect (juce::jlimit (0, items.size() - 1, i)).getCentre(); }

    int indexAt (juce::Point<float> p) const
    {
        for (int i = 0; i < items.size(); ++i)
            if (cellRect (i).contains (p)) return i;
        return -1;
    }

    void timerCallback() override
    {
        const auto target = cellCentre (selected);
        pos += (target - pos) * 0.2f;
        if (pos.getDistanceFrom (target) < 0.3f) { pos = target; stopTimer(); }
        repaint();
    }

    juce::StringArray items;
    int cols;
    int selected = 0, hover = -1;
    juce::Point<float> pos;
    juce::ParameterAttachment attachment;
};

//==============================================================================
// Glowing pill toggle (used for Tremolo)
class PillToggle : public juce::ToggleButton, private juce::Timer
{
public:
    explicit PillToggle (const juce::String& text) : juce::ToggleButton (text)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        startTimerHz (60);
    }
    ~PillToggle() override { stopTimer(); }

    void paintButton (juce::Graphics& g, bool isOver, bool) override
    {
        const auto b = getLocalBounds().toFloat().reduced (4.0f);
        const float r = b.getHeight() * 0.5f;
        const float pulse = on * (0.7f + 0.3f * std::sin (phase));

        if (on > 0.01f)
        {
            g.setColour (velvet::ui::accentA.withAlpha (0.3f * pulse));
            g.fillRoundedRectangle (b.expanded (3.0f * pulse), r + 3.0f);
        }
        g.setColour (velvet::ui::panelDark.interpolatedWith (velvet::ui::accentA.darker (0.5f), on));
        g.fillRoundedRectangle (b, r);
        g.setColour (velvet::ui::accentA.withAlpha (0.3f + 0.6f * on + (isOver ? 0.1f : 0.0f)));
        g.drawRoundedRectangle (b.reduced (0.5f), r, 1.2f);

        // three little "strokes"
        for (int i = 0; i < 3; ++i)
        {
            const float x = b.getX() + r * 0.8f + (float) i * 5.0f;
            const float h = 6.0f + 4.0f * on * std::abs (std::sin (phase * 1.5f + (float) i));
            g.setColour (juce::Colours::white.withAlpha (0.5f + 0.5f * on));
            g.fillRoundedRectangle (x, b.getCentreY() - h * 0.5f, 2.5f, h, 1.0f);
        }

        g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (0.7f + 0.3f * on));
        g.drawText (getButtonText(), b.withTrimmedLeft (r * 0.8f + 16.0f), juce::Justification::centred);
    }

private:
    void timerCallback() override
    {
        const float target = getToggleState() ? 1.0f : 0.0f;
        const bool anim = std::abs (on - target) > 0.002f;
        on += (target - on) * 0.18f;
        if (on > 0.01f) phase += 0.12f;
        if (anim || on > 0.01f) repaint();
    }

    float on = 0.0f, phase = 0.0f;
};

//==============================================================================
// Oud rosette (kafes) with six vibrating double courses drawn over it.
class StringsView : public juce::Component, private juce::Timer
{
public:
    explicit StringsView (VelvetUdAudioProcessor& p) : proc (p)
    {
        setInterceptsMouseClicks (false, false);
        startTimerHz (60);
    }
    ~StringsView() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (1.0f);

        // Wood panel
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2a1d15), 0.0f, b.getY(), juce::Colour (0xff120c09), 0.0f, b.getBottom(), false));
        g.fillRoundedRectangle (b, 14.0f);

        juce::Graphics::ScopedSaveState save (g);
        {
            juce::Path clip; clip.addRoundedRectangle (b, 14.0f);
            g.reduceClipRegion (clip);
        }

        // Subtle wood grain
        for (int i = 0; i < 18; ++i)
        {
            const float y = b.getY() + b.getHeight() * ((float) i + 0.5f) / 18.0f;
            juce::Path grain;
            grain.startNewSubPath (b.getX(), y);
            for (float x = b.getX(); x <= b.getRight(); x += 20.0f)
                grain.lineTo (x, y + 3.0f * std::sin (x * 0.012f + (float) i * 1.7f));
            g.setColour (juce::Colours::black.withAlpha (0.10f));
            g.strokePath (grain, juce::PathStrokeType (1.0f));
        }

        drawRosette (g, b);
        drawStrings (g, b);
        drawMakamInfo (g, b);

        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawRoundedRectangle (b, 14.0f, 1.0f);
    }

private:
    static constexpr int openNotes[6] = { 36, 41, 45, 50, 55, 60 };

    void timerCallback() override
    {
        std::array<float, 6> target {};
        float total = 0.0f;
        for (int n = 0; n < 128; ++n)
        {
            const float lv = proc.getNoteLevel (n);
            if (lv <= 0.0001f) continue;
            int course = 0;
            for (int c = 0; c < 6; ++c) if (n >= openNotes[c]) course = c;
            target[(size_t) course] += lv;
            total += lv;
        }
        for (size_t c = 0; c < 6; ++c)
        {
            const float t = juce::jmin (1.0f, std::sqrt (target[c] * 6.0f));
            amp[c] = t > amp[c] ? amp[c] + (t - amp[c]) * 0.5f : amp[c] * 0.93f;
        }
        const float tl = juce::jmin (1.0f, std::sqrt (total * 4.0f));
        glow = tl > glow ? glow + (tl - glow) * 0.4f : glow * 0.95f;
        t += 1.0f / 60.0f;
        spin += 0.0015f + 0.01f * glow;
        repaint();
    }

    void drawRosette (juce::Graphics& g, juce::Rectangle<float> b)
    {
        const auto c = juce::Point<float> (b.getX() + b.getWidth() * 0.42f, b.getCentreY());
        const float R = b.getHeight() * 0.44f;

        // Halo that follows the sound
        g.setGradientFill (juce::ColourGradient (velvet::ui::accentA.withAlpha (0.10f + 0.35f * glow), c.x, c.y,
                                                 velvet::ui::accentA.withAlpha (0.0f), c.x + R * 2.2f, c.y, true));
        g.fillEllipse (juce::Rectangle<float> (R * 4.4f, R * 4.4f).withCentre (c));

        // Soundhole
        g.setColour (juce::Colour (0xff070504));
        g.fillEllipse (juce::Rectangle<float> (R * 2.0f, R * 2.0f).withCentre (c));

        // Inlaid rings
        for (int ring = 0; ring < 3; ++ring)
        {
            const float rr = R * (1.0f + 0.06f * (float) ring);
            g.setColour (velvet::ui::accentA.withAlpha (0.25f + 0.1f * (float) ring + 0.3f * glow));
            g.drawEllipse (juce::Rectangle<float> (rr * 2.0f, rr * 2.0f).withCentre (c), ring == 1 ? 2.0f : 1.0f);
        }
        // Dotted ring
        for (int i = 0; i < 48; ++i)
        {
            const auto pnt = c.getPointOnCircumference (R * 1.03f, kTwoPiF * (float) i / 48.0f);
            g.setColour (juce::Colour (0xffe8d3b0).withAlpha (0.35f + 0.4f * glow));
            g.fillEllipse (juce::Rectangle<float> (2.2f, 2.2f).withCentre (pnt));
        }

        // Geometric kafes: two interlaced 8-point stars and a 16-point rosette
        auto star = [&] (int points, int step, float radius, float rot, juce::Colour col, float thickness)
        {
            juce::Path pth;
            for (int i = 0; i <= points; ++i)
            {
                const auto pt = c.getPointOnCircumference (radius, rot + kTwoPiF * (float) ((i * step) % points) / (float) points);
                if (i == 0) pth.startNewSubPath (pt); else pth.lineTo (pt);
            }
            pth.closeSubPath();
            g.setColour (col);
            g.strokePath (pth, juce::PathStrokeType (thickness));
        };

        const auto gold = juce::Colour (0xffe8c38a);
        star (16, 7, R * 0.92f, spin,         gold.withAlpha (0.35f + 0.45f * glow), 1.0f);
        star (8,  3, R * 0.80f, -spin * 1.3f, gold.withAlpha (0.45f + 0.45f * glow), 1.4f);
        star (8,  3, R * 0.80f, -spin * 1.3f + kTwoPiF / 16.0f, gold.withAlpha (0.30f + 0.4f * glow), 1.0f);
        star (8,  3, R * 0.42f, spin * 2.0f,  velvet::ui::accentA.withAlpha (0.5f + 0.5f * glow), 1.2f);
        g.setColour (velvet::ui::accentA.withAlpha (0.4f + 0.6f * glow));
        g.fillEllipse (juce::Rectangle<float> (R * 0.12f, R * 0.12f).withCentre (c));
    }

    void drawStrings (juce::Graphics& g, juce::Rectangle<float> b)
    {
        const float top = b.getY() + b.getHeight() * 0.20f, bottom = b.getBottom() - b.getHeight() * 0.20f;
        const char* names[6] = { "C2", "F2", "A2", "D3", "G3", "C4" };

        for (int c = 0; c < 6; ++c)
        {
            const float yBase = bottom - (bottom - top) * (float) c / 5.0f;   // low course at the bottom
            const float a = amp[(size_t) c];
            const float thick = 2.2f - 0.25f * (float) c;

            for (int s = 0; s < 2; ++s)
            {
                const float y0 = yBase + (s == 0 ? -2.2f : 2.2f);
                juce::Path pth;
                const float x0 = b.getX() + 54.0f, x1 = b.getRight() - 10.0f;
                for (float x = x0; x <= x1; x += 4.0f)
                {
                    const float u = (x - x0) / (x1 - x0);
                    const float disp = a * 9.0f * (std::sin (juce::MathConstants<float>::pi * u) * std::sin (t * 47.0f + (float) c + (float) s * 0.7f)
                                                   + 0.35f * std::sin (2.0f * juce::MathConstants<float>::pi * u) * std::sin (t * 71.0f + (float) c * 2.0f));
                    if (x == x0) pth.startNewSubPath (x, y0 + disp); else pth.lineTo (x, y0 + disp);
                }
                if (a > 0.02f)
                {
                    g.setColour (velvet::ui::accentA.withAlpha (0.35f * a));
                    g.strokePath (pth, juce::PathStrokeType (thick + 5.0f * a));
                }
                g.setColour (juce::Colour (0xffe9dcc8).withAlpha (0.45f + 0.5f * a).interpolatedWith (velvet::ui::accentA, 0.6f * a));
                g.strokePath (pth, juce::PathStrokeType (thick));
            }

            g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
            g.setColour (juce::Colours::white.withAlpha (0.35f + 0.6f * a));
            g.drawText (names[c], juce::Rectangle<float> (b.getX() + 12.0f, yBase - 8.0f, 36.0f, 16.0f), juce::Justification::centredLeft);
        }
    }

    void drawMakamInfo (juce::Graphics& g, juce::Rectangle<float> b)
    {
        const int makam = (int) proc.getParam ("makam");
        const int karar = (int) proc.getParam ("karar");
        std::array<float, 12> off; std::array<bool, 12> in;
        proc.getTuning (off, in);

        auto box = juce::Rectangle<float> (b.getRight() - 300.0f, b.getY() + 14.0f, 286.0f, 74.0f);
        g.setColour (juce::Colour (0xcc120c09));
        g.fillRoundedRectangle (box, 10.0f);
        g.setColour (velvet::ui::accentA.withAlpha (0.35f));
        g.drawRoundedRectangle (box, 10.0f, 1.0f);

        g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
        g.setColour (velvet::ui::accentA);
        g.drawText (VelvetUdAudioProcessor::makamNames()[makam], box.withTrimmedLeft (14.0f).withHeight (36.0f), juce::Justification::centredLeft);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (0.6f));
        g.drawText ("KARAR " + VelvetUdAudioProcessor::kararNames[karar], box.withTrimmedRight (14.0f).withHeight (36.0f), juce::Justification::centredRight);

        // Degrees with their comma offsets in cents
        juce::String degrees;
        for (int i = 0; i < 12; ++i)
        {
            const int pc = (karar + i) % 12;
            if (! in[(size_t) pc]) continue;
            degrees += VelvetUdAudioProcessor::kararNames[pc];
            const int cents = juce::roundToInt (off[(size_t) pc]);
            if (cents != 0) degrees += (cents > 0 ? "+" : "") + juce::String (cents);
            degrees += "   ";
        }
        g.setFont (juce::FontOptions (12.0f));
        g.setColour (juce::Colours::white.withAlpha (0.8f));
        g.drawText (degrees.trim(), box.withTrimmedTop (36.0f).reduced (14.0f, 4.0f), juce::Justification::centredLeft);
    }

    static constexpr float kTwoPiF = 6.28318530718f;

    VelvetUdAudioProcessor& proc;
    std::array<float, 6> amp {};
    float glow = 0.0f, t = 0.0f, spin = 0.0f;
};

//==============================================================================
// On-screen keyboard that shows the maqam: degrees highlighted, comma offsets
// written on the keys, karar marked, played notes glowing.
class MakamKeyboard : public juce::MidiKeyboardComponent
{
public:
    explicit MakamKeyboard (VelvetUdAudioProcessor& p)
        : juce::MidiKeyboardComponent (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard), proc (p)
    {
        setAvailableRange (36, 84);
        setScrollButtonsVisible (false);
        setBlackNoteLengthProportion (0.62f);
        setOctaveForMiddleC (4);
        setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour (0xffeee3d4));
        setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, juce::Colour (0xff8a7a68));
        setColour (juce::MidiKeyboardComponent::shadowColourId, juce::Colours::black.withAlpha (0.25f));
        refresher.callback = [this] { refresh(); };
        refresher.startTimerHz (30);
    }

    ~MakamKeyboard() override { refresher.stopTimer(); }

    void drawWhiteNote (int note, juce::Graphics& g, juce::Rectangle<float> area, bool isDown, bool isOver,
                        juce::Colour, juce::Colour) override
    {
        const int pc = note % 12;
        const bool in = inScale[(size_t) pc];
        const float lv = juce::jmin (1.0f, proc.getNoteLevel (note) * 4.0f);

        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff4ebdf), area.getX(), area.getY(),
                                                 juce::Colour (in ? 0xffe2d2bc : 0xffb9ad9f), area.getX(), area.getBottom(), false));
        g.fillRect (area);

        if (isDown || lv > 0.01f)
        {
            const float k = isDown ? 1.0f : lv;
            g.setGradientFill (juce::ColourGradient (velvet::ui::accentA.withAlpha (0.9f * k), area.getX(), area.getBottom(),
                                                     velvet::ui::accentB.withAlpha (0.2f * k), area.getX(), area.getY(), false));
            g.fillRect (area);
        }
        else if (isOver)
        {
            g.setColour (velvet::ui::accentA.withAlpha (0.15f));
            g.fillRect (area);
        }

        if (in)
        {
            g.setColour (velvet::ui::accentB);
            g.fillRect (area.withTop (area.getBottom() - 4.0f).reduced (2.0f, 0.0f));
        }

        g.setColour (juce::Colour (0xff8a7a68));
        g.drawLine (area.getRight(), area.getY(), area.getRight(), area.getBottom(), 1.0f);

        drawLabel (g, note, area, juce::Colour (0xff3a2a1e), area.getBottom() - 34.0f);
    }

    void drawBlackNote (int note, juce::Graphics& g, juce::Rectangle<float> area, bool isDown, bool isOver, juce::Colour) override
    {
        const int pc = note % 12;
        const bool in = inScale[(size_t) pc];
        const float lv = juce::jmin (1.0f, proc.getNoteLevel (note) * 4.0f);

        g.setGradientFill (juce::ColourGradient (juce::Colour (in ? 0xff3b2c22 : 0xff1c1612), area.getX(), area.getY(),
                                                 juce::Colour (0xff0e0b09), area.getX(), area.getBottom(), false));
        g.fillRoundedRectangle (area.withTrimmedTop (-4.0f), 3.0f);

        if (isDown || lv > 0.01f)
        {
            const float k = isDown ? 1.0f : lv;
            g.setColour (velvet::ui::accentA.withAlpha (0.85f * k));
            g.fillRoundedRectangle (area.reduced (2.0f, 0.0f).withTrimmedBottom (2.0f), 2.5f);
        }
        else if (isOver)
        {
            g.setColour (velvet::ui::accentA.withAlpha (0.2f));
            g.fillRoundedRectangle (area, 3.0f);
        }

        if (in)
        {
            g.setColour (velvet::ui::accentB);
            g.fillRoundedRectangle (area.withTop (area.getBottom() - 4.0f).reduced (3.0f, 0.0f), 1.5f);
        }

        drawLabel (g, note, area, juce::Colours::white, area.getBottom() - 30.0f);
    }

private:
    void drawLabel (juce::Graphics& g, int note, juce::Rectangle<float> area, juce::Colour col, float y)
    {
        const int pc = note % 12;
        if (! inScale[(size_t) pc]) return;

        const int cents = juce::roundToInt (offsets[(size_t) pc]);
        if (cents != 0)
        {
            g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
            g.setColour (col.withAlpha (0.85f));
            g.drawText ((cents > 0 ? "+" : "") + juce::String (cents), juce::Rectangle<float> (area.getX(), y, area.getWidth(), 14.0f),
                        juce::Justification::centred);
        }
        if (pc == karar)
        {
            const auto dot = juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ area.getCentreX(), y + 22.0f });
            g.setColour (velvet::ui::accentB);
            g.fillEllipse (dot);
        }
    }

    // MidiKeyboardComponent already owns a Timer, so animation uses a separate one
    struct Refresher : juce::Timer
    {
        std::function<void()> callback;
        void timerCallback() override { if (callback) callback(); }
    };

    void refresh()
    {
        makam = (int) proc.getParam ("makam"); karar = (int) proc.getParam ("karar");
        proc.getTuning (offsets, inScale);
        repaint();
    }

public:
    // Custom makam: the mouse wheel over a key moves that pitch class (1 ct per notch, Shift = 10 ct),
    // right-click resets it.
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if ((int) proc.getParam ("makam") != ud::kCustomMakam) { juce::MidiKeyboardComponent::mouseWheelMove (e, w); return; }
        const int note = getNoteAndVelocityAtPosition (e.position).note;
        if (note < 0) return;
        const float step = (e.mods.isShiftDown() ? 10.0f : 1.0f) * (w.deltaY > 0 ? 1.0f : -1.0f);
        proc.nudgeCustomCents (note % 12, step);
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() && (int) proc.getParam ("makam") == ud::kCustomMakam)
        {
            const int note = getNoteAndVelocityAtPosition (e.position).note;
            if (note >= 0) proc.nudgeCustomCents (note % 12, -1000.0f);   // clamps to the range, then reset below
            if (note >= 0) proc.setCustomCents (note % 12, 0.0f);
            return;
        }
        juce::MidiKeyboardComponent::mouseDown (e);
    }
private:

    VelvetUdAudioProcessor& proc;
    Refresher refresher;
    int makam = -1, karar = -1;
    std::array<float, 12> offsets {};
    std::array<bool, 12> inScale {};
};
