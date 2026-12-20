#pragma once

// Velvet Tune – shared look and small animated widgets (same widgets as the other Velvet plugins)

#include <juce_gui_basics/juce_gui_basics.h>
#include "../../Shared/VelvetDesign.h"
#include <optional>

namespace velvet::ui
{

// ---- theme: colours chosen for what this plugin does ----
inline const juce::Colour panelDark (0xff0d1719);
inline const juce::Colour bgTop     (0xff0f2126);
inline const juce::Colour bgBottom  (0xff05090b);
inline const juce::Colour knobTop   (0xff23434a);
inline const juce::Colour knobBottom (0xff0a1417);
inline const juce::Colour accentA   (0xff4ff0c8);
inline const juce::Colour accentB   (0xff7c9dff);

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
class SegmentedControl : public velvet::design::Segmented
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

} // namespace velvet::ui
