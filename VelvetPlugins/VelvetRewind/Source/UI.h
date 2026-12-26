#pragma once

// Velvet Rewind – custom look & animated components (shared Velvet design)

#include <juce_gui_basics/juce_gui_basics.h>
#include "../../Shared/VelvetDesign.h"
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
// Velvet design system: this plugin's palette
inline velvet::design::Palette makePalette()
{
    velvet::design::Palette p;
    p.panel = panelDark;
    p.bgTop = bgTop;
    p.bgBottom = bgBottom;
    p.knobTop = knobTop;
    p.knobBottom = knobBottom;
    p.accent = juce::Colour (0xffc59bff);
    p.accent2 = juce::Colour (0xffff8fc7);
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
    SegmentedControl (juce::RangedAudioParameter& param, const juce::StringArray& itemNames, VelvetLookAndFeel& l)
        : velvet::design::Segmented (param, itemNames) { followTheme (&l); }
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
class PresetBar : public juce::Component, private juce::Timer, private velvet::design::Animated
{
public:
    PresetBar (VelvetRewindAudioProcessor& p, VelvetLookAndFeel& l) : proc (p), lnf (l)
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
            for (int i = 0; i < n; ++i)
            {
                const auto section = VelvetRewindAudioProcessor::presetSection (i);
                if (section.isNotEmpty()) menu.addSectionHeader (section);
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

    VelvetRewindAudioProcessor& proc;
    VelvetLookAndFeel& lnf;
    int hoverZone = 1, lastProgram = 0, slideDir = 1;
    velvet::design::Smoothed hover;
    float change = 1.0f;
    juce::String previousName;
};

} // namespace velvet::ui
