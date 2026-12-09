#pragma once

// Velvet Chorus – animated voice traces + stereo vectorscope

#include "PluginProcessor.h"
#include "UI.h"

namespace chv
{
using namespace velvet::ui;

class ChorusView : public juce::Component, private juce::Timer
{
public:
    explicit ChorusView (VelvetChorusAudioProcessor& p) : proc (p)
    {
        for (auto& h : hist) h.fill (0.0f);
        startTimerHz (60);
    }
    ~ChorusView() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        g.setColour (panelDark.withAlpha (0.92f));
        g.fillRoundedRectangle (b, 14.0f);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawRoundedRectangle (b.reduced (0.5f), 14.0f, 1.0f);

        auto inner = b.reduced (18.0f, 18.0f);
        auto scopeArea = inner.removeFromRight (inner.getHeight());
        inner.removeFromRight (18.0f);
        drawTraces (g, inner);
        drawScope (g, scopeArea);
    }

private:
    void drawTraces (juce::Graphics& g, juce::Rectangle<float> r)
    {
        const int mode = (int) proc.getParam ("mode");
        const int voices = mode == 4 ? 3 : 2;
        // y range from current history
        float lo = 1e9f, hi = -1e9f;
        for (int v = 0; v < voices; ++v)
            for (float x : hist[(size_t) v]) { lo = juce::jmin (lo, x); hi = juce::jmax (hi, x); }
        if (hi - lo < 0.5f) { const float c = 0.5f * (hi + lo); lo = c - 0.25f; hi = c + 0.25f; }
        dispLo += (lo - dispLo) * 0.1f; dispHi += (hi - dispHi) * 0.1f;
        const float pad = (dispHi - dispLo) * 0.15f;
        const float y0 = dispLo - pad, y1 = dispHi + pad;

        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        for (int i = 0; i <= 4; ++i)
        {
            const float y = r.getY() + r.getHeight() * (float) i / 4.0f;
            g.setColour (juce::Colours::white.withAlpha (0.04f));
            g.drawHorizontalLine (juce::roundToInt (y), r.getX(), r.getRight());
            const float ms = y1 - (y1 - y0) * (float) i / 4.0f;
            g.setColour (juce::Colours::white.withAlpha (0.3f));
            g.drawText (juce::String (ms, 1) + " ms", juce::Rectangle<float> (r.getX() + 4.0f, y - 14.0f, 60.0f, 12.0f), juce::Justification::centredLeft);
        }

        const juce::Colour cols[3] { accentA, accentB, juce::Colour (0xfff783ac) };
        for (int v = 0; v < voices; ++v)
        {
            juce::Path p;
            for (int i = 0; i < kHist; ++i)
            {
                const int idx = (head + i) % kHist;
                const float x = r.getX() + r.getWidth() * (float) i / (float) (kHist - 1);
                const float y = r.getBottom() - (hist[(size_t) v][(size_t) idx] - y0) / (y1 - y0) * r.getHeight();
                if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
            }
            g.setColour (cols[v].withAlpha (0.18f));
            g.strokePath (p, juce::PathStrokeType (7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (cols[v]);
            g.strokePath (p, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            const float yh = r.getBottom() - (hist[(size_t) v][(size_t) ((head + kHist - 1) % kHist)] - y0) / (y1 - y0) * r.getHeight();
            g.setColour (cols[v].withAlpha (0.35f));
            g.fillEllipse (juce::Rectangle<float> (18.0f, 18.0f).withCentre ({ r.getRight(), yh }));
            g.setColour (juce::Colours::white);
            g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ r.getRight(), yh }));
        }
        g.setColour (juce::Colours::white.withAlpha (0.4f));
        g.drawText (mode == 5 ? "PITCH-SHIFT TAPS" : "VOICE DELAY", juce::Rectangle<float> (r.getRight() - 170.0f, r.getBottom() - 12.0f, 150.0f, 12.0f),
                    juce::Justification::centredRight);
    }

    void drawScope (juce::Graphics& g, juce::Rectangle<float> r)
    {
        const auto c = r.getCentre();
        const float rad = r.getWidth() * 0.5f;
        g.setColour (juce::Colours::white.withAlpha (0.03f));
        g.fillEllipse (r);
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.drawEllipse (r.reduced (0.5f), 1.0f);
        g.drawLine (c.x, r.getY(), c.x, r.getBottom(), 1.0f);
        g.drawLine (r.getX(), c.y, r.getRight(), c.y, 1.0f);
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.drawText ("M", juce::Rectangle<float> (c.x - 8.0f, r.getY() + 4.0f, 16.0f, 12.0f), juce::Justification::centred);
        g.drawText ("L", juce::Rectangle<float> (r.getX() + rad * 0.25f - 8.0f, r.getY() + rad * 0.25f, 16.0f, 12.0f), juce::Justification::centred);
        g.drawText ("R", juce::Rectangle<float> (r.getRight() - rad * 0.25f - 8.0f, r.getY() + rad * 0.25f, 16.0f, 12.0f), juce::Justification::centred);

        auto& eng = proc.getEngine();
        const int pos = eng.scopePos.load();
        float peak = 1.0e-3f;
        for (int i = 0; i < ch::Engine::kScope; ++i)
            peak = juce::jmax (peak, std::abs (eng.scopeL[(size_t) i].load()), std::abs (eng.scopeR[(size_t) i].load()));
        scopeGain += (0.9f / peak - scopeGain) * 0.1f;
        scopeGain = juce::jlimit (0.5f, 40.0f, scopeGain);
        for (int i = 0; i < ch::Engine::kScope; ++i)
        {
            const int idx = (pos + i) % ch::Engine::kScope;
            const float l = eng.scopeL[(size_t) idx].load() * scopeGain, rr = eng.scopeR[(size_t) idx].load() * scopeGain;
            const float m = (l + rr) * 0.7071f, s = (rr - l) * 0.7071f;   // 45° rotated: mono = vertical
            float sx = s, my = m;
            const float len = std::sqrt (sx * sx + my * my);
            if (len > 1.0f) { sx /= len; my /= len; }
            const float x = c.x + sx * rad * 0.95f;
            const float y = c.y - my * rad * 0.95f;
            const float age = (float) i / (float) ch::Engine::kScope;
            g.setColour (accentB.interpolatedWith (accentA, age).withAlpha (0.08f + 0.5f * age));
            g.fillEllipse (x - 1.2f, y - 1.2f, 2.4f, 2.4f);
        }
        g.setColour (juce::Colours::white.withAlpha (0.4f));
        g.drawText ("STEREO", juce::Rectangle<float> (r.getX(), r.getBottom() - 14.0f, r.getWidth(), 12.0f), juce::Justification::centred);
    }

    void timerCallback() override
    {
        auto& eng = proc.getEngine();
        if (! primed)
        {
            for (int v = 0; v < 3; ++v) hist[(size_t) v].fill (eng.uiVoiceMs[(size_t) v].load());
            primed = eng.uiVoiceMs[0].load() > 0.0f;
            if (primed) { dispLo = eng.uiVoiceMs[0].load() - 2.0f; dispHi = eng.uiVoiceMs[0].load() + 2.0f; }
        }
        for (int v = 0; v < 3; ++v) hist[(size_t) v][(size_t) head] = eng.uiVoiceMs[(size_t) v].load();
        head = (head + 1) % kHist;
        repaint();
    }

    static constexpr int kHist = 240;
    VelvetChorusAudioProcessor& proc;
    std::array<std::array<float, kHist>, 3> hist {};
    int head = 0;
    bool primed = false;
    float dispLo = 0.0f, dispHi = 8.0f, scopeGain = 4.0f;
};

} // namespace chv
