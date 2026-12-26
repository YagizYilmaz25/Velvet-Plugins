#pragma once

// Velvet Syrup – animated views

#include "PluginProcessor.h"
#include "UI.h"

//==============================================================================
// Shows the current loop: input on top, slowed output below, and the ribbon
// that maps the played part of the input onto the whole output loop.
class LoopView : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit LoopView (VelvetHalfTimeAudioProcessor& p) : proc (p)
    {
        setInterceptsMouseClicks (true, false);
        startTimerHz (60);
    }
    ~LoopView() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        using namespace velvet::ui;
        auto& e = proc.getEngine();
        const auto b = getLocalBounds().toFloat().reduced (1.0f);

        g.setGradientFill (juce::ColourGradient (velvet::ui::panelDark.brighter (0.08f), 0.0f, b.getY(), juce::Colour (0xff0e0d15), 0.0f, b.getBottom(), false));
        g.fillRoundedRectangle (b, 14.0f);

        juce::Graphics::ScopedSaveState save (g);
        { juce::Path clip; clip.addRoundedRectangle (b, 14.0f); g.reduceClipRegion (clip); }

        const auto area = b.reduced (18.0f, 16.0f).withTrimmedTop (14.0f);
        const float laneH = area.getHeight() * 0.36f;
        const auto top = area.withHeight (laneH);
        const auto bottom = area.withTop (area.getBottom() - laneH);

        const float phase = e.uiPhase.load();
        const float speed = e.uiSpeed.load();
        const float power = e.uiPower.load();
        const int64_t start = e.uiCycleStartPeak.load();
        const int lenPeaks = std::max (1, e.uiCycleLenPeaks.load());
        const int64_t nowPeak = e.uiNowPeak.load();

        // Beat grid (8 divisions)
        for (int i = 0; i <= 8; ++i)
        {
            const float x = area.getX() + area.getWidth() * (float) i / 8.0f;
            g.setColour (juce::Colours::white.withAlpha (i % 4 == 0 ? 0.10f : 0.04f));
            g.drawVerticalLine ((int) x, area.getY(), area.getBottom());
        }

        auto peakAt = [&] (double frac)   // input level at a fraction of the loop
        {
            const int64_t idx = start + (int64_t) (frac * lenPeaks);
            if (idx > nowPeak || idx < nowPeak - syrup::Engine::kPeakRing + 8) return 0.0f;
            return e.peakRing[(size_t) (idx & (syrup::Engine::kPeakRing - 1))].load (std::memory_order_relaxed);
        };

        const int cols = std::max (8, (int) (area.getWidth() / 3.0f));
        const float colW = area.getWidth() / (float) cols;

        // Input lane: the part that is used (0..speed) bright, the rest dim
        for (int c = 0; c < cols; ++c)
        {
            const double frac = (c + 0.5) / cols;
            if (frac > phase) break;
            const float v = std::sqrt (juce::jmin (1.0f, peakAt (frac) * 1.6f));
            const float h = std::max (1.0f, v * top.getHeight() * 0.95f);
            const bool used = frac <= speed;
            const bool played = frac <= phase * speed;
            g.setColour ((used ? (played ? accentB : accentA) : juce::Colours::white).withAlpha (used ? (played ? 0.95f : 0.55f) : 0.15f));
            g.fillRoundedRectangle (top.getX() + (float) c * colW + 0.5f, top.getCentreY() - h * 0.5f, colW - 1.0f, h, 1.0f);
        }

        // Output lane: the used part stretched over the loop
        for (int c = 0; c < cols; ++c)
        {
            const double frac = (c + 0.5) / cols;
            if (frac > phase) break;
            const float v = std::sqrt (juce::jmin (1.0f, peakAt (frac * speed) * 1.6f));
            const float h = std::max (1.0f, v * bottom.getHeight() * 0.95f);
            g.setColour (accentA.interpolatedWith (accentB, (float) frac).withAlpha (0.25f + 0.7f * power));
            g.fillRoundedRectangle (bottom.getX() + (float) c * colW + 0.5f, bottom.getCentreY() - h * 0.5f, colW - 1.0f, h, 1.0f);
        }

        // Stretch ribbon between the lanes
        {
            const float xUsed = area.getX() + area.getWidth() * speed;
            juce::Path ribbon;
            ribbon.startNewSubPath (area.getX(), top.getBottom() + 4.0f);
            ribbon.lineTo (xUsed, top.getBottom() + 4.0f);
            ribbon.lineTo (area.getRight(), bottom.getY() - 4.0f);
            ribbon.lineTo (area.getX(), bottom.getY() - 4.0f);
            ribbon.closeSubPath();
            g.setGradientFill (juce::ColourGradient (accentA.withAlpha (0.16f * (0.3f + 0.7f * power)), 0.0f, top.getBottom(),
                                                     accentB.withAlpha (0.06f), 0.0f, bottom.getY(), false));
            g.fillPath (ribbon);

            // Connector between read head and write head
            const float xr = area.getX() + area.getWidth() * phase * speed;
            const float xw = area.getX() + area.getWidth() * phase;
            juce::Path link;
            link.startNewSubPath (xr, top.getBottom() + 4.0f);
            link.cubicTo (xr, area.getCentreY(), xw, area.getCentreY(), xw, bottom.getY() - 4.0f);
            g.setColour (accentB.withAlpha (0.25f + 0.5f * power));
            g.strokePath (link, juce::PathStrokeType (1.5f));
        }

        // Heads
        auto head = [&] (float x, juce::Rectangle<float> lane, juce::Colour c, float glowAmt)
        {
            g.setColour (c.withAlpha (0.25f * glowAmt));
            g.fillRect (x - 4.0f, lane.getY() - 4.0f, 8.0f, lane.getHeight() + 8.0f);
            g.setColour (c);
            g.fillRect (x - 1.0f, lane.getY() - 4.0f, 2.0f, lane.getHeight() + 8.0f);
        };
        head (area.getX() + area.getWidth() * phase * speed, top, accentB, 1.0f);   // read head
        head (area.getX() + area.getWidth() * phase, top, juce::Colours::white.withAlpha (0.5f), 0.4f);   // write head
        head (area.getX() + area.getWidth() * phase, bottom, juce::Colours::white, 0.3f + power);

        // Restart flash
        if (flash > 0.01f)
        {
            g.setColour (accentB.withAlpha (0.22f * flash));
            g.fillRect (area.withWidth (6.0f + 20.0f * flash).translated (-2.0f, 0.0f));
        }

        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (0.42f));
        g.drawText ("INPUT", top.translated (0.0f, -16.0f).withHeight (14.0f), juce::Justification::centredLeft);
        g.drawText ("OUTPUT", bottom.translated (0.0f, -16.0f).withHeight (14.0f), juce::Justification::centredLeft);

        const auto loopName = VelvetHalfTimeAudioProcessor::loopNames[(int) proc.getParam ("loop")];
        const auto speedName = VelvetHalfTimeAudioProcessor::speedNames[(int) proc.getParam ("speed")];
        g.drawText ("LOOP " + loopName + "   |   " + speedName + "   |   "
                        + VelvetHalfTimeAudioProcessor::modeNames[(int) proc.getParam ("mode")].toUpperCase(),
                    top.translated (0.0f, -16.0f).withHeight (14.0f), juce::Justification::centredRight);

        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawRoundedRectangle (b, 14.0f, 1.0f);
    }

private:
    void timerCallback() override
    {
        const float ph = proc.getEngine().uiPhase.load();
        if (ph + 0.2f < lastPhase) flash = 1.0f;
        lastPhase = ph;
        flash *= 0.88f;
        repaint();
    }

    VelvetHalfTimeAudioProcessor& proc;
    float lastPhase = 0.0f, flash = 0.0f;
};

//==============================================================================
// Big power button: loop-phase ring, glow that follows the power fade,
// pulse on every loop restart.
class PowerOrb : public juce::ToggleButton, private juce::Timer
{
public:
    explicit PowerOrb (VelvetHalfTimeAudioProcessor& p) : proc (p)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        startTimerHz (60);
    }
    ~PowerOrb() override { stopTimer(); }

    void paintButton (juce::Graphics& g, bool isOver, bool isDown) override
    {
        using namespace velvet::ui;
        auto& e = proc.getEngine();
        const float power = e.uiPower.load();
        const float phase = e.uiPhase.load();

        const auto b = getLocalBounds().toFloat();
        const float d = juce::jmin (b.getWidth(), b.getHeight()) - 16.0f;
        const auto c = b.getCentre();
        const float R = d * 0.5f;

        // Outer glow
        const float glowR = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;   // stays inside the component, no clipped edges
        g.setGradientFill (juce::ColourGradient (accentA.withAlpha (0.10f + 0.30f * power + 0.15f * pulse), c.x, c.y,
                                                 accentA.withAlpha (0.0f), c.x + glowR, c.y, true));
        g.fillEllipse (juce::Rectangle<float> (glowR * 2.0f, glowR * 2.0f).withCentre (c));

        // Phase ring
        juce::Path track;
        track.addCentredArc (c.x, c.y, R - 4.0f, R - 4.0f, 0.0f, 0.0f, juce::MathConstants<float>::twoPi, true);
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.strokePath (track, juce::PathStrokeType (5.0f));

        juce::Path arc;
        arc.addCentredArc (c.x, c.y, R - 4.0f, R - 4.0f, 0.0f, 0.0f, juce::MathConstants<float>::twoPi * juce::jmax (0.001f, phase), true);
        g.setColour (accentB.withAlpha (0.25f * (0.4f + power)));
        g.strokePath (arc, juce::PathStrokeType (12.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setGradientFill (juce::ColourGradient (accentA, c.x, c.y - R, accentB, c.x, c.y + R, false));
        g.strokePath (arc, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const auto tip = c.getPointOnCircumference (R - 4.0f, juce::MathConstants<float>::twoPi * phase);
        g.setColour (juce::Colours::white);
        g.fillEllipse (juce::Rectangle<float> (8.0f, 8.0f).withCentre (tip));

        // Body
        const float br = R - 18.0f - (isDown ? 2.0f : 0.0f);
        const auto body = juce::Rectangle<float> (br * 2.0f, br * 2.0f).withCentre (c);
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillEllipse (body.translated (0.0f, 5.0f));
        g.setGradientFill (juce::ColourGradient (velvet::ui::knobTop.interpolatedWith (accentA.darker (0.4f), 0.55f * power), c.x, body.getY(),
                                                 velvet::ui::knobBottom.interpolatedWith (accentB.darker (0.8f), 0.4f * power), c.x, body.getBottom(), false));
        g.fillEllipse (body);
        g.setColour ((isOver ? juce::Colours::white : accentA).withAlpha (0.25f + 0.5f * power + 0.25f * pulse));
        g.drawEllipse (body.reduced (1.0f), 2.0f);

        // Power icon + speed
        const float ir = br * 0.22f;
        const juce::Point<float> ic (c.x, c.y - br * 0.22f);
        juce::Path icon;
        icon.addCentredArc (ic.x, ic.y, ir, ir, 0.0f, 0.7f, juce::MathConstants<float>::twoPi - 0.7f, true);
        g.setColour (juce::Colours::white.withAlpha (0.45f + 0.55f * power));
        g.strokePath (icon, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.drawLine (ic.x, ic.y - ir * 1.3f, ic.x, ic.y - ir * 0.15f, 3.0f);

        g.setFont (juce::FontOptions (br * 0.36f, juce::Font::bold));
        g.drawFittedText (VelvetHalfTimeAudioProcessor::speedNames[(int) proc.getParam ("speed")],
                          body.withTrimmedTop (br * 0.95f).withHeight (br * 0.5f).reduced (br * 0.2f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.6f);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (0.4f + 0.3f * power));
        g.drawText (power > 0.5f ? "ON" : "OFF", body.withTrimmedTop (br * 1.42f).withHeight (16.0f), juce::Justification::centred);
    }

private:
    void timerCallback() override
    {
        const float ph = proc.getEngine().uiPhase.load();
        if (ph + 0.2f < lastPhase) pulse = 1.0f;
        lastPhase = ph;
        pulse *= 0.9f;
        repaint();
    }

    VelvetHalfTimeAudioProcessor& proc;
    float lastPhase = 0.0f, pulse = 0.0f;
};
