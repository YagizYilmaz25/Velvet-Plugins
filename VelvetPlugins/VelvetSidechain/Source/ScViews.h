#pragma once

// Velvet Sidechain – animated views: curve editor, shape strip, spectral view, meter, preset bar

#include "PluginProcessor.h"
#include "UI.h"

namespace scv
{
using namespace velvet::ui;

inline juce::Path curvePath (const std::vector<sc::CurvePoint>& pts, juce::Rectangle<float> r, int steps = 240)
{
    juce::Path p;
    for (int i = 0; i <= steps; ++i)
    {
        const float x = (float) i / (float) steps;
        const float y = sc::evalCurve (pts, x);
        const juce::Point<float> pt (r.getX() + x * r.getWidth(), r.getBottom() - y * r.getHeight());
        if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
    }
    return p;
}

//==============================================================================
// Drawable gain curve with live waveform, playhead and gain dot.
//   drag point          : move (first/last only vertically), Shift = snap to grid
//   drag segment handle : bend (tension)
//   double-click empty  : add point;  double-click point / right-click : delete
class CurveEditor : public juce::Component, private juce::Timer
{
public:
    explicit CurveEditor (VelvetSidechainAudioProcessor& p) : proc (p) { startTimerHz (60); setMouseCursor (juce::MouseCursor::CrosshairCursor); }
    ~CurveEditor() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        g.setColour (panelDark.withAlpha (0.92f));
        g.fillRoundedRectangle (b, 14.0f);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawRoundedRectangle (b.reduced (0.5f), 14.0f, 1.0f);

        const auto r = plot();
        const auto& pts = proc.getCurvePoints();

        // grid: 16 steps, beats emphasised
        for (int i = 0; i <= 16; ++i)
        {
            const float x = r.getX() + r.getWidth() * (float) i / 16.0f;
            g.setColour (juce::Colours::white.withAlpha (i % 4 == 0 ? 0.09f : 0.035f));
            g.drawVerticalLine (juce::roundToInt (x), r.getY(), r.getBottom());
        }
        for (int i = 0; i <= 4; ++i)
        {
            const float y = r.getY() + r.getHeight() * (float) i / 4.0f;
            g.setColour (juce::Colours::white.withAlpha (i == 0 || i == 4 ? 0.08f : 0.035f));
            g.drawHorizontalLine (juce::roundToInt (y), r.getX(), r.getRight());
        }

        // waveform history (input ghost + processed output), mirrored around the centre line
        {
            auto& eng = proc.getEngine();
            const float mid = r.getCentreY();
            const float bw = r.getWidth() / (float) sc::kWaveBins;
            for (int i = 0; i < sc::kWaveBins; ++i)
            {
                const float in  = juce::jmin (1.0f, waveIn[(size_t) i]);
                const float out = juce::jmin (1.0f, waveOut[(size_t) i]);
                const float x = r.getX() + (float) i * bw;
                const float hi = std::sqrt (in) * r.getHeight() * 0.46f;
                const float ho = std::sqrt (out) * r.getHeight() * 0.46f;
                g.setColour (juce::Colours::white.withAlpha (0.07f));
                g.fillRect (x, mid - hi, bw - 0.6f, hi * 2.0f);
                g.setColour (accentB.withAlpha (0.22f));
                g.fillRect (x, mid - ho, bw - 0.6f, ho * 2.0f);
            }
            juce::ignoreUnused (eng);
        }

        // filled curve
        auto path = curvePath (pts, r);
        juce::Path fill (path);
        fill.lineTo (r.getRight(), r.getBottom());
        fill.lineTo (r.getX(), r.getBottom());
        fill.closeSubPath();
        g.setGradientFill (juce::ColourGradient (accentA.withAlpha (0.30f), 0.0f, r.getY(), accentA.withAlpha (0.02f), 0.0f, r.getBottom(), false));
        g.fillPath (fill);

        g.setColour (accentA.withAlpha (0.18f));
        g.strokePath (path, juce::PathStrokeType (7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setGradientFill (juce::ColourGradient (accentB, r.getX(), 0.0f, accentA, r.getRight(), 0.0f, false));
        g.strokePath (path, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // playhead + gain dot
        if (phase >= 0.0f)
        {
            const float x = r.getX() + phase * r.getWidth();
            g.setGradientFill (juce::ColourGradient (accentB.withAlpha (0.0f), x - 40.0f, 0.0f, accentB.withAlpha (0.14f), x, 0.0f, false));
            g.fillRect (juce::Rectangle<float> (x - 40.0f, r.getY(), 40.0f, r.getHeight()));
            g.setColour (accentB.withAlpha (0.7f));
            g.drawVerticalLine (juce::roundToInt (x), r.getY(), r.getBottom());
            const float y = r.getBottom() - sc::evalCurve (pts, phase) * r.getHeight();
            g.setColour (accentB.withAlpha (0.3f));
            g.fillEllipse (juce::Rectangle<float> (18.0f, 18.0f).withCentre ({ x, y }));
            g.setColour (juce::Colours::white);
            g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ x, y }));
        }

        // trigger flash
        if (flash > 0.01f)
        {
            g.setColour (accentB.withAlpha (0.16f * flash));
            g.fillRoundedRectangle (b.withWidth (6.0f).translated (4.0f, 0.0f).reduced (0.0f, 14.0f), 3.0f);
        }

        // segment handles
        for (size_t i = 0; i + 1 < pts.size(); ++i)
        {
            const auto hp = handlePos ((int) i);
            const bool hot = hoverHandle == (int) i || dragHandle == (int) i;
            juce::Path d; d.addRectangle (-4.0f, -4.0f, 8.0f, 8.0f);
            d.applyTransform (juce::AffineTransform::rotation (juce::MathConstants<float>::pi * 0.25f).translated (hp));
            g.setColour (juce::Colours::white.withAlpha (hot ? 0.9f : 0.28f));
            g.fillPath (d);
        }

        // points
        for (size_t i = 0; i < pts.size(); ++i)
        {
            const auto c = toScreen (pts[i]);
            const bool hot = hoverPoint == (int) i || dragPoint == (int) i;
            if (hot)
            {
                g.setColour (accentA.withAlpha (0.35f));
                g.fillEllipse (juce::Rectangle<float> (22.0f, 22.0f).withCentre (c));
            }
            g.setColour (panelDark);
            g.fillEllipse (juce::Rectangle<float> (12.0f, 12.0f).withCentre (c));
            g.setColour (hot ? juce::Colours::white : accentA);
            g.drawEllipse (juce::Rectangle<float> (12.0f, 12.0f).withCentre (c), 2.2f);
        }

        // labels
        g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.drawText ("0 dB", juce::Rectangle<float> (r.getX() + 6.0f, r.getY() + 2.0f, 60.0f, 14.0f), juce::Justification::centredLeft);
        g.drawText ("-inf", juce::Rectangle<float> (r.getX() + 6.0f, r.getBottom() - 16.0f, 60.0f, 14.0f), juce::Justification::centredLeft);
        const int presetIdx = proc.getCurvePresetIndex();
        const auto& list = sc::curvePresets();
        g.drawText (presetIdx >= 0 && presetIdx < (int) list.size() ? juce::String (list[(size_t) presetIdx].name).toUpperCase() : juce::String ("CUSTOM"),
                    juce::Rectangle<float> (r.getRight() - 160.0f, r.getY() + 2.0f, 154.0f, 14.0f), juce::Justification::centredRight);
    }

    //---------------------------------------------------------------- mouse
    void mouseMove (const juce::MouseEvent& e) override
    {
        const int hp = hitPoint (e.position), hh = hp < 0 ? hitHandle (e.position) : -1;
        if (hp != hoverPoint || hh != hoverHandle) { hoverPoint = hp; hoverHandle = hh; repaint(); }
        setMouseCursor (hp >= 0 || hh >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::CrosshairCursor);
    }
    void mouseExit (const juce::MouseEvent&) override { hoverPoint = hoverHandle = -1; repaint(); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        pts = proc.getCurvePoints();
        dragPoint = hitPoint (e.position);
        dragHandle = dragPoint < 0 ? hitHandle (e.position) : -1;

        if (e.mods.isPopupMenu() && dragPoint > 0 && dragPoint < (int) pts.size() - 1)
        {
            pts.erase (pts.begin() + dragPoint);
            dragPoint = -1;
            proc.setCurvePoints (pts, -1);
            repaint();
            return;
        }
        if (dragHandle >= 0) startTension = pts[(size_t) dragHandle].tension;
        downPos = e.position;
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        const auto r = plot();
        if (dragPoint >= 0)
        {
            auto& pt = pts[(size_t) dragPoint];
            float x = juce::jlimit (0.0f, 1.0f, (e.position.x - r.getX()) / r.getWidth());
            float y = juce::jlimit (0.0f, 1.0f, (r.getBottom() - e.position.y) / r.getHeight());
            if (e.mods.isShiftDown()) { x = std::round (x * 16.0f) / 16.0f; y = std::round (y * 8.0f) / 8.0f; }
            const bool edge = dragPoint == 0 || dragPoint == (int) pts.size() - 1;
            if (! edge)
            {
                const float lo = pts[(size_t) dragPoint - 1].x + 0.002f, hi = pts[(size_t) dragPoint + 1].x - 0.002f;
                pt.x = juce::jlimit (lo, juce::jmax (lo, hi), x);
            }
            pt.y = y;
            proc.setCurvePoints (pts, -1);
        }
        else if (dragHandle >= 0)
        {
            const auto& a = pts[(size_t) dragHandle];
            const auto& b2 = pts[(size_t) dragHandle + 1];
            const float dir = b2.y >= a.y ? 1.0f : -1.0f;
            const float dy = (e.position.y - downPos.y) / r.getHeight();
            pts[(size_t) dragHandle].tension = juce::jlimit (-1.0f, 1.0f, startTension + dy * 2.2f * dir);
            proc.setCurvePoints (pts, -1);
        }
        repaint();
    }

    void mouseUp (const juce::MouseEvent&) override { dragPoint = dragHandle = -1; repaint(); }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        pts = proc.getCurvePoints();
        const int hp = hitPoint (e.position);
        if (hp > 0 && hp < (int) pts.size() - 1)
            pts.erase (pts.begin() + hp);
        else if (hp < 0 && hitHandle (e.position) < 0 && (int) pts.size() < sc::kMaxPoints)
        {
            const auto r = plot();
            const float x = juce::jlimit (0.001f, 0.999f, (e.position.x - r.getX()) / r.getWidth());
            const float y = juce::jlimit (0.0f, 1.0f, (r.getBottom() - e.position.y) / r.getHeight());
            pts.push_back ({ x, y, 0.0f });
        }
        else if (hp < 0)
        {
            const int hh = hitHandle (e.position);
            if (hh >= 0) pts[(size_t) hh].tension = 0.0f;   // double-click a handle: straighten
        }
        proc.setCurvePoints (pts, -1);
        repaint();
    }

private:
    juce::Rectangle<float> plot() const { return getLocalBounds().toFloat().reduced (18.0f, 20.0f); }

    juce::Point<float> toScreen (const sc::CurvePoint& pt) const
    {
        const auto r = plot();
        return { r.getX() + pt.x * r.getWidth(), r.getBottom() - pt.y * r.getHeight() };
    }

    juce::Point<float> handlePos (int seg) const
    {
        const auto& p = proc.getCurvePoints();
        const float xm = 0.5f * (p[(size_t) seg].x + p[(size_t) seg + 1].x);
        const auto r = plot();
        return { r.getX() + xm * r.getWidth(), r.getBottom() - sc::evalCurve (p, xm) * r.getHeight() };
    }

    int hitPoint (juce::Point<float> pos) const
    {
        const auto& p = proc.getCurvePoints();
        for (int i = (int) p.size() - 1; i >= 0; --i)
            if (toScreen (p[(size_t) i]).getDistanceFrom (pos) < 10.0f) return i;
        return -1;
    }

    int hitHandle (juce::Point<float> pos) const
    {
        const auto& p = proc.getCurvePoints();
        for (int i = 0; i + 1 < (int) p.size(); ++i)
        {
            const float w = (p[(size_t) i + 1].x - p[(size_t) i].x) * plot().getWidth();
            if (w > 18.0f && handlePos (i).getDistanceFrom (pos) < 8.0f) return i;
        }
        return -1;
    }

    void timerCallback() override
    {
        auto& eng = proc.getEngine();
        const float ph = eng.meterPhase.load();
        phase = ph;
        for (int i = 0; i < sc::kWaveBins; ++i)
        {
            waveIn[(size_t) i]  += (eng.waveIn[(size_t) i].load()  - waveIn[(size_t) i]) * 0.35f;
            waveOut[(size_t) i] += (eng.waveOut[(size_t) i].load() - waveOut[(size_t) i]) * 0.35f;
        }
        const int tc = eng.triggerCount.load();
        if (tc != lastTrig) { flash = 1.0f; lastTrig = tc; }
        flash *= 0.86f;
        repaint();
    }

    VelvetSidechainAudioProcessor& proc;
    std::vector<sc::CurvePoint> pts;
    std::array<float, sc::kWaveBins> waveIn {}, waveOut {};
    int hoverPoint = -1, hoverHandle = -1, dragPoint = -1, dragHandle = -1, lastTrig = 0;
    float startTension = 0.0f, phase = -1.0f, flash = 0.0f;
    juce::Point<float> downPos;
};

//==============================================================================
// Row of curve-preset thumbnails.
class ShapeStrip : public juce::Component, private juce::Timer
{
public:
    explicit ShapeStrip (VelvetSidechainAudioProcessor& p) : proc (p)
    {
        hover.fill (0.0f);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        startTimerHz (60);
    }
    ~ShapeStrip() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        const auto& list = sc::curvePresets();
        const int n = (int) list.size();
        const int sel = proc.getCurvePresetIndex();
        for (int i = 0; i < n; ++i)
        {
            const auto cell = cellBounds (i);
            const float h = hover[(size_t) i];
            const bool on = i == sel;
            g.setColour (on ? accentA.withAlpha (0.18f) : juce::Colours::white.withAlpha (0.03f + 0.04f * h));
            g.fillRoundedRectangle (cell, 9.0f);
            g.setColour (on ? accentA.withAlpha (0.8f) : juce::Colours::white.withAlpha (0.07f + 0.15f * h));
            g.drawRoundedRectangle (cell.reduced (0.5f), 9.0f, on ? 1.4f : 1.0f);

            auto area = cell.reduced (8.0f, 6.0f);
            auto label = area.removeFromBottom (12.0f);
            const auto path = curvePath (list[(size_t) i].points, area.translated (0.0f, -2.0f * h), 60);
            g.setColour ((on ? accentB : juce::Colours::white).withAlpha (on ? 1.0f : 0.45f + 0.4f * h));
            g.strokePath (path, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
            g.setColour (juce::Colours::white.withAlpha (on ? 0.95f : 0.45f + 0.3f * h));
            g.drawText (juce::String (list[(size_t) i].name).toUpperCase(), label, juce::Justification::centred);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override { hot = indexAt (e.position); }
    void mouseExit (const juce::MouseEvent&) override { hot = -1; }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const int i = indexAt (e.position);
        if (i >= 0) { proc.loadCurvePreset (i); repaint(); }
    }

private:
    juce::Rectangle<float> cellBounds (int i) const
    {
        const int n = (int) sc::curvePresets().size();
        const float gap = 6.0f;
        const float w = ((float) getWidth() - gap * (float) (n - 1)) / (float) n;
        return { (float) i * (w + gap), 0.0f, w, (float) getHeight() };
    }

    int indexAt (juce::Point<float> p) const
    {
        for (int i = 0; i < (int) sc::curvePresets().size(); ++i)
            if (cellBounds (i).contains (p)) return i;
        return -1;
    }

    void timerCallback() override
    {
        jassert (sc::curvePresets().size() <= hover.size());
        bool dirty = false;
        for (int i = 0; i < (int) hover.size(); ++i)
        {
            const float t = i == hot ? 1.0f : 0.0f;
            if (std::abs (hover[(size_t) i] - t) > 0.003f) { hover[(size_t) i] += (t - hover[(size_t) i]) * 0.2f; dirty = true; }
        }
        const int sel = proc.getCurvePresetIndex();
        if (dirty || sel != lastSel) { lastSel = sel; repaint(); }
    }

    VelvetSidechainAudioProcessor& proc;
    std::array<float, 16> hover {};   // one per curve preset (checked in timerCallback)
    int hot = -1, lastSel = -2;
};

//==============================================================================
// Spectral mode: sidechain spectrum (bars) and the gain-reduction curve hanging from the top.
class SpectralView : public juce::Component, private juce::Timer
{
public:
    explicit SpectralView (VelvetSidechainAudioProcessor& p) : proc (p) { level.fill (-100.0f); gr.fill (0.0f); startTimerHz (60); }
    ~SpectralView() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        g.setColour (panelDark.withAlpha (0.92f));
        g.fillRoundedRectangle (b, 14.0f);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawRoundedRectangle (b.reduced (0.5f), 14.0f, 1.0f);

        const auto r = b.reduced (18.0f, 20.0f).withTrimmedBottom (14.0f);
        const float range = juce::jmax (3.0f, proc.getParam ("range"));

        // frequency grid
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        for (float f : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
        {
            const float x = r.getX() + r.getWidth() * std::log (f / 20.0f) / std::log (1000.0f);
            g.setColour (juce::Colours::white.withAlpha (0.05f));
            g.drawVerticalLine (juce::roundToInt (x), r.getY(), r.getBottom());
            g.setColour (juce::Colours::white.withAlpha (0.35f));
            g.drawText (f >= 1000.0f ? juce::String ((int) (f / 1000.0f)) + "k" : juce::String ((int) f),
                        juce::Rectangle<float> (x - 20.0f, r.getBottom() + 2.0f, 40.0f, 12.0f), juce::Justification::centred);
        }

        // sidechain filter window
        const float lo = proc.getParam ("sclow"), hi = proc.getParam ("schigh");
        const float xl = r.getX() + r.getWidth() * juce::jlimit (0.0f, 1.0f, std::log (lo / 20.0f) / std::log (1000.0f));
        const float xh = r.getX() + r.getWidth() * juce::jlimit (0.0f, 1.0f, std::log (hi / 20.0f) / std::log (1000.0f));
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRect (juce::Rectangle<float> (r.getX(), r.getY(), xl - r.getX(), r.getHeight()));
        g.fillRect (juce::Rectangle<float> (xh, r.getY(), r.getRight() - xh, r.getHeight()));

        // sidechain bars
        const float bw = r.getWidth() / (float) sc::kNumBands;
        for (int i = 0; i < sc::kNumBands; ++i)
        {
            const float v = juce::jlimit (0.0f, 1.0f, (level[(size_t) i] + 72.0f) / 66.0f);
            const auto bar = juce::Rectangle<float> (r.getX() + (float) i * bw + 2.0f, r.getBottom() - v * r.getHeight(), bw - 4.0f, v * r.getHeight());
            g.setGradientFill (juce::ColourGradient (accentB.withAlpha (0.55f), 0.0f, bar.getY(), accentB.withAlpha (0.08f), 0.0f, r.getBottom(), false));
            g.fillRoundedRectangle (bar, 3.0f);
        }

        // gain reduction curve from the top
        juce::Path p;
        p.startNewSubPath (r.getX(), r.getY());
        for (int i = 0; i < sc::kNumBands; ++i)
        {
            const float x = r.getX() + ((float) i + 0.5f) * bw;
            const float y = r.getY() + juce::jlimit (0.0f, 1.0f, -gr[(size_t) i] / range) * r.getHeight() * 0.85f;
            if (i == 0) p.lineTo (r.getX(), y);
            p.lineTo (x, y);
        }
        const float yEnd = r.getY() + juce::jlimit (0.0f, 1.0f, -gr[(size_t) sc::kNumBands - 1] / range) * r.getHeight() * 0.85f;
        p.lineTo (r.getRight(), yEnd);
        juce::Path stroke (p);
        p.lineTo (r.getRight(), r.getY());
        p.closeSubPath();
        g.setGradientFill (juce::ColourGradient (accentA.withAlpha (0.45f), 0.0f, r.getY(), accentA.withAlpha (0.05f), 0.0f, r.getY() + r.getHeight() * 0.85f, false));
        g.fillPath (p);
        g.setColour (accentA);
        g.strokePath (stroke, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.drawText ("SIDECHAIN SPECTRUM", juce::Rectangle<float> (r.getX() + 6.0f, r.getBottom() - 16.0f, 200.0f, 14.0f), juce::Justification::centredLeft);
        g.setColour (accentA.withAlpha (0.8f));
        g.drawText ("GAIN REDUCTION  -" + juce::String (juce::roundToInt (range)) + " dB max", juce::Rectangle<float> (r.getRight() - 246.0f, r.getY() + 2.0f, 240.0f, 14.0f), juce::Justification::centredRight);

        if (proc.getEngine().scActivity.load() < 1.0e-4f)
        {
            g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
            g.setColour (juce::Colours::white.withAlpha (0.55f));
            g.drawText ("Route a track to the SIDECHAIN input to start carving", r, juce::Justification::centred);
        }
    }

private:
    void timerCallback() override
    {
        auto& eng = proc.getEngine();
        for (int i = 0; i < sc::kNumBands; ++i)
        {
            level[(size_t) i] += (eng.bandLevelDb[(size_t) i].load() - level[(size_t) i]) * 0.3f;
            gr[(size_t) i]    += (eng.bandGrDb[(size_t) i].load() - gr[(size_t) i]) * 0.3f;
        }
        repaint();
    }

    VelvetSidechainAudioProcessor& proc;
    std::array<float, sc::kNumBands> level {}, gr {};
};

//==============================================================================
// Vertical gain meter with trigger LED and sidechain indicator.
class GainMeter : public juce::Component, private juce::Timer
{
public:
    explicit GainMeter (VelvetSidechainAudioProcessor& p) : proc (p) { startTimerHz (60); }
    ~GainMeter() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        g.setColour (panelDark.withAlpha (0.92f));
        g.fillRoundedRectangle (b, 14.0f);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawRoundedRectangle (b.reduced (0.5f), 14.0f, 1.0f);

        auto r = b.reduced (12.0f, 14.0f);
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (0.45f));
        g.drawText ("GAIN", r.removeFromTop (14.0f), juce::Justification::centred);

        auto leds = r.removeFromBottom (54.0f);
        auto meter = r.reduced (juce::jmax (0.0f, (r.getWidth() - 14.0f) * 0.5f), 6.0f);
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.fillRoundedRectangle (meter, 7.0f);
        const float frac = juce::jlimit (0.0f, 1.0f, gainDisp);
        const auto fillR = meter.withTop (meter.getBottom() - frac * meter.getHeight());
        g.setGradientFill (juce::ColourGradient (accentA, 0.0f, meter.getBottom(), accentB, 0.0f, meter.getY(), false));
        g.fillRoundedRectangle (fillR, 7.0f);

        const float db = juce::Decibels::gainToDecibels (gainDisp, -60.0f);
        g.setColour (juce::Colours::white.withAlpha (0.85f));
        g.drawText (db <= -59.0f ? juce::String ("-inf") : juce::String (db, 1), leds.removeFromTop (16.0f), juce::Justification::centred);

        auto led = [&] (juce::Rectangle<float> a, const juce::String& txt, float on, juce::Colour c)
        {
            const auto dot = juce::Rectangle<float> (8.0f, 8.0f).withCentre ({ a.getX() + 8.0f, a.getCentreY() });
            g.setColour (c.withAlpha (0.18f + 0.82f * on));
            g.fillEllipse (dot);
            if (on > 0.05f) { g.setColour (c.withAlpha (0.3f * on)); g.fillEllipse (dot.expanded (4.0f)); }
            g.setColour (juce::Colours::white.withAlpha (0.5f));
            g.drawText (txt, a.withTrimmedLeft (16.0f), juce::Justification::centredLeft);
        };
        led (leds.removeFromTop (18.0f), "TRIG", trig, accentB);
        led (leds.removeFromTop (18.0f), "SC", scOn, accentA);
    }

private:
    void timerCallback() override
    {
        auto& eng = proc.getEngine();
        const bool spectral = (int) proc.getParam ("mode") == 1;
        float target = eng.meterGain.load();
        if (spectral)
        {
            float maxGr = 0.0f;
            for (auto& a : eng.bandGrDb) maxGr = juce::jmin (maxGr, a.load());
            target = juce::Decibels::decibelsToGain (maxGr);
        }
        gainDisp += (target - gainDisp) * 0.5f;
        const int tc = eng.triggerCount.load();
        if (tc != lastTrig) { trig = 1.0f; lastTrig = tc; }
        trig *= 0.85f;
        scOn += ((eng.scActivity.load() > 1.0e-4f ? 1.0f : 0.0f) - scOn) * 0.2f;
        repaint();
    }

    VelvetSidechainAudioProcessor& proc;
    float gainDisp = 1.0f, trig = 0.0f, scOn = 0.0f;
    int lastTrig = 0;
};

//==============================================================================
class PresetBar : public juce::Component, private juce::Timer
{
public:
    explicit PresetBar (VelvetSidechainAudioProcessor& p) : proc (p) { setMouseCursor (juce::MouseCursor::PointingHandCursor); startTimerHz (15); }
    ~PresetBar() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (1.0f);
        const float r = b.getHeight() * 0.5f;
        g.setColour (panelDark);
        g.fillRoundedRectangle (b, r);
        g.setColour (accentA.withAlpha (0.25f + 0.25f * hoverAmt));
        g.drawRoundedRectangle (b, r, 1.0f);

        auto arrow = [&] (juce::Rectangle<float> a, bool isLeft, bool hot)
        {
            juce::Path t;
            const auto c = a.getCentre();
            if (isLeft) t.addTriangle (c.x + 4, c.y - 6, c.x + 4, c.y + 6, c.x - 4, c.y);
            else        t.addTriangle (c.x - 4, c.y - 6, c.x - 4, c.y + 6, c.x + 4, c.y);
            g.setColour ((hot ? accentB : juce::Colours::white).withAlpha (hot ? 1.0f : 0.6f));
            g.fillPath (t);
        };
        arrow (arrowArea (true), true, hoverZone == 0);
        arrow (arrowArea (false), false, hoverZone == 2);

        g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (0.9f));
        g.drawText (proc.getProgramName (proc.getCurrentProgram()), b.reduced (36.0f, 0.0f), juce::Justification::centred);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int n = proc.getNumPrograms(), cur = proc.getCurrentProgram();
        if (arrowArea (true).contains (e.position))       proc.applyPreset ((cur - 1 + n) % n);
        else if (arrowArea (false).contains (e.position)) proc.applyPreset ((cur + 1) % n);
        else
        {
            juce::PopupMenu menu;
            juce::String lastCat;
            for (int i = 0; i < n; ++i)
            {
                const auto cat = proc.getProgramCategory (i);
                if (cat != lastCat) { menu.addSectionHeader (cat.toUpperCase()); lastCat = cat; }
                menu.addItem (i + 1, proc.getProgramName (i), true, i == cur);
            }
            juce::Component::SafePointer<PresetBar> safe (this);
            menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe] (int res)
            {
                if (safe != nullptr && res > 0) safe->proc.applyPreset (res - 1);
            });
        }
        repaint();
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const int z = arrowArea (true).contains (e.position) ? 0 : (arrowArea (false).contains (e.position) ? 2 : 1);
        if (z != hoverZone) { hoverZone = z; repaint(); }
    }
    void mouseEnter (const juce::MouseEvent&) override { hovering = true; }
    void mouseExit (const juce::MouseEvent&) override  { hovering = false; hoverZone = 1; repaint(); }

private:
    juce::Rectangle<float> arrowArea (bool left) const
    {
        const auto b = getLocalBounds().toFloat();
        return left ? b.withWidth (34.0f) : b.withLeft (b.getRight() - 34.0f);
    }
    void timerCallback() override { hoverAmt += ((hovering ? 1.0f : 0.0f) - hoverAmt) * 0.3f; repaint(); }

    VelvetSidechainAudioProcessor& proc;
    float hoverAmt = 0.0f;
    bool hovering = false;
    int hoverZone = 1;
};

} // namespace scv
