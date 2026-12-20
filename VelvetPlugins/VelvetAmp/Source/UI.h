#pragma once

// Velvet Amp – shared look and small animated widgets

#include <juce_gui_basics/juce_gui_basics.h>
#include <optional>

namespace velvet::ui
{

// ---- theme: colours chosen for what this plugin does ----
// dark grill cloth, brass hardware, blue pilot light
inline const juce::Colour panelDark (0xff0f1418);
inline const juce::Colour bgTop     (0xff17212a);
inline const juce::Colour bgBottom  (0xff05080a);
inline const juce::Colour knobTop   (0xff34404a);
inline const juce::Colour knobBottom (0xff0c1115);
inline const juce::Colour accentA   (0xfff2b544);
inline const juce::Colour accentB   (0xff6fd0ff);

inline juce::Colour bandColour (int band)
{
    static const juce::uint32 cols[8] = { 0xffff6b6b, 0xffffa94d, 0xffffd43b, 0xff69db7c,
                                          0xff38d9a9, 0xff4dabf7, 0xff9775fa, 0xfff783ac };
    return juce::Colour (cols[juce::jlimit (0, 7, band)]);
}

//==============================================================================
class VelvetLookAndFeel : public juce::LookAndFeel_V4
{
public:
    VelvetLookAndFeel()
    {
        setColour (juce::Slider::textBoxTextColourId,        juce::Colours::white.withAlpha (0.9f));
        setColour (juce::Slider::textBoxOutlineColourId,     juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId,  juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxHighlightColourId,   juce::Colours::white.withAlpha (0.2f));
        setColour (juce::Label::textColourId,                juce::Colours::white.withAlpha (0.6f));
        setColour (juce::TextEditor::backgroundColourId,     panelDark);
        setColour (juce::TextEditor::outlineColourId,        juce::Colours::transparentBlack);
        setColour (juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);

        setColour (juce::PopupMenu::backgroundColourId,            velvet::ui::panelDark.brighter (0.12f).withAlpha (0.95f));
        setColour (juce::PopupMenu::textColourId,                  juce::Colours::white.withAlpha (0.85f));
        setColour (juce::PopupMenu::highlightedBackgroundColourId, accentA.withAlpha (0.35f));
        setColour (juce::PopupMenu::highlightedTextColourId,       juce::Colours::white);
        setColour (juce::PopupMenu::headerTextColourId,            juce::Colours::white.withAlpha (0.5f));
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
        const auto& props = slider.getProperties();
        const juce::Colour c1 = props.contains ("accent")  ? juce::Colour ((juce::uint32) (juce::int64) props["accent"])  : accentA;
        const juce::Colour c2 = props.contains ("accent2") ? juce::Colour ((juce::uint32) (juce::int64) props["accent2"]) : accentB;
        const bool bipolar = (bool) props.getWithDefault ("bipolar", false);

        const auto  area   = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
        const float radius = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f - 6.0f;
        const auto  centre = area.getCentre();
        const float angle  = startAngle + pos * (endAngle - startAngle);

        if (radius < 8.0f)
            return;

        juce::Path track;
        track.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, startAngle, endAngle, true);
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.strokePath (track, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const float from = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;
        juce::Path value;
        value.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, juce::jmin (from, angle), juce::jmax (from, angle), true);

        for (int i = 3; i >= 1; --i)
        {
            g.setColour (c1.withAlpha ((0.05f + 0.06f * hover) * (float) (4 - i)));
            g.strokePath (value, juce::PathStrokeType (4.0f + (float) i * (3.0f + 2.0f * hover),
                                                       juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        g.setGradientFill (juce::ColourGradient (c2, centre.x - radius, centre.y + radius,
                                                 c1, centre.x + radius, centre.y - radius, false));
        g.strokePath (value, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const float kr = radius - 10.0f - 1.5f * hover;
        const auto body = juce::Rectangle<float> (kr * 2.0f, kr * 2.0f).withCentre (centre);

        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillEllipse (body.translated (0.0f, 3.0f).expanded (1.0f));
        g.setGradientFill (juce::ColourGradient (velvet::ui::knobTop, centre.x, body.getY(),
                                                 velvet::ui::knobBottom, centre.x, body.getBottom(), false));
        g.fillEllipse (body);
        g.setColour (juce::Colours::white.withAlpha (0.07f + 0.12f * hover));
        g.drawEllipse (body.reduced (0.5f), 1.0f);

        const auto p1 = centre.getPointOnCircumference (kr * 0.30f, angle);
        const auto p2 = centre.getPointOnCircumference (kr * 0.82f, angle);
        g.setColour (c1.withAlpha (0.35f + 0.3f * hover));
        g.drawLine ({ p1, p2 }, 6.0f);
        g.setColour (juce::Colours::white);
        g.drawLine ({ p1, p2 }, 2.2f);

        const auto dot = centre.getPointOnCircumference (radius, angle);
        g.setColour (c2.withAlpha (0.35f));
        g.fillEllipse (juce::Rectangle<float> (10.0f, 10.0f).withCentre (dot));
        g.setColour (juce::Colours::white);
        g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f).withCentre (dot));
    }
};

//==============================================================================
class AnimatedKnob : public juce::Slider, private juce::Timer
{
public:
    AnimatedKnob()
    {
        setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        setTextBoxStyle (juce::Slider::TextBoxBelow, false, 90, 20);
        setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        setMouseDragSensitivity (220);
        setColour (juce::Slider::textBoxOutlineColourId,    juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxTextColourId,       juce::Colours::white.withAlpha (0.85f));
        getProperties().set ("hover", 0.0f);
        startTimerHz (60);
    }

    ~AnimatedKnob() override { stopTimer(); }

    void setAccent (juce::Colour a, juce::Colour b)
    {
        getProperties().set ("accent",  (juce::int64) a.getARGB());
        getProperties().set ("accent2", (juce::int64) b.getARGB());
        repaint();
    }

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
class SegmentedControl : public juce::Component, private juce::Timer
{
public:
    SegmentedControl (juce::RangedAudioParameter& param, const juce::StringArray& itemNames)
        : items (itemNames),
          attachment (param, [this] (float v) { selected = juce::roundToInt (v); startTimerHz (60); }, nullptr)
    {
        attachment.sendInitialUpdate();
        pillPos = (float) selected;
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    ~SegmentedControl() override { stopTimer(); }

    void setColours (juce::Colour a, juce::Colour b) { colA = a; colB = b; repaint(); }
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
        g.setColour (colA.withAlpha (0.22f));
        g.fillRoundedRectangle (pill.expanded (3.0f), r);
        g.setGradientFill (juce::ColourGradient (colA, pill.getX(), 0.0f, colB, pill.getRight(), 0.0f, false));
        g.fillRoundedRectangle (pill, pill.getHeight() * 0.5f);

        g.setFont (juce::FontOptions (fontSize, juce::Font::bold));
        for (int i = 0; i < n; ++i)
        {
            const float onPill = juce::jlimit (0.0f, 1.0f, 1.0f - std::abs ((float) i - pillPos) * 2.0f);
            g.setColour (juce::Colours::white.withAlpha (i == hoverIdx ? 0.9f : 0.6f)
                             .interpolatedWith (juce::Colour (0xff120f1a), onPill));
            g.drawFittedText (items[i], juce::Rectangle<float> (b.getX() + (float) i * segW, b.getY(), segW, b.getHeight()).toNearestInt().reduced (3, 0),
                              juce::Justification::centred, 1, 0.7f);   // long names squeeze a little when there are many segments
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (isEnabled())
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
        if (std::abs ((float) selected - pillPos) < 0.002f) { pillPos = (float) selected; stopTimer(); }
        repaint();
    }

    juce::StringArray items;
    juce::Colour colA = accentA, colB = accentB;
    float fontSize = 13.0f;
    int selected = 0, hoverIdx = -1;
    float pillPos = 0.0f;
    juce::ParameterAttachment attachment;
};

//==============================================================================
// Round power switch with a glowing ring.
class PowerButton : public juce::ToggleButton, private juce::Timer
{
public:
    PowerButton() { setMouseCursor (juce::MouseCursor::PointingHandCursor); startTimerHz (60); }
    ~PowerButton() override { stopTimer(); }

    void setPowerColour (juce::Colour c) { colour = c; repaint(); }

    void paintButton (juce::Graphics& g, bool isOver, bool) override
    {
        const auto b = getLocalBounds().toFloat().reduced (3.0f);
        const float d = juce::jmin (b.getWidth(), b.getHeight());
        const auto circle = juce::Rectangle<float> (d, d).withCentre (b.getCentre());

        if (onAmount > 0.01f)
        {
            g.setColour (colour.withAlpha (0.3f * onAmount));
            g.fillEllipse (circle.expanded (3.0f * onAmount));
        }

        g.setColour (panelDark.interpolatedWith (colour.darker (0.5f), onAmount));
        g.fillEllipse (circle);
        g.setColour (colour.withAlpha (0.3f + 0.7f * onAmount + (isOver ? 0.1f : 0.0f)));
        g.drawEllipse (circle.reduced (0.5f), 1.2f);

        // Power icon
        const auto c = circle.getCentre();
        const float r = d * 0.24f;
        juce::Path arc;
        arc.addCentredArc (c.x, c.y, r, r, 0.0f, 0.75f, juce::MathConstants<float>::twoPi - 0.75f, true);
        g.setColour (juce::Colours::white.withAlpha (0.5f + 0.5f * onAmount));
        g.strokePath (arc, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.drawLine (c.x, c.y - r * 1.25f, c.x, c.y - r * 0.2f, 1.8f);
    }

private:
    void timerCallback() override
    {
        const float target = getToggleState() ? 1.0f : 0.0f;
        if (std::abs (onAmount - target) > 0.002f) { onAmount += (target - onAmount) * 0.18f; repaint(); }
    }

    juce::Colour colour = accentA;
    float onAmount = 0.0f;
};

} // namespace velvet::ui
