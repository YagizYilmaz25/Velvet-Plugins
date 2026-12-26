#pragma once

// Velvet Zenith (formerly Velvet Limit) – custom look & animated components (shared Velvet design)

#include <juce_gui_basics/juce_gui_basics.h>
#include "../../Shared/VelvetDesign.h"
#include "PluginProcessor.h"

namespace velvet::ui
{

// ---- theme: colours chosen for what this plugin does ----
inline const juce::Colour panelDark (0xff1b1214);
inline const juce::Colour bgTop     (0xff23151a);
inline const juce::Colour bgBottom  (0xff070506);
inline const juce::Colour knobTop   (0xff44302f);
inline const juce::Colour knobBottom (0xff181010);
inline const juce::Colour accentRed  (0xffff5a4e);
inline const juce::Colour accentGold (0xffffc04d);
inline const juce::Colour okGreen    (0xff5be39a);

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
    p.accent = juce::Colour (0xffff5a4e);
    p.accent2 = juce::Colour (0xffffc04d);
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



class PresetBar : public juce::Component, private juce::Timer, private velvet::design::Animated
{
public:
    PresetBar (VelvetLimitAudioProcessor& p, VelvetLookAndFeel& l) : proc (p), lnf (l)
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

    VelvetLimitAudioProcessor& proc;
    VelvetLookAndFeel& lnf;
    int hoverZone = 1, lastProgram = 0, slideDir = 1;
    velvet::design::Smoothed hover;
    float change = 1.0f;
    juce::String previousName;
};

//==============================================================================
// Pill switch bound to a bool parameter.
class ToggleChip : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    ToggleChip (juce::RangedAudioParameter& param, const juce::String& text, VelvetLookAndFeel& l)
        : label (text), lnf (l),
          attachment (param, [this] (float v) { on = v > 0.5f; startTimerHz (60); }, nullptr)
    {
        attachment.sendInitialUpdate();
        anim = on ? 1.0f : 0.0f;
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }
    ~ToggleChip() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (1.0f);
        const float r = b.getHeight() * 0.5f;
        g.setColour (panelDark);
        g.fillRoundedRectangle (b, r);
        g.setColour (lnf.accent.withAlpha (0.15f + 0.6f * anim));
        g.drawRoundedRectangle (b, r, 1.0f + anim);

        // LED
        const auto led = juce::Rectangle<float> (9.0f, 9.0f).withCentre ({ b.getX() + 16.0f, b.getCentreY() });
        g.setColour (lnf.accent2.withAlpha (0.25f * anim));
        g.fillEllipse (led.expanded (4.0f));
        g.setColour (juce::Colours::white.withAlpha (0.15f).interpolatedWith (lnf.accent2, anim));
        g.fillEllipse (led);

        g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (0.5f + 0.45f * anim + (hover ? 0.05f : 0.0f)));
        g.drawText (label, b.withTrimmedLeft (28.0f), juce::Justification::centredLeft);
    }

    void mouseDown (const juce::MouseEvent&) override { attachment.setValueAsCompleteGesture (on ? 0.0f : 1.0f); }
    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { hover = false; repaint(); }

private:
    void timerCallback() override
    {
        const float t = on ? 1.0f : 0.0f;
        anim += (t - anim) * 0.25f;
        if (std::abs (t - anim) < 0.003f) { anim = t; stopTimer(); }
        repaint();
    }

    juce::String label;
    VelvetLookAndFeel& lnf;
    bool on = false, hover = false;
    float anim = 0.0f;
    juce::ParameterAttachment attachment;
};

//==============================================================================
// Scrolling history: level going into the limiter (dim), the output (bright), gain reduction
// hanging from the top (red), the ceiling line, plus gain-reduction and output meters on the right.
class HistoryDisplay : public juce::Component, private juce::Timer
{
public:
    HistoryDisplay (VelvetLimitAudioProcessor& p, VelvetLookAndFeel& l) : proc (p), lnf (l)
    {
        // frames that piled up while no window was open are old: drop them
        VelvetLimitAudioProcessor::Frame tmp[256];
        while (proc.readFrames (tmp, 256) > 0) {}
        setInterceptsMouseClicks (false, false);
        startTimerHz (60);
    }
    ~HistoryDisplay() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (1.0f);
        g.setGradientFill (juce::ColourGradient (panelDark.brighter (0.06f), 0.0f, b.getY(), juce::Colour (0xff100a0b), 0.0f, b.getBottom(), false));
        g.fillRoundedRectangle (b, 14.0f);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawRoundedRectangle (b, 14.0f, 1.0f);

        juce::Graphics::ScopedSaveState save (g);
        { juce::Path clip; clip.addRoundedRectangle (b, 14.0f); g.reduceClipRegion (clip); }

        auto inner = b.reduced (16.0f, 12.0f);
        auto header = inner.removeFromTop (18.0f);
        auto meters = inner.removeFromRight (64.0f);
        inner.removeFromRight (10.0f);
        auto scale = inner.removeFromLeft (30.0f);
        const auto plot = inner.withTrimmedTop (6.0f);

        // level scale: 0 dB at the top, -30 dB at the bottom
        auto yOf = [&] (float db) { return plot.getY() + plot.getHeight() * juce::jlimit (0.0f, 1.0f, -db / 30.0f); };
        g.setFont (juce::FontOptions (9.5f));
        for (int db = 0; db >= -30; db -= 6)
        {
            const float y = yOf ((float) db);
            g.setColour (juce::Colours::white.withAlpha (db == 0 ? 0.08f : 0.035f));
            g.drawHorizontalLine ((int) y, plot.getX(), plot.getRight());
            g.setColour (juce::Colours::white.withAlpha (0.28f));
            g.drawText (juce::String (db), juce::Rectangle<float> (scale.getX(), y - 6.0f, scale.getWidth() - 4.0f, 12.0f), juce::Justification::centredRight);
        }

        const int n = (int) history.size();
        const float dx = plot.getWidth() / (float) juce::jmax (1, n - 1);

        auto area = [&] (auto valueOf, juce::Colour top, juce::Colour bottom, float alphaLine)
        {
            juce::Path p;
            p.startNewSubPath (plot.getX(), plot.getBottom());
            for (int i = 0; i < n; ++i)
            {
                const auto& f = history[(size_t) ((head + i) % n)];
                p.lineTo (plot.getX() + (float) i * dx, yOf (valueOf (f)));
            }
            p.lineTo (plot.getRight(), plot.getBottom());
            p.closeSubPath();
            g.setGradientFill (juce::ColourGradient (top, 0.0f, plot.getY(), bottom, 0.0f, plot.getBottom(), false));
            g.fillPath (p);
            if (alphaLine > 0.0f)
            {
                juce::Path line;
                for (int i = 0; i < n; ++i)
                {
                    const auto& f = history[(size_t) ((head + i) % n)];
                    const juce::Point<float> pt (plot.getX() + (float) i * dx, yOf (valueOf (f)));
                    if (i == 0) line.startNewSubPath (pt); else line.lineTo (pt);
                }
                g.setColour (top.withAlpha (alphaLine));
                g.strokePath (line, juce::PathStrokeType (1.4f));
            }
        };

        // input after GAIN (what reaches the limiter)
        area ([] (const VelvetLimitAudioProcessor::Frame& f) { return vlim::gainToDb (f.inPeak, -60.0f); },
              juce::Colours::white.withAlpha (0.16f), juce::Colours::white.withAlpha (0.03f), 0.0f);
        // output
        area ([] (const VelvetLimitAudioProcessor::Frame& f) { return vlim::gainToDb (f.outPeak, -60.0f); },
              lnf.accent2.withAlpha (0.55f), lnf.accent2.withAlpha (0.05f), 0.9f);

        // gain reduction from the top, 0..-12 dB over the plot's upper half
        {
            juce::Path p;
            auto grY = [&] (float gr) { return plot.getY() + plot.getHeight() * 0.5f * juce::jlimit (0.0f, 1.0f, -gr / 12.0f); };
            p.startNewSubPath (plot.getX(), plot.getY());
            for (int i = 0; i < n; ++i)
            {
                const auto& f = history[(size_t) ((head + i) % n)];
                p.lineTo (plot.getX() + (float) i * dx, grY (f.grDb));
            }
            p.lineTo (plot.getRight(), plot.getY());
            p.closeSubPath();
            g.setGradientFill (juce::ColourGradient (lnf.accent.withAlpha (0.75f), 0.0f, plot.getY(),
                                                     lnf.accent.withAlpha (0.25f), 0.0f, plot.getCentreY(), false));
            g.fillPath (p);
        }

        // ceiling
        {
            const float y = yOf (ceilingDb);
            juce::Path dash; dash.startNewSubPath (plot.getX(), y); dash.lineTo (plot.getRight(), y);
            juce::Path dashed; const float pattern[] = { 6.0f, 4.0f };
            juce::PathStrokeType (1.2f).createDashedStroke (dashed, dash, pattern, 2);
            g.setColour (lnf.accent2.withAlpha (0.8f));
            g.fillPath (dashed);
            g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
            g.drawText ("CEILING " + juce::String (ceilingDb, 1) + " dBTP", juce::Rectangle<float> (plot.getRight() - 150.0f, y + 2.0f, 146.0f, 14.0f),
                        juce::Justification::centredRight);
        }

        // header
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (0.4f));
        g.drawText ("IN (after gain)  /  OUT  /  GAIN REDUCTION", header, juce::Justification::centredLeft);
        g.drawText (juce::String (latencyMs, 1) + " ms latency", header, juce::Justification::centredRight);

        // meters: gain reduction and output level
        auto grBar = meters.removeFromLeft (26.0f).withTrimmedTop (24.0f);
        meters.removeFromLeft (12.0f);
        auto outBar = meters.withTrimmedTop (24.0f);
        auto bar = [&] (juce::Rectangle<float> r, float norm, juce::Colour c1, juce::Colour c2, bool fromTop, const juce::String& caption, const juce::String& value)
        {
            auto body = r.withTrimmedBottom (18.0f);
            g.setColour (juce::Colours::white.withAlpha (0.06f));
            g.fillRoundedRectangle (body, 5.0f);
            norm = juce::jlimit (0.0f, 1.0f, norm);
            if (norm > 0.0f)
            {
                auto filled = fromTop ? body.withHeight (body.getHeight() * norm) : body.withTop (body.getBottom() - body.getHeight() * norm);
                g.setGradientFill (juce::ColourGradient (c1, 0.0f, body.getY(), c2, 0.0f, body.getBottom(), false));
                g.fillRoundedRectangle (filled, 5.0f);
            }
            g.setColour (juce::Colours::white.withAlpha (0.45f));
            g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
            g.drawText (caption, juce::Rectangle<float> (r.getCentreX() - 22.0f, r.getY() - 24.0f, 44.0f, 12.0f), juce::Justification::centred);
            g.setColour (juce::Colours::white.withAlpha (0.85f));
            g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
            g.drawText (value, juce::Rectangle<float> (r.getCentreX() - 24.0f, r.getBottom() - 15.0f, 48.0f, 14.0f), juce::Justification::centred);
        };
        bar (grBar, -grShown / 12.0f, lnf.accent, lnf.accent.withAlpha (0.5f), true, "GR", juce::String (grShown, 1));
        const float outDb = vlim::gainToDb (outShown, -60.0f);
        bar (outBar, (outDb + 30.0f) / 30.0f, lnf.accent2, lnf.accent2.withAlpha (0.4f), false, "OUT", outDb <= -59.0f ? juce::String ("-inf") : juce::String (outDb, 1));
    }

private:
    void timerCallback() override
    {
        VelvetLimitAudioProcessor::Frame tmp[256];
        int got;
        while ((got = proc.readFrames (tmp, 256)) > 0)
            for (int i = 0; i < got; ++i)
            {
                history[(size_t) head] = tmp[i];
                head = (head + 1) % (int) history.size();
            }

        const float gr = proc.grNowDb.load();
        grShown = gr < grShown ? gr : grShown + (gr - grShown) * 0.12f;
        const float pk = proc.outPeakHold.exchange (0.0f);
        outShown = pk > outShown ? pk : outShown * 0.92f;
        ceilingDb = proc.get ("ceiling");
        latencyMs = (float) (1000.0 * proc.getLatencySamples() / juce::jmax (1.0, proc.getCurrentSampleRate()));
        repaint();
    }

    VelvetLimitAudioProcessor& proc;
    VelvetLookAndFeel& lnf;
    std::array<VelvetLimitAudioProcessor::Frame, 600> history {};   // 6 s
    int head = 0;
    float grShown = 0.0f, outShown = 0.0f, ceilingDb = -1.0f, latencyMs = 0.0f;
};

//==============================================================================
// Loudness panel: integrated LUFS (big), short-term, momentary, range, true peak; the platform
// target and what the platform would do with the song; AUTO and its message.
class LoudnessPanel : public juce::Component, private juce::Timer
{
public:
    LoudnessPanel (VelvetLimitAudioProcessor& p, VelvetLookAndFeel& l) : proc (p), lnf (l)
    {
        startTimerHz (15);
    }
    ~LoudnessPanel() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (1.0f);
        g.setGradientFill (juce::ColourGradient (panelDark.brighter (0.06f), 0.0f, b.getY(), juce::Colour (0xff100a0b), 0.0f, b.getBottom(), false));
        g.fillRoundedRectangle (b, 14.0f);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawRoundedRectangle (b, 14.0f, 1.0f);

        auto r = b.reduced (16.0f, 12.0f);
        const auto& t = currentTarget();
        const float I = proc.meters.integrated.load();

        // header with reset
        auto head = r.removeFromTop (18.0f);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (0.4f));
        g.drawText ("LOUDNESS (OUT)", head, juce::Justification::centredLeft);
        resetArea = head.removeFromRight (54.0f);
        g.setColour (juce::Colours::white.withAlpha (hoverReset ? 0.9f : 0.45f));
        g.drawText ("RESET", resetArea, juce::Justification::centredRight);

        // big integrated value, coloured against the target
        auto big = r.removeFromTop (58.0f);
        juce::Colour c = juce::Colours::white.withAlpha (0.9f);
        if (t.lufs < 0.0f && I > -69.0f)
        {
            const float d = I - t.lufs;
            c = std::abs (d) <= 1.0f ? okGreen : (d > 0.0f ? accentGold : juce::Colours::white.withAlpha (0.85f));
        }
        auto caption = big.removeFromBottom (14.0f);
        const juce::String value = I > -69.0f ? juce::String (I, 1) : juce::String ("--");
        const juce::Font bigFont (juce::FontOptions (40.0f, juce::Font::bold));
        const float w = juce::GlyphArrangement::getStringWidth (bigFont, value);
        g.setColour (c);
        g.setFont (bigFont);
        g.drawText (value, big, juce::Justification::centredLeft);
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        g.drawText ("LUFS", big.withTrimmedLeft (w + 8.0f).withTrimmedBottom (8.0f), juce::Justification::bottomLeft);
        g.setColour (juce::Colours::white.withAlpha (0.38f));
        g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
        g.drawText ("INTEGRATED", caption, juce::Justification::centredLeft);

        // grid
        auto grid = r.removeFromTop (111.0f);
        auto cell = [&] (juce::Rectangle<float> cr, const juce::String& cap, const juce::String& val, juce::Colour vc)
        {
            g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
            g.setColour (juce::Colours::white.withAlpha (0.38f));
            g.drawText (cap, cr.removeFromTop (14.0f), juce::Justification::centredLeft);
            g.setFont (juce::FontOptions (17.0f, juce::Font::bold));
            g.setColour (vc);
            g.drawText (val, cr, juce::Justification::centredLeft);
        };
        auto fmt = [] (float v, const char* unit) { return v > -69.0f ? juce::String (v, 1) + " " + unit : juce::String ("--"); };
        const float tp = proc.meters.truePeak.load();
        const auto white = juce::Colours::white.withAlpha (0.85f);
        auto row1 = grid.removeFromTop (37.0f), row2 = grid.removeFromTop (37.0f), row3 = grid;
        cell (row1.removeFromLeft (row1.getWidth() * 0.5f), "SHORT-TERM", fmt (proc.meters.shortTerm.load(), "LUFS"), white);
        cell (row1, "MOMENTARY", fmt (proc.meters.momentary.load(), "LUFS"), white);
        cell (row2.removeFromLeft (row2.getWidth() * 0.5f), "RANGE", proc.meters.seconds.load() > 3.0 ? juce::String (proc.meters.range.load(), 1) + " LU" : juce::String ("--"), white);
        cell (row2, "TRUE PEAK", tp > -100.0f ? juce::String (tp, 1) + " dBTP" : juce::String ("--"),
              tp > proc.get ("ceiling") + 0.05f ? lnf.accent : white);
        {
            // PSR: short-term peak vs short-term loudness (under ~8 dB sounds squashed, 8-12 punchy, over 12 open)
            const float psr = proc.meters.psr.load(), plr = proc.meters.plr.load();
            const bool haveS = proc.meters.shortTerm.load() > -40.0f, haveI = proc.meters.integrated.load() > -69.0f;
            auto dynColour = [&] (float v) { return v < 6.0f ? lnf.accent : (v < 8.0f ? accentGold : white); };
            cell (row3.removeFromLeft (row3.getWidth() * 0.5f), "PSR (PUNCH)", haveS ? juce::String (psr, 1) + " dB" : juce::String ("--"),
                  haveS ? dynColour (psr) : white);
            cell (row3, "PLR (DYNAMICS)", haveI ? juce::String (plr, 1) + " dB" : juce::String ("--"), haveI ? dynColour (plr) : white);
        }

        r.removeFromTop (8.0f);

        // target selector
        targetArea = r.removeFromTop (30.0f);
        g.setColour (panelDark.brighter (0.1f));
        g.fillRoundedRectangle (targetArea, 15.0f);
        g.setColour (lnf.accent.withAlpha (hoverTarget ? 0.8f : 0.4f));
        g.drawRoundedRectangle (targetArea.reduced (0.5f), 15.0f, 1.0f);
        g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (0.9f));
        g.drawText ("TARGET:  " + VelvetLimitAudioProcessor::targetNames()[targetIndex()], targetArea.reduced (14.0f, 0.0f), juce::Justification::centredLeft);
        {
            juce::Path tri; const auto cc = juce::Point<float> (targetArea.getRight() - 16.0f, targetArea.getCentreY());
            tri.addTriangle (cc.x - 5, cc.y - 3, cc.x + 5, cc.y - 3, cc.x, cc.y + 3);
            g.setColour (lnf.accent2); g.fillPath (tri);
        }

        // what the platform does with it
        auto info = r.removeFromTop (34.0f);
        g.setFont (juce::FontOptions (11.0f));
        g.setColour (juce::Colours::white.withAlpha (0.65f));
        g.drawFittedText (platformLine (t, I, tp), info.toNearestInt(), juce::Justification::centredLeft, 2);

        r.removeFromTop (6.0f);

        // AUTO button and message
        autoArea = r.removeFromTop (34.0f).withWidth (112.0f);
        const auto st = proc.getAutoState();
        const bool busy = st == VelvetLimitAudioProcessor::AutoState::listening || st == VelvetLimitAudioProcessor::AutoState::analysing;
        const float pulse = busy ? 0.5f + 0.5f * std::sin (phase) : 0.0f;
        g.setColour (lnf.accent.withAlpha (0.2f + 0.25f * pulse));
        g.fillRoundedRectangle (autoArea.expanded (3.0f), 19.0f);
        g.setGradientFill (juce::ColourGradient (lnf.accent, autoArea.getX(), 0.0f, lnf.accent2, autoArea.getRight(), 0.0f, false));
        g.fillRoundedRectangle (autoArea, 17.0f);
        g.setColour (juce::Colour (0xff1a0f0f));
        g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        g.drawText (st == VelvetLimitAudioProcessor::AutoState::listening ? "FINISH" : (st == VelvetLimitAudioProcessor::AutoState::analysing ? "..." : "AUTO"),
                    autoArea, juce::Justification::centred);

        auto msg = r.withTrimmedTop (6.0f);
        g.setFont (juce::FontOptions (10.5f));
        g.setColour (juce::Colours::white.withAlpha (0.6f));
        g.drawFittedText (proc.autoMessage(), msg.toNearestInt(), juce::Justification::topLeft, 3);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (resetArea.contains (e.position)) { proc.resetMeters(); return; }
        if (autoArea.contains (e.position)) { proc.autoButtonPressed(); repaint(); return; }
        if (targetArea.contains (e.position))
        {
            juce::PopupMenu menu;
            menu.addSectionHeader ("LOUDNESS TARGET");
            const auto names = VelvetLimitAudioProcessor::targetNames();
            for (int i = 0; i < names.size(); ++i) menu.addItem (i + 1, names[i], true, i == targetIndex());
            juce::Component::SafePointer<LoudnessPanel> safe (this);
            menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe] (int res)
            {
                if (safe == nullptr || res <= 0) return;
                if (auto* p = safe->proc.apvts.getParameter ("target"))
                {
                    p->beginChangeGesture();
                    p->setValueNotifyingHost (p->convertTo0to1 ((float) (res - 1)));
                    p->endChangeGesture();
                }
                safe->repaint();
            });
        }
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const bool ht = targetArea.contains (e.position), hr = resetArea.contains (e.position);
        if (ht != hoverTarget || hr != hoverReset) { hoverTarget = ht; hoverReset = hr; repaint(); }
        setMouseCursor (ht || hr || autoArea.contains (e.position) ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    }
    void mouseExit (const juce::MouseEvent&) override { hoverTarget = hoverReset = false; repaint(); }

private:
    int targetIndex() const { return juce::jlimit (0, (int) vlim::targets().size() - 1, (int) proc.get ("target")); }
    const vlim::Target& currentTarget() const { return vlim::targets()[(size_t) targetIndex()]; }

    static juce::String platformLine (const vlim::Target& t, float I, float tp)
    {
        if (t.lufs >= 0.0f) return "No target: pick a platform to see how it will play your song.";
        if (I <= -69.0f) return "Play the song to measure it.";
        juce::String name (t.name);
        const float d = I - t.lufs;
        juce::String line;
        if (d > 0.5f)       line << name << " will turn it down by " << juce::String (d, 1) << " dB.";
        else if (d < -0.5f) line << "Quieter than " << name << "'s level (" << juce::String ((int) t.lufs) << " LUFS) by " << juce::String (-d, 1) << " dB.";
        else                line << "On target for " << name << ".";
        if (tp > t.ceilingDb + 0.05f) line << " True peak is above the suggested " << juce::String (t.ceilingDb, 1) << " dBTP.";
        return line;
    }

    void timerCallback() override { phase += 0.5f; repaint(); }

    VelvetLimitAudioProcessor& proc;
    VelvetLookAndFeel& lnf;
    juce::Rectangle<float> resetArea, targetArea, autoArea;
    bool hoverTarget = false, hoverReset = false;
    float phase = 0.0f;
};

} // namespace velvet::ui
