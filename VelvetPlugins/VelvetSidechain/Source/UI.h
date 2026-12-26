#pragma once

// Velvet Tide (formerly Velvet Sidechain) – shared look and small animated widgets

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "../../Shared/VelvetDesign.h"
#include <optional>

namespace velvet::ui
{

// ---- theme: colours chosen for what this plugin does ----
inline const juce::Colour panelDark (0xff1f0b19);
inline const juce::Colour bgTop     (0xff2c0c24);
inline const juce::Colour bgBottom  (0xff0d040a);
inline const juce::Colour knobTop   (0xff4d2545);
inline const juce::Colour knobBottom (0xff1a0a16);
inline const juce::Colour accentA   (0xffff4fa3);
inline const juce::Colour accentB   (0xffa970ff);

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
// Segmented control whose segments map to parameter indices in a custom order.
class MappedSegmented : public juce::Component, public juce::SettableTooltipClient
{
public:
    MappedSegmented (juce::RangedAudioParameter& param, const juce::StringArray& names, std::vector<int> paramIndexOfSegment)
        : items (names), map (std::move (paramIndexOfSegment)),
          attachment (param, [this] (float v) { value = juce::roundToInt (v); repaint(); }, nullptr)
    {
        attachment.sendInitialUpdate();
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void setColours (juce::Colour a, juce::Colour b) { colA = a; colB = b; repaint(); }
    void setFontSize (float f) { fontSize = f; repaint(); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (0.5f);
        const float r = juce::jmin (b.getHeight() * 0.5f, 10.0f);
        const int n = juce::jmax (1, items.size());
        const float segW = b.getWidth() / (float) n;
        const float alpha = isEnabled() ? 1.0f : 0.45f;

        g.setColour (juce::Colours::black.withAlpha (0.38f * alpha));
        g.fillRoundedRectangle (b, r);
        g.setColour (juce::Colours::white.withAlpha (0.06f * alpha));
        g.drawRoundedRectangle (b, r, 1.0f);

        for (int i = 0; i < n; ++i)
        {
            const auto cell = juce::Rectangle<float> (b.getX() + (float) i * segW, b.getY(), segW, b.getHeight());
            const bool sel = i < (int) map.size() && map[(size_t) i] == value;
            if (sel)
            {
                const auto p = cell.reduced (2.5f);
                g.setGradientFill (juce::ColourGradient (colA.withMultipliedAlpha (alpha), p.getX(), p.getY(),
                                                         colB.withMultipliedAlpha (alpha), p.getRight(), p.getBottom(), false));
                g.fillRoundedRectangle (p, juce::jmin (p.getHeight() * 0.5f, r - 2.0f));
            }
            else if (i == hover)
            {
                g.setColour (juce::Colours::white.withAlpha (0.05f));
                g.fillRoundedRectangle (cell.reduced (3.0f), r - 2.0f);
            }
            g.setFont (velvet::design::font (fontSize, velvet::design::Weight::semibold, 0.01f));
            g.setColour ((sel ? velvet::design::ink::onAccent() : juce::Colours::white.withAlpha (i == hover ? 0.92f : 0.58f)).withMultipliedAlpha (alpha));
            g.drawFittedText (items[i], cell.reduced (3.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.75f);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int i = indexAt (e.position.x);
        if (isEnabled() && i < (int) map.size())
            attachment.setValueAsCompleteGesture ((float) map[(size_t) i]);
    }
    void mouseMove (const juce::MouseEvent& e) override { hover = indexAt (e.position.x); repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }

private:
    int indexAt (float x) const
    {
        const int n = juce::jmax (1, items.size());
        return juce::jlimit (0, n - 1, (int) (x / (float) juce::jmax (1, getWidth()) * (float) n));
    }

    juce::StringArray items;
    std::vector<int> map;
    juce::Colour colA { accentA }, colB { accentB };
    int value = 0, hover = -1;
    float fontSize = 12.0f;
    juce::ParameterAttachment attachment;
};

} // namespace velvet::ui
