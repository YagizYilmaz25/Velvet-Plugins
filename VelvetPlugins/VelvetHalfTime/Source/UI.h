#pragma once

// Velvet Syrup – shared look and small animated widgets

#include <juce_gui_basics/juce_gui_basics.h>
#include "../../Shared/VelvetDesign.h"
#include <optional>

namespace velvet::ui
{

// ---- theme: colours chosen for what this plugin does ----
inline const juce::Colour panelDark (0xff1d120b);
inline const juce::Colour bgTop     (0xff2b170c);
inline const juce::Colour bgBottom  (0xff0d0604);
inline const juce::Colour knobTop   (0xff4c3427);
inline const juce::Colour knobBottom (0xff1a100b);
inline const juce::Colour accentA   (0xffff9a3d);
inline const juce::Colour accentB   (0xffffd479);

inline juce::Colour bandColour (int band)
{
    static const juce::uint32 cols[8] = { 0xffff6b6b, 0xffffa94d, 0xffffd43b, 0xff69db7c,
                                          0xff38d9a9, 0xff4dabf7, 0xff9775fa, 0xfff783ac };
    return juce::Colour (cols[juce::jlimit (0, 7, band)]);
}

//==============================================================================
// Velvet design system: this plugin's palette
inline velvet::design::Palette makePalette()
{
    velvet::design::Palette p;
    p.panel = panelDark;
    p.bgTop = bgTop;
    p.bgBottom = bgBottom;
    p.knobTop = knobTop;
    p.knobBottom = knobBottom;
    p.accent = accentA;
    p.accent2 = accentB;
    return p;
}

//==============================================================================
class VelvetLookAndFeel : public velvet::design::LookAndFeel
{
public:
    VelvetLookAndFeel() : velvet::design::LookAndFeel (makePalette()) {}
};

//==============================================================================
class AnimatedKnob : public velvet::design::Knob {};

//==============================================================================
class SegmentedControl : public velvet::design::Segmented, public juce::SettableTooltipClient
{
public:
    SegmentedControl (juce::RangedAudioParameter& param, const juce::StringArray& itemNames)
        : velvet::design::Segmented (param, itemNames) { setColours (accentA, accentB); }
};

//==============================================================================
// Round power switch with a glowing ring.
class PowerButton : public velvet::design::PowerSwitch
{
public:
    PowerButton() { setPowerColour (accentA); }
};

//==============================================================================
// A choice parameter as a grid of buttons (rows x cols), same look as Segmented.
class ChoiceGrid : public juce::Component, public juce::SettableTooltipClient
{
public:
    ChoiceGrid (juce::RangedAudioParameter& param, const juce::StringArray& itemNames, int numCols)
        : items (itemNames), cols (juce::jmax (1, numCols)),
          attachment (param, [this] (float v) { selected = juce::roundToInt (v); repaint(); }, nullptr)
    {
        attachment.sendInitialUpdate();
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void setFontSize (float s) { fontSize = s; repaint(); }

    void paint (juce::Graphics& g) override
    {
        using namespace velvet::design;
        const int n = items.size(), rows = (n + cols - 1) / cols;
        for (int i = 0; i < n; ++i)
        {
            const auto c = cell (i, rows).reduced (2.0f);
            const float r = juce::jmin (c.getHeight() * 0.5f, 9.0f);
            if (i == selected)
            {
                g.setColour (accentA.withAlpha (0.22f));
                g.fillRoundedRectangle (c.expanded (1.5f), r + 1.5f);
                g.setGradientFill (juce::ColourGradient (accentA, c.getX(), c.getY(), accentB, c.getRight(), c.getBottom(), false));
                g.fillRoundedRectangle (c, r);
                g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.28f), c.getX(), c.getY(),
                                                         juce::Colours::transparentWhite, c.getX(), c.getCentreY() + 2.0f, false));
                g.fillRoundedRectangle (c.reduced (1.0f), r - 1.0f);
            }
            else
            {
                g.setColour (juce::Colours::black.withAlpha (0.38f));
                g.fillRoundedRectangle (c, r);
                g.setColour (juce::Colours::white.withAlpha (i == hoverIdx ? 0.12f : 0.06f));
                g.drawRoundedRectangle (c, r, 1.0f);
            }
            g.setFont (font (fontSize, Weight::semibold, 0.01f));
            g.setColour (i == selected ? ink::onAccent() : juce::Colours::white.withAlpha (i == hoverIdx ? 0.92f : 0.62f));
            g.drawFittedText (items[i], c.reduced (4.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.75f);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int i = indexAt (e.position);
        if (i >= 0) attachment.setValueAsCompleteGesture ((float) i);
    }
    void mouseMove (const juce::MouseEvent& e) override { const int i = indexAt (e.position); if (i != hoverIdx) { hoverIdx = i; repaint(); } }
    void mouseExit (const juce::MouseEvent&) override { hoverIdx = -1; repaint(); }

private:
    juce::Rectangle<float> cell (int i, int rows) const
    {
        const auto b = getLocalBounds().toFloat();
        const float w = b.getWidth() / (float) cols, h = b.getHeight() / (float) juce::jmax (1, rows);
        return { b.getX() + (float) (i % cols) * w, b.getY() + (float) (i / cols) * h, w, h };
    }
    int indexAt (juce::Point<float> pt) const
    {
        const int rows = (items.size() + cols - 1) / cols;
        for (int i = 0; i < items.size(); ++i) if (cell (i, rows).contains (pt)) return i;
        return -1;
    }

    juce::StringArray items;
    int cols = 6, selected = 0, hoverIdx = -1;
    float fontSize = 12.0f;
    juce::ParameterAttachment attachment;
};

} // namespace velvet::ui
