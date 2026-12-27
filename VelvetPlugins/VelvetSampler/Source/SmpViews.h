#pragma once

// Velvet Kolaj (formerly Velvet Sampler) – waveform editor, keyboard and envelope views

#include "PluginProcessor.h"
#include "UI.h"

namespace smv
{
using namespace velvet::ui;

//==============================================================================
// Waveform with draggable START / END / LOOP markers, slice lines, live playheads and a drop target.
class WaveView : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit WaveView (VelvetSamplerAudioProcessor& p) : proc (p) { startTimerHz (60); }
    ~WaveView() override { stopTimer(); }

    std::function<void()> onLoadRequest;

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        g.setColour (panelDark.withAlpha (0.92f));
        g.fillRoundedRectangle (b, 14.0f);
        g.setColour ((dragOver ? accentB : juce::Colours::white).withAlpha (dragOver ? 0.8f : 0.06f));
        g.drawRoundedRectangle (b.reduced (0.5f), 14.0f, dragOver ? 2.0f : 1.0f);

        const auto r = plot();
        auto s = proc.getSample();
        if (s == nullptr)
        {
            g.setFont (juce::FontOptions (17.0f, juce::Font::bold));
            g.setColour (juce::Colours::white.withAlpha (0.7f));
            g.drawText ("Drop a sample here", r.withTrimmedBottom (r.getHeight() * 0.5f - 6.0f), juce::Justification::centredBottom);
            g.setFont (juce::FontOptions (12.0f));
            g.setColour (juce::Colours::white.withAlpha (0.4f));
            g.drawText ("WAV  |  AIFF  |  FLAC  |  MP3  |  OGG      or click to browse", r.withTrimmedTop (r.getHeight() * 0.5f + 6.0f), juce::Justification::centredTop);
            if (proc.getLastError().isNotEmpty())
            {
                g.setColour (juce::Colour (0xffff8a8a));
                g.drawText (proc.getLastError(), r.withTop (r.getBottom() - 20.0f), juce::Justification::centred);
            }
            return;
        }

        const float st = proc.getParam ("start"), en = juce::jmax (st + 0.0005f, proc.getParam ("end"));
        const int mode = (int) proc.getParam ("mode");
        const bool loopOn = mode == 0 && (int) proc.getParam ("loop") != 0;
        const float ls = proc.getParam ("loopstart"), le = juce::jmax (ls + 0.0005f, proc.getParam ("loopend"));

        // inactive region shading
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRect (juce::Rectangle<float> (r.getX(), r.getY(), xOf (st) - r.getX(), r.getHeight()));
        g.fillRect (juce::Rectangle<float> (xOf (en), r.getY(), r.getRight() - xOf (en), r.getHeight()));
        if (loopOn)
        {
            g.setColour (accentB.withAlpha (0.07f));
            g.fillRect (juce::Rectangle<float> (xOf (ls), r.getY(), xOf (le) - xOf (ls), r.getHeight()));
        }

        // waveform
        const int buckets = (int) s->overviewMin.size();
        const float mid = r.getCentreY(), half = r.getHeight() * 0.46f;
        float peak = 1.0e-4f;
        for (int i = 0; i < buckets; ++i) peak = juce::jmax (peak, -s->overviewMin[(size_t) i], s->overviewMax[(size_t) i]);
        const float norm = 1.0f / peak;
        juce::Path wave;
        const int cols = juce::jmax (2, (int) r.getWidth());
        for (int x = 0; x < cols; ++x)
        {
            const int b0 = x * buckets / cols, b1 = juce::jmax (b0 + 1, (x + 1) * buckets / cols);
            float mn = 0, mx = 0;
            for (int k = b0; k < b1 && k < buckets; ++k) { mn = juce::jmin (mn, s->overviewMin[(size_t) k]); mx = juce::jmax (mx, s->overviewMax[(size_t) k]); }
            wave.addRectangle (r.getX() + (float) x, mid - mx * norm * half, 1.0f, juce::jmax (1.0f, (mx - mn) * norm * half));
        }
        g.setGradientFill (juce::ColourGradient (accentA, r.getX(), 0.0f, accentB, r.getRight(), 0.0f, false));
        g.fillPath (wave);
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.drawHorizontalLine (juce::roundToInt (mid), r.getX(), r.getRight());

        // slices
        if (mode == 1)
        {
            const int count = proc.getEngine().sliceCount.load();
            g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
            for (int i = 0; i < count; ++i)
            {
                const float x = xOf ((float) proc.getEngine().slicePos[(size_t) i].load() / (float) s->numFrames);
                const bool lit = sliceLit[(size_t) juce::jmin (i, 63)] > 0.02f;
                g.setColour ((lit ? accentB : juce::Colours::white).withAlpha (lit ? 0.9f : 0.35f));
                g.drawVerticalLine (juce::roundToInt (x), r.getY(), r.getBottom());
                const auto tag = juce::Rectangle<float> (x + 1.0f, r.getY(), 22.0f, 14.0f);
                g.setColour (lit ? accentB : panelDark.brighter (0.25f));
                g.fillRoundedRectangle (tag, 3.0f);
                g.setColour (lit ? panelDark : juce::Colours::white.withAlpha (0.8f));
                g.drawText (juce::String (i + 1), tag, juce::Justification::centred);
                // per-slice settings (right-click a slice to change them)
                auto& eng = proc.getEngine();
                juce::String extra;
                const float sst = eng.sliceSemis[(size_t) i].load(), gd = eng.sliceGainDb[(size_t) i].load();
                if (std::abs (sst) > 0.01f) extra << (sst > 0 ? "+" : "") << juce::String (juce::roundToInt (sst)) << "st ";
                if (std::abs (gd) > 0.01f) extra << (gd > 0 ? "+" : "") << juce::String (gd, 0) << "dB ";
                if (eng.sliceRev[(size_t) i].load()) extra << "REV";
                if (extra.isNotEmpty())
                {
                    g.setColour (accentB.withAlpha (0.85f));
                    g.drawText (extra.trim(), juce::Rectangle<float> (x + 3.0f, r.getY() + 16.0f, 80.0f, 12.0f), juce::Justification::centredLeft);
                }
            }
        }

        // markers
        marker (g, xOf (st), "S", juce::Colours::white, hot == 0);
        marker (g, xOf (en), "E", juce::Colours::white, hot == 1);
        if (loopOn)
        {
            marker (g, xOf (ls), "L", accentB, hot == 2);
            marker (g, xOf (le), "L", accentB, hot == 3);
        }

        // playheads
        for (int i = 0; i < smp::kUiHeads; ++i)
        {
            const float h = heads[(size_t) i];
            if (h < 0.0f) continue;
            const float x = xOf (h);
            g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.0f), x - 30.0f, 0.0f, juce::Colours::white.withAlpha (0.18f), x, 0.0f, false));
            g.fillRect (juce::Rectangle<float> (x - 30.0f, r.getY(), 30.0f, r.getHeight()));
            g.setColour (juce::Colours::white.withAlpha (0.85f));
            g.drawVerticalLine (juce::roundToInt (x), r.getY(), r.getBottom());
        }

        // info line
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (0.85f));
        g.drawText (s->name, juce::Rectangle<float> (b.getX() + 16.0f, b.getY() + 6.0f, 400.0f, 16.0f), juce::Justification::centredLeft);
        g.setColour (juce::Colours::white.withAlpha (0.4f));
        const double secs = s->numFrames / s->sampleRate;
        juce::String info = juce::String (secs, 2) + " s  |  " + juce::String (s->sampleRate / 1000.0, 1) + " kHz  |  " + (s->numChannels > 1 ? "stereo" : "mono");
        if (s->detectedHz > 0) info << "  |  pitch " << juce::MidiMessage::getMidiNoteName (juce::roundToInt (69 + 12 * std::log2 (s->detectedHz / 440.0)), true, true, 4);
        if (s->detectedBpm > 0) info << "  |  " << juce::String (s->detectedBpm, 1) << " BPM";
        g.drawText (info, juce::Rectangle<float> (b.getRight() - 420.0f, b.getY() + 6.0f, 404.0f, 16.0f), juce::Justification::centredRight);
    }

    // ---- mouse: drag markers, click empty area to browse when no sample ----
    void mouseMove (const juce::MouseEvent& e) override
    {
        const int h = hitMarker (e.position.x);
        if (h != hot) { hot = h; repaint(); }
        setMouseCursor (h >= 0 ? juce::MouseCursor::LeftRightResizeCursor
                               : (proc.getSample() == nullptr ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor));
    }
    void mouseExit (const juce::MouseEvent&) override { hot = -1; repaint(); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() && proc.getSample() != nullptr && (int) proc.getParam ("mode") == 1) { sliceMenu (e.position.x); return; }
        drag = hitMarker (e.position.x);
        if (drag >= 0) { if (auto* p = param (drag)) p->beginChangeGesture(); }
        else if (proc.getSample() == nullptr && onLoadRequest) onLoadRequest();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (drag < 0) return;
        float v = juce::jlimit (0.0f, 1.0f, (e.position.x - plot().getX()) / plot().getWidth());
        if (auto s = proc.getSample(); s != nullptr && e.mods.isShiftDown() == false)
            v = snapToZero (*s, v);
        if (auto* p = param (drag)) p->setValueNotifyingHost (p->convertTo0to1 (v));
        repaint();
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (drag >= 0) if (auto* p = param (drag)) p->endChangeGesture();
        drag = -1;
    }

    // ---- drag & drop ----
    bool isInterestedInFileDrag (const juce::StringArray& files) override { return files.size() > 0 && proc.isSupportedFile (files[0]); }
    void fileDragEnter (const juce::StringArray&, int, int) override { dragOver = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dragOver = false; repaint(); }
    void filesDropped (const juce::StringArray& files, int, int) override
    {
        dragOver = false;
        if (files.size() > 0) proc.loadFile (juce::File (files[0]));
        repaint();
    }

private:
    // right-click on a slice: its own tune, level and direction
    void sliceMenu (float x)
    {
        auto s = proc.getSample();
        auto& eng = proc.getEngine();
        const int count = eng.sliceCount.load();
        const float pos = (x - plot().getX()) / plot().getWidth() * (float) s->numFrames;
        int slice = -1;
        for (int i = 0; i < count; ++i)
            if (pos >= (float) eng.slicePos[(size_t) i].load() && pos < (float) eng.slicePos[(size_t) i + 1].load()) slice = i;
        if (slice < 0) return;
        const float st = eng.sliceSemis[(size_t) slice].load(), gd = eng.sliceGainDb[(size_t) slice].load();
        const bool rv = eng.sliceRev[(size_t) slice].load();
        juce::PopupMenu m, tune, gain;
        for (int t = 12; t >= -12; --t) tune.addItem (1000 + t + 100, (t > 0 ? "+" : "") + juce::String (t) + " st", true, juce::roundToInt (st) == t);
        for (int d : { 6, 3, 0, -3, -6, -9, -12, -18, -24 }) gain.addItem (2000 + d + 100, (d > 0 ? "+" : "") + juce::String (d) + " dB", true, juce::roundToInt (gd) == d);
        m.addSectionHeader ("SLICE " + juce::String (slice + 1) + "  (key " + juce::MidiMessage::getMidiNoteName (60 + slice, true, true, 4) + ")");
        m.addSubMenu ("Tune", tune);
        m.addSubMenu ("Level", gain);
        m.addItem (3, "Reverse", true, rv);
        m.addSeparator();
        m.addItem (4, "Reset this slice");
        m.addItem (5, "Reset all slices");
        juce::Component::SafePointer<WaveView> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [safe, slice, st, gd, rv] (int res)
        {
            if (safe == nullptr || res == 0) return;
            auto& pr = safe->proc;
            if (res >= 2000)      pr.setSliceSetting (slice, st, (float) (res - 2100), rv);
            else if (res >= 1000) pr.setSliceSetting (slice, (float) (res - 1100), gd, rv);
            else if (res == 3)    pr.setSliceSetting (slice, st, gd, ! rv);
            else if (res == 4)    pr.setSliceSetting (slice, 0.0f, 0.0f, false);
            else if (res == 5)    for (int i = 0; i < smp::kMaxSlices; ++i) pr.setSliceSetting (i, 0.0f, 0.0f, false);
            safe->repaint();
        });
    }

    juce::Rectangle<float> plot() const { return getLocalBounds().toFloat().reduced (16.0f, 28.0f).withTrimmedTop (-4.0f); }
    float xOf (float n) const { const auto r = plot(); return r.getX() + n * r.getWidth(); }

    void marker (juce::Graphics& g, float x, const juce::String& txt, juce::Colour c, bool isHot)
    {
        const auto r = plot();
        g.setColour (c.withAlpha (isHot ? 1.0f : 0.75f));
        g.drawLine (x, r.getY() - 6.0f, x, r.getBottom() + 6.0f, isHot ? 2.4f : 1.6f);
        const auto flag = juce::Rectangle<float> (14.0f, 14.0f).withCentre ({ x, r.getBottom() + 12.0f });
        g.fillRoundedRectangle (flag, 3.0f);
        g.setColour (panelDark);
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        g.drawText (txt, flag, juce::Justification::centred);
    }

    int hitMarker (float x) const
    {
        if (proc.getSample() == nullptr) return -1;
        const bool loopOn = (int) proc.getParam ("mode") == 0 && (int) proc.getParam ("loop") != 0;
        const float xs[4] = { xOf (proc.getParam ("start")), xOf (proc.getParam ("end")), xOf (proc.getParam ("loopstart")), xOf (proc.getParam ("loopend")) };
        int best = -1; float bestD = 8.0f;
        for (int i = 0; i < (loopOn ? 4 : 2); ++i) if (std::abs (xs[i] - x) < bestD) { bestD = std::abs (xs[i] - x); best = i; }
        return best;
    }

    juce::RangedAudioParameter* param (int i) const
    {
        static const char* ids[4] = { "start", "end", "loopstart", "loopend" };
        return proc.apvts.getParameter (ids[i]);
    }

    // snap to the nearest zero crossing within ±2 ms (hold Shift for free placement)
    static float snapToZero (const smp::SampleData& s, float v)
    {
        const int pos = (int) (v * s.numFrames);
        const int range = (int) (0.002 * s.sampleRate);
        const float* d = s.channel (0, false);
        for (int k = 0; k < range; ++k)
            for (int sgn : { 1, -1 })
            {
                const int i = pos + sgn * k;
                if (i > 0 && i < s.numFrames && ((d[i - 1] <= 0.0f && d[i] > 0.0f) || (d[i - 1] >= 0.0f && d[i] < 0.0f)))
                    return (float) i / (float) s.numFrames;
            }
        return v;
    }

    void timerCallback() override
    {
        auto& e = proc.getEngine();
        for (int i = 0; i < smp::kUiHeads; ++i) heads[(size_t) i] = e.uiHeads[(size_t) i].load();
        // light slices whose key is held
        for (int i = 0; i < 64; ++i)
        {
            const int note = 60 + i;
            const bool on = note < 128 && (e.uiNotes[(size_t) (note >> 5)].load() >> (note & 31)) & 1u;
            sliceLit[(size_t) i] = on ? 1.0f : sliceLit[(size_t) i] * 0.85f;
        }
        repaint();
    }

    VelvetSamplerAudioProcessor& proc;
    std::array<float, smp::kUiHeads> heads {};
    std::array<float, 64> sliceLit {};
    int hot = -1, drag = -1;
    bool dragOver = false;
};

//==============================================================================
// Keyboard strip: shows the root key, the slice keys and held notes; click to audition.
class KeyStrip : public juce::Component, private juce::Timer
{
public:
    explicit KeyStrip (VelvetSamplerAudioProcessor& p) : proc (p) { startTimerHz (30); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    ~KeyStrip() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        const int mode = (int) proc.getParam ("mode");
        const int root = juce::roundToInt (proc.getParam ("root"));
        const int slices = proc.getEngine().sliceCount.load();
        const float ww = b.getWidth() / (float) numWhite();

        // white keys
        int wi = 0;
        for (int n = lo; n <= hi; ++n)
        {
            if (isBlack (n)) continue;
            auto k = juce::Rectangle<float> (b.getX() + (float) wi * ww, b.getY(), ww, b.getHeight()).reduced (1.0f, 0.0f);
            g.setColour (keyColour (n, mode, root, slices, false));
            g.fillRoundedRectangle (k, 3.0f);
            if (n % 12 == 0)
            {
                g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
                g.setColour (juce::Colours::black.withAlpha (0.5f));
                g.drawText (juce::MidiMessage::getMidiNoteName (n, true, true, 4), k.removeFromBottom (14.0f), juce::Justification::centred);
            }
            ++wi;
        }
        // black keys
        wi = 0;
        for (int n = lo; n <= hi; ++n)
        {
            if (! isBlack (n)) { ++wi; continue; }
            auto k = juce::Rectangle<float> (b.getX() + (float) wi * ww - ww * 0.32f, b.getY(), ww * 0.64f, b.getHeight() * 0.6f);
            g.setColour (keyColour (n, mode, root, slices, true));
            g.fillRoundedRectangle (k, 2.5f);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override { const int n = noteAt (e.position); if (n >= 0) { down = n; proc.keyboardState.noteOn (1, n, 0.85f); } }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        const int n = noteAt (e.position);
        if (n != down && n >= 0) { if (down >= 0) proc.keyboardState.noteOff (1, down, 0.0f); down = n; proc.keyboardState.noteOn (1, n, 0.85f); }
    }
    void mouseUp (const juce::MouseEvent&) override { if (down >= 0) proc.keyboardState.noteOff (1, down, 0.0f); down = -1; }

private:
    static bool isBlack (int n) { const int m = n % 12; return m == 1 || m == 3 || m == 6 || m == 8 || m == 10; }
    int numWhite() const { int c = 0; for (int n = lo; n <= hi; ++n) if (! isBlack (n)) ++c; return c; }

    juce::Colour keyColour (int n, int mode, int root, int slices, bool black) const
    {
        const bool held = (proc.getEngine().uiNotes[(size_t) (n >> 5)].load() >> (n & 31)) & 1u;
        juce::Colour base = black ? juce::Colour (0xff1c1a26) : juce::Colour (0xffd9d6e4);
        if (mode == 1 && n >= 60 && n < 60 + slices) base = black ? accentB.darker (0.9f) : accentB.withSaturation (0.35f).brighter (0.2f);
        if (mode != 1 && n == root) base = accentA.withAlpha (black ? 0.8f : 1.0f);
        if (held) base = black ? accentB : accentB.brighter (0.3f);
        return base;
    }

    int noteAt (juce::Point<float> p) const
    {
        const auto b = getLocalBounds().toFloat();
        const float ww = b.getWidth() / (float) numWhite();
        if (p.y < b.getHeight() * 0.6f)
        {
            int wi = 0;
            for (int n = lo; n <= hi; ++n)
            {
                if (! isBlack (n)) { ++wi; continue; }
                const float x = b.getX() + (float) wi * ww - ww * 0.32f;
                if (p.x >= x && p.x < x + ww * 0.64f) return n;
            }
        }
        int wi = 0;
        for (int n = lo; n <= hi; ++n)
        {
            if (isBlack (n)) continue;
            if (p.x >= b.getX() + (float) wi * ww && p.x < b.getX() + (float) (wi + 1) * ww) return n;
            ++wi;
        }
        return -1;
    }

    void timerCallback() override { repaint(); }

    VelvetSamplerAudioProcessor& proc;
    int lo = 24, hi = 108, down = -1;
};

//==============================================================================
// ADSR shape with a dot showing the newest voice's level.
class EnvView : public juce::Component, private juce::Timer
{
public:
    EnvView (VelvetSamplerAudioProcessor& p, bool filterEnv) : proc (p), isFilter (filterEnv) { startTimerHz (30); }
    ~EnvView() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.2f));
        g.fillRoundedRectangle (b, 8.0f);
        const auto r = b.reduced (8.0f, 8.0f);
        const float a = proc.getParam (isFilter ? "fattack" : "attack"), d = proc.getParam (isFilter ? "fdecay" : "decay");
        const float s = proc.getParam (isFilter ? "fsustain" : "sustain") / 100.0f, rl = proc.getParam (isFilter ? "frelease" : "release");
        // log-ish time axis so short and long settings both read well
        auto w = [] (float t) { return std::log1p (t * 20.0f); };
        const float wa = w (a), wd = w (d), wr = w (rl), hold = 0.6f;
        const float total = wa + wd + hold + wr;
        const float xa = r.getX() + r.getWidth() * wa / total, xd = xa + r.getWidth() * wd / total, xs = xd + r.getWidth() * hold / total;
        juce::Path p;
        p.startNewSubPath (r.getX(), r.getBottom());
        p.lineTo (xa, r.getY());
        p.quadraticTo (xa + (xd - xa) * 0.2f, r.getBottom() - s * r.getHeight(), xd, r.getBottom() - s * r.getHeight());
        p.lineTo (xs, r.getBottom() - s * r.getHeight());
        p.quadraticTo (xs + (r.getRight() - xs) * 0.2f, r.getBottom(), r.getRight(), r.getBottom());
        juce::Path f (p); f.lineTo (r.getX(), r.getBottom()); f.closeSubPath();
        const auto col = isFilter ? accentB : accentA;
        g.setGradientFill (juce::ColourGradient (col.withAlpha (0.3f), 0.0f, r.getY(), col.withAlpha (0.02f), 0.0f, r.getBottom(), false));
        g.fillPath (f);
        g.setColour (col);
        g.strokePath (p, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        if (level > 0.003f)
        {
            const float y = r.getBottom() - level * r.getHeight();
            g.setColour (col.withAlpha (0.35f));
            g.fillEllipse (juce::Rectangle<float> (16.0f, 16.0f).withCentre ({ r.getRight() - 6.0f, y }));
            g.setColour (juce::Colours::white);
            g.fillEllipse (juce::Rectangle<float> (6.0f, 6.0f).withCentre ({ r.getRight() - 6.0f, y }));
            g.setColour (col.withAlpha (0.5f));
            g.drawHorizontalLine (juce::roundToInt (y), r.getX(), r.getRight());
        }
    }

private:
    void timerCallback() override
    {
        const float target = isFilter ? proc.getEngine().uiFltLevel.load() : proc.getEngine().uiAmpLevel.load();
        level += (target - level) * 0.5f;
        repaint();
    }
    VelvetSamplerAudioProcessor& proc;
    bool isFilter;
    float level = 0.0f;
};

//==============================================================================
class PillButton : public juce::Button
{
public:
    explicit PillButton (const juce::String& t) : juce::Button (t) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto b = getLocalBounds().toFloat().reduced (1.0f);
        const bool on = getToggleState();
        g.setColour (on ? accentA.withAlpha (0.85f) : panelDark.brighter (over ? 0.12f : 0.0f));
        g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
        g.setColour (accentA.withAlpha (0.4f + (over ? 0.3f : 0.0f) + (down ? 0.3f : 0.0f)));
        g.drawRoundedRectangle (b, b.getHeight() * 0.5f, 1.0f);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.setColour (on ? panelDark : juce::Colours::white.withAlpha (0.85f));
        g.drawText (getButtonText(), b, juce::Justification::centred);
    }
};

//==============================================================================
// Drag the slices out as a MIDI clip (one note per slice, at the slice's own time, at the sample's BPM).
class MidiDragButton : public PillButton
{
public:
    explicit MidiDragButton (VelvetSamplerAudioProcessor& p) : PillButton ("DRAG MIDI"), proc (p) {}
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragging || e.getDistanceFromDragStart() < 6) return;
        auto s = proc.getSample();
        auto& eng = proc.getEngine();
        const int count = eng.sliceCount.load();
        if (s == nullptr || count < 1) return;
        dragging = true;
        const double bpm = juce::jlimit (40.0, 240.0, (double) proc.getParam ("srcbpm"));
        const int ppq = 960;
        juce::MidiMessageSequence seq;
        seq.addEvent (juce::MidiMessage::tempoMetaEvent ((int) std::round (60000000.0 / bpm)), 0);
        const double t0 = eng.slicePos[0].load() / s->sampleRate;
        for (int i = 0; i < count && 60 + i < 128; ++i)
        {
            const double a = eng.slicePos[(size_t) i].load() / s->sampleRate - t0, b = eng.slicePos[(size_t) i + 1].load() / s->sampleRate - t0;
            const double ta = a * bpm / 60.0 * ppq, tb = juce::jmax (ta + 1.0, b * bpm / 60.0 * ppq - 1.0);
            seq.addEvent (juce::MidiMessage::noteOn (1, 60 + i, (juce::uint8) 100), ta);
            seq.addEvent (juce::MidiMessage::noteOff (1, 60 + i), tb);
        }
        seq.updateMatchedPairs();
        juce::MidiFile mf; mf.setTicksPerQuarterNote (ppq); mf.addTrack (seq);
        auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Velvet LoopSampler " + juce::File::createLegalFileName (s->name) + " slices.mid");
        f.deleteFile();
        if (auto os = f.createOutputStream()) { mf.writeTo (*os); os->flush(); }
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this, [this] { dragging = false; });
    }
    void mouseUp (const juce::MouseEvent& e) override { dragging = false; PillButton::mouseUp (e); }
private:
    VelvetSamplerAudioProcessor& proc;
    bool dragging = false;
};

} // namespace smv
