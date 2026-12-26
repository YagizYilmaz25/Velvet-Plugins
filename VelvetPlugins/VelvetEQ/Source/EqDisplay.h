#pragma once

// Interactive EQ display: spectrum analyser, per-band and total curves,
// draggable band nodes with hover / selection animations.

#include <juce_dsp/juce_dsp.h>
#include "PluginProcessor.h"
#include "UI.h"

class EqDisplay : public juce::Component, private juce::Timer
{
public:
    explicit EqDisplay (VelvetEQAudioProcessor& p) : proc (p)
    {
        window.resize ((size_t) fftSize);
        juce::dsp::WindowingFunction<float>::fillWindowingTables (window.data(), (size_t) fftSize,
                                                                   juce::dsp::WindowingFunction<float>::hann, false);
        for (auto* s : { &pre, &post })
        {
            s->ring.assign ((size_t) fftSize, 0.0f);
            s->db.assign ((size_t) fftSize / 2, -120.0f);
        }
        fftData.assign ((size_t) fftSize * 2, 0.0f);
        pullBuffer.assign (8192, 0.0f);

        for (int b = 0; b < veq::kNumBands; ++b)
        {
            const auto bp = proc.getBand (b);
            auto& a = anim[(size_t) b];
            a.freq = bp.freq; a.gain = bp.gain; a.q = bp.q; a.enable = bp.on ? 1.0f : 0.0f;
        }
        rangeAnim = currentRange();

        setMouseCursor (juce::MouseCursor::CrosshairCursor);
        startTimerHz (60);
    }

    ~EqDisplay() override { stopTimer(); }

    std::function<void (int)> onBandSelected;

    void setSelectedBand (int b) { selected = b; repaint(); }
    int  getSelectedBand() const { return selected; }

    //==========================================================================
    void paint (juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat().reduced (1.0f);

        g.setGradientFill (juce::ColourGradient (velvet::ui::panelDark.brighter (0.08f), 0.0f, bounds.getY(),
                                                 juce::Colour (0xff0e0d15), 0.0f, bounds.getBottom(), false));
        g.fillRoundedRectangle (bounds, 14.0f);

        juce::Graphics::ScopedSaveState save (g);
        {
            juce::Path clip;
            clip.addRoundedRectangle (bounds, 14.0f);
            g.reduceClipRegion (clip);
        }

        const auto plot = plotArea();
        const double sr = sampleRate();

        drawGrid (g, plot);

        // Curves and spectrum are clipped to the plot so steep slopes never cover the labels
        g.saveState();
        g.reduceClipRegion (plot.expanded (0.0f, 1.0f).toNearestInt());
        drawSpectrum (g, plot, sr);

        // Pre-compute warped frequencies for every column
        const int cols = juce::jmax (2, (int) (plot.getWidth() / 2.0f));
        std::vector<float> xs ((size_t) cols), fs ((size_t) cols);
        for (int i = 0; i < cols; ++i)
        {
            xs[(size_t) i] = plot.getX() + plot.getWidth() * (float) i / (float) (cols - 1);
            fs[(size_t) i] = xToFreq (xs[(size_t) i]);
        }

        std::vector<float> total ((size_t) cols, 0.0f);
        const float outDb = proc.getParam ("output");

        // Per-band curves
        for (int b = 0; b < veq::kNumBands; ++b)
        {
            const auto& a = anim[(size_t) b];
            if (a.enable < 0.005f)
                continue;

            const auto bp = animatedBand (b);
            const bool focus = (b == selected || b == hoverBand || b == dragBand);
            juce::Path curve;
            const float zeroY = gainToY (0.0f);
            curve.startNewSubPath (xs[0], zeroY);

            mags.resize ((size_t) cols);
            veq::bandMagnitudes (bp, fs.data(), cols, sr, mags.data());
            for (int i = 0; i < cols; ++i)
            {
                const float db = (float) juce::Decibels::gainToDecibels (mags[(size_t) i], -120.0) * a.enable;
                total[(size_t) i] += db;
                curve.lineTo (xs[(size_t) i], gainToY (db));
            }

            juce::Path fill (curve);
            fill.lineTo (xs.back(), zeroY);
            fill.closeSubPath();

            const auto col = velvet::ui::bandColour (b);
            g.setColour (col.withAlpha ((focus ? 0.20f : 0.08f) * a.enable + 0.08f * a.hover));
            g.fillPath (fill);
            g.setColour (col.withAlpha ((focus ? 0.8f : 0.35f) * a.enable));
            g.strokePath (curve, juce::PathStrokeType (focus ? 1.6f : 1.0f));
        }

        // Total curve
        {
            juce::Path curve;
            for (int i = 0; i < cols; ++i)
            {
                const float y = gainToY (total[(size_t) i] + outDb);
                if (i == 0) curve.startNewSubPath (xs[0], y);
                else        curve.lineTo (xs[(size_t) i], y);
            }

            g.setColour (velvet::ui::accentA.withAlpha (0.18f));
            g.strokePath (curve, juce::PathStrokeType (8.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (velvet::ui::accentB.withAlpha (0.25f));
            g.strokePath (curve, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (juce::Colours::white);
            g.strokePath (curve, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        g.restoreState();

        drawNodes (g, plot, sr);
        drawTooltip (g, plot);

        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawRoundedRectangle (bounds, 14.0f, 1.0f);
    }

    //==========================================================================
    void mouseMove (const juce::MouseEvent& e) override
    {
        const int h = hitTestNode (e.position);
        if (h != hoverBand) { hoverBand = h; repaint(); }
        setMouseCursor (h >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::CrosshairCursor);
    }

    void mouseExit (const juce::MouseEvent&) override { hoverBand = -1; }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int b = hitTestNode (e.position);
        if (b < 0)
            return;

        select (b);

        if (e.mods.isPopupMenu())
        {
            showBandMenu (b);
            return;
        }

        dragBand = b;
        dragStart = e.position;
        const auto bp = proc.getBand (b);
        dragStartX = freqToX (bp.freq);
        dragStartY = gainToY (bp.gain);

        for (auto* id : { "freq", "gain" })
            if (auto* p = param (b, id)) p->beginChangeGesture();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragBand < 0)
            return;

        const float fine = e.mods.isShiftDown() ? 0.2f : 1.0f;
        const auto plot = plotArea();
        const float x = juce::jlimit (plot.getX(), plot.getRight(), dragStartX + (e.position.x - dragStart.x) * fine);
        const float y = juce::jlimit (plot.getY(), plot.getBottom(), dragStartY + (e.position.y - dragStart.y) * fine);

        setValue (dragBand, "freq", juce::jlimit (10.0f, 22000.0f, xToFreq (x)));
        if (veq::hasGain ((int) proc.getParam (VelvetEQAudioProcessor::bandId (dragBand, "type"))))
            setValue (dragBand, "gain", juce::jlimit (-30.0f, 30.0f, yToGain (y)));
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (dragBand >= 0)
            for (auto* id : { "freq", "gain" })
                if (auto* p = param (dragBand, id)) p->endChangeGesture();
        dragBand = -1;
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int b = hitTestNode (e.position);

        if (b >= 0)
        {
            setGesture (b, "on", 0.0f);   // remove band
            return;
        }

        // Add a band where the user double-clicked
        for (int i = 0; i < veq::kNumBands; ++i)
        {
            if (proc.getBand (i).on)
                continue;

            const float f = juce::jlimit (10.0f, 22000.0f, xToFreq (e.position.x));
            const int type = f < 35.0f ? veq::LowCut : (f > 15000.0f ? veq::HighCut : veq::Bell);
            setGesture (i, "type", (float) type);
            setGesture (i, "freq", f);
            setGesture (i, "gain", type == veq::Bell ? juce::jlimit (-30.0f, 30.0f, yToGain (e.position.y)) : 0.0f);
            setGesture (i, "q", 0.71f);
            setGesture (i, "on", 1.0f);
            anim[(size_t) i].freq = f;
            select (i);
            return;
        }
    }

    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        const int b = hoverBand >= 0 ? hoverBand : selected;
        if (b < 0 || ! proc.getBand (b).on)
            return;

        const float q = proc.getBand (b).q * std::exp (w.deltaY * 1.6f);
        setGesture (b, "q", juce::jlimit (0.1f, 18.0f, q));
    }

private:
    //==========================================================================
    struct Anim { float freq = 1000, gain = 0, q = 0.7f, enable = 0, hover = 0; };
    struct Stream { std::vector<float> ring, db; int write = 0; int fresh = 0; };

    static constexpr int fftOrder = 13;
    static constexpr int fftSize  = 1 << fftOrder;

    double sampleRate() const { const auto s = proc.getCurrentSampleRate(); return s > 0 ? s : 44100.0; }
    float currentRange() const { return VelvetEQAudioProcessor::rangeDb[juce::jlimit (0, 3, (int) proc.getParam ("range"))]; }

    juce::Rectangle<float> plotArea() const
    {
        return getLocalBounds().toFloat().withTrimmedLeft (44.0f).withTrimmedRight (44.0f)
                                         .withTrimmedTop (14.0f).withTrimmedBottom (26.0f);
    }

    float freqToX (float f) const
    {
        const auto p = plotArea();
        return p.getX() + p.getWidth() * std::log (juce::jmax (1.0f, f) / 20.0f) / std::log (1000.0f);
    }

    float xToFreq (float x) const
    {
        const auto p = plotArea();
        return 20.0f * std::pow (1000.0f, (x - p.getX()) / p.getWidth());
    }

    float gainToY (float db) const
    {
        const auto p = plotArea();
        return juce::jmap (juce::jlimit (-rangeAnim * 1.6f, rangeAnim * 1.6f, db), -rangeAnim, rangeAnim, p.getBottom(), p.getY());
    }

    float yToGain (float y) const
    {
        const auto p = plotArea();
        return juce::jmap (y, p.getBottom(), p.getY(), -rangeAnim, rangeAnim);
    }

    veq::BandParams animatedBand (int b) const
    {
        auto bp = proc.getBand (b);
        const auto& a = anim[(size_t) b];
        bp.freq = a.freq; bp.gain = a.gain * proc.getParam ("scale") / 100.0f; bp.q = a.q;
        return bp;
    }

    juce::Point<float> nodePosition (int b, double sr) const
    {
        const auto bp = animatedBand (b);
        const float x = freqToX (bp.freq);
        float db;
        if (veq::hasGain (bp.type)) db = bp.gain;
        else db = (float) juce::Decibels::gainToDecibels (veq::bandMagnitude (bp, bp.freq, sr), -120.0);
        if (bp.type == veq::Notch || bp.type == veq::BandPass) db = 0.0f;
        const auto p = plotArea();
        return { x, juce::jlimit (p.getY() + 6.0f, p.getBottom() - 6.0f, gainToY (db)) };
    }

    int hitTestNode (juce::Point<float> pos) const
    {
        const double sr = sampleRate();
        int best = -1;
        float bestD = 14.0f;
        for (int b = 0; b < veq::kNumBands; ++b)
        {
            if (! proc.getBand (b).on && b != selected)
                continue;
            const float d = nodePosition (b, sr).getDistanceFrom (pos);
            if (d < bestD) { bestD = d; best = b; }
        }
        return best;
    }

    juce::RangedAudioParameter* param (int b, const char* id) const
    {
        return proc.apvts.getParameter (VelvetEQAudioProcessor::bandId (b, id));
    }

    void setValue (int b, const char* id, float v)
    {
        if (auto* p = param (b, id))
            p->setValueNotifyingHost (p->convertTo0to1 (v));
    }

    void setGesture (int b, const char* id, float v)
    {
        if (auto* p = param (b, id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (v));
            p->endChangeGesture();
        }
    }

    void select (int b)
    {
        selected = b;
        if (onBandSelected) onBandSelected (b);
        repaint();
    }

    void showBandMenu (int b)
    {
        const auto bp = proc.getBand (b);
        juce::PopupMenu menu, slopeMenu, placeMenu;
        menu.addSectionHeader ("BAND " + juce::String (b + 1));

        for (int t = 0; t < veq::NumTypes; ++t)
            menu.addItem (100 + t, VelvetEQAudioProcessor::typeNames[t], true, bp.type == t);

        for (int s : VelvetEQAudioProcessor::slopeDisplayOrder)
            slopeMenu.addItem (200 + s, VelvetEQAudioProcessor::slopeNames[s], true, bp.slope == s);
        for (int s = 0; s < 3; ++s)
            placeMenu.addItem (300 + s, VelvetEQAudioProcessor::placementNames[s], true, bp.placement == s);

        menu.addSeparator();
        menu.addSubMenu ("Slope", slopeMenu, veq::isCut (bp.type));
        menu.addSubMenu ("Stereo Placement", placeMenu);
        menu.addSeparator();
        menu.addItem (402, "Dynamic", veq::canBeDynamic (bp.type), bp.dynOn);
        menu.addItem (400, "Reset Gain");
        menu.addItem (401, bp.on ? "Remove Band" : "Enable Band");

        juce::Component::SafePointer<EqDisplay> safe (this);
        menu.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [safe, b] (int r)
        {
            if (safe == nullptr || r == 0) return;
            if (r >= 100 && r < 200) safe->setGesture (b, "type", (float) (r - 100));
            else if (r >= 200 && r < 300) safe->setGesture (b, "slope", (float) (r - 200));
            else if (r >= 300 && r < 400) safe->setGesture (b, "place", (float) (r - 300));
            else if (r == 400) safe->setGesture (b, "gain", 0.0f);
            else if (r == 401) safe->setGesture (b, "on", safe->proc.getBand (b).on ? 0.0f : 1.0f);
            else if (r == 402) safe->setGesture (b, "dyn", safe->proc.getBand (b).dynOn ? 0.0f : 1.0f);
        });
    }

    //==========================================================================
    void timerCallback() override
    {
        // Animate band values toward their parameters
        for (int b = 0; b < veq::kNumBands; ++b)
        {
            const auto bp = proc.getBand (b);
            auto& a = anim[(size_t) b];
            const float k = (b == dragBand) ? 0.6f : 0.25f;
            a.freq   = std::exp (std::log (a.freq) + k * (std::log (bp.freq) - std::log (a.freq)));
            a.gain  += k * (bp.gain - a.gain);
            a.q      = std::exp (std::log (a.q) + k * (std::log (bp.q) - std::log (a.q)));
            a.enable += ((bp.on ? 1.0f : 0.0f) - a.enable) * 0.15f;
            const float hoverTarget = (b == hoverBand || b == dragBand) ? 1.0f : 0.0f;
            a.hover += (hoverTarget - a.hover) * 0.2f;
        }

        rangeAnim += (currentRange() - rangeAnim) * 0.18f;
        pulse += 0.05f;

        updateAnalyzer();
        repaint();
    }

    void updateAnalyzer()
    {
        const int mode = (int) proc.getParam ("analyzer");
        analyzerFade += ((mode == 0 ? 0.0f : 1.0f) - analyzerFade) * 0.12f;

        auto pullInto = [this] (Stream& s, bool postStream)
        {
            for (;;)
            {
                const int n = proc.pullAnalyzerSamples (postStream, pullBuffer.data(), (int) pullBuffer.size());
                if (n <= 0) break;
                for (int i = 0; i < n; ++i)
                {
                    s.ring[(size_t) s.write] = pullBuffer[(size_t) i];
                    s.write = (s.write + 1) & (fftSize - 1);
                }
                s.fresh += n;
            }
        };

        const bool wantPre  = mode == 1 || mode == 3;
        const bool wantPost = mode >= 2;
        pullInto (pre, false);
        pullInto (post, true);

        auto analyse = [this] (Stream& s, bool active)
        {
            const float release = 0.9f;  // dB per frame
            if (active && s.fresh >= 512)
            {
                s.fresh = 0;
                for (int i = 0; i < fftSize; ++i)
                    fftData[(size_t) i] = s.ring[(size_t) ((s.write + i) & (fftSize - 1))] * window[(size_t) i];
                std::fill (fftData.begin() + fftSize, fftData.end(), 0.0f);
                fft.performFrequencyOnlyForwardTransform (fftData.data(), true);

                for (int i = 0; i < fftSize / 2; ++i)
                {
                    const float db = juce::Decibels::gainToDecibels (fftData[(size_t) i] * 4.0f / (float) fftSize, -140.0f);
                    float& cur = s.db[(size_t) i];
                    cur = db > cur ? cur + (db - cur) * 0.6f : juce::jmax (db, cur - release);
                }
            }
            else
            {
                for (auto& v : s.db) v = juce::jmax (-140.0f, v - (active ? 0.0f : release * 2.0f));
            }
        };

        analyse (pre, wantPre);
        analyse (post, wantPost);
        preFade  += ((wantPre  ? 1.0f : 0.0f) - preFade)  * 0.12f;
        postFade += ((wantPost ? 1.0f : 0.0f) - postFade) * 0.12f;
    }

    //==========================================================================
    void drawGrid (juce::Graphics& g, juce::Rectangle<float> plot)
    {
        g.setFont (juce::FontOptions (10.5f));

        const float freqs[] = { 20, 30, 40, 50, 60, 70, 80, 90, 100, 200, 300, 400, 500, 600, 700, 800, 900,
                                1000, 2000, 3000, 4000, 5000, 6000, 7000, 8000, 9000, 10000, 20000 };
        for (float f : freqs)
        {
            const bool major = (f == 20 || f == 50 || f == 100 || f == 200 || f == 500 || f == 1000
                                || f == 2000 || f == 5000 || f == 10000 || f == 20000);
            const float x = freqToX (f);
            g.setColour (juce::Colours::white.withAlpha (major ? 0.07f : 0.03f));
            g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());

            if (major)
            {
                const juce::String label = f >= 1000 ? juce::String ((int) (f / 1000)) + "k" : juce::String ((int) f);
                g.setColour (juce::Colours::white.withAlpha (0.38f));
                g.drawText (label, juce::Rectangle<float> (x - 20.0f, plot.getBottom() + 4.0f, 40.0f, 16.0f), juce::Justification::centred);
            }
        }

        const float r = rangeAnim;
        const float step = r <= 6.5f ? 2.0f : (r <= 12.5f ? 3.0f : 6.0f);
        for (float db = -std::floor (r / step) * step; db <= r + 0.01f; db += step)
        {
            const float y = gainToY (db);
            g.setColour (juce::Colours::white.withAlpha (std::abs (db) < 0.01f ? 0.16f : 0.045f));
            g.drawHorizontalLine ((int) y, plot.getX(), plot.getRight());
            g.setColour (juce::Colours::white.withAlpha (0.38f));
            g.drawText ((db > 0 ? "+" : "") + juce::String ((int) db), juce::Rectangle<float> (4.0f, y - 8.0f, 36.0f, 16.0f),
                        juce::Justification::centredRight);
        }

        // Analyser scale on the right
        if (analyzerFade > 0.02f)
        {
            g.setColour (juce::Colours::white.withAlpha (0.25f * analyzerFade));
            for (int db = 0; db >= -72; db -= 12)
            {
                const float y = juce::jmap ((float) db, specMin, specMax, plot.getBottom(), plot.getY());
                g.drawText (juce::String (db), juce::Rectangle<float> (plot.getRight() + 4.0f, y - 8.0f, 36.0f, 16.0f),
                            juce::Justification::centredLeft);
            }
        }
    }

    void drawSpectrum (juce::Graphics& g, juce::Rectangle<float> plot, double sr)
    {
        auto buildPath = [&] (const Stream& s, juce::Path& path)
        {
            const float binHz = (float) sr / (float) fftSize;
            bool started = false;
            for (float x = plot.getX(); x <= plot.getRight(); x += 1.5f)
            {
                const float f0 = xToFreq (x), f1 = xToFreq (x + 1.5f);
                const float b0 = f0 / binHz, b1 = f1 / binHz;
                float db;

                if (b1 - b0 < 1.0f)
                {
                    const int i = juce::jlimit (0, fftSize / 2 - 2, (int) b0);
                    const float frac = juce::jlimit (0.0f, 1.0f, b0 - (float) i);
                    db = s.db[(size_t) i] + (s.db[(size_t) i + 1] - s.db[(size_t) i]) * frac;
                }
                else
                {
                    db = -140.0f;
                    for (int i = (int) b0; i <= juce::jmin (fftSize / 2 - 1, (int) b1); ++i)
                        db = juce::jmax (db, s.db[(size_t) i]);
                }

                db += 4.5f * std::log2 (juce::jmax (1.0f, f0) / 1000.0f);   // pink-noise tilt
                const float y = juce::jmap (juce::jlimit (specMin - 10.0f, specMax, db), specMin, specMax, plot.getBottom(), plot.getY());

                if (! started) { path.startNewSubPath (x, y); started = true; }
                else path.lineTo (x, y);
            }
        };

        if (preFade > 0.01f)
        {
            juce::Path p;
            buildPath (pre, p);
            g.setColour (velvet::ui::accentB.withAlpha (0.28f * preFade));
            g.strokePath (p, juce::PathStrokeType (1.0f));
        }

        if (postFade > 0.01f)
        {
            juce::Path p;
            buildPath (post, p);
            juce::Path fill (p);
            fill.lineTo (plot.getRight(), plot.getBottom() + 20.0f);
            fill.lineTo (plot.getX(), plot.getBottom() + 20.0f);
            fill.closeSubPath();
            g.setGradientFill (juce::ColourGradient (velvet::ui::accentA.withAlpha (0.22f * postFade), 0.0f, plot.getY(),
                                                     velvet::ui::accentA.withAlpha (0.02f * postFade), 0.0f, plot.getBottom(), false));
            g.fillPath (fill);
            g.setColour (juce::Colours::white.withAlpha (0.22f * postFade));
            g.strokePath (p, juce::PathStrokeType (1.0f));
        }
    }

    void drawNodes (juce::Graphics& g, juce::Rectangle<float>, double sr)
    {
        for (int b = 0; b < veq::kNumBands; ++b)
        {
            const auto& a = anim[(size_t) b];
            const bool isSel = (b == selected);
            const float vis = juce::jmax (a.enable, isSel ? 0.45f : 0.0f);
            if (vis < 0.01f)
                continue;

            const auto pos = nodePosition (b, sr);
            const auto col = velvet::ui::bandColour (b);
            const float r = 7.5f + 2.5f * a.hover + (isSel ? 1.0f : 0.0f);

            // Glow
            const float glow = a.hover * 0.5f + (isSel ? 0.25f + 0.1f * std::sin (pulse * 2.0f) : 0.0f);
            if (glow > 0.01f)
            {
                g.setGradientFill (juce::ColourGradient (col.withAlpha (0.55f * glow * vis), pos.x, pos.y,
                                                         col.withAlpha (0.0f), pos.x + r * 3.2f, pos.y, true));
                g.fillEllipse (juce::Rectangle<float> (r * 6.4f, r * 6.4f).withCentre (pos));
            }

            // Dynamic band: faint track to gain + range, bright bar for the live gain change
            const auto bpNow = proc.getBand (b);
            if (bpNow.dynOn && veq::canBeDynamic (bpNow.type) && a.enable > 0.05f)
            {
                const float scaleK = proc.getParam ("scale") / 100.0f;
                const float baseDb = bpNow.gain * scaleK;
                const float yRange = gainToY (baseDb + bpNow.dynRange * scaleK);
                const float yLive  = gainToY (baseDb + proc.dynamicDb[(size_t) b].load());
                g.setColour (col.withAlpha (0.25f * vis));
                g.drawLine (pos.x, pos.y, pos.x, yRange, 3.0f);
                g.fillEllipse (juce::Rectangle<float> (6.0f, 6.0f).withCentre ({ pos.x, yRange }));
                g.setColour (col.withAlpha (0.95f * vis));
                g.drawLine (pos.x, pos.y, pos.x, yLive, 3.0f);
                g.drawEllipse (juce::Rectangle<float> (r * 2.0f + 6.0f, r * 2.0f + 6.0f).withCentre (pos), 1.0f);
            }

            const auto circle = juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (pos);
            if (a.enable > 0.5f)
            {
                g.setColour (col.withAlpha (vis));
                g.fillEllipse (circle);
            }
            else
            {
                g.setColour (velvet::ui::panelDark.withAlpha (0.9f));
                g.fillEllipse (circle);
                g.setColour (col.withAlpha (vis));
                g.drawEllipse (circle.reduced (1.0f), 1.5f);
            }

            if (isSel)
            {
                g.setColour (juce::Colours::white.withAlpha (0.9f));
                g.drawEllipse (circle.expanded (2.5f), 1.5f);
            }

            g.setColour ((a.enable > 0.5f ? juce::Colour (0xff120f1a) : col).withAlpha (vis));
            g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
            g.drawText (juce::String (b + 1), circle, juce::Justification::centred);

            // Mid / Side badge
            const int place = proc.getBand (b).placement;
            if (place != veq::Stereo)
            {
                const auto badge = juce::Rectangle<float> (16.0f, 13.0f).withCentre ({ pos.x, circle.getBottom() + 10.0f });
                g.setColour (velvet::ui::panelDark.withAlpha (0.9f * vis));
                g.fillRoundedRectangle (badge, 4.0f);
                g.setColour (col.withAlpha (vis));
                g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
                g.drawText (place == veq::Mid ? "M" : "S", badge, juce::Justification::centred);
            }
        }
    }

    void drawTooltip (juce::Graphics& g, juce::Rectangle<float> plot)
    {
        const int b = dragBand >= 0 ? dragBand : hoverBand;
        if (b < 0)
            return;

        const auto bp = proc.getBand (b);
        const auto pos = nodePosition (b, sampleRate());

        juce::String line1 = "BAND " + juce::String (b + 1) + "  " + VelvetEQAudioProcessor::typeNames[bp.type].toUpperCase();
        if (bp.placement != veq::Stereo) line1 += "  [" + VelvetEQAudioProcessor::placementNames[bp.placement].toUpperCase() + "]";

        juce::String line2 = proc.apvts.getParameter (VelvetEQAudioProcessor::bandId (b, "freq"))->getCurrentValueAsText();
        if (veq::hasGain (bp.type)) line2 += "   " + proc.apvts.getParameter (VelvetEQAudioProcessor::bandId (b, "gain"))->getCurrentValueAsText();
        if (! veq::isFirstOrder (bp.type, bp.slope)) line2 += "   Q " + juce::String (bp.q, 2);
        if (veq::isCut (bp.type)) line2 += "   " + juce::String (veq::slopeDbPerOct (bp.slope)) + " dB/oct";
        if (bp.dynOn && veq::canBeDynamic (bp.type)) line1 += "  DYN";

        const float w = 240.0f, h = 42.0f;
        auto box = juce::Rectangle<float> (w, h).withCentre (pos).translated (0.0f, pos.y > plot.getCentreY() ? -44.0f : 44.0f);
        box = box.constrainedWithin (plot.reduced (4.0f));

        const auto col = velvet::ui::bandColour (b);
        g.setColour (juce::Colour (0xee15131f));
        g.fillRoundedRectangle (box, 8.0f);
        g.setColour (col.withAlpha (0.6f));
        g.drawRoundedRectangle (box, 8.0f, 1.0f);

        g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        g.setColour (col);
        g.drawText (line1, box.withTrimmedTop (5.0f).withHeight (16.0f), juce::Justification::centred);
        g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
        g.setColour (juce::Colours::white);
        g.drawText (line2, box.withTrimmedTop (20.0f).withHeight (18.0f), juce::Justification::centred);
    }

    //==========================================================================
    VelvetEQAudioProcessor& proc;
    std::array<Anim, veq::kNumBands> anim;
    float rangeAnim = 12.0f, pulse = 0.0f;
    int selected = 0, hoverBand = -1, dragBand = -1;
    juce::Point<float> dragStart;
    float dragStartX = 0, dragStartY = 0;

    juce::dsp::FFT fft { fftOrder };
    std::vector<float> window, fftData, pullBuffer;
    std::vector<double> mags;
    Stream pre, post;
    float analyzerFade = 1.0f, preFade = 0.0f, postFade = 1.0f;
    static constexpr float specMin = -84.0f, specMax = 6.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EqDisplay)
};
