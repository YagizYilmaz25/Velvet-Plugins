#pragma once

// Velvet Reverb – custom look & animated components

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

namespace velvet::ui
{

//==============================================================================
struct Theme { juce::Colour accent, accent2; };

inline Theme themeFor (int colorMode)
{
    switch (colorMode)
    {
        case 1:  return { juce::Colour (0xffffb35c), juce::Colour (0xffff6b4a) }; // 1970s – amber
        case 2:  return { juce::Colour (0xffff5fd2), juce::Colour (0xff5ff3ff) }; // 1980s – neon
        case 3:  return { juce::Colour (0xff9be37a), juce::Colour (0xffe0e36a) }; // Lo-Fi – phosphor
        default: return { juce::Colour (0xff8fc9ff), juce::Colour (0xffb7a6ff) }; // Modern – ice blue / periwinkle
    }
}

// ---- theme: colours chosen for what this plugin does ----
inline const juce::Colour panelDark (0xff0d1428);
inline const juce::Colour bgTop     (0xff111c38);
inline const juce::Colour bgBottom  (0xff04070f);
inline const juce::Colour knobTop   (0xff2d3c62);
inline const juce::Colour knobBottom (0xff0e1426);

inline float hash01 (int i)
{
    const float x = std::sin ((float) i * 12.9898f) * 43758.5453f;
    return x - std::floor (x);
}

//==============================================================================
class VelvetLookAndFeel : public juce::LookAndFeel_V4
{
public:
    juce::Colour accent  { 0xff8fc9ff };
    juce::Colour accent2 { 0xffb7a6ff };

    VelvetLookAndFeel()
    {
        setColour (juce::Slider::textBoxTextColourId,       juce::Colours::white.withAlpha (0.9f));
        setColour (juce::Slider::textBoxOutlineColourId,    juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxHighlightColourId,  juce::Colours::white.withAlpha (0.2f));
        setColour (juce::Label::textColourId,               juce::Colours::white.withAlpha (0.6f));
        setColour (juce::TextEditor::backgroundColourId,    panelDark);
        setColour (juce::TextEditor::outlineColourId,       juce::Colours::transparentBlack);
        setColour (juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
    }

    juce::Label* createSliderTextBox (juce::Slider& s) override
    {
        auto* l = LookAndFeel_V4::createSliderTextBox (s);
        l->setFont (juce::FontOptions (13.0f, juce::Font::bold));
        l->setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.85f));
        l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
        l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
        return l;
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider& slider) override
    {
        const float hover = (float) slider.getProperties().getWithDefault ("hover", 0.0f);

        const auto  area   = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
        const float radius = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f - 6.0f;
        const auto  centre = area.getCentre();
        const float angle  = startAngle + pos * (endAngle - startAngle);

        if (radius < 8.0f)
            return;

        // Track
        juce::Path track;
        track.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, startAngle, endAngle, true);
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.strokePath (track, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Value arc with glow
        juce::Path value;
        value.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, startAngle, angle, true);

        for (int i = 3; i >= 1; --i)
        {
            g.setColour (accent.withAlpha ((0.05f + 0.06f * hover) * (float) (4 - i)));
            g.strokePath (value, juce::PathStrokeType (4.0f + (float) i * (3.0f + 2.0f * hover),
                                                       juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        g.setGradientFill (juce::ColourGradient (accent2, centre.x - radius, centre.y + radius,
                                                 accent,  centre.x + radius, centre.y - radius, false));
        g.strokePath (value, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Knob body
        const float kr = radius - 10.0f - 1.5f * hover;
        const auto body = juce::Rectangle<float> (kr * 2.0f, kr * 2.0f).withCentre (centre);

        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillEllipse (body.translated (0.0f, 3.0f).expanded (1.0f));

        g.setGradientFill (juce::ColourGradient (velvet::ui::knobTop, centre.x, body.getY(),
                                                 velvet::ui::knobBottom, centre.x, body.getBottom(), false));
        g.fillEllipse (body);

        g.setColour (juce::Colours::white.withAlpha (0.07f + 0.12f * hover));
        g.drawEllipse (body.reduced (0.5f), 1.0f);

        // Pointer
        const auto p1 = centre.getPointOnCircumference (kr * 0.30f, angle);
        const auto p2 = centre.getPointOnCircumference (kr * 0.82f, angle);
        g.setColour (accent.withAlpha (0.35f + 0.3f * hover));
        g.drawLine ({ p1, p2 }, 6.0f);
        g.setColour (juce::Colours::white);
        g.drawLine ({ p1, p2 }, 2.2f);

        // Dot at the end of the arc
        const auto dot = centre.getPointOnCircumference (radius, angle);
        g.setColour (accent2.withAlpha (0.35f));
        g.fillEllipse (juce::Rectangle<float> (10.0f, 10.0f).withCentre (dot));
        g.setColour (juce::Colours::white);
        g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f).withCentre (dot));
    }
};

//==============================================================================
// Rotary slider with an animated hover / drag glow.
class AnimatedKnob : public juce::Slider, private juce::Timer
{
public:
    AnimatedKnob()
    {
        setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        setTextBoxStyle (juce::Slider::TextBoxBelow, false, 90, 20);
        setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                             juce::MathConstants<float>::pi * 2.75f, true);
        setMouseDragSensitivity (220);
        setColour (juce::Slider::textBoxOutlineColourId,    juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxTextColourId,       juce::Colours::white.withAlpha (0.85f));
        getProperties().set ("hover", 0.0f);
        startTimerHz (60);
    }

    ~AnimatedKnob() override { stopTimer(); }

private:
    void timerCallback() override
    {
        const float target = isMouseOverOrDragging() ? (isMouseButtonDown() ? 1.0f : 0.7f) : 0.0f;
        if (std::abs (hover - target) > 0.002f)
        {
            hover += (target - hover) * 0.18f;
            getProperties().set ("hover", hover);
            repaint();
        }
    }

    float hover = 0.0f;
};

//==============================================================================
// Pill-shaped selector with a sliding, glowing highlight.
class SegmentedControl : public juce::Component, private juce::Timer
{
public:
    SegmentedControl (juce::RangedAudioParameter& param, const juce::StringArray& itemNames, VelvetLookAndFeel& l)
        : items (itemNames), lnf (l),
          attachment (param, [this] (float v) { selected = juce::roundToInt (v); startTimerHz (60); }, nullptr)
    {
        attachment.sendInitialUpdate();
        pillPos = (float) selected;
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    ~SegmentedControl() override { stopTimer(); }

    void setFontSize (float s) { fontSize = s; repaint(); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        const float r = b.getHeight() * 0.5f;
        const int n = juce::jmax (1, items.size());
        const float segW = b.getWidth() / (float) n;

        g.setColour (panelDark);
        g.fillRoundedRectangle (b, r);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawRoundedRectangle (b.reduced (0.5f), r, 1.0f);

        if (hoverIdx >= 0 && hoverIdx != selected)
        {
            g.setColour (juce::Colours::white.withAlpha (0.05f));
            g.fillRoundedRectangle (juce::Rectangle<float> (b.getX() + (float) hoverIdx * segW, b.getY(), segW, b.getHeight()).reduced (3.0f), r - 3.0f);
        }

        const auto pill = juce::Rectangle<float> (b.getX() + pillPos * segW, b.getY(), segW, b.getHeight()).reduced (3.0f);
        g.setColour (lnf.accent.withAlpha (0.22f));
        g.fillRoundedRectangle (pill.expanded (3.0f), r);
        g.setGradientFill (juce::ColourGradient (lnf.accent, pill.getX(), 0.0f, lnf.accent2, pill.getRight(), 0.0f, false));
        g.fillRoundedRectangle (pill, pill.getHeight() * 0.5f);

        g.setFont (juce::FontOptions (fontSize, juce::Font::bold));
        for (int i = 0; i < n; ++i)
        {
            const float onPill = juce::jlimit (0.0f, 1.0f, 1.0f - std::abs ((float) i - pillPos) * 2.0f);
            const auto textCol = juce::Colours::white.withAlpha (i == hoverIdx ? 0.9f : 0.6f)
                                     .interpolatedWith (juce::Colour (0xff120f1a), onPill);
            g.setColour (textCol);
            g.drawText (items[i], juce::Rectangle<float> (b.getX() + (float) i * segW, b.getY(), segW, b.getHeight()),
                        juce::Justification::centred);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        attachment.setValueAsCompleteGesture ((float) indexAt (e.position.x));
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const int idx = indexAt (e.position.x);
        if (idx != hoverIdx) { hoverIdx = idx; repaint(); }
    }

    void mouseExit (const juce::MouseEvent&) override { hoverIdx = -1; repaint(); }

private:
    int indexAt (float x) const
    {
        const int n = juce::jmax (1, items.size());
        return juce::jlimit (0, n - 1, (int) (x / (float) juce::jmax (1, getWidth()) * (float) n));
    }

    void timerCallback() override
    {
        pillPos += ((float) selected - pillPos) * 0.2f;
        if (std::abs ((float) selected - pillPos) < 0.002f)
        {
            pillPos = (float) selected;
            stopTimer();
        }
        repaint();
    }

    juce::StringArray items;
    VelvetLookAndFeel& lnf;
    float fontSize = 13.0f;
    int selected = 0;
    int hoverIdx = -1;
    float pillPos = 0.0f;
    juce::ParameterAttachment attachment;
};

//==============================================================================
// Freeze toggle that glows and pulses while active.
class FreezeButton : public juce::ToggleButton, private juce::Timer
{
public:
    explicit FreezeButton (VelvetLookAndFeel& l) : juce::ToggleButton ("FREEZE"), lnf (l)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        startTimerHz (60);
    }

    ~FreezeButton() override { stopTimer(); }

    void paintButton (juce::Graphics& g, bool isOver, bool) override
    {
        auto b = getLocalBounds().toFloat().reduced (5.0f);
        const float r = b.getHeight() * 0.5f;
        const float pulse = onAmount * (0.65f + 0.35f * std::sin (phase));

        if (onAmount > 0.01f)
        {
            g.setColour (lnf.accent2.withAlpha (0.28f * pulse));
            g.fillRoundedRectangle (b.expanded (4.0f * pulse), r + 4.0f * pulse);
        }

        g.setColour (panelDark.interpolatedWith (lnf.accent2.darker (0.6f), onAmount));
        g.fillRoundedRectangle (b, r);
        g.setColour (lnf.accent2.withAlpha (0.25f + 0.6f * onAmount + (isOver ? 0.15f : 0.0f)));
        g.drawRoundedRectangle (b.reduced (0.5f), r, 1.2f);

        // Snowflake icon
        const juce::Point<float> c (b.getX() + r + 2.0f, b.getCentreY());
        const float len = r * 0.48f;
        g.setColour (juce::Colours::white.withAlpha (0.55f + 0.45f * onAmount));
        for (int i = 0; i < 3; ++i)
        {
            const float a = juce::MathConstants<float>::pi * (float) i / 3.0f + phase * 0.15f * onAmount;
            g.drawLine ({ c.getPointOnCircumference (len, a), c.getPointOnCircumference (len, a + juce::MathConstants<float>::pi) }, 1.6f);
        }

        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (0.7f + 0.3f * onAmount));
        g.drawText ("FREEZE", b.withTrimmedLeft (r * 2.0f), juce::Justification::centredLeft);
    }

private:
    void timerCallback() override
    {
        const float target = getToggleState() ? 1.0f : 0.0f;
        const bool animating = std::abs (onAmount - target) > 0.002f;
        onAmount += (target - onAmount) * 0.15f;
        if (onAmount > 0.01f) phase += 0.09f;
        if (animating || onAmount > 0.01f)
            repaint();
    }

    VelvetLookAndFeel& lnf;
    float onAmount = 0.0f, phase = 0.0f;
};

//==============================================================================
// Animated impulse-response view: early reflections, decay envelope,
// shimmering density bars and ripples driven by the live reverb level.
class SpaceDisplay : public juce::Component, private juce::Timer
{
public:
    SpaceDisplay (VelvetReverbAudioProcessor& p, VelvetLookAndFeel& l) : proc (p), lnf (l)
    {
        setInterceptsMouseClicks (false, false);
        startTimerHz (60);
    }

    ~SpaceDisplay() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (1.0f);

        g.setGradientFill (juce::ColourGradient (velvet::ui::panelDark.brighter (0.08f), 0.0f, b.getY(),
                                                 juce::Colour (0xff0f0d16), 0.0f, b.getBottom(), false));
        g.fillRoundedRectangle (b, 14.0f);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawRoundedRectangle (b, 14.0f, 1.0f);

        juce::Graphics::ScopedSaveState save (g);
        {
            juce::Path clip;
            clip.addRoundedRectangle (b, 14.0f);
            g.reduceClipRegion (clip);
        }

        auto inner  = b.reduced (18.0f, 12.0f);
        auto header = inner.removeFromTop (18.0f);
        auto footer = inner.removeFromBottom (16.0f);
        auto meter  = inner.removeFromRight (8.0f);
        inner.removeFromRight (14.0f);
        const auto plot = inner;

        const float preS  = pre * 0.001f;
        const float total = juce::jmax (0.8f, preS + decay * 1.1f);
        const float base  = plot.getBottom();
        const float H     = plot.getHeight();

        // Warped time axis: stretches the first milliseconds so early reflections are readable
        constexpr float warp = 0.6f;
        auto tx = [&] (float sec)
        {
            return plot.getX() + plot.getWidth() * std::pow (juce::jlimit (0.0f, 1.0f, sec / total), warp);
        };
        auto secAt = [&] (float xFrac) { return total * std::pow (juce::jlimit (0.0f, 1.0f, xFrac), 1.0f / warp); };

        // Ambient glow following the level
        {
            const auto c = juce::Point<float> (tx (preS), base);
            const float rad = plot.getWidth() * (0.35f + 0.25f * level);
            g.setGradientFill (juce::ColourGradient (lnf.accent.withAlpha (0.10f + 0.20f * level), c.x, c.y,
                                                     lnf.accent.withAlpha (0.0f), c.x + rad, c.y, true));
            g.fillRect (b);
        }

        // Grid
        g.setColour (juce::Colours::white.withAlpha (0.035f));
        for (int i = 1; i < 8; ++i)
            g.drawVerticalLine ((int) (plot.getX() + plot.getWidth() * (float) i / 8.0f), plot.getY(), base);
        for (int i = 1; i < 4; ++i)
            g.drawHorizontalLine ((int) (base - H * (float) i / 4.0f), plot.getX(), plot.getRight());
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.drawHorizontalLine ((int) base, plot.getX(), plot.getRight());

        // Ripples
        const juce::Point<float> origin (tx (preS), base);
        for (const auto& rp : ripples)
        {
            const float rad = rp.age * plot.getWidth() * 0.9f;
            g.setColour (lnf.accent.withAlpha ((1.0f - rp.age) * rp.strength * 0.4f));
            g.drawEllipse (origin.x - rad, origin.y - rad, rad * 2.0f, rad * 2.0f, 1.5f);
        }

        // Late envelope model
        const float lateAmp = std::sqrt (juce::jlimit (0.0f, 1.0f, el));
        const float rise    = 0.015f + 0.08f * (1.0f - diff);
        auto env = [&] (float sec)
        {
            const float tt = sec - preS;
            if (tt < 0.0f) return 0.0f;
            float e = std::exp (-6.9078f * tt / juce::jmax (0.05f, decay));
            e += (1.0f - e) * frz;
            return lateAmp * e * (1.0f - std::exp (-tt / rise));
        };

        // Density bars
        const int bars = juce::jmax (40, (int) (plot.getWidth() / 5.0f));
        const float barW = plot.getWidth() / (float) bars;
        for (int i = 0; i < bars; ++i)
        {
            const float e = env (secAt (((float) i + 0.5f) / (float) bars));
            if (e < 0.003f) continue;
            const float hs  = hash01 (i);
            const float wob = 0.55f + 0.45f * std::sin (t * (1.2f + 4.0f * mod) + hs * juce::MathConstants<float>::twoPi);
            const float h   = e * H * 0.85f * (0.3f + 0.7f * hs * wob);
            g.setColour (lnf.accent.withAlpha (0.14f + 0.22f * hs));
            g.fillRoundedRectangle (plot.getX() + (float) i * barW + 1.0f, base - h, juce::jmax (1.0f, barW - 2.0f), h, 1.5f);
        }

        // Envelope curve
        juce::Path curve;
        curve.startNewSubPath (plot.getX(), base);
        for (float x = plot.getX(); x <= plot.getRight(); x += 2.0f)
        {
            const float sec = secAt ((x - plot.getX()) / plot.getWidth());
            const float e = env (sec) * (1.0f + 0.05f * mod * std::sin (x * 0.06f + t * 4.0f));
            curve.lineTo (x, base - e * H * 0.85f);
        }

        juce::Path fill (curve);
        fill.lineTo (plot.getRight(), base);
        fill.closeSubPath();
        g.setGradientFill (juce::ColourGradient (lnf.accent.withAlpha (0.32f), 0.0f, plot.getY(),
                                                 lnf.accent.withAlpha (0.0f), 0.0f, base, false));
        g.fillPath (fill);

        g.setColour (lnf.accent2.withAlpha (0.14f));
        g.strokePath (curve, juce::PathStrokeType (7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setGradientFill (juce::ColourGradient (lnf.accent2, plot.getX(), 0.0f, lnf.accent, plot.getRight(), 0.0f, false));
        g.strokePath (curve, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Early reflections
        static constexpr float taps[10][2] = { { 4.3f, 0.84f }, { 9.7f, 0.71f }, { 14.9f, 0.62f }, { 21.1f, 0.55f }, { 27.7f, 0.47f },
                                               { 34.3f, 0.41f }, { 42.1f, 0.35f }, { 50.9f, 0.30f }, { 60.7f, 0.25f }, { 71.3f, 0.21f } };
        static constexpr float erModeScale[4] = { 0.5f, 0.75f, 1.2f, 0.4f };
        const float erAmp   = std::sqrt (juce::jlimit (0.0f, 1.0f, 1.0f - el)) * (1.0f - frz);
        const float erScale = (0.5f + size) * erModeScale[juce::jlimit (0, 3, mode)];

        if (erAmp > 0.01f)
        {
            for (int k = 0; k < 10; ++k)
            {
                const float x = tx (preS + taps[k][0] * 0.001f * erScale);
                const float h = taps[k][1] * erAmp * H * 0.9f * (0.92f + 0.08f * std::sin (t * 3.0f + (float) k));
                g.setColour (lnf.accent2.withAlpha (0.25f));
                g.fillRect (x - 2.5f, base - h, 5.0f, h);
                g.setColour (lnf.accent2);
                g.fillRect (x - 1.0f, base - h, 2.0f, h);
                g.setColour (juce::Colours::white);
                g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f).withCentre ({ x, base - h }));
            }
        }

        // Level meter
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.fillRoundedRectangle (meter, 4.0f);
        const float db   = juce::Decibels::gainToDecibels (level, -60.0f);
        const float norm = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
        if (norm > 0.0f)
        {
            const auto filled = meter.withTop (meter.getBottom() - meter.getHeight() * norm);
            g.setGradientFill (juce::ColourGradient (lnf.accent, 0.0f, meter.getBottom(), lnf.accent2, 0.0f, meter.getY(), false));
            g.fillRoundedRectangle (filled, 4.0f);
        }

        // Text
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (0.4f));
        g.drawText ("IMPULSE RESPONSE", header, juce::Justification::centredLeft);

        const juce::String info = juce::String (decay, 2) + " s   |   PRE " + juce::String ((int) pre) + " ms   |   SIZE "
                                  + juce::String ((int) (size * 100.0f)) + "%";
        g.drawText (info, header, juce::Justification::centredRight);

        if (frz > 0.02f)
        {
            g.setColour (lnf.accent2.withAlpha (frz * (0.6f + 0.4f * std::sin (t * 4.0f))));
            g.drawText ("FROZEN", header, juce::Justification::centred);
        }

        g.setColour (juce::Colours::white.withAlpha (0.3f));
        g.setFont (juce::FontOptions (10.0f));
        g.drawText ("0 s", footer.withWidth (40.0f).withX (plot.getX()), juce::Justification::centredLeft);
        g.drawText (juce::String (total, 1) + " s", footer.withX (plot.getRight() - 60.0f).withWidth (60.0f),
                    juce::Justification::centredRight);
    }

private:
    void timerCallback() override
    {
        constexpr float dt = 1.0f / 60.0f;
        const float k = first ? 1.0f : 0.12f;
        first = false;

        auto approach = [] (float& v, float target, float amount) { v += (target - v) * amount; };
        approach (decay, proc.get ("decay"), k);
        approach (size,  proc.get ("size") / 100.0f, k);
        approach (pre,   proc.get ("predelay"), k);
        approach (el,    proc.get ("earlylate") / 100.0f, k);
        approach (diff,  proc.get ("diffusion") / 100.0f, k);
        approach (mod,   proc.get ("moddepth") / 100.0f, k);
        approach (frz,   proc.get ("freeze") > 0.5f ? 1.0f : 0.0f, first ? 1.0f : 0.07f);
        mode = (int) proc.get ("mode");

        const float lv = proc.wetLevel.load();
        level = juce::jmax (juce::jmin (1.0f, lv), level * 0.9f);

        t += dt;
        sinceRipple += dt;
        if (lv > 0.01f && sinceRipple > 0.2f && ripples.size() < 14)
        {
            ripples.push_back ({ 0.0f, juce::jmin (1.0f, lv * 3.0f) });
            sinceRipple = 0.0f;
        }

        for (auto& rp : ripples)
            rp.age += dt / (0.8f + 1.4f * size);

        ripples.erase (std::remove_if (ripples.begin(), ripples.end(), [] (const Ripple& r) { return r.age >= 1.0f; }),
                       ripples.end());

        repaint();
    }

    struct Ripple { float age, strength; };

    VelvetReverbAudioProcessor& proc;
    VelvetLookAndFeel& lnf;

    float decay = 2.5f, size = 0.6f, pre = 15.0f, el = 0.7f, diff = 0.75f, mod = 0.4f, frz = 0.0f;
    float level = 0.0f, t = 0.0f, sinceRipple = 1.0f;
    int mode = 2;
    bool first = true;
    std::vector<Ripple> ripples;
};


//==============================================================================
// Preset selector: < name >, click the name for the full list
class PresetBar : public juce::Component, private juce::Timer
{
public:
    PresetBar (VelvetReverbAudioProcessor& p, VelvetLookAndFeel& l) : proc (p), lnf (l)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        startTimerHz (15);
    }
    ~PresetBar() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (1.0f);
        const float r = b.getHeight() * 0.5f;
        g.setColour (panelDark);
        g.fillRoundedRectangle (b, r);
        g.setColour (lnf.accent.withAlpha (0.25f + 0.25f * hoverAmt));
        g.drawRoundedRectangle (b, r, 1.0f);

        const auto left = arrowArea (true), right = arrowArea (false);
        auto arrow = [&] (juce::Rectangle<float> a, bool isLeft, bool hot)
        {
            juce::Path t;
            const auto c = a.getCentre();
            if (isLeft) t.addTriangle (c.x + 4, c.y - 6, c.x + 4, c.y + 6, c.x - 4, c.y);
            else        t.addTriangle (c.x - 4, c.y - 6, c.x - 4, c.y + 6, c.x + 4, c.y);
            g.setColour ((hot ? lnf.accent2 : juce::Colours::white).withAlpha (hot ? 1.0f : 0.6f));
            g.fillPath (t);
        };
        arrow (left, true, hoverZone == 0);
        arrow (right, false, hoverZone == 2);

        g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (0.9f));
        g.drawText (proc.getProgramName (proc.getCurrentProgram()), b.reduced (36.0f, 0.0f), juce::Justification::centred);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int n = proc.getNumPrograms();
        const int cur = proc.getCurrentProgram();
        if (arrowArea (true).contains (e.position))       proc.applyPreset ((cur - 1 + n) % n);
        else if (arrowArea (false).contains (e.position)) proc.applyPreset ((cur + 1) % n);
        else
        {
            juce::PopupMenu menu;
            menu.addSectionHeader ("PRESETS");
            for (int i = 0; i < n; ++i) menu.addItem (i + 1, proc.getProgramName (i), true, i == cur);
            juce::Component::SafePointer<PresetBar> safe (this);
            menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe] (int r)
            {
                if (safe != nullptr && r > 0) safe->proc.applyPreset (r - 1);
            });
        }
        repaint();
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const int z = arrowArea (true).contains (e.position) ? 0 : (arrowArea (false).contains (e.position) ? 2 : 1);
        if (z != hoverZone) { hoverZone = z; repaint(); }
    }
    void mouseEnter (const juce::MouseEvent&) override { hovering = true; }
    void mouseExit (const juce::MouseEvent&) override  { hovering = false; hoverZone = 1; repaint(); }

private:
    juce::Rectangle<float> arrowArea (bool left) const
    {
        const auto b = getLocalBounds().toFloat();
        return left ? b.withWidth (34.0f) : b.withLeft (b.getRight() - 34.0f);
    }

    void timerCallback() override
    {
        const float t = hovering ? 1.0f : 0.0f;
        hoverAmt += (t - hoverAmt) * 0.3f;
        repaint();
    }

    VelvetReverbAudioProcessor& proc;
    VelvetLookAndFeel& lnf;
    int hoverZone = 1;
    bool hovering = false;
    float hoverAmt = 0.0f;
};

} // namespace velvet::ui
