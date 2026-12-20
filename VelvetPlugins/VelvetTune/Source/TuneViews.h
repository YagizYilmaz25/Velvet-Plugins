#pragma once

// Velvet Tune – the pitch graph, the note display and small controls

#include <deque>
#include "PluginProcessor.h"
#include "Common.h"

namespace tuneui
{
using namespace velvet::ui;
inline juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }

inline juce::String noteText (int midi) { return juce::String (vtune::noteName (midi)) + juce::String (midi / 12 - 1); }

// notes the plugin is allowed to land on right now (for drawing)
inline uint16_t shownMask (VelvetTuneAudioProcessor& p)
{
    auto& e = p.getEngine();
    if (p.getParam ("midi") > 0.5f && p.heldMidiMask() != 0) return p.heldMidiMask();
    const int key = e.shownKey();
    if (key < 0) return 0x0fff;
    const auto& sc = vtune::scales();
    const uint16_t m = sc[(size_t) juce::jlimit (0, (int) sc.size() - 1, e.shownScale())].mask;
    return (uint16_t) (((m << key) | (m >> (12 - key))) & 0x0fff);
}

//==============================================================================
// Scrolling graph: what was sung (grey) and what comes out (green), over the notes of the scale
class PitchGraph : public juce::Component, private juce::Timer
{
public:
    explicit PitchGraph (VelvetTuneAudioProcessor& p) : proc (p) { startTimerHz (30); }
    ~PitchGraph() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        g.setColour (panelDark.withAlpha (0.9f));
        g.fillRoundedRectangle (b, 12.0f);
        auto plot = b.reduced (2.0f).withTrimmedLeft (44.0f);
        const float lo = centre - span, hi = centre + span;
        auto yOf = [&] (float semi) { return plot.getBottom() - (semi - lo) / (hi - lo) * plot.getHeight(); };
        const uint16_t mask = shownMask (proc);

        g.saveState();
        g.reduceClipRegion (b.toNearestInt());
        for (int s = (int) std::floor (lo); s <= (int) std::ceil (hi); ++s)
        {
            const float y0 = yOf ((float) s + 0.5f), y1 = yOf ((float) s - 0.5f);
            const bool allowed = (mask >> (((s % 12) + 12) % 12)) & 1;
            const bool isTarget = s == lastTarget;
            g.setColour (isTarget ? accentA.withAlpha (0.16f) : juce::Colours::white.withAlpha (allowed ? 0.045f : 0.012f));
            g.fillRect (juce::Rectangle<float> (plot.getX(), y0, plot.getWidth(), y1 - y0).reduced (0.0f, 0.5f));
            g.setFont (juce::FontOptions (10.5f, allowed ? juce::Font::bold : juce::Font::plain));
            g.setColour (juce::Colours::white.withAlpha (allowed ? (isTarget ? 0.95f : 0.6f) : 0.18f));
            g.drawText (noteText (s), juce::Rectangle<float> (b.getX() + 6.0f, y0, 38.0f, y1 - y0), juce::Justification::centredLeft);
        }

        // curves, newest on the right
        const int count = (int) hist.size();
        if (count > 1)
        {
            const float dx = plot.getWidth() / (float) (visible - 1);
            auto drawCurve = [&] (bool out, juce::Colour c, float w)
            {
                juce::Path path; bool open = false;
                for (int i = 0; i < count; ++i)
                {
                    const auto& f = hist[(size_t) i];
                    const float v = out ? f.outSemi : f.inSemi;
                    const float x = plot.getRight() - (float) (count - 1 - i) * dx;
                    if (v < 0.0f || x < plot.getX()) { open = false; continue; }
                    const float y = yOf (v);
                    if (! open) { path.startNewSubPath (x, y); open = true; } else path.lineTo (x, y);
                }
                g.setColour (c.withAlpha (0.25f));
                g.strokePath (path, juce::PathStrokeType (w + 4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                g.setColour (c);
                g.strokePath (path, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            };
            drawCurve (false, juce::Colours::white.withAlpha (0.45f), 1.4f);
            drawCurve (true, accentA, 2.2f);
        }
        g.restoreState();

        g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (0.45f));
        g.drawText (u8 ("— SÖYLENEN"), b.reduced (12.0f, 8.0f).removeFromTop (14.0f).removeFromRight (230.0f), juce::Justification::centredLeft);
        g.setColour (accentA.withAlpha (0.9f));
        g.drawText (u8 ("— DÜZELTİLEN"), b.reduced (12.0f, 8.0f).removeFromTop (14.0f).removeFromRight (120.0f), juce::Justification::centredLeft);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawRoundedRectangle (b.reduced (0.5f), 12.0f, 1.0f);
    }

private:
    void timerCallback() override
    {
        auto& e = proc.getEngine();
        const double hopSec = e.viewHopSeconds();
        visible = juce::jlimit (50, 4000, (int) (5.0 / hopSec));
        const int written = e.viewWritten();
        if (written < seen) seen = written;      // engine was reset
        int from = std::max (seen + 1, written - vtune::Engine::kView + 8);
        for (int i = from; i <= written; ++i) hist.push_back (e.viewAt (i));
        seen = written;
        while ((int) hist.size() > visible) hist.pop_front();

        // follow the voice: centre on the recent notes
        float sum = 0.0f; int n = 0;
        for (int i = std::max (0, (int) hist.size() - (int) (2.0 / hopSec)); i < (int) hist.size(); ++i)
            if (hist[(size_t) i].inSemi > 0.0f) { sum += hist[(size_t) i].inSemi; ++n; }
        for (auto it = hist.rbegin(); it != hist.rend(); ++it) if (it->target >= 0) { lastTarget = it->target; break; }
        if (n > 0) centre += (sum / (float) n - centre) * 0.08f;
        repaint();
    }

    VelvetTuneAudioProcessor& proc;
    std::deque<vtune::ViewFrame> hist;
    int seen = 0, visible = 800, lastTarget = -1;
    float centre = 57.0f, span = 7.5f;
};

//==============================================================================
// Big note name + how far the voice is from it
class NoteDisplay : public juce::Component, private juce::Timer
{
public:
    explicit NoteDisplay (VelvetTuneAudioProcessor& p) : proc (p) { startTimerHz (30); }
    ~NoteDisplay() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        g.setColour (juce::Colours::white.withAlpha (0.025f));
        g.fillRoundedRectangle (b, 12.0f);
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.drawRoundedRectangle (b.reduced (0.5f), 12.0f, 1.0f);

        auto r = b.reduced (16.0f, 10.0f);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.setColour (accentA.withAlpha (0.8f));
        g.drawText ("NOTA", r.removeFromTop (16.0f), juce::Justification::centredLeft);

        const bool live = target >= 0 && quietFrames < 20;
        g.setFont (juce::FontOptions (54.0f, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (live ? 0.95f : 0.25f));
        g.drawText (live ? noteText (target) : juce::String ("-"), r.removeFromTop (64.0f), juce::Justification::centred);

        // meter: -50 .. +50 cents
        auto m = r.removeFromTop (22.0f).reduced (10.0f, 6.0f);
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.fillRoundedRectangle (m, 4.0f);
        g.setColour (juce::Colours::white.withAlpha (0.25f));
        g.fillRect (juce::Rectangle<float> (1.5f, m.getHeight() + 6.0f).withCentre (m.getCentre()));
        if (live)
        {
            const float x = m.getCentreX() + juce::jlimit (-1.0f, 1.0f, centsShown / 50.0f) * m.getWidth() * 0.5f;
            const auto c = std::abs (centsShown) < 10.0f ? accentA : (std::abs (centsShown) < 25.0f ? accentB : juce::Colour (0xffff7a7a));
            g.setColour (c.withAlpha (0.3f));
            g.fillEllipse (juce::Rectangle<float> (18.0f, 18.0f).withCentre ({ x, m.getCentreY() }));
            g.setColour (c);
            g.fillEllipse (juce::Rectangle<float> (9.0f, 9.0f).withCentre ({ x, m.getCentreY() }));
        }
        g.setFont (juce::FontOptions (11.0f));
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.drawText (live ? u8 ("söylenen: ") + (centsShown > 0.5f ? "+" : "") + juce::String (juce::roundToInt (centsShown)) + " cent"
                         : u8 ("ses bekleniyor"), r.removeFromTop (18.0f), juce::Justification::centred);
    }

private:
    void timerCallback() override
    {
        auto& e = proc.getEngine();
        const int w = e.viewWritten();
        bool any = false;
        for (int i = std::max (seen + 1, w - 64); i <= w; ++i)
        {
            const auto f = e.viewAt (i);
            if (f.inSemi > 0.0f && f.target >= 0) { target = f.target; cents = (f.inSemi - (float) f.target) * 100.0f; any = true; quietFrames = 0; }
            else ++quietFrames;
        }
        seen = w;
        if (any) centsShown += (cents - centsShown) * 0.35f;
        repaint();
    }

    VelvetTuneAudioProcessor& proc;
    int seen = 0, target = -1, quietFrames = 100;
    float cents = 0.0f, centsShown = 0.0f;
};

//==============================================================================
// rounded on/off pill bound to a bool parameter
class PillToggle : public juce::Component
{
public:
    PillToggle (juce::RangedAudioParameter& param, juce::String text)
        : label (std::move (text)), attachment (param, [this] (float v) { on = v > 0.5f; repaint(); }, nullptr)
    {
        attachment.sendInitialUpdate();
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }
    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (1.0f);
        const float r = b.getHeight() * 0.5f;
        g.setColour (on ? accentA.withAlpha (0.22f) : panelDark);
        g.fillRoundedRectangle (b, r);
        g.setColour (on ? accentA : juce::Colours::white.withAlpha (0.15f + (isMouseOver() ? 0.1f : 0.0f)));
        g.drawRoundedRectangle (b, r, 1.2f);
        g.setColour (on ? accentA : juce::Colours::white.withAlpha (0.3f));
        g.fillEllipse (juce::Rectangle<float> (8.0f, 8.0f).withCentre ({ b.getX() + 14.0f, b.getCentreY() }));
        g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (on ? 0.95f : 0.55f));
        g.drawText (label, b.withTrimmedLeft (24.0f), juce::Justification::centredLeft);
    }
    void mouseDown (const juce::MouseEvent&) override { attachment.setValueAsCompleteGesture (on ? 0.0f : 1.0f); }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }

private:
    juce::String label;
    bool on = false;
    juce::ParameterAttachment attachment;
};

//==============================================================================
inline void styleCombo (juce::ComboBox& c)
{
    c.setColour (juce::ComboBox::backgroundColourId, panelDark);
    c.setColour (juce::ComboBox::outlineColourId, accentA.withAlpha (0.35f));
    c.setColour (juce::ComboBox::textColourId, juce::Colours::white.withAlpha (0.92f));
    c.setColour (juce::ComboBox::arrowColourId, accentA);
    c.setJustificationType (juce::Justification::centred);
}

} // namespace tuneui
