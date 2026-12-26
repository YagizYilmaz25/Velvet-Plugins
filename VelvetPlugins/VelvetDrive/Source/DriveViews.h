#pragma once

// Velvet Drive – amp display: live waveform (clean input vs. driven output), glowing tubes that
// follow how hard the preamp is driven, the signal chain, and in/out meters.

#include "PluginProcessor.h"
#include "UI.h"

namespace dvv
{
using namespace velvet::ui;

class PowerToggle : public juce::ToggleButton
{
public:
    PowerToggle() { setMouseCursor (juce::MouseCursor::PointingHandCursor); setClickingTogglesState (true); }
    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        const auto b = getLocalBounds().toFloat().reduced (2.0f);
        const bool on = getToggleState();
        g.setColour (on ? accentA.withAlpha (0.25f) : juce::Colours::white.withAlpha (over ? 0.08f : 0.03f));
        g.fillEllipse (b);
        g.setColour (on ? accentB : juce::Colours::white.withAlpha (0.35f));
        const auto c = b.getCentre(); const float r = b.getWidth() * 0.26f;
        juce::Path arc; arc.addCentredArc (c.x, c.y, r, r, 0.0f, 0.75f, juce::MathConstants<float>::twoPi - 0.75f, true);
        g.strokePath (arc, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.drawLine (c.x, c.y - r * 1.25f, c.x, c.y - r * 0.15f, 1.6f);
    }
};

class AmpDisplay : public juce::Component, private juce::Timer
{
public:
    explicit AmpDisplay (VelvetDriveAudioProcessor& p) : proc (p) { startTimerHz (40); }
    ~AmpDisplay() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        // tolex panel
        g.setColour (panelDark.withAlpha (0.95f));
        g.fillRoundedRectangle (b, 14.0f);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawRoundedRectangle (b.reduced (0.5f), 14.0f, 1.0f);

        auto inner = b.reduced (18.0f, 14.0f);
        auto chain = inner.removeFromBottom (34.0f);
        auto meters = inner.removeFromRight (64.0f);
        auto tubes = inner.removeFromLeft (150.0f);
        inner.removeFromLeft (14.0f);

        drawTubes (g, tubes);
        drawScope (g, inner);
        drawMeters (g, meters);
        drawChain (g, chain);
    }

private:
    void timerCallback() override
    {
        auto& e = proc.getEngine();
        heat += (e.uiHeat.load() - heat) * 0.25f;
        inLv = juce::jmax (e.uiInPeak.load(), inLv * 0.88f);
        outLv = juce::jmax (e.uiOutPeak.load(), outLv * 0.88f);
        gate += (e.uiGate.load() - gate) * 0.3f;
        const int r0 = e.uiScopePos.load (std::memory_order_acquire);
        for (int i = 0; i < dv::kScope; ++i) { const auto j = (size_t) ((r0 + i) & (dv::kScope - 1)); sIn[(size_t) i] = e.uiScopeIn[j].load(); sOut[(size_t) i] = e.uiScopeOut[j].load(); }
        ++tick;
        repaint();
    }

    void drawTubes (juce::Graphics& g, juce::Rectangle<float> r)
    {
        const bool ampOn = proc.getParam ("ampon") > 0.5f;
        const int stages = ampOn ? dv::ampModel ((int) proc.getParam ("amp")).stages : 0;
        const float drive = proc.getParam ("gain") / 10.0f;
        g.setFont (velvet::design::captionFont (10.5f));
        g.setColour (velvet::design::ink::muted());
        g.drawText ("PREAMP TUBES", r.removeFromTop (16.0f), juce::Justification::centredLeft);
        const int n = juce::jmax (4, stages);
        const float w = r.getWidth() / (float) n;
        for (int i = 0; i < n; ++i)
        {
            auto t = juce::Rectangle<float> (r.getX() + w * (float) i, r.getY(), w, r.getHeight()).reduced (w * 0.16f, 4.0f);
            const bool active = i < stages;
            // later stages glow hotter as gain rises; all breathe with the signal
            const float glow = active ? juce::jlimit (0.0f, 1.0f, 0.25f + 0.45f * heat + 0.3f * drive * (float) (i + 1) / (float) n
                                                      + 0.03f * std::sin ((float) tick * 0.21f + (float) i)) : 0.0f;
            // glass
            juce::Path glass;
            glass.addRoundedRectangle (t.getX(), t.getY(), t.getWidth(), t.getHeight() - 10.0f, t.getWidth() * 0.5f, t.getWidth() * 0.5f, true, true, false, false);
            g.setColour (juce::Colours::white.withAlpha (0.05f));
            g.fillPath (glass);
            // ember glow
            if (glow > 0.0f)
            {
                const auto c = juce::Point<float> (t.getCentreX(), t.getY() + t.getHeight() * 0.55f);
                juce::ColourGradient cg (accentB.withAlpha (0.9f * glow), c.x, c.y, accentA.withAlpha (0.0f), c.x + t.getWidth() * 0.9f, c.y, true);
                g.setGradientFill (cg);
                g.fillEllipse (juce::Rectangle<float> (t.getWidth() * 1.8f, t.getHeight() * 0.9f).withCentre (c));
                // filament
                g.setColour (accentB.withAlpha (0.4f + 0.6f * glow));
                g.drawLine (c.x, c.y - t.getHeight() * 0.22f, c.x, c.y + t.getHeight() * 0.18f, 1.6f);
            }
            g.setColour (juce::Colours::white.withAlpha (active ? 0.25f : 0.1f));
            g.strokePath (glass, juce::PathStrokeType (1.1f));
            // base
            g.setColour (juce::Colour (0xff2b201c));
            g.fillRoundedRectangle (t.withTrimmedTop (t.getHeight() - 12.0f), 2.0f);
        }
    }

    void drawScope (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (r, 10.0f);
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        for (int i = 1; i < 4; ++i) g.drawHorizontalLine (juce::roundToInt (r.getY() + r.getHeight() * (float) i / 4.0f), r.getX(), r.getRight());
        // trigger on a rising zero crossing of the output so the wave stands still
        int start = 0;
        for (int i = dv::kScope - 1300; i > 1; --i) if (sOut[(size_t) i - 1] < 0.0f && sOut[(size_t) i] >= 0.0f) { start = i; break; }
        const int len = juce::jmin (dv::kScope - start, 1300);
        if (len < 32) return;
        float pkI = 1.0e-4f, pkO = 1.0e-4f;
        for (int i = 0; i < dv::kScope; ++i) { pkI = juce::jmax (pkI, std::abs (sIn[(size_t) i])); pkO = juce::jmax (pkO, std::abs (sOut[(size_t) i])); }
        auto path = [&] (const std::array<float, dv::kScope>& s, float norm)
        {
            juce::Path p;
            for (int i = 0; i < len; ++i)
            {
                const float x = r.getX() + 8.0f + (r.getWidth() - 16.0f) * (float) i / (float) (len - 1);
                const float y = r.getCentreY() - juce::jlimit (-1.0f, 1.0f, s[(size_t) (start + i)] / norm) * r.getHeight() * 0.42f;
                if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
            }
            return p;
        };
        g.setColour (juce::Colours::white.withAlpha (0.28f));
        g.strokePath (path (sIn, pkI), juce::PathStrokeType (1.0f));
        const auto out = path (sOut, pkO);
        g.setColour (accentA.withAlpha (0.25f));
        g.strokePath (out, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (accentB);
        g.strokePath (out, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setFont (velvet::design::captionFont (10.5f));
        g.setColour (velvet::design::ink::muted());
        g.drawText ("CLEAN IN", r.reduced (10.0f, 6.0f), juce::Justification::topLeft);
        g.setColour (accentB.withAlpha (0.8f));
        g.drawText ("DRIVEN OUT", r.reduced (10.0f, 6.0f), juce::Justification::topRight);
    }

    void drawMeters (juce::Graphics& g, juce::Rectangle<float> r)
    {
        auto meter = [&] (juce::Rectangle<float> m, float lv, const char* label)
        {
            g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
            g.setColour (juce::Colours::white.withAlpha (0.4f));
            g.drawText (label, m.removeFromBottom (14.0f), juce::Justification::centred);
            auto bar = m.withSizeKeepingCentre (8.0f, m.getHeight());
            g.setColour (juce::Colours::white.withAlpha (0.07f));
            g.fillRoundedRectangle (bar, 4.0f);
            const float db = juce::Decibels::gainToDecibels (lv, -60.0f);
            const float t = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
            auto fill = bar.withTrimmedTop (bar.getHeight() * (1.0f - t));
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffff3b2f), bar.getX(), bar.getY(), accentB, bar.getX(), bar.getBottom(), false));
            g.fillRoundedRectangle (fill, 4.0f);
        };
        meter (r.removeFromLeft (r.getWidth() * 0.5f), inLv, "IN");
        meter (r, outLv, "OUT");
    }

    void drawChain (juce::Graphics& g, juce::Rectangle<float> r)
    {
        struct Blk { juce::String name; bool on; };
        const int pedal = (int) proc.getParam ("pedal");
        const int cab = (int) proc.getParam ("cab");
        juce::String cabName = VelvetDriveAudioProcessor::cabChoiceNames[cab];
        if (cab == 4 && proc.getUserIRName().isNotEmpty()) cabName = proc.getUserIRName();
        const Blk blocks[] = {
            { "GATE", proc.getParam ("gateon") > 0.5f },
            { pedal == 0 ? juce::String ("NO PEDAL") : VelvetDriveAudioProcessor::pedalNames[pedal].toUpperCase(), pedal != 0 },
            { VelvetDriveAudioProcessor::ampNames[(int) proc.getParam ("amp")].toUpperCase() + " AMP", proc.getParam ("ampon") > 0.5f },
            { cabName.toUpperCase(), proc.getParam ("cabon") > 0.5f },
        };
        const float gap = 22.0f, w = (r.getWidth() - gap * 3.0f) / 4.0f;
        g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        for (int i = 0; i < 4; ++i)
        {
            auto c = juce::Rectangle<float> (r.getX() + (float) i * (w + gap), r.getY() + 6.0f, w, r.getHeight() - 6.0f);
            const bool on = blocks[i].on;
            const float gl = i == 0 ? gate : 1.0f;
            g.setColour (on ? accentA.withAlpha (0.10f + 0.12f * gl) : juce::Colours::white.withAlpha (0.03f));
            g.fillRoundedRectangle (c, 8.0f);
            g.setColour (on ? accentA.withAlpha (0.4f + 0.5f * gl) : juce::Colours::white.withAlpha (0.12f));
            g.drawRoundedRectangle (c, 8.0f, 1.0f);
            g.setColour (juce::Colours::white.withAlpha (on ? 0.9f : 0.3f));
            g.drawFittedText (blocks[i].name, c.toNearestInt().reduced (6, 0), juce::Justification::centred, 1);
            if (i < 3)
            {
                const float ax = c.getRight() + 5.0f, ay = c.getCentreY();
                juce::Path arrow; arrow.startNewSubPath (ax, ay); arrow.lineTo (ax + gap - 10.0f, ay);
                arrow.startNewSubPath (ax + gap - 15.0f, ay - 4.0f); arrow.lineTo (ax + gap - 10.0f, ay); arrow.lineTo (ax + gap - 15.0f, ay + 4.0f);
                g.setColour (juce::Colours::white.withAlpha (0.3f));
                g.strokePath (arrow, juce::PathStrokeType (1.2f));
            }
        }
    }

    VelvetDriveAudioProcessor& proc;
    std::array<float, dv::kScope> sIn {}, sOut {};
    float heat = 0.0f, inLv = 0.0f, outLv = 0.0f, gate = 1.0f;
    int tick = 0;
};

} // namespace dvv
