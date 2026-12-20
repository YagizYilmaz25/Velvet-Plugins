#pragma once

// Velvet Comp – custom look & animated components (shared Velvet design)

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

namespace velvet::ui
{

//==============================================================================
struct Theme { juce::Colour accent, accent2; };

inline Theme themeFor (int mode)
{
    switch (mode)
    {
        case 1:  return { juce::Colour (0xff5fb8ff), juce::Colour (0xff9df0ff) }; // FET – electric blue
        case 2:  return { juce::Colour (0xffff8a5c), juce::Colour (0xffffc56b) }; // Opto – warm glow
        case 3:  return { juce::Colour (0xff6fe3b0), juce::Colour (0xffb7f5a0) }; // Clean – mint
        default: return { juce::Colour (0xffffb347), juce::Colour (0xffff6f61) }; // Bus – console amber
    }
}

// ---- theme: colours chosen for what this plugin does ----
inline const juce::Colour panelDark (0xff17131c);
inline const juce::Colour bgTop     (0xff1d1722);
inline const juce::Colour bgBottom  (0xff070509);
inline const juce::Colour knobTop   (0xff3b3442);
inline const juce::Colour knobBottom (0xff141117);

inline float hash01 (int i)
{
    const float x = std::sin ((float) i * 12.9898f) * 43758.5453f;
    return x - std::floor (x);
}

//==============================================================================
class VelvetLookAndFeel : public juce::LookAndFeel_V4
{
public:
    juce::Colour accent  { 0xffffb347 };
    juce::Colour accent2 { 0xffff6f61 };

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
// Pill toggle (AUTO REL, AUTO GAIN, ALL) with a glowing "on" state.
class PillToggle : public juce::ToggleButton, private juce::Timer
{
public:
    PillToggle (const juce::String& caption, VelvetLookAndFeel& l) : lnf (l)
    {
        setButtonText (caption);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        startTimerHz (60);
    }
    ~PillToggle() override { stopTimer(); }

    void paintButton (juce::Graphics& g, bool isOver, bool) override
    {
        const auto b = getLocalBounds().toFloat().reduced (2.0f);
        const float r = b.getHeight() * 0.5f;
        const float dim = isEnabled() ? 1.0f : 0.35f;

        if (onAmount > 0.01f)
        {
            g.setColour (lnf.accent.withAlpha (0.25f * onAmount * dim));
            g.fillRoundedRectangle (b.expanded (2.0f), r + 2.0f);
        }
        g.setColour (panelDark);
        g.fillRoundedRectangle (b, r);
        if (onAmount > 0.01f)
        {
            g.setGradientFill (juce::ColourGradient (lnf.accent.withAlpha (onAmount * dim), b.getX(), 0.0f,
                                                     lnf.accent2.withAlpha (onAmount * dim), b.getRight(), 0.0f, false));
            g.fillRoundedRectangle (b, r);
        }
        g.setColour (juce::Colours::white.withAlpha ((isOver ? 0.18f : 0.08f) * dim));
        g.drawRoundedRectangle (b, r, 1.0f);

        // LED
        const auto led = juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ b.getX() + 14.0f, b.getCentreY() });
        g.setColour ((onAmount > 0.5f ? juce::Colour (0xff120f1a) : juce::Colours::white.withAlpha (0.25f)).withMultipliedAlpha (dim));
        g.fillEllipse (led);

        g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (0.75f * dim).interpolatedWith (juce::Colour (0xff120f1a), onAmount * dim));
        g.drawText (getButtonText(), b.withTrimmedLeft (18.0f), juce::Justification::centred);
    }

private:
    void timerCallback() override
    {
        const float target = getToggleState() ? 1.0f : 0.0f;
        if (std::abs (onAmount - target) > 0.002f) { onAmount += (target - onAmount) * 0.2f; repaint(); }
    }

    VelvetLookAndFeel& lnf;
    float onAmount = 0.0f;
};

//==============================================================================
// Main view: scrolling level/gain-reduction history, the transfer curve with a live dot,
// and IN / GR / OUT meters.
class CompDisplay : public juce::Component, private juce::Timer
{
public:
    CompDisplay (VelvetCompAudioProcessor& p, VelvetLookAndFeel& l) : proc (p), lnf (l)
    {
        setInterceptsMouseClicks (false, false);
        hist.resize (kHist);
        startTimerHz (60);
    }
    ~CompDisplay() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (1.0f);
        g.setGradientFill (juce::ColourGradient (panelDark.brighter (0.08f), 0.0f, b.getY(),
                                                 juce::Colour (0xff0e0b11), 0.0f, b.getBottom(), false));
        g.fillRoundedRectangle (b, 14.0f);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawRoundedRectangle (b, 14.0f, 1.0f);

        auto inner = b.reduced (16.0f, 12.0f);
        auto header = inner.removeFromTop (18.0f);
        inner.removeFromTop (6.0f);

        auto meters = inner.removeFromRight (96.0f);
        inner.removeFromRight (14.0f);
        auto curveArea = inner.removeFromRight (inner.getHeight());
        inner.removeFromRight (16.0f);
        const auto histArea = inner;

        drawHeader (g, header);
        drawHistory (g, histArea);
        drawCurve (g, curveArea);
        drawMeters (g, meters);
    }

private:
    static constexpr int kHist = 360;
    struct Frame { float in = -100.0f, out = -100.0f, gr = 0.0f; };

    static float dbOf (float g) { return juce::Decibels::gainToDecibels (g, -100.0f); }

    void drawHeader (juce::Graphics& g, juce::Rectangle<float> r)
    {
        static const char* desc[] = { "BUS  -  VCA GLUE FOR DRUMS AND THE MIX",
                                      "FET  -  FAST, AGGRESSIVE, UP FRONT",
                                      "OPTO  -  SMOOTH, MUSICAL LEVELING",
                                      "CLEAN  -  TRANSPARENT CONTROL" };
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (0.42f));
        juce::String d = desc[juce::jlimit (0, 3, mode)];
        if (mode == 1 && allOn) d = "FET  -  ALL BUTTONS IN: SMASH";
        g.drawText (d, r, juce::Justification::centredLeft);

        juce::String info;
        info << "GR " << juce::String (grShown, 1) << " dB";
        if (autoRel) info << "   |   AUTO RELEASE";
        g.drawText (info, r, juce::Justification::centredRight);
    }

    void drawHistory (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setColour (juce::Colours::white.withAlpha (0.025f));
        g.fillRoundedRectangle (r, 8.0f);

        // dB grid (input/output: -60..0 from the bottom)
        g.setFont (juce::FontOptions (9.5f));
        for (int db = -12; db >= -48; db -= 12)
        {
            const float y = r.getBottom() - r.getHeight() * (1.0f + (float) db / 60.0f);
            g.setColour (juce::Colours::white.withAlpha (0.05f));
            g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
            g.setColour (juce::Colours::white.withAlpha (0.22f));
            g.drawText (juce::String (db), juce::Rectangle<float> (r.getX() + 4.0f, y - 12.0f, 30.0f, 11.0f), juce::Justification::centredLeft);
        }

        const int n = (int) hist.size();
        const float dx = r.getWidth() / (float) (n - 1);
        auto yLvl = [&] (float db) { return r.getBottom() - r.getHeight() * juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f); };
        auto yGr  = [&] (float gr) { return r.getY() + 0.5f * r.getHeight() * juce::jlimit (0.0f, 1.0f, gr / 24.0f); };

        juce::Path inPath, outPath, grPath;
        inPath.startNewSubPath (r.getX(), r.getBottom());
        grPath.startNewSubPath (r.getX(), r.getY());
        for (int i = 0; i < n; ++i)
        {
            const auto& f = hist[(size_t) ((head + i) % n)];
            const float x = r.getX() + (float) i * dx;
            inPath.lineTo (x, yLvl (f.in));
            if (i == 0) outPath.startNewSubPath (x, yLvl (f.out)); else outPath.lineTo (x, yLvl (f.out));
            grPath.lineTo (x, yGr (f.gr));
        }
        inPath.lineTo (r.getRight(), r.getBottom());
        inPath.closeSubPath();
        grPath.lineTo (r.getRight(), r.getY());
        grPath.closeSubPath();

        g.setColour (juce::Colours::white.withAlpha (0.13f));
        g.fillPath (inPath);

        g.setColour (lnf.accent.withAlpha (0.14f));
        g.strokePath (outPath, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (lnf.accent.withAlpha (0.85f));
        g.strokePath (outPath, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        g.setGradientFill (juce::ColourGradient (lnf.accent2.withAlpha (0.42f), 0.0f, r.getY(),
                                                 lnf.accent2.withAlpha (0.06f), 0.0f, yGr (24.0f), false));
        g.fillPath (grPath);
        g.setColour (lnf.accent2.withAlpha (0.9f));
        juce::Path grLine;
        for (int i = 0; i < n; ++i)
        {
            const auto& f = hist[(size_t) ((head + i) % n)];
            const float x = r.getX() + (float) i * dx;
            if (i == 0) grLine.startNewSubPath (x, yGr (f.gr)); else grLine.lineTo (x, yGr (f.gr));
        }
        g.strokePath (grLine, juce::PathStrokeType (1.4f));

        // threshold line
        const float ty = yLvl (threshold);
        g.setColour (lnf.accent.withAlpha (0.45f));
        const float dashes[] = { 4.0f, 4.0f };
        g.drawDashedLine ({ r.getX(), ty, r.getRight(), ty }, dashes, 2, 1.0f);

        g.setFont (juce::FontOptions (9.5f));
        g.setColour (juce::Colours::white.withAlpha (0.32f));
        for (int db = -12; db >= -48; db -= 12)
        {
            const float y = r.getBottom() - r.getHeight() * (1.0f + (float) db / 60.0f);
            g.drawText (juce::String (db), juce::Rectangle<float> (r.getX() + 4.0f, y - 12.0f, 30.0f, 11.0f), juce::Justification::centredLeft);
        }

        g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
        g.setColour (lnf.accent2.withAlpha (0.8f));
        g.drawText ("GAIN REDUCTION", r.reduced (8.0f, 4.0f), juce::Justification::topRight);
        g.setColour (lnf.accent.withAlpha (0.7f));
        g.drawText ("OUTPUT", r.reduced (8.0f, 4.0f), juce::Justification::bottomRight);
    }

    void drawCurve (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setColour (juce::Colours::white.withAlpha (0.025f));
        g.fillRoundedRectangle (r, 8.0f);
        const auto plot = r.reduced (8.0f);

        auto px = [&] (float db) { return plot.getX() + plot.getWidth() * (db + 60.0f) / 60.0f; };
        auto py = [&] (float db) { return plot.getBottom() - plot.getHeight() * juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f); };

        g.setColour (juce::Colours::white.withAlpha (0.05f));
        for (int db = -12; db >= -48; db -= 12)
        {
            g.drawVerticalLine ((int) px ((float) db), plot.getY(), plot.getBottom());
            g.drawHorizontalLine ((int) py ((float) db), plot.getX(), plot.getRight());
        }
        g.setColour (juce::Colours::white.withAlpha (0.1f));
        g.drawLine (px (-60.0f), py (-60.0f), px (0.0f), py (0.0f), 1.0f);

        juce::Path curve;
        for (int i = 0; i <= 120; ++i)
        {
            const float x = -60.0f + 0.5f * (float) i;
            const float y = x + vcomp::gainComputerDb (x, settings);
            if (i == 0) curve.startNewSubPath (px (x), py (y)); else curve.lineTo (px (x), py (y));
        }
        g.setColour (lnf.accent.withAlpha (0.18f));
        g.strokePath (curve, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setGradientFill (juce::ColourGradient (lnf.accent, plot.getX(), plot.getBottom(), lnf.accent2, plot.getRight(), plot.getY(), false));
        g.strokePath (curve, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // live dot
        if (dotIn > -60.0f)
        {
            const float x = juce::jmin (0.0f, dotIn);
            const juce::Point<float> c (px (x), py (x + vcomp::gainComputerDb (x, settings)));
            g.setColour (lnf.accent2.withAlpha (0.3f));
            g.fillEllipse (juce::Rectangle<float> (16.0f, 16.0f).withCentre (c));
            g.setColour (juce::Colours::white);
            g.fillEllipse (juce::Rectangle<float> (6.0f, 6.0f).withCentre (c));
        }

        g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (0.3f));
        juce::String ratioTxt = (mode == 1 && allOn) ? juce::String ("ALL") : juce::String (settings.ratio, 1) + ":1";
        g.drawText (ratioTxt, plot.reduced (4.0f), juce::Justification::topLeft);
    }

    void drawMeters (juce::Graphics& g, juce::Rectangle<float> r)
    {
        const float w = r.getWidth() / 3.0f;
        auto one = [&] (int idx, const char* name, float norm, bool fromTop, float value)
        {
            auto col = juce::Rectangle<float> (r.getX() + w * (float) idx, r.getY(), w, r.getHeight()).reduced (6.0f, 0.0f);
            auto label = col.removeFromBottom (14.0f);
            auto val = col.removeFromTop (14.0f);
            col.removeFromTop (4.0f);
            g.setColour (juce::Colours::white.withAlpha (0.06f));
            g.fillRoundedRectangle (col, 4.0f);
            norm = juce::jlimit (0.0f, 1.0f, norm);
            if (norm > 0.001f)
            {
                auto filled = fromTop ? col.withHeight (col.getHeight() * norm)
                                      : col.withTop (col.getBottom() - col.getHeight() * norm);
                if (fromTop)
                    g.setGradientFill (juce::ColourGradient (lnf.accent2, 0.0f, col.getY(), lnf.accent2.withAlpha (0.5f), 0.0f, filled.getBottom(), false));
                else
                    g.setGradientFill (juce::ColourGradient (lnf.accent, 0.0f, col.getBottom(), lnf.accent2, 0.0f, col.getY(), false));
                g.fillRoundedRectangle (filled, 4.0f);
            }
            g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
            g.setColour (juce::Colours::white.withAlpha (0.45f));
            g.drawText (name, label, juce::Justification::centred);
            g.setColour (juce::Colours::white.withAlpha (0.7f));
            g.drawText (value <= -99.0f ? juce::String ("-inf") : juce::String (value, 1), val, juce::Justification::centred);
        };
        one (0, "IN",  (inDb + 60.0f) / 60.0f, false, inDb);
        one (1, "GR",  grShown / 24.0f, true, -grShown);
        one (2, "OUT", (outDb + 60.0f) / 60.0f, false, outDb);
    }

    void timerCallback() override
    {
        settings = proc.currentSettings();
        mode = settings.mode;
        allOn = settings.allButtons;
        autoRel = settings.autoRelease;
        threshold = settings.threshold;

        const float in  = dbOf (proc.inLevel.exchange (0.0f));
        const float out = dbOf (proc.outLevel.exchange (0.0f));
        const float gr  = proc.grDb.exchange (0.0f);

        inDb  = juce::jmax (in,  inDb  - 1.2f);
        outDb = juce::jmax (out, outDb - 1.2f);
        grShown = gr > grShown ? gr : grShown + (gr - grShown) * 0.25f;
        dotIn = in > dotIn ? in : dotIn - 1.0f;

        hist[(size_t) head] = { in, out, gr };
        head = (head + 1) % kHist;
        repaint();
    }

    VelvetCompAudioProcessor& proc;
    VelvetLookAndFeel& lnf;
    std::vector<Frame> hist;
    int head = 0;
    vcomp::Settings settings;
    int mode = 0;
    bool allOn = false, autoRel = false;
    float threshold = -18.0f, inDb = -100.0f, outDb = -100.0f, grShown = 0.0f, dotIn = -100.0f;
};

// Preset selector: < name >, click the name for the full list
class PresetBar : public juce::Component, private juce::Timer
{
public:
    PresetBar (VelvetCompAudioProcessor& p, VelvetLookAndFeel& l) : proc (p), lnf (l)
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
            juce::String lastGroup = "-";
            for (int i = 0; i < n; ++i)
            {
                const auto grp = VelvetCompAudioProcessor::presetGroup (i);
                if (grp != lastGroup && grp.isNotEmpty()) menu.addSectionHeader (grp);
                lastGroup = grp;
                menu.addItem (i + 1, proc.getProgramName (i), true, i == cur);
            }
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

    VelvetCompAudioProcessor& proc;
    VelvetLookAndFeel& lnf;
    int hoverZone = 1;
    bool hovering = false;
    float hoverAmt = 0.0f;
};

} // namespace velvet::ui
