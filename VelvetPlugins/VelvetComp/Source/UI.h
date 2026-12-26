#pragma once

// Velvet Clasp (formerly Velvet Comp) – custom look & animated components (shared Velvet design)

#include <juce_gui_basics/juce_gui_basics.h>
#include "../../Shared/VelvetDesign.h"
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
        case 4:  return { juce::Colour (0xffff7a59), juce::Colour (0xffffd08a) }; // Vari-Mu – tube glow
        case 5:  return { juce::Colour (0xffa9c4ff), juce::Colour (0xffe8eeff) }; // Master – silver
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
// Velvet design system: this plugin's palette
inline velvet::design::Palette makePalette()
{
    velvet::design::Palette p;
    p.panel = panelDark;
    p.bgTop = bgTop;
    p.bgBottom = bgBottom;
    p.knobTop = knobTop;
    p.knobBottom = knobBottom;
    p.accent = juce::Colour (0xffffb347);
    p.accent2 = juce::Colour (0xffff6f61);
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
    SegmentedControl (juce::RangedAudioParameter& param, const juce::StringArray& itemNames, VelvetLookAndFeel& l)
        : velvet::design::Segmented (param, itemNames) { followTheme (&l); }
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
        startTimerHz (30);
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
                                      "CLEAN  -  TRANSPARENT CONTROL",
                                      "VARI-MU  -  WARM TUBE GLUE, GENTLE THEN FIRM",
                                      "MASTER  -  TRANSPARENT, PROGRAM-DEPENDENT RELEASE" };
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (0.42f));
        juce::String d = desc[juce::jlimit (0, 5, mode)];
        if (mode == 1 && allOn) d = "FET  -  ALL BUTTONS IN: SMASH";
        g.drawText (d, r, juce::Justification::centredLeft);

        juce::String info;
        info << "GR " << juce::String (grShown, 1) << " dB";
        if (autoRel) info << "   |   AUTO RELEASE";
        if (settings.lookaheadMs > 0.005f) info << "   |   LOOK-AHEAD " << juce::String (settings.lookaheadMs, 1) << " ms";
        if (settings.scListen) info << "   |   SC LISTEN";
        if (extSc) info << (scLive ? "   |   EXT SC" : "   |   EXT SC (NO SIGNAL)");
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

        // range limit (maximum reduction)
        if (settings.rangeDb < 23.9f)
        {
            const float ry = yGr (settings.rangeDb);
            g.setColour (lnf.accent2.withAlpha (0.4f));
            const float d2[] = { 2.0f, 3.0f };
            g.drawDashedLine ({ r.getX(), ry, r.getRight(), ry }, d2, 2, 1.0f);
        }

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
        juce::String ratioTxt = (mode == 1 && allOn) ? juce::String ("ALL") : juce::String (settings.ratio, 1) + (mode == 4 ? ":1+" : ":1");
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
        extSc = proc.get ("extsc") > 0.5f;
        if (proc.scConnected.load()) scHoldFrames = 60;
        else if (scHoldFrames > 0) --scHoldFrames;
        scLive = scHoldFrames > 0;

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
    bool allOn = false, autoRel = false, extSc = false, scLive = false;
    int scHoldFrames = 0;
    float threshold = -18.0f, inDb = -100.0f, outDb = -100.0f, grShown = 0.0f, dotIn = -100.0f;
};

// Preset selector: < name >, click the name for the full list
class PresetBar : public juce::Component, private juce::Timer, private velvet::design::Animated
{
public:
    PresetBar (VelvetCompAudioProcessor& p, VelvetLookAndFeel& l) : proc (p), lnf (l)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        lastProgram = proc.getCurrentProgram();
        startTimerHz (10);
    }
    ~PresetBar() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        velvet::design::paintPresetField (g, getLocalBounds().toFloat(), proc.getProgramName (proc.getCurrentProgram()),
                                          previousName, change, slideDir, hover.value, hoverZone, lnf.accent, lnf.accent2);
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
    void mouseEnter (const juce::MouseEvent&) override { hover.target = 1.0f; wakeAnimation(); }
    void mouseExit (const juce::MouseEvent&) override  { hover.target = 0.0f; hoverZone = 1; wakeAnimation(); }

private:
    juce::Rectangle<float> arrowArea (bool left) const
    {
        const auto b = getLocalBounds().toFloat();
        return left ? b.withWidth (34.0f) : b.withLeft (b.getRight() - 34.0f);
    }

    void timerCallback() override
    {
        // the host or a parameter can switch presets too; slide the new name in
        const int cur = proc.getCurrentProgram();
        if (cur != lastProgram)
        {
            const int n = juce::jmax (1, proc.getNumPrograms());
            slideDir = ((cur - lastProgram + n) % n) <= n / 2 ? 1 : -1;
            previousName = proc.getProgramName (lastProgram);
            lastProgram = cur;
            change = 0.0f;
            wakeAnimation();
        }
    }

    bool animate (float dt) override
    {
        const bool h = hover.step (dt, 16.0f);
        change = juce::jmin (1.0f, change + dt * 4.5f);
        repaint();
        return h || change < 1.0f;
    }

    VelvetCompAudioProcessor& proc;
    VelvetLookAndFeel& lnf;
    int hoverZone = 1, lastProgram = 0, slideDir = 1;
    velvet::design::Smoothed hover;
    float change = 1.0f;
    juce::String previousName;
};

} // namespace velvet::ui
