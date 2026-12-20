#pragma once

// Velvet Rewind – custom look & animated components (shared Velvet design)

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
        default: return { juce::Colour (0xffc59bff), juce::Colour (0xffff8fc7) }; // Modern – violet / rose
    }
}

// ---- theme: colours chosen for what this plugin does ----
inline const juce::Colour panelDark (0xff15102a);
inline const juce::Colour bgTop     (0xff1a1236);
inline const juce::Colour bgBottom  (0xff06040e);
inline const juce::Colour knobTop   (0xff3a3060);
inline const juce::Colour knobBottom (0xff141024);

inline float hash01 (int i)
{
    const float x = std::sin ((float) i * 12.9898f) * 43758.5453f;
    return x - std::floor (x);
}

//==============================================================================
class VelvetLookAndFeel : public juce::LookAndFeel_V4
{
public:
    juce::Colour accent  { 0xffc59bff };
    juce::Colour accent2 { 0xffff8fc7 };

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
// Animated swell view: the reversed reverb rising into the note (Pre-Verb) or after it (Reverse),
// optional forward tail, particles flowing towards the note, level meter.
class SwellDisplay : public juce::Component, private juce::Timer
{
public:
    SwellDisplay (VelvetRewindAudioProcessor& p, VelvetLookAndFeel& l) : proc (p), lnf (l)
    {
        setInterceptsMouseClicks (false, false);
        startTimerHz (60);
    }

    ~SwellDisplay() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (1.0f);

        g.setGradientFill (juce::ColourGradient (panelDark.brighter (0.08f), 0.0f, b.getY(),
                                                 juce::Colour (0xff0f0b18), 0.0f, b.getBottom(), false));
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
        const auto plot = inner.withTrimmedTop (6.0f);

        const bool preVerb = mode < 0.5f;
        const float L = juce::jmax (0.05f, lengthSec);
        const float tailSec = tail > 0.001f ? juce::jlimit (0.6f, 4.0f, 0.6f + 0.8f * L) : 0.0f;
        const float tailShown = tail > 0.001f ? juce::jmin (tailSec, L * 1.2f + 0.3f) : L * 0.25f;

        // time axis: Pre-Verb [-L .. +tailShown], note at 0; Reverse [-pad .. L + tailShown], note at 0
        const float t0 = preVerb ? -L : -0.12f * L;
        const float t1 = preVerb ? tailShown : L + tailShown;
        auto tx = [&] (float sec) { return plot.getX() + plot.getWidth() * (sec - t0) / (t1 - t0); };
        const float base = plot.getBottom(), H = plot.getHeight();

        const float swellStart = preVerb ? -L : 0.0f;   // where the swell begins
        const float swellEnd   = swellStart + L;         // loudest point
        const float noteX = tx (0.0f);

        // Glow around the note, following the dry level
        {
            const float rad = plot.getWidth() * (0.25f + 0.2f * dry);
            g.setGradientFill (juce::ColourGradient (lnf.accent2.withAlpha (0.08f + 0.22f * dry), noteX, base,
                                                     lnf.accent2.withAlpha (0.0f), noteX + rad, base, true));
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

        // Envelope model: swell u^p, then the forward tail
        const float p = vrw::shapeExponent (shape);
        const float tailAmp = 0.55f * tail;
        auto env = [&] (float sec)
        {
            if (sec >= swellStart && sec < swellEnd)
                return std::pow ((sec - swellStart) / L, p);
            if (sec >= swellEnd && tailAmp > 0.0f)
            {
                const float tt = sec - swellEnd;
                return tailAmp * std::exp (-6.9078f * tt / juce::jmax (0.1f, tailSec)) * (1.0f - std::exp (-tt / 0.02f));
            }
            return 0.0f;
        };
        auto secAt = [&] (float x) { return t0 + (t1 - t0) * (x - plot.getX()) / plot.getWidth(); };

        // Density bars
        const int bars = juce::jmax (40, (int) (plot.getWidth() / 5.0f));
        const float barW = plot.getWidth() / (float) bars;
        for (int i = 0; i < bars; ++i)
        {
            const float e = env (secAt (plot.getX() + ((float) i + 0.5f) * barW));
            if (e < 0.003f) continue;
            const float hs  = hash01 (i);
            const float wob = 0.55f + 0.45f * std::sin (t * (1.5f + 4.0f * motion) + hs * juce::MathConstants<float>::twoPi);
            const float h   = e * H * 0.85f * (0.35f + 0.65f * hs * wob);
            g.setColour (lnf.accent.withAlpha (0.12f + 0.22f * hs));
            g.fillRoundedRectangle (plot.getX() + (float) i * barW + 1.0f, base - h, juce::jmax (1.0f, barW - 2.0f), h, 1.5f);
        }

        // Envelope curve
        juce::Path curve;
        curve.startNewSubPath (plot.getX(), base);
        for (float x = plot.getX(); x <= plot.getRight(); x += 1.5f)
        {
            const float e = env (secAt (x)) * (1.0f + 0.04f * motion * std::sin (x * 0.07f + t * 4.0f));
            curve.lineTo (x, base - e * H * 0.85f);
        }

        juce::Path fill (curve);
        fill.lineTo (plot.getRight(), base);
        fill.closeSubPath();
        g.setGradientFill (juce::ColourGradient (lnf.accent.withAlpha (0.34f), 0.0f, plot.getY(),
                                                 lnf.accent.withAlpha (0.0f), 0.0f, base, false));
        g.fillPath (fill);

        g.setColour (lnf.accent2.withAlpha (0.14f));
        g.strokePath (curve, juce::PathStrokeType (7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setGradientFill (juce::ColourGradient (lnf.accent, plot.getX(), 0.0f, lnf.accent2, plot.getRight(), 0.0f, false));
        g.strokePath (curve, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Particles riding the swell towards its peak
        for (const auto& pt : particles)
        {
            const float sec = swellStart + pt.pos * L;
            const float x = tx (sec);
            const float y = base - env (sec) * H * 0.85f * pt.height;
            const float a = juce::jlimit (0.0f, 1.0f, pt.life) * (0.35f + 0.65f * pt.pos);
            g.setColour (lnf.accent2.withAlpha (0.25f * a));
            g.fillEllipse (juce::Rectangle<float> (9.0f, 9.0f).withCentre ({ x, y }));
            g.setColour (juce::Colours::white.withAlpha (0.85f * a));
            g.fillEllipse (juce::Rectangle<float> (3.0f, 3.0f).withCentre ({ x, y }));
        }

        // Note marker
        {
            const float glow = 0.35f + 0.65f * dry;
            g.setColour (lnf.accent2.withAlpha (0.18f * glow));
            g.fillRect (noteX - 4.0f, plot.getY(), 8.0f, H);
            g.setColour (juce::Colours::white.withAlpha (0.55f + 0.45f * dry));
            g.fillRect (noteX - 1.0f, plot.getY(), 2.0f, H);

            auto pill = juce::Rectangle<float> (54.0f, 18.0f).withCentre ({ noteX, plot.getY() + 9.0f });
            pill = pill.withX (juce::jlimit (plot.getX(), plot.getRight() - pill.getWidth(), pill.getX()));
            g.setColour (lnf.accent2.withAlpha (0.85f));
            g.fillRoundedRectangle (pill, 9.0f);
            g.setColour (juce::Colour (0xff120f1a));
            g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
            g.drawText ("NOTE", pill, juce::Justification::centred);
        }

        // Level meter (wet)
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
        g.drawText (preVerb ? "PRE-VERB  -  SWELL RISES INTO THE NOTE" : "REVERSE  -  SWELL AFTER THE NOTE", header, juce::Justification::centredLeft);

        juce::String info = juce::String (juce::roundToInt (L * 1000.0f)) + " ms";
        if (syncName.isNotEmpty() && syncName != "Free") info << " (" << syncName << ")";
        info << "   |   " << (preVerb ? "LATENCY " + juce::String (juce::roundToInt (latencyMs)) + " ms" : juce::String ("NO LATENCY"));
        if (duck < 0.98f) info << "   |   DUCK " << juce::String (juce::roundToInt (juce::Decibels::gainToDecibels (duck))) << " dB";
        g.drawText (info, header, juce::Justification::centredRight);

        g.setColour (juce::Colours::white.withAlpha (0.3f));
        g.setFont (juce::FontOptions (10.0f));
        auto label = [&] (float sec, const juce::String& txt)
        {
            const float x = tx (sec);
            g.drawText (txt, juce::Rectangle<float> (x - 40.0f, footer.getY(), 80.0f, footer.getHeight()), juce::Justification::centred);
        };
        if (preVerb) label (-L * 0.97f, "-" + juce::String (juce::roundToInt (L * 1000.0f)) + " ms");
        else         label (L, "+" + juce::String (juce::roundToInt (L * 1000.0f)) + " ms");
        label (0.0f, "0");
    }

private:
    void timerCallback() override
    {
        constexpr float dt = 1.0f / 60.0f;
        const float k = first ? 1.0f : 0.15f;
        first = false;

        auto approach = [] (float& v, float target, float amount) { v += (target - v) * amount; };
        approach (lengthSec, proc.swellLengthSec(), k);
        approach (shape,  proc.get ("shape"), k);
        approach (tail,   proc.get ("tail") / 100.0f, k);
        approach (motion, proc.get ("motion") / 100.0f, k);
        approach (mode,   proc.get ("mode"), first ? 1.0f : 0.5f);
        syncName = VelvetRewindAudioProcessor::syncNames[juce::jlimit (0, 6, (int) proc.get ("sync"))];
        latencyMs = 1000.0f * proc.swellLengthSec();

        const float lv = proc.wetLevel.load();
        level = juce::jmax (juce::jmin (1.0f, lv), level * 0.9f);
        const float dv = juce::jmin (1.0f, proc.dryLevel.load() * 2.0f);
        dry = juce::jmax (dv, dry * 0.88f);
        approach (duck, proc.duckGain.load(), 0.3f);

        t += dt;

        // particles: more and faster while sound is playing
        spawn += dt * (2.0f + 30.0f * juce::jmin (1.0f, lv * 4.0f));
        while (spawn >= 1.0f && particles.size() < 60)
        {
            spawn -= 1.0f;
            particles.push_back ({ 0.0f, 0.3f + 0.7f * rng.nextFloat(), 1.0f, 0.6f + 0.8f * rng.nextFloat() });
        }
        spawn = juce::jmin (spawn, 1.0f);

        const float speed = dt / juce::jlimit (0.4f, 3.0f, lengthSec);
        for (auto& pt : particles)
        {
            pt.pos += speed * pt.speed;
            if (pt.pos > 0.96f) pt.life -= dt * 6.0f;
        }
        particles.erase (std::remove_if (particles.begin(), particles.end(),
                                         [] (const Particle& p) { return p.pos >= 1.0f || p.life <= 0.0f; }),
                         particles.end());

        repaint();
    }

    struct Particle { float pos, height, life, speed; };

    VelvetRewindAudioProcessor& proc;
    VelvetLookAndFeel& lnf;
    juce::Random rng { 1234 };

    float lengthSec = 1.0f, shape = 50.0f, tail = 0.15f, motion = 0.35f, mode = 0.0f, latencyMs = 0.0f;
    float level = 0.0f, dry = 0.0f, duck = 1.0f, t = 0.0f, spawn = 0.0f;
    juce::String syncName;
    bool first = true;
    std::vector<Particle> particles;
};

// Preset selector: < name >, click the name for the full list
class PresetBar : public juce::Component, private juce::Timer
{
public:
    PresetBar (VelvetRewindAudioProcessor& p, VelvetLookAndFeel& l) : proc (p), lnf (l)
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

    VelvetRewindAudioProcessor& proc;
    VelvetLookAndFeel& lnf;
    int hoverZone = 1;
    bool hovering = false;
    float hoverAmt = 0.0f;
};

} // namespace velvet::ui
