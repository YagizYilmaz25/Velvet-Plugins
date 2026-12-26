#pragma once

// Velvet Magma (formerly Velvet 808) - custom look & animated components (shared Velvet design)

#include <juce_gui_basics/juce_gui_basics.h>
#include "../../Shared/VelvetDesign.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

namespace velvet::ui
{

//==============================================================================
struct Theme { juce::Colour accent, accent2; };

// The colours follow the drive type
inline Theme themeFor (int driveType)
{
    switch (driveType)
    {
        case 1:  return { juce::Colour (0xffffb347), juce::Colour (0xffff7a3d) }; // Tape – amber
        case 2:  return { juce::Colour (0xffff4d4d), juce::Colour (0xffff9a3d) }; // Hard – red
        case 3:  return { juce::Colour (0xffff4fb8), juce::Colour (0xffffa04d) }; // Fold – hot pink
        case 4:  return { juce::Colour (0xffffd25c), juce::Colour (0xffff6a3d) }; // Tube – gold
        case 5:  return { juce::Colour (0xffff6f3d), juce::Colour (0xffffe066) }; // Diode – lava
        case 6:  return { juce::Colour (0xffd56bff), juce::Colour (0xffff7ad1) }; // Rectify – violet
        default: return { juce::Colour (0xffff8a3d), juce::Colour (0xffffc95c) }; // Soft – orange
    }
}

// ---- theme: colours chosen for what this plugin does ----
inline const juce::Colour panelDark (0xff1c120e);
inline const juce::Colour bgTop     (0xff23140f);
inline const juce::Colour bgBottom  (0xff080505);
inline const juce::Colour knobTop   (0xff4a3228);
inline const juce::Colour knobBottom (0xff1a110d);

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
    p.accent = juce::Colour (0xffff8a3d);
    p.accent2 = juce::Colour (0xffffc95c);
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
// Animated bass view: drive curve, waveform, pitch trail (glides and punch are visible), note readout, meter.
class BassDisplay : public juce::Component, private juce::Timer
{
public:
    BassDisplay (Velvet808AudioProcessor& p, VelvetLookAndFeel& l) : proc (p), lnf (l)
    {
        setInterceptsMouseClicks (false, false);
        trail.fill ({ 36.0f, 0.0f });
        startTimerHz (60);
    }
    ~BassDisplay() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (1.0f);
        g.setGradientFill (juce::ColourGradient (panelDark.brighter (0.08f), 0.0f, b.getY(),
                                                 juce::Colour (0xff120b08), 0.0f, b.getBottom(), false));
        g.fillRoundedRectangle (b, 14.0f);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawRoundedRectangle (b, 14.0f, 1.0f);

        juce::Graphics::ScopedSaveState save (g);
        {
            juce::Path clip;
            clip.addRoundedRectangle (b, 14.0f);
            g.reduceClipRegion (clip);
        }

        // glow that breathes with the output
        g.setGradientFill (juce::ColourGradient (lnf.accent.withAlpha (0.05f + 0.25f * level), b.getCentreX(), b.getBottom(),
                                                 lnf.accent.withAlpha (0.0f), b.getCentreX(), b.getY() - 40.0f, true));
        g.fillRect (b);

        auto inner = b.reduced (16.0f, 12.0f);
        auto meter = inner.removeFromRight (8.0f);
        inner.removeFromRight (12.0f);
        auto readout = inner.removeFromRight (150.0f);
        inner.removeFromRight (12.0f);
        auto curveBox = inner.removeFromLeft (170.0f);
        inner.removeFromLeft (14.0f);
        auto waveBox = inner.removeFromLeft (inner.getWidth() * 0.42f);
        inner.removeFromLeft (14.0f);
        auto trailBox = inner;

        drawCaption (g, curveBox, "DRIVE  " + Velvet808AudioProcessor::driveTypeNames[juce::jlimit (0, 6, driveType)].toUpperCase());
        drawCurve (g, curveBox.withTrimmedTop (18.0f));
        drawCaption (g, waveBox, "WAVE  " + Velvet808AudioProcessor::waveNames[juce::jlimit (0, 4, wave)].toUpperCase());
        drawWave (g, waveBox.withTrimmedTop (18.0f));
        drawCaption (g, trailBox, "PITCH  /  GLIDE");
        drawTrail (g, trailBox.withTrimmedTop (18.0f));
        drawReadout (g, readout);

        // meter
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.fillRoundedRectangle (meter, 4.0f);
        const float db = juce::Decibels::gainToDecibels (level, -60.0f);
        const float norm = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
        if (norm > 0.0f)
        {
            const auto filled = meter.withTop (meter.getBottom() - meter.getHeight() * norm);
            g.setGradientFill (juce::ColourGradient (lnf.accent, 0.0f, meter.getBottom(), lnf.accent2, 0.0f, meter.getY(), false));
            g.fillRoundedRectangle (filled, 4.0f);
        }
        if (peakHold > 0.0f)
        {
            const float ph = juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (peakHold, -60.0f) + 60.0f) / 60.0f);
            g.setColour (peakHold >= 0.99f ? juce::Colour (0xffff3b3b) : juce::Colours::white.withAlpha (0.7f));
            g.fillRect (meter.getX(), meter.getBottom() - meter.getHeight() * ph - 1.0f, meter.getWidth(), 2.0f);
        }
    }

private:
    void drawCaption (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text)
    {
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (0.4f));
        g.drawText (text, r.withHeight (14.0f), juce::Justification::centredLeft);
    }

    void panel (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setColour (juce::Colours::black.withAlpha (0.22f));
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (juce::Colours::white.withAlpha (0.04f));
        g.drawRoundedRectangle (r, 8.0f, 1.0f);
    }

    void drawCurve (juce::Graphics& g, juce::Rectangle<float> r)
    {
        panel (g, r);
        auto p = r.reduced (8.0f);
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.drawLine (p.getX(), p.getCentreY(), p.getRight(), p.getCentreY());
        g.drawLine (p.getCentreX(), p.getY(), p.getCentreX(), p.getBottom());

        const auto type = (v808::DriveType) juce::jlimit (0, 6, driveType);
        const float gain = v808::driveGain (drive);
        const float mk = v808::makeupGain (type, drive, Velvet808AudioProcessor::kOscAmp);
        const float mix = juce::jmin (1.0f, drive * 8.0f) * driveMix;
        const float a = Velvet808AudioProcessor::kOscAmp;
        const float offset = v808::shape (type, 0.0f, gain);

        juce::Path curve;
        for (int i = 0; i <= 96; ++i)
        {
            const float x = -1.0f + 2.0f * (float) i / 96.0f;     // -1..1 = +-kOscAmp
            const float in = x * a;
            float y = in + ((v808::shape (type, in, gain) - offset) * mk - in) * mix;
            y = juce::jlimit (-1.0f, 1.0f, y / (a * 1.6f));
            const float px = p.getX() + p.getWidth() * (float) i / 96.0f;
            const float py = p.getCentreY() - y * p.getHeight() * 0.5f;
            if (i == 0) curve.startNewSubPath (px, py); else curve.lineTo (px, py);
        }
        g.setColour (lnf.accent.withAlpha (0.18f));
        g.strokePath (curve, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setGradientFill (juce::ColourGradient (lnf.accent2, p.getX(), 0.0f, lnf.accent, p.getRight(), 0.0f, false));
        g.strokePath (curve, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    void drawWave (juce::Graphics& g, juce::Rectangle<float> r)
    {
        panel (g, r);
        auto p = r.reduced (6.0f, 8.0f);
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.drawLine (p.getX(), p.getCentreY(), p.getRight(), p.getCentreY());

        // show about two cycles of the current note, starting at a rising zero crossing
        const int n = Velvet808AudioProcessor::kScopeSize;
        proc.copyScope (scopeBuf.data(), n);
        const double sr = juce::jmax (8000.0, proc.getSampleRate());
        const float hz = juce::jlimit (20.0f, 400.0f, hzShown);
        const int span = juce::jlimit (64, n / 2, (int) (2.0 * sr / hz));
        int start = n - span - 1;
        for (int i = n - span - 1; i > n / 2 - span && i > 1; --i)
            if (scopeBuf[(size_t) i - 1] < 0.0f && scopeBuf[(size_t) i] >= 0.0f) { start = i; break; }
        start = juce::jlimit (0, n - span, start);

        float mx = 0.05f;
        for (int i = 0; i < span; ++i) mx = juce::jmax (mx, std::abs (scopeBuf[(size_t) (start + i)]));
        scale += (1.0f / mx - scale) * 0.15f;

        juce::Path wavePath;
        for (int i = 0; i < span; i += 2)
        {
            const float px = p.getX() + p.getWidth() * (float) i / (float) span;
            const float py = p.getCentreY() - juce::jlimit (-1.0f, 1.0f, scopeBuf[(size_t) (start + i)] * scale * 0.9f) * p.getHeight() * 0.5f;
            if (i == 0) wavePath.startNewSubPath (px, py); else wavePath.lineTo (px, py);
        }
        g.setColour (lnf.accent2.withAlpha (0.16f));
        g.strokePath (wavePath, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (lnf.accent2.withAlpha (0.9f));
        g.strokePath (wavePath, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    void drawTrail (juce::Graphics& g, juce::Rectangle<float> r)
    {
        panel (g, r);
        auto p = r.reduced (8.0f);

        // range: around the notes in view
        float lo = 1000.0f, hi = -1000.0f;
        for (const auto& s : trail)
            if (s.env > 0.01f) { lo = juce::jmin (lo, s.pitch); hi = juce::jmax (hi, s.pitch); }
        if (lo > hi) { lo = hi = trail[(size_t) head].pitch; }
        const float mid = 0.5f * (lo + hi);
        const float half = juce::jmax (7.0f, 0.5f * (hi - lo) + 3.0f);
        viewMid += (mid - viewMid) * 0.08f;
        viewHalf += (half - viewHalf) * 0.08f;
        auto y = [&] (float pitch) { return p.getCentreY() - (pitch - viewMid) / viewHalf * p.getHeight() * 0.5f; };

        // semitone grid with C labels
        g.setFont (juce::FontOptions (9.5f));
        for (int k = (int) std::floor (viewMid - viewHalf); k <= (int) std::ceil (viewMid + viewHalf); ++k)
        {
            const float yy = y ((float) k);
            if (yy < p.getY() || yy > p.getBottom()) continue;
            const bool c = (k % 12) == 0;
            g.setColour (juce::Colours::white.withAlpha (c ? 0.10f : 0.035f));
            g.drawHorizontalLine ((int) yy, p.getX(), p.getRight());
            if (c)
            {
                g.setColour (juce::Colours::white.withAlpha (0.3f));
                g.drawText ("C" + juce::String (k / 12 - 1), juce::Rectangle<float> (p.getX() + 2.0f, yy - 12.0f, 30.0f, 11.0f), juce::Justification::left);
            }
        }

        const int n = (int) trail.size();
        for (int i = 1; i < n; ++i)
        {
            const auto& a = trail[(size_t) ((head + 1 + i - 1) % n)];
            const auto& c = trail[(size_t) ((head + 1 + i) % n)];
            const float e = juce::jmax (a.env, c.env);
            if (e < 0.003f) continue;
            const float x0 = p.getX() + p.getWidth() * (float) (i - 1) / (float) (n - 1);
            const float x1 = p.getX() + p.getWidth() * (float) i / (float) (n - 1);
            const float alpha = juce::jlimit (0.15f, 1.0f, 0.2f + e);
            g.setColour (lnf.accent.withAlpha (0.2f * alpha));
            g.drawLine (x0, y (a.pitch), x1, y (c.pitch), 7.0f);
            g.setColour (lnf.accent2.withAlpha (alpha));
            g.drawLine (x0, y (a.pitch), x1, y (c.pitch), 2.2f);
        }

        // current position dot
        const auto& now = trail[(size_t) head];
        if (now.env > 0.003f)
        {
            const juce::Point<float> pt (p.getRight(), y (now.pitch));
            g.setColour (lnf.accent2.withAlpha (0.3f));
            g.fillEllipse (juce::Rectangle<float> (14.0f, 14.0f).withCentre (pt));
            g.setColour (juce::Colours::white);
            g.fillEllipse (juce::Rectangle<float> (6.0f, 6.0f).withCentre (pt));
        }
    }

    void drawReadout (juce::Graphics& g, juce::Rectangle<float> r)
    {
        panel (g, r);
        auto p = r.reduced (10.0f, 8.0f);
        const bool on = envShown > 0.003f;
        const int midi = juce::roundToInt (pitchShown);
        juce::String name = on ? juce::String (v808::noteName (midi)) + juce::String (midi / 12 - 1) : juce::String ("--");

        g.setColour (juce::Colours::white.withAlpha (0.4f));
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText ("NOTE", p.removeFromTop (14.0f), juce::Justification::centred);

        g.setColour (on ? lnf.accent2 : juce::Colours::white.withAlpha (0.25f));
        g.setFont (juce::FontOptions (40.0f, juce::Font::bold));
        g.drawText (name, p.removeFromTop (p.getHeight() * 0.55f), juce::Justification::centred);

        g.setColour (juce::Colours::white.withAlpha (on ? 0.75f : 0.3f));
        g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
        g.drawText (on ? juce::String (hzShown, 1) + " Hz" : juce::String ("- Hz"), p.removeFromTop (20.0f), juce::Justification::centred);

        // glue gain reduction
        g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (grShown > 0.05f ? 0.6f : 0.25f));
        g.drawText (grShown > 0.05f ? "GLUE  -" + juce::String (grShown, 1) + " dB" : juce::String ("GLUE  0.0 dB"),
                    p.removeFromTop (14.0f), juce::Justification::centred);

        // envelope bar
        auto bar = p.removeFromBottom (6.0f).reduced (6.0f, 0.0f);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.fillRoundedRectangle (bar, 3.0f);
        g.setColour (lnf.accent);
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, envShown)), 3.0f);
    }

    void timerCallback() override
    {
        driveType = juce::jlimit (0, 6, (int) proc.get ("drivetype"));
        drive = proc.get ("drive") / 100.0f;
        driveMix = proc.get ("drivemix") / 100.0f;
        wave = juce::jlimit (0, 4, (int) proc.get ("wave"));
        const float gr = proc.uiGr.load();
        grShown = gr > grShown ? gr : grShown + (gr - grShown) * 0.15f;

        const float out = proc.uiOut.load();
        level = juce::jmax (juce::jmin (1.0f, out), level * 0.9f);
        if (out >= peakHold) { peakHold = out; peakAge = 0; }
        else if (++peakAge > 90) peakHold *= 0.95f;

        envShown = proc.uiEnv.load();
        pitchShown = proc.uiPitch.load();
        const float hz = proc.uiHz.load();
        if (hz > 0.0f && envShown > 0.003f) hzShown = hz;

        head = (head + 1) % (int) trail.size();
        trail[(size_t) head] = { pitchShown, envShown };
        repaint();
    }

    struct TrailPoint { float pitch, env; };

    Velvet808AudioProcessor& proc;
    VelvetLookAndFeel& lnf;
    std::array<TrailPoint, 180> trail {};
    int head = 0;
    std::array<float, Velvet808AudioProcessor::kScopeSize> scopeBuf {};
    float level = 0.0f, peakHold = 0.0f, envShown = 0.0f, pitchShown = 36.0f, hzShown = 65.4f;
    float scale = 1.0f, viewMid = 36.0f, viewHalf = 7.0f, drive = 0.25f, driveMix = 1.0f, grShown = 0.0f;
    int driveType = 0, wave = 0, peakAge = 0;
};

//==============================================================================
class BassKeyboard : public juce::MidiKeyboardComponent
{
public:
    BassKeyboard (Velvet808AudioProcessor& p)
        : juce::MidiKeyboardComponent (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
    {
        setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour (0xffe9e2dc));
        setColour (juce::MidiKeyboardComponent::blackNoteColourId, juce::Colour (0xff1e1612));
        setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, juce::Colour (0xff4a3a32));
        setColour (juce::MidiKeyboardComponent::shadowColourId, juce::Colours::black.withAlpha (0.25f));
        setColour (juce::MidiKeyboardComponent::upDownButtonBackgroundColourId, juce::Colour (0xff1c120e));
        setColour (juce::MidiKeyboardComponent::upDownButtonArrowColourId, juce::Colours::white.withAlpha (0.6f));
        setLowestVisibleKey (24);   // C1: 808 range
        setOctaveForMiddleC (4);
    }

    void setAccent (juce::Colour c)
    {
        setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, c.withAlpha (0.85f));
        setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, c.withAlpha (0.3f));
    }
};

// Preset selector: < name >, click the name for the full list
class PresetBar : public juce::Component, public juce::SettableTooltipClient, private juce::Timer, private velvet::design::Animated
{
public:
    PresetBar (Velvet808AudioProcessor& p, VelvetLookAndFeel& l) : proc (p), lnf (l)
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
            juce::StringArray categories;
            for (int i = 0; i < n; ++i) categories.addIfNotAlreadyThere (Velvet808AudioProcessor::presetCategory (i));
            for (const auto& cat : categories)
            {
                menu.addSectionHeader (cat.toUpperCase());
                for (int i = 0; i < n; ++i)
                    if (Velvet808AudioProcessor::presetCategory (i) == cat)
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

    Velvet808AudioProcessor& proc;
    VelvetLookAndFeel& lnf;
    int hoverZone = 1, lastProgram = 0, slideDir = 1;
    velvet::design::Smoothed hover;
    float change = 1.0f;
    juce::String previousName;
};

} // namespace velvet::ui
