#pragma once

// Velvet Sepia (formerly Velvet Lofi) – custom look & animated components (shared Velvet design)

#include <juce_gui_basics/juce_gui_basics.h>
#include "../../Shared/VelvetDesign.h"
#include "PluginProcessor.h"

namespace velvet::ui
{

// ---- theme: colours chosen for what this plugin does ----
inline const juce::Colour panelDark (0xff1c1420);
inline const juce::Colour bgTop     (0xff2a1c2c);
inline const juce::Colour bgBottom  (0xff0b0709);
inline const juce::Colour knobTop   (0xff4a3646);
inline const juce::Colour knobBottom (0xff1a1218);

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
    p.accent = juce::Colour (0xffffb27a);
    p.accent2 = juce::Colour (0xffb79cff);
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



// Preset selector: < name >, click the name for the full list
class PresetBar : public juce::Component, private juce::Timer, private velvet::design::Animated
{
public:
    PresetBar (VelvetLofiAudioProcessor& p, VelvetLookAndFeel& l) : proc (p), lnf (l)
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
                const auto section = VelvetLofiAudioProcessor::presetSection (i);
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

    VelvetLofiAudioProcessor& proc;
    VelvetLookAndFeel& lnf;
    int hoverZone = 1, lastProgram = 0, slideDir = 1;
    velvet::design::Smoothed hover;
    float change = 1.0f;
    juce::String previousName;
};


//==============================================================================
// Round power switch for a module (bool parameter)
class PowerToggle : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    PowerToggle (juce::RangedAudioParameter& param, VelvetLookAndFeel& l)
        : lnf (l), attachment (param, [this] (float v) { on = v > 0.5f; startTimerHz (60); }, nullptr)
    {
        attachment.sendInitialUpdate();
        glow = on ? 1.0f : 0.0f;
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }
    ~PowerToggle() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (2.0f);
        const float d = juce::jmin (b.getWidth(), b.getHeight());
        const auto c = juce::Rectangle<float> (d, d).withCentre (b.getCentre());

        g.setColour (lnf.accent.withAlpha (0.25f * glow));
        g.fillEllipse (c.expanded (3.0f));
        g.setColour (panelDark.brighter (0.15f + 0.1f * hover));
        g.fillEllipse (c);
        g.setColour (juce::Colours::white.withAlpha (0.1f + 0.4f * glow));
        g.drawEllipse (c.reduced (0.5f), 1.0f);

        // power symbol
        const auto ctr = c.getCentre();
        const float r = d * 0.26f;
        juce::Path arc;
        arc.addCentredArc (ctr.x, ctr.y, r, r, 0.0f, 0.75f, juce::MathConstants<float>::twoPi - 0.75f, true);
        arc.startNewSubPath (ctr.x, ctr.y - r * 1.25f);
        arc.lineTo (ctr.x, ctr.y - r * 0.2f);
        const auto col = juce::Colours::white.withAlpha (0.35f).interpolatedWith (lnf.accent, glow);
        g.setColour (col);
        g.strokePath (arc, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    void mouseDown (const juce::MouseEvent&) override { attachment.setValueAsCompleteGesture (on ? 0.0f : 1.0f); }
    void mouseEnter (const juce::MouseEvent&) override { hover = 1.0f; repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { hover = 0.0f; repaint(); }

    bool isOn() const { return on; }

private:
    void timerCallback() override
    {
        const float t = on ? 1.0f : 0.0f;
        glow += (t - glow) * 0.2f;
        if (std::abs (t - glow) < 0.002f) { glow = t; stopTimer(); }
        repaint();
    }

    VelvetLookAndFeel& lnf;
    bool on = false;
    float glow = 0.0f, hover = 0.0f;
    juce::ParameterAttachment attachment;
};

//==============================================================================
// Animated display: a cassette whose reels turn with the live tape speed (wow / flutter),
// the output waveform (the steps of the crusher are visible) and dust specks on each crackle.
class LofiDisplay : public juce::Component, private juce::Timer
{
public:
    LofiDisplay (VelvetLofiAudioProcessor& p, VelvetLookAndFeel& l) : proc (p), lnf (l)
    {
        setInterceptsMouseClicks (false, false);
        lastClicks = proc.crackleEvents.load();
        startTimerHz (60);
    }
    ~LofiDisplay() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (1.0f);

        g.setGradientFill (juce::ColourGradient (panelDark.brighter (0.08f), 0.0f, b.getY(),
                                                 juce::Colour (0xff120c10), 0.0f, b.getBottom(), false));
        g.fillRoundedRectangle (b, 14.0f);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawRoundedRectangle (b, 14.0f, 1.0f);

        juce::Graphics::ScopedSaveState save (g);
        {
            juce::Path clip;
            clip.addRoundedRectangle (b, 14.0f);
            g.reduceClipRegion (clip);
        }

        auto inner  = b.reduced (16.0f, 12.0f);
        auto footer = inner.removeFromBottom (16.0f);
        inner.removeFromBottom (4.0f);
        auto meters = inner.removeFromRight (22.0f);
        inner.removeFromRight (12.0f);
        auto cassetteArea = inner.removeFromLeft (juce::jmin (300.0f, inner.getWidth() * 0.36f));
        inner.removeFromLeft (16.0f);
        const auto scopeArea = inner;

        drawCassette (g, cassetteArea);
        drawScope (g, scopeArea);
        drawMeters (g, meters);

        // footer text
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (0.42f));
        juce::String left;
        left << (tapeOn ? tapeName : juce::String ("TAPE OFF"));
        if (tapeOn) left << "  " << (cents >= 0 ? "+" : "") << juce::String (cents, 1) << " cents";
        left << "   |   " << (crushOn ? juce::String (juce::roundToInt (bits)) + "-BIT  " + juce::String (rate / 1000.0f, 1) + " kHz  " + modeName
                                     : juce::String ("CRUSH OFF"));
        left << "   |   " << (vinylOn ? rpmName : juce::String ("NOISE OFF"));
        if (spaceOn) left << "   |   " << spaceName;
        g.drawText (left, footer, juce::Justification::centredLeft);
        juce::String right = "LATENCY " + juce::String (vlofi::kBaseDelayMs, 0) + " ms";
        if (vinylOn && stopped && stopNoise) right = juce::String::fromUTF8 ("NOISE WAITS FOR PLAY   ·   ") + right;
        g.drawText (right, footer, juce::Justification::centredRight);
    }

private:
    void drawCassette (juce::Graphics& g, juce::Rectangle<float> area)
    {
        const auto body = area.withSizeKeepingCentre (area.getWidth(), juce::jmin (area.getHeight(), area.getWidth() * 0.62f));

        // shell
        g.setColour (juce::Colours::black.withAlpha (0.4f));
        g.fillRoundedRectangle (body.translated (0.0f, 3.0f), 10.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a2a36), body.getX(), body.getY(),
                                                 juce::Colour (0xff1e161c), body.getX(), body.getBottom(), false));
        g.fillRoundedRectangle (body, 10.0f);
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.drawRoundedRectangle (body.reduced (0.5f), 10.0f, 1.0f);

        // label
        auto label = body.reduced (body.getWidth() * 0.07f, body.getHeight() * 0.1f).withTrimmedBottom (body.getHeight() * 0.28f);
        g.setGradientFill (juce::ColourGradient (lnf.accent.withAlpha (0.9f), label.getX(), label.getY(),
                                                 lnf.accent2.withAlpha (0.9f), label.getRight(), label.getBottom(), false));
        g.fillRoundedRectangle (label, 6.0f);
        g.setColour (juce::Colour (0xff1a1218));
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText ("VELVET LOFITAPE   C-60", label.removeFromTop (18.0f).reduced (8.0f, 0.0f), juce::Justification::centredLeft);

        // window with the two reels
        auto window = label.reduced (label.getWidth() * 0.1f, label.getHeight() * 0.12f);
        g.setColour (juce::Colour (0xff140e12));
        g.fillRoundedRectangle (window, window.getHeight() * 0.5f);

        const float rr = window.getHeight() * 0.42f;
        const juce::Point<float> c1 (window.getX() + window.getHeight() * 0.55f, window.getCentreY());
        const juce::Point<float> c2 (window.getRight() - window.getHeight() * 0.55f, window.getCentreY());

        // tape between the reels (left reel full, right reel almost empty)
        g.setColour (juce::Colour (0xff3b2418));
        g.setColour (juce::Colour (0xff5a3a2a));
        g.fillEllipse (juce::Rectangle<float> (rr * 2.3f, rr * 2.3f).withCentre (c1));
        g.fillEllipse (juce::Rectangle<float> (rr * 1.55f, rr * 1.55f).withCentre (c2));
        g.setColour (juce::Colour (0xff5a3a2a).withAlpha (0.8f));
        g.drawLine (c1.x, c1.y + rr * 1.15f, c2.x, c2.y + rr * 0.78f, 1.5f);

        drawReel (g, c1, rr * 0.72f, reelAngle);
        drawReel (g, c2, rr * 0.72f, reelAngle * 1.3f);

        // bottom with screw holes
        auto bottom = body.withTop (body.getBottom() - body.getHeight() * 0.2f).reduced (body.getWidth() * 0.2f, 3.0f);
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.fillRoundedRectangle (bottom, 4.0f);
        for (float fx : { 0.25f, 0.75f })
        {
            g.setColour (juce::Colours::black.withAlpha (0.6f));
            g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ bottom.getX() + bottom.getWidth() * fx, bottom.getCentreY() }));
        }
    }

    void drawReel (juce::Graphics& g, juce::Point<float> c, float r, float angle)
    {
        g.setColour (juce::Colour (0xffe9dfe6));
        g.fillEllipse (juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c));
        g.setColour (juce::Colour (0xff1a1218));
        g.fillEllipse (juce::Rectangle<float> (r * 0.8f, r * 0.8f).withCentre (c));
        g.setColour (juce::Colour (0xffe9dfe6));
        for (int i = 0; i < 6; ++i)
        {
            const float a = angle + (float) i * juce::MathConstants<float>::twoPi / 6.0f;
            const auto p = c.getPointOnCircumference (r * 0.4f, a);
            g.fillEllipse (juce::Rectangle<float> (r * 0.22f, r * 0.22f).withCentre (p));
        }
    }

    void drawScope (juce::Graphics& g, juce::Rectangle<float> area)
    {
        // grid
        g.setColour (juce::Colours::white.withAlpha (0.035f));
        for (int i = 1; i < 8; ++i)
            g.drawVerticalLine ((int) (area.getX() + area.getWidth() * (float) i / 8.0f), area.getY(), area.getBottom());
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.drawHorizontalLine ((int) area.getCentreY(), area.getX(), area.getRight());

        // glow following the output level
        g.setGradientFill (juce::ColourGradient (lnf.accent.withAlpha (0.05f + 0.15f * outLvl), area.getCentreX(), area.getCentreY(),
                                                 lnf.accent.withAlpha (0.0f), area.getRight(), area.getCentreY(), true));
        g.fillRect (area);

        // waveform
        const int n = (int) samples.size();
        if (n > 1)
        {
            float peak = 0.05f;
            for (float v : samples) peak = juce::jmax (peak, std::abs (v));
            const float scale = 0.42f * area.getHeight() / juce::jmax (0.25f, peak);
            juce::Path wave;
            for (int i = 0; i < n; ++i)
            {
                const float x = area.getX() + area.getWidth() * (float) i / (float) (n - 1);
                const float y = area.getCentreY() - samples[(size_t) i] * scale;
                if (i == 0) wave.startNewSubPath (x, y); else wave.lineTo (x, y);
            }
            g.setColour (lnf.accent2.withAlpha (0.18f));
            g.strokePath (wave, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setGradientFill (juce::ColourGradient (lnf.accent, area.getX(), 0.0f, lnf.accent2, area.getRight(), 0.0f, false));
            g.strokePath (wave, juce::PathStrokeType (1.6f, juce::PathStrokeType::mitered, juce::PathStrokeType::butt));
        }

        // dust specks (one per crackle)
        for (const auto& d : dust)
        {
            const auto p = juce::Point<float> (area.getX() + d.x * area.getWidth(), area.getY() + d.y * area.getHeight());
            g.setColour (juce::Colours::white.withAlpha (0.8f * d.life));
            g.fillEllipse (juce::Rectangle<float> (d.size, d.size).withCentre (p));
            g.setColour (lnf.accent.withAlpha (0.2f * d.life));
            g.fillEllipse (juce::Rectangle<float> (d.size * 3.0f, d.size * 3.0f).withCentre (p));
        }

        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (0.38f));
        g.drawText ("OUTPUT", area.removeFromTop (14.0f), juce::Justification::centredLeft);
    }

    void drawMeters (juce::Graphics& g, juce::Rectangle<float> area)
    {
        auto one = [&] (juce::Rectangle<float> r, float lvl)
        {
            g.setColour (juce::Colours::white.withAlpha (0.06f));
            g.fillRoundedRectangle (r, 3.0f);
            const float db = juce::Decibels::gainToDecibels (lvl, -60.0f);
            const float norm = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
            if (norm > 0.0f)
            {
                g.setGradientFill (juce::ColourGradient (lnf.accent, 0.0f, r.getBottom(), lnf.accent2, 0.0f, r.getY(), false));
                g.fillRoundedRectangle (r.withTop (r.getBottom() - r.getHeight() * norm), 3.0f);
            }
        };
        auto top = area.removeFromTop (14.0f);
        g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.drawText ("I  O", top, juce::Justification::centred);
        const float w = (area.getWidth() - 4.0f) * 0.5f;
        one (area.withWidth (w), inLvl);
        one (area.withTrimmedLeft (w + 4.0f), outLvl);
    }

    void timerCallback() override
    {
        constexpr float dt = 1.0f / 60.0f;

        tapeOn  = proc.get ("tape_on") > 0.5f;
        vinylOn = proc.get ("vinyl_on") > 0.5f;
        crushOn = proc.get ("crush_on") > 0.5f;
        bits = proc.get ("bits");
        rate = proc.get ("rate");
        modeName = VelvetLofiAudioProcessor::crushModeNames[juce::jlimit (0, VelvetLofiAudioProcessor::crushModeNames.size() - 1,
                                                                          juce::roundToInt (proc.get ("crushmode")))].toUpperCase();
        tapeName = VelvetLofiAudioProcessor::tapeTypeNames[juce::jlimit (0, VelvetLofiAudioProcessor::tapeTypeNames.size() - 1,
                                                                         juce::roundToInt (proc.get ("tape_type")))].toUpperCase();
        rpmName = "VINYL " + VelvetLofiAudioProcessor::rpmNames[juce::jlimit (0, 2, juce::roundToInt (proc.get ("vinyl_rpm")))].toUpperCase();
        spaceOn = proc.get ("space_on") > 0.5f;
        spaceName = VelvetLofiAudioProcessor::spaceTypeNames[juce::jlimit (0, 2, juce::roundToInt (proc.get ("space_type")))].toUpperCase();
        stopNoise = proc.get ("noise_stop") > 0.5f;
        stopped = proc.transportStopped.load();

        const float c = proc.wowCents.load();
        cents += (c - cents) * 0.25f;

        const float il = juce::jmin (1.0f, proc.inLevel.load());
        const float ol = juce::jmin (1.0f, proc.outLevel.load());
        inLvl = juce::jmax (il, inLvl * 0.9f);
        outLvl = juce::jmax (ol, outLvl * 0.9f);

        // reels: turn while the tape runs, speed follows the wow / flutter pitch
        reelSpeed += ((tapeOn ? 2.2f * (1.0f + cents / 60.0f) : 0.0f) - reelSpeed) * 0.08f;
        reelAngle += reelSpeed * dt;

        // waveform: the last ~0.19 s
        const int w = proc.scope.write.load (std::memory_order_acquire);
        const int count = 700;
        samples.resize ((size_t) count);
        for (int i = 0; i < count; ++i)
        {
            const int idx = (w - count + i + vlofi::Engine::Scope::kSize) & (vlofi::Engine::Scope::kSize - 1);
            samples[(size_t) i] = proc.scope.data[(size_t) idx].load (std::memory_order_relaxed);
        }

        // dust specks for new crackle events
        const int clicks = proc.crackleEvents.load();
        int fresh = clicks - lastClicks;
        lastClicks = clicks;
        fresh = juce::jlimit (0, 6, fresh);
        for (int i = 0; i < fresh && dust.size() < 40; ++i)
            dust.push_back ({ rng.nextFloat(), 0.1f + 0.8f * rng.nextFloat(), 2.0f + 3.0f * rng.nextFloat(), 1.0f });
        for (auto& d : dust) d.life -= dt * 2.5f;
        dust.erase (std::remove_if (dust.begin(), dust.end(), [] (const Dust& d) { return d.life <= 0.0f; }), dust.end());

        repaint();
    }

    struct Dust { float x, y, size, life; };

    VelvetLofiAudioProcessor& proc;
    VelvetLookAndFeel& lnf;
    juce::Random rng { 4321 };
    std::vector<float> samples;
    std::vector<Dust> dust;
    int lastClicks = 0;
    float cents = 0.0f, inLvl = 0.0f, outLvl = 0.0f, reelAngle = 0.0f, reelSpeed = 0.0f, bits = 12.0f, rate = 26000.0f;
    bool tapeOn = true, vinylOn = true, crushOn = false, spaceOn = false, stopNoise = true, stopped = false;
    juce::String modeName, tapeName, rpmName, spaceName;
};

} // namespace velvet::ui
