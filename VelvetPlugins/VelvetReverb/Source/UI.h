#pragma once

// Velvet Kubbe (formerly Velvet Reverb) – custom look & animated components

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
        default: return { juce::Colour (0xff8fc9ff), juce::Colour (0xffb7a6ff) }; // Modern – ice blue / periwinkle
    }
}

// ---- theme: colours chosen for what this plugin does ----
inline const juce::Colour panelDark (0xff0d1428);
inline const juce::Colour bgTop     (0xff111c38);
inline const juce::Colour bgBottom  (0xff04070f);
inline const juce::Colour knobTop   (0xff2d3c62);
inline const juce::Colour knobBottom (0xff0e1426);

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
    p.accent = juce::Colour (0xff8fc9ff);
    p.accent2 = juce::Colour (0xffb7a6ff);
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
// Freeze toggle that glows and pulses while active.
class FreezeButton : public juce::ToggleButton, private juce::Timer
{
public:
    explicit FreezeButton (VelvetLookAndFeel& l) : juce::ToggleButton ("FREEZE"), lnf (l)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        startTimerHz (60);
    }

    ~FreezeButton() override { stopTimer(); }

    void paintButton (juce::Graphics& g, bool isOver, bool) override
    {
        auto b = getLocalBounds().toFloat().reduced (5.0f);
        const float r = b.getHeight() * 0.5f;
        const float pulse = onAmount * (0.65f + 0.35f * std::sin (phase));

        if (onAmount > 0.01f)
        {
            g.setColour (lnf.accent2.withAlpha (0.28f * pulse));
            g.fillRoundedRectangle (b.expanded (4.0f * pulse), r + 4.0f * pulse);
        }

        g.setColour (panelDark.interpolatedWith (lnf.accent2.darker (0.6f), onAmount));
        g.fillRoundedRectangle (b, r);
        g.setColour (lnf.accent2.withAlpha (0.25f + 0.6f * onAmount + (isOver ? 0.15f : 0.0f)));
        g.drawRoundedRectangle (b.reduced (0.5f), r, 1.2f);

        // Snowflake icon
        const juce::Point<float> c (b.getX() + r + 2.0f, b.getCentreY());
        const float len = r * 0.48f;
        g.setColour (juce::Colours::white.withAlpha (0.55f + 0.45f * onAmount));
        for (int i = 0; i < 3; ++i)
        {
            const float a = juce::MathConstants<float>::pi * (float) i / 3.0f + phase * 0.15f * onAmount;
            g.drawLine ({ c.getPointOnCircumference (len, a), c.getPointOnCircumference (len, a + juce::MathConstants<float>::pi) }, 1.6f);
        }

        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (0.7f + 0.3f * onAmount));
        g.drawText ("FREEZE", b.withTrimmedLeft (r * 2.0f), juce::Justification::centredLeft);
    }

private:
    void timerCallback() override
    {
        const float target = getToggleState() ? 1.0f : 0.0f;
        const bool animating = std::abs (onAmount - target) > 0.002f;
        onAmount += (target - onAmount) * 0.15f;
        if (onAmount > 0.01f) phase += 0.09f;
        if (animating || onAmount > 0.01f)
            repaint();
    }

    VelvetLookAndFeel& lnf;
    float onAmount = 0.0f, phase = 0.0f;
};

//==============================================================================
// Animated impulse-response view: early reflections, decay envelope,
// shimmering density bars and ripples driven by the live reverb level.
class SpaceDisplay : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    SpaceDisplay (VelvetReverbAudioProcessor& p, VelvetLookAndFeel& l) : proc (p), lnf (l)
    {
        setInterceptsMouseClicks (true, false);   // only for the tooltip
        startTimerHz (30);
    }

    ~SpaceDisplay() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (1.0f);

        g.setGradientFill (juce::ColourGradient (velvet::ui::panelDark.brighter (0.08f), 0.0f, b.getY(),
                                                 juce::Colour (0xff0f0d16), 0.0f, b.getBottom(), false));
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
        const auto plot = inner;

        const float preS  = pre * 0.001f;
        const float total = juce::jmax (0.8f, preS + (mode == 8 ? juce::jlimit (0.05f, 2.0f, decay) * 1.6f + 0.1f : decay * 1.1f));
        const float base  = plot.getBottom();
        const float H     = plot.getHeight();

        // Warped time axis: stretches the first milliseconds so early reflections are readable
        constexpr float warp = 0.6f;
        auto tx = [&] (float sec)
        {
            return plot.getX() + plot.getWidth() * std::pow (juce::jlimit (0.0f, 1.0f, sec / total), warp);
        };
        auto secAt = [&] (float xFrac) { return total * std::pow (juce::jlimit (0.0f, 1.0f, xFrac), 1.0f / warp); };

        // Ambient glow following the level
        {
            const auto c = juce::Point<float> (tx (preS), base);
            const float rad = plot.getWidth() * (0.35f + 0.25f * level);
            g.setGradientFill (juce::ColourGradient (lnf.accent.withAlpha (0.10f + 0.20f * level), c.x, c.y,
                                                     lnf.accent.withAlpha (0.0f), c.x + rad, c.y, true));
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

        // Ripples
        const juce::Point<float> origin (tx (preS), base);
        for (const auto& rp : ripples)
        {
            const float rad = rp.age * plot.getWidth() * 0.9f;
            g.setColour (lnf.accent.withAlpha ((1.0f - rp.age) * rp.strength * 0.4f));
            g.drawEllipse (origin.x - rad, origin.y - rad, rad * 2.0f, rad * 2.0f, 1.5f);
        }

        // Late envelope model (Gated: flat, then shut; Cathedral / Attack: slow swell)
        const float lateAmp = std::sqrt (juce::jlimit (0.0f, 1.0f, el));
        const bool gated = mode == 8;
        const float bloom = juce::jmax (attack, mode == 5 ? 0.5f : (mode == 6 ? 0.2f : 0.0f));
        const float rise  = 0.015f + 0.08f * (1.0f - diff) + 0.22f * bloom * juce::jlimit (0.3f, 1.0f, decay / 2.0f);
        auto env = [&] (float sec)
        {
            const float tt = sec - preS;
            if (tt < 0.0f) return 0.0f;
            float e;
            if (gated)
            {
                const float gateT = juce::jlimit (0.05f, 2.0f, decay);
                e = std::exp (-6.9078f * tt / (10.0f * gateT)) * (tt < gateT ? 1.0f : std::exp (-(tt - gateT) / 0.006f));
            }
            else
                e = std::exp (-6.9078f * tt / juce::jmax (0.05f, decay));
            e += (1.0f - e) * frz;
            return lateAmp * e * (1.0f - std::exp (-tt / rise));
        };

        // Density bars
        const int bars = juce::jmax (40, (int) (plot.getWidth() / 5.0f));
        const float barW = plot.getWidth() / (float) bars;
        for (int i = 0; i < bars; ++i)
        {
            const float e = env (secAt (((float) i + 0.5f) / (float) bars));
            if (e < 0.003f) continue;
            const float hs  = hash01 (i);
            const float wob = 0.55f + 0.45f * std::sin (t * (1.2f + 4.0f * mod) + hs * juce::MathConstants<float>::twoPi);
            const float h   = e * H * 0.85f * (0.3f + 0.7f * hs * wob);
            g.setColour (lnf.accent.withAlpha (0.14f + 0.22f * hs));
            g.fillRoundedRectangle (plot.getX() + (float) i * barW + 1.0f, base - h, juce::jmax (1.0f, barW - 2.0f), h, 1.5f);
        }

        // Envelope curve
        juce::Path curve;
        curve.startNewSubPath (plot.getX(), base);
        for (float x = plot.getX(); x <= plot.getRight(); x += 2.0f)
        {
            const float sec = secAt ((x - plot.getX()) / plot.getWidth());
            const float e = env (sec) * (1.0f + 0.05f * mod * std::sin (x * 0.06f + t * 4.0f));
            curve.lineTo (x, base - e * H * 0.85f);
        }

        juce::Path fill (curve);
        fill.lineTo (plot.getRight(), base);
        fill.closeSubPath();
        g.setGradientFill (juce::ColourGradient (lnf.accent.withAlpha (0.32f), 0.0f, plot.getY(),
                                                 lnf.accent.withAlpha (0.0f), 0.0f, base, false));
        g.fillPath (fill);

        g.setColour (lnf.accent2.withAlpha (0.14f));
        g.strokePath (curve, juce::PathStrokeType (7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setGradientFill (juce::ColourGradient (lnf.accent2, plot.getX(), 0.0f, lnf.accent, plot.getRight(), 0.0f, false));
        g.strokePath (curve, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Early reflections
        static constexpr float taps[10][2] = { { 4.3f, 0.84f }, { 9.7f, 0.71f }, { 14.9f, 0.62f }, { 21.1f, 0.55f }, { 27.7f, 0.47f },
                                               { 34.3f, 0.41f }, { 42.1f, 0.35f }, { 50.9f, 0.30f }, { 60.7f, 0.25f }, { 71.3f, 0.21f } };
        static constexpr float erModeScale[9] = { 0.5f, 0.75f, 1.2f, 0.4f, 0.0f, 1.9f, 1.2f, 0.33f, 0.7f };
        const float erAmp   = std::sqrt (juce::jlimit (0.0f, 1.0f, 1.0f - el)) * (1.0f - frz) * (mode == 4 ? 0.0f : 1.0f);
        const float erScale = (0.5f + size) * erModeScale[juce::jlimit (0, 8, mode)];

        if (erAmp > 0.01f)
        {
            for (int k = 0; k < 10; ++k)
            {
                const float x = tx (preS + taps[k][0] * 0.001f * erScale);
                const float h = taps[k][1] * erAmp * H * 0.9f * (0.92f + 0.08f * std::sin (t * 3.0f + (float) k));
                g.setColour (lnf.accent2.withAlpha (0.25f));
                g.fillRect (x - 2.5f, base - h, 5.0f, h);
                g.setColour (lnf.accent2);
                g.fillRect (x - 1.0f, base - h, 2.0f, h);
                g.setColour (juce::Colours::white);
                g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f).withCentre ({ x, base - h }));
            }
        }

        // Level meter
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
        g.drawText ("IMPULSE RESPONSE", header, juce::Justification::centredLeft);

        const juce::String info = VelvetReverbAudioProcessor::modeNames[juce::jlimit (0, 8, mode)].toUpperCase() + "   |   "
                                  + (mode == 8 ? "GATE " : "") + juce::String (decay, 2) + " s   |   PRE " + juce::String ((int) pre) + " ms   |   SIZE "
                                  + juce::String ((int) (size * 100.0f)) + "%";
        g.drawText (info, header, juce::Justification::centredRight);

        if (frz > 0.02f)
        {
            g.setColour (lnf.accent2.withAlpha (frz * (0.6f + 0.4f * std::sin (t * 4.0f))));
            g.drawText ("FROZEN", header, juce::Justification::centred);
        }

        g.setColour (juce::Colours::white.withAlpha (0.3f));
        g.setFont (juce::FontOptions (10.0f));
        g.drawText ("0 s", footer.withWidth (40.0f).withX (plot.getX()), juce::Justification::centredLeft);
        g.drawText (juce::String (total, 1) + " s", footer.withX (plot.getRight() - 60.0f).withWidth (60.0f),
                    juce::Justification::centredRight);
    }

private:
    void timerCallback() override
    {
        if (! isShowing()) return;
        constexpr float dt = 1.0f / 30.0f;
        const float k = first ? 1.0f : 0.12f;
        first = false;

        auto approach = [] (float& v, float target, float amount) { v += (target - v) * amount; };
        approach (decay, proc.get ("decay"), k);
        approach (size,  proc.get ("size") / 100.0f, k);
        approach (pre,   effectivePredelay(), k);
        approach (attack, proc.get ("attack") / 100.0f, k);
        approach (el,    proc.get ("earlylate") / 100.0f, k);
        approach (diff,  proc.get ("diffusion") / 100.0f, k);
        approach (mod,   proc.get ("moddepth") / 100.0f, k);
        approach (frz,   proc.get ("freeze") > 0.5f ? 1.0f : 0.0f, first ? 1.0f : 0.07f);
        mode = (int) proc.get ("mode");

        const float lv = proc.wetLevel.load();
        level = juce::jmax (juce::jmin (1.0f, lv), level * 0.9f);

        t += dt;
        sinceRipple += dt;
        if (lv > 0.01f && sinceRipple > 0.2f && ripples.size() < 14)
        {
            ripples.push_back ({ 0.0f, juce::jmin (1.0f, lv * 3.0f) });
            sinceRipple = 0.0f;
        }

        for (auto& rp : ripples)
            rp.age += dt / (0.8f + 1.4f * size);

        ripples.erase (std::remove_if (ripples.begin(), ripples.end(), [] (const Ripple& r) { return r.age >= 1.0f; }),
                       ripples.end());

        repaint();
    }

    struct Ripple { float age, strength; };

    float effectivePredelay() const
    {
        static const float notes[10] = { 0.0f, 1.0f / 64.0f, 1.0f / 32.0f, 1.0f / 16.0f, 1.0f / 8.0f, 1.0f / 4.0f,
                                         1.5f / 8.0f, 1.5f / 16.0f, 1.0f / 12.0f, 1.0f / 24.0f };
        const int sync = juce::jlimit (0, 9, (int) proc.get ("pdsync"));
        if (sync == 0) return proc.get ("predelay");
        return juce::jmin (500.0f, 4.0f * notes[sync] * 60000.0f / juce::jmax (20.0f, proc.hostBpm.load()));
    }

    VelvetReverbAudioProcessor& proc;
    VelvetLookAndFeel& lnf;

    float decay = 2.5f, size = 0.6f, pre = 15.0f, el = 0.7f, diff = 0.75f, mod = 0.4f, frz = 0.0f, attack = 0.0f;
    float level = 0.0f, t = 0.0f, sinceRipple = 1.0f;
    int mode = 2;
    bool first = true;
    std::vector<Ripple> ripples;
};


//==============================================================================
// Preset selector: < name >, click the name for the full list
class PresetBar : public juce::Component, public juce::SettableTooltipClient, private juce::Timer, private velvet::design::Animated
{
public:
    PresetBar (VelvetReverbAudioProcessor& p, VelvetLookAndFeel& l) : proc (p), lnf (l)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        lastProgram = proc.getCurrentProgram();
        startTimerHz (10);
    }
    ~PresetBar() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        const auto name = proc.userPresetName.isNotEmpty() ? proc.userPresetName : proc.getProgramName (proc.getCurrentProgram());
        velvet::design::paintPresetField (g, getLocalBounds().toFloat(), name,
                                          previousName, change, slideDir, hover.value, hoverZone, lnf.accent, lnf.accent2);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int n = proc.getNumPrograms();
        const int cur = proc.getCurrentProgram();
        if (arrowArea (true).contains (e.position))       proc.applyPreset ((cur - 1 + n) % n);
        else if (arrowArea (false).contains (e.position)) proc.applyPreset ((cur + 1) % n);
        else showMenu();
        repaint();
    }

    void showMenu()
    {
        const int n = proc.getNumPrograms();
        const int cur = proc.getCurrentProgram();
        juce::PopupMenu menu;
        juce::String lastCat;
        for (int i = 0; i < n; ++i)
        {
            const auto cat = VelvetReverbAudioProcessor::presetCategory (i);
            if (cat != lastCat) { menu.addSectionHeader (cat); lastCat = cat; }
            menu.addItem (i + 1, proc.getProgramName (i), true, i == cur && proc.userPresetName.isEmpty());
        }

        userFiles = VelvetReverbAudioProcessor::userPresetFolder().findChildFiles (juce::File::findFiles, false, "*.xml");
        userFiles.sort();
        menu.addSectionHeader (juce::String::fromUTF8 ("KENDİ PRESETLERİM"));
        if (userFiles.isEmpty())
            menu.addItem (-1, juce::String::fromUTF8 ("(henüz kayıtlı preset yok)"), false);
        for (int i = 0; i < userFiles.size(); ++i)
            menu.addItem (kUserBase + i, userFiles[i].getFileNameWithoutExtension(), true,
                          proc.userPresetName == userFiles[i].getFileNameWithoutExtension());
        menu.addSeparator();
        menu.addItem (kSave, juce::String::fromUTF8 ("Şu anki sesi preset olarak kaydet..."));
        menu.addItem (kLoad, juce::String::fromUTF8 ("Preset dosyası aç..."));
        menu.addItem (kFolder, juce::String::fromUTF8 ("Preset klasörünü göster"));

        juce::Component::SafePointer<PresetBar> safe (this);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe] (int r)
        {
            if (safe != nullptr) safe->menuResult (r);
        });
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const int z = arrowArea (true).contains (e.position) ? 0 : (arrowArea (false).contains (e.position) ? 2 : 1);
        if (z != hoverZone) { hoverZone = z; repaint(); }
    }
    void mouseEnter (const juce::MouseEvent&) override { hover.target = 1.0f; wakeAnimation(); }
    void mouseExit (const juce::MouseEvent&) override  { hover.target = 0.0f; hoverZone = 1; wakeAnimation(); }

private:
    static constexpr int kUserBase = 10000, kSave = 9001, kLoad = 9002, kFolder = 9003;

    void menuResult (int r)
    {
        if (r <= 0) return;
        if (r < kSave) { proc.applyPreset (r - 1); repaint(); return; }
        if (r >= kUserBase)
        {
            const int i = r - kUserBase;
            if (juce::isPositiveAndBelow (i, userFiles.size())) proc.loadUserPreset (userFiles[i]);
            repaint();
            return;
        }
        auto folder = VelvetReverbAudioProcessor::userPresetFolder();
        folder.createDirectory();
        if (r == kFolder) { folder.revealToUser(); return; }

        const bool saving = r == kSave;
        chooser = std::make_unique<juce::FileChooser> (saving ? juce::String::fromUTF8 ("Preset kaydet") : juce::String::fromUTF8 ("Preset aç"),
                                                       folder, "*.xml");
        const int chooserFlags = saving ? (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                           | juce::FileBrowserComponent::warnAboutOverwriting)
                                        : (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles);
        juce::Component::SafePointer<PresetBar> safe (this);
        chooser->launchAsync (chooserFlags, [safe, saving] (const juce::FileChooser& fc)
        {
            if (safe == nullptr) return;
            auto f = fc.getResult();
            if (f == juce::File()) return;
            if (saving) safe->proc.saveUserPreset (f.withFileExtension ("xml"));
            else        safe->proc.loadUserPreset (f);
            safe->repaint();
        });
    }

    juce::Rectangle<float> arrowArea (bool left) const
    {
        const auto b = getLocalBounds().toFloat();
        return left ? b.withWidth (34.0f) : b.withLeft (b.getRight() - 34.0f);
    }

    void timerCallback() override
    {
        // the host or a parameter can switch presets too; slide the new name in
        const int cur = proc.getCurrentProgram();
        if (proc.userPresetName != lastUserName) { lastUserName = proc.userPresetName; change = 0.0f; wakeAnimation(); }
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

    VelvetReverbAudioProcessor& proc;
    VelvetLookAndFeel& lnf;
    int hoverZone = 1, lastProgram = 0, slideDir = 1;
    velvet::design::Smoothed hover;
    float change = 1.0f;
    juce::String previousName, lastUserName;
    juce::Array<juce::File> userFiles;
    std::unique_ptr<juce::FileChooser> chooser;
};

} // namespace velvet::ui
