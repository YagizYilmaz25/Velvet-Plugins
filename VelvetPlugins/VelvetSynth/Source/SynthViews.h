#pragma once

// Velvet Yakamoz (formerly Velvet Synth) – synth-specific animated views

#include "PluginProcessor.h"
#include "UI.h"
#include <cmath>
#include <complex>

inline juce::String T (const char* utf8) { return juce::String::fromUTF8 (utf8); }

//==============================================================================
// Glowing pill toggle
class PillToggle : public juce::ToggleButton, private juce::Timer
{
public:
    explicit PillToggle (const juce::String& buttonText) : juce::ToggleButton (buttonText)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        startTimerHz (60);
    }
    ~PillToggle() override { stopTimer(); }

    void paintButton (juce::Graphics& g, bool isOver, bool) override
    {
        const auto b = getLocalBounds().toFloat().reduced (3.0f);
        const float r = b.getHeight() * 0.5f;

        if (on > 0.01f)
        {
            g.setColour (velvet::ui::accentA.withAlpha (0.25f * on));
            g.fillRoundedRectangle (b.expanded (2.5f * on), r + 2.5f);
        }
        g.setColour (velvet::ui::panelDark.interpolatedWith (velvet::ui::accentA.darker (0.6f), on));
        g.fillRoundedRectangle (b, r);
        g.setColour (velvet::ui::accentA.withAlpha (0.25f + 0.65f * on + (isOver ? 0.1f : 0.0f)));
        g.drawRoundedRectangle (b.reduced (0.5f), r, 1.2f);

        // LED
        const auto led = juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ b.getX() + r, b.getCentreY() });
        g.setColour (velvet::ui::accentA.withAlpha (0.2f + 0.8f * on));
        g.fillEllipse (led);
        if (on > 0.05f)
        {
            g.setColour (velvet::ui::accentA.withAlpha (0.35f * on));
            g.fillEllipse (led.expanded (3.0f));
        }

        g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (0.65f + 0.35f * on));
        g.drawText (getButtonText(), b.withTrimmedLeft (r + 6.0f).withTrimmedRight (4.0f), juce::Justification::centred);
    }

private:
    void timerCallback() override
    {
        const float target = getToggleState() ? 1.0f : 0.0f;
        if (std::abs (on - target) > 0.002f) { on += (target - on) * 0.2f; repaint(); }
    }

    float on = 0.0f;
};

//==============================================================================
// Turkish names of the built-in wavetables (for menus, tooltips and the wavetable view)
inline const juce::StringArray& wavetableNames()
{
    static const juce::StringArray n { T ("Analog (sinüs > testere > pulse)"), T ("Vokal (a-e-i-o-u)"), T ("Dijital (metalik)"),
                                       T ("Org (drawbar)"), T ("Cam (zil)"), T ("PWM (daralan pulse)"),
                                       T ("Kamış (ney > klarnet > zurna)"), T ("8-Bit (oyun konsolu)") };
    return n;
}
inline const juce::StringArray& wavetableShortNames()
{
    static const juce::StringArray n { "ANLG", "VOK", T ("DİJ"), "ORG", "CAM", "PWM", T ("KAMIŞ"), "8BIT" };
    return n;
}

//==============================================================================
// Row of waveform icons bound to a choice parameter: the six classic waves, the sine and one cell for the
// eight wavetables (a click on it opens the wavetable menu; it then draws the chosen table at its position)
class WaveSelector : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit WaveSelector (juce::RangedAudioParameter& param)
        : attachment (param, [this] (float v) { selected = juce::roundToInt (v); startTimerHz (60); }, nullptr)
    {
        attachment.sendInitialUpdate();
        pill = (float) cellOf (selected);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }
    ~WaveSelector() override { stopTimer(); }

    static constexpr int kCells = 8;                     // 0-5 classic, 6 sine, 7 wavetables
    static constexpr int kFirstTable = 7;                 // wave index of the first wavetable
    static constexpr int kNumTables = 8;
    static int cellOf (int wave) { return wave >= kFirstTable ? 7 : juce::jlimit (0, 6, wave); }

    // the wavetable position (0..1) for the drawing of the wavetable cell
    void setTablePosition (float pos)
    {
        if (std::abs (pos - tablePos) > 0.004f) { tablePos = pos; if (selected >= kFirstTable) repaint(); }
    }

    juce::String getTooltip() override
    {
        static const char* classic[7] = { "Üçgen: yumuşak, flüt gibi.", "Köpekbalığı: üçgenle testere arası, yumuşak ama parlak.",
                                           "Testere: en parlak ve dolgun dalga (lead, pad, brass).", "Kare: oyuk, klarnet gibi.",
                                           "Geniş pulse: kareden biraz daha ince.", "Dar pulse: ince ve nazal.",
                                           "Sinüs: tek harmonik, en saf ses (sub bas, ıslık, FM taşıyıcısı)." };
        juce::String t = T ("Dalga. Şu an: ");
        if (selected >= kFirstTable) t += T ("dalga tablosu ") + wavetableNames()[selected - kFirstTable]
                                            + T (". Rengini DALGA & FM sayfasındaki KONUM düğmesi değiştirir.");
        else t += T (classic[juce::jlimit (0, 6, selected)]);
        return t + T ("  Son kutu (WT) 8 dalga tablosunu açar.");
    }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        const float w = b.getWidth() / (float) kCells;
        g.setColour (velvet::ui::panelDark);
        g.fillRoundedRectangle (b, 8.0f);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawRoundedRectangle (b.reduced (0.5f), 8.0f, 1.0f);

        const auto p = juce::Rectangle<float> (b.getX() + pill * w, b.getY(), w, b.getHeight()).reduced (2.0f);
        g.setGradientFill (juce::ColourGradient (velvet::ui::accentA.withAlpha (0.9f), p.getX(), p.getY(),
                                                 velvet::ui::accentB.withAlpha (0.9f), p.getRight(), p.getBottom(), false));
        g.fillRoundedRectangle (p, 6.0f);

        for (int i = 0; i < kCells; ++i)
        {
            const auto full = juce::Rectangle<float> (b.getX() + (float) i * w, b.getY(), w, b.getHeight());
            const float onPill = juce::jlimit (0.0f, 1.0f, 1.0f - std::abs ((float) i - pill) * 2.0f);
            const auto col = juce::Colours::white.withAlpha (i == hover ? 0.95f : 0.6f).interpolatedWith (juce::Colour (0xff0b0a14), onPill);
            g.setColour (col);
            if (i < 7)
            {
                const auto cell = full.reduced (w * 0.2f, b.getHeight() * 0.28f);
                g.strokePath (wavePath (i, cell), juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
            else
            {
                // wavetable cell: the chosen table at its position, or a stack of waves; a tiny name below
                const auto cell = full.reduced (w * 0.14f, b.getHeight() * 0.2f).withTrimmedBottom (b.getHeight() * 0.2f);
                const int table = selected >= kFirstTable ? selected - kFirstTable : -1;
                if (table >= 0)
                    g.strokePath (tablePath (table + 1, tablePos, cell), juce::PathStrokeType (1.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                else
                    for (int k = 0; k < 3; ++k)
                        g.strokePath (tablePath (1, 0.25f + 0.3f * (float) k, cell.translated (0.0f, (float) (k - 1) * 2.5f)),
                                      juce::PathStrokeType (1.0f));
                g.setFont (juce::FontOptions (7.5f, juce::Font::bold));
                g.drawText (table >= 0 ? wavetableShortNames()[table] : juce::String ("WT"),
                            full.withTop (full.getBottom() - 12.0f), juce::Justification::centred);
            }
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int cell = indexAt (e.position.x);
        if (cell < 7) { attachment.setValueAsCompleteGesture ((float) cell); return; }
        juce::PopupMenu m;
        m.addSectionHeader (T ("DALGA TABLOSU"));
        for (int t = 0; t < kNumTables; ++t)
            m.addItem (t + 1, wavetableNames()[t], true, selected == kFirstTable + t);
        juce::Component::SafePointer<WaveSelector> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe] (int r)
        {
            if (safe != nullptr && r > 0) safe->attachment.setValueAsCompleteGesture ((float) (kFirstTable + r - 1));
        });
    }
    void mouseMove (const juce::MouseEvent& e) override { const int i = indexAt (e.position.x); if (i != hover) { hover = i; repaint(); } }
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }

    static juce::Path wavePath (int wave, juce::Rectangle<float> r)
    {
        juce::Path p;
        const float x0 = r.getX(), x1 = r.getRight(), y0 = r.getY(), y1 = r.getBottom(), ym = r.getCentreY();
        const float w = r.getWidth();
        switch (wave)
        {
            case 0: p.startNewSubPath (x0, ym); p.lineTo (x0 + w * 0.25f, y0); p.lineTo (x0 + w * 0.75f, y1); p.lineTo (x1, ym); break;
            case 1: p.startNewSubPath (x0, y1); p.lineTo (x0 + w * 0.62f, y0); p.lineTo (x1, y1); break;
            case 2: p.startNewSubPath (x0, y1); p.lineTo (x0 + w * 0.5f, y0); p.lineTo (x0 + w * 0.5f, y1); p.lineTo (x1, y0); break;
            case 3: p.startNewSubPath (x0, y1); p.lineTo (x0, y0); p.lineTo (x0 + w * 0.5f, y0); p.lineTo (x0 + w * 0.5f, y1); p.lineTo (x1, y1); p.lineTo (x1, y0); break;
            case 4: p.startNewSubPath (x0, y1); p.lineTo (x0, y0); p.lineTo (x0 + w * 0.3f, y0); p.lineTo (x0 + w * 0.3f, y1); p.lineTo (x1, y1); p.lineTo (x1, y0); break;
            case 5: p.startNewSubPath (x0, y1); p.lineTo (x0, y0); p.lineTo (x0 + w * 0.1f, y0); p.lineTo (x0 + w * 0.1f, y1); p.lineTo (x1, y1); p.lineTo (x1, y0); break;
            case 6:
                for (int i = 0; i <= 24; ++i)
                {
                    const float x = x0 + w * (float) i / 24.0f, y = ym - std::sin (6.2831853f * (float) i / 24.0f) * (y1 - y0) * 0.5f;
                    if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
                }
                break;
            default: break;
        }
        return p;
    }

    // one cycle of a table (table id of WavetableBank, frame position 0..1) drawn into r
    static juce::Path tablePath (int table, float pos, juce::Rectangle<float> r, int points = 64)
    {
        const auto& bank = vsynth::WavetableBank::get();
        juce::Path p;
        for (int i = 0; i <= points; ++i)
        {
            const float ph = (float) i / (float) points;
            const float v = juce::jlimit (-1.1f, 1.1f, bank.read (table, pos, 0, ph));
            const float x = r.getX() + r.getWidth() * ph, y = r.getCentreY() - v * r.getHeight() * 0.48f;
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        return p;
    }

private:
    int indexAt (float x) const { return juce::jlimit (0, kCells - 1, (int) (x / (float) juce::jmax (1, getWidth()) * (float) kCells)); }

    void timerCallback() override
    {
        const float target = (float) cellOf (selected);
        pill += (target - pill) * 0.22f;
        if (std::abs (target - pill) < 0.002f) { pill = target; stopTimer(); }
        repaint();
    }

    int selected = 0, hover = -1;
    float pill = 0.0f, tablePos = 0.0f;
    juce::ParameterAttachment attachment;
};

//==============================================================================
// The wavetables of the four oscillators: the frames as a slanted stack, the current position highlighted
class WavetableView : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit WavetableView (VelvetSynthAudioProcessor& p) : proc (p) { startTimerHz (15); }
    ~WavetableView() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        g.setColour (juce::Colour (0xff0a0912));
        g.fillRoundedRectangle (b, 10.0f);
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.drawRoundedRectangle (b.reduced (0.5f), 10.0f, 1.0f);

        const int table = shownTable;
        auto area = b.reduced (14.0f, 12.0f);
        g.setFont (velvet::design::captionFont (10.0f));
        g.setColour (velvet::design::ink::muted());
        if (table < 0)
        {
            g.drawFittedText (T ("Bir osilatörün dalgasını WT kutusundan seç: dalga tablosu burada görünür ve KONUM düğmesiyle taranır."),
                              area.toNearestInt(), juce::Justification::centred, 3);
            return;
        }
        g.drawText (T ("OSC ") + juce::String (shownOsc + 1) + "  ·  " + wavetableNames()[table], area.removeFromTop (14.0f), juce::Justification::topLeft);
        g.drawText (T ("KONUM ") + juce::String (juce::roundToInt (pos * 100.0f)) + " %", area.withHeight (0.0f).withY (b.getY() + 12.0f).withHeight (14.0f),
                    juce::Justification::topRight);
        area.removeFromTop (4.0f);

        const auto& bank = vsynth::WavetableBank::get();
        const int nf = bank.numFrames (table + 1);
        const int shown = juce::jmin (16, nf);
        const float depthX = area.getWidth() * 0.22f, depthY = area.getHeight() * 0.42f;
        const auto front = juce::Rectangle<float> (area.getX(), area.getY() + depthY, area.getWidth() - depthX, area.getHeight() - depthY);
        for (int k = shown - 1; k >= 0; --k)
        {
            const float fpos = shown > 1 ? (float) k / (float) (shown - 1) : 0.0f;
            const auto r = front.translated (depthX * fpos, -depthY * fpos);
            g.setColour (juce::Colours::white.withAlpha (0.10f + 0.05f * (1.0f - fpos)));
            g.strokePath (WaveSelector::tablePath (table + 1, fpos, r, 96), juce::PathStrokeType (1.0f));
        }
        const auto cur = front.translated (depthX * pos, -depthY * pos);
        const auto path = WaveSelector::tablePath (table + 1, pos, cur, 160);
        g.setColour (velvet::ui::accentA.withAlpha (0.18f));
        g.strokePath (path, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setGradientFill (juce::ColourGradient (velvet::ui::accentA, cur.getX(), 0.0f, velvet::ui::accentB, cur.getRight(), 0.0f, false));
        g.strokePath (path, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

private:
    void timerCallback() override
    {
        static const char* waveIds[4] = { "o1wave", "o2wave", "o3wave", "o4wave" };
        static const char* levelIds[4] = { "o1level", "o2level", "o3level", "o4level" };
        int table = -1, osc = 0;
        for (int o = 0; o < 4 && table < 0; ++o)
        {
            const int w = juce::roundToInt (proc.getParam (waveIds[o]));
            if (w >= WaveSelector::kFirstTable && proc.getParam (levelIds[o]) > 0.5f) { table = w - WaveSelector::kFirstTable; osc = o; }
        }
        for (int o = 0; o < 4 && table < 0; ++o)
        {
            const int w = juce::roundToInt (proc.getParam (waveIds[o]));
            if (w >= WaveSelector::kFirstTable) { table = w - WaveSelector::kFirstTable; osc = o; }
        }
        const float p = juce::jlimit (0.0f, 1.0f, proc.getParam ("wtpos") / 100.0f);
        if (table != shownTable || osc != shownOsc || std::abs (p - pos) > 0.002f)
        {
            shownTable = table; shownOsc = osc; pos = p;
            repaint();
        }
    }

    VelvetSynthAudioProcessor& proc;
    int shownTable = -2, shownOsc = 0;
    float pos = 0.0f;
};

//==============================================================================
// Oscilloscope (rising-edge triggered) + live filter response
class ScopeView : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit ScopeView (VelvetSynthAudioProcessor& p) : proc (p) { startTimerHz (30); }
    ~ScopeView() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        g.setColour (juce::Colour (0xff0a0912));
        g.fillRoundedRectangle (b, 12.0f);
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.drawRoundedRectangle (b.reduced (0.5f), 12.0f, 1.0f);

        const auto scopeArea = b.reduced (12.0f, 10.0f).removeFromLeft (b.getWidth() * 0.52f);
        const auto filtArea  = b.reduced (12.0f, 10.0f).removeFromRight (b.getWidth() * 0.44f);

        // grid
        g.setColour (juce::Colours::white.withAlpha (0.04f));
        for (int i = 1; i < 4; ++i)
        {
            const float y = scopeArea.getY() + scopeArea.getHeight() * (float) i / 4.0f;
            g.drawHorizontalLine ((int) y, scopeArea.getX(), scopeArea.getRight());
        }

        // scope trace
        juce::Path trace;
        const int n = (int) display.size();
        for (int i = 0; i < n; ++i)
        {
            const float x = scopeArea.getX() + scopeArea.getWidth() * (float) i / (float) (n - 1);
            const float y = scopeArea.getCentreY() - juce::jlimit (-1.0f, 1.0f, display[(size_t) i] * gain) * scopeArea.getHeight() * 0.45f;
            if (i == 0) trace.startNewSubPath (x, y); else trace.lineTo (x, y);
        }
        g.setColour (velvet::ui::accentA.withAlpha (0.15f));
        g.strokePath (trace, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setGradientFill (juce::ColourGradient (velvet::ui::accentA, scopeArea.getX(), 0.0f, velvet::ui::accentB, scopeArea.getRight(), 0.0f, false));
        g.strokePath (trace, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // filter response of the selected type (ladder taps / SEM), at the current cutoff incl. envelope
        juce::Path resp, fill;
        const float r01 = juce::jlimit (0.0f, 1.0f, proc.getParam ("reso") / 100.0f);
        const float k = 4.8f * std::pow (r01, 1.2f);
        const float svfK = 2.0f * (1.0f - 0.99f * std::pow (r01, 0.8f));
        const int type = juce::roundToInt (proc.getParam ("filtertype"));
        const float morph = proc.getParam ("filtermorph") / 100.0f;
        const float env = proc.getFilterEnvValue() * proc.getParam ("envamt") / 100.0f * 6.0f;
        const float fc = juce::jlimit (20.0f, 20000.0f, proc.getParam ("cutoff") * std::exp2 (juce::jlimit (-6.0f, 7.0f, env)));
        const int pts = 120;
        for (int i = 0; i < pts; ++i)
        {
            const float f = 20.0f * std::pow (1000.0f, (float) i / (float) (pts - 1));
            const std::complex<float> s (0.0f, f / fc);
            std::complex<float> h;
            if (type >= 3)
            {
                const auto den = s * s + svfK * s + 1.0f;
                const auto lp = 1.0f / den, hp = s * s / den, bp = s / den;
                if (type == 4) h = bp * svfK;
                else h = morph <= 0.5f ? lp + 2.0f * morph * hp : (2.0f - 2.0f * morph) * lp + hp;
            }
            else
            {
                const auto stage = 1.0f / (1.0f + s);
                const auto h4 = stage * stage * stage * stage;
                const auto tap = type == 2 ? stage * stage : (type == 1 ? stage * stage * stage : h4);
                h = (1.0f + 0.45f * k) * tap / (1.0f + k * h4);
            }
            const float db = juce::jlimit (-48.0f, 24.0f, 20.0f * std::log10 (std::abs (h) + 1.0e-6f));
            const float x = filtArea.getX() + filtArea.getWidth() * (float) i / (float) (pts - 1);
            const float y = juce::jmap (db, 24.0f, -48.0f, filtArea.getY(), filtArea.getBottom());
            if (i == 0) { resp.startNewSubPath (x, y); fill.startNewSubPath (x, filtArea.getBottom()); fill.lineTo (x, y); }
            else        { resp.lineTo (x, y); fill.lineTo (x, y); }
        }
        fill.lineTo (filtArea.getRight(), filtArea.getBottom());
        fill.closeSubPath();
        g.setGradientFill (juce::ColourGradient (velvet::ui::accentB.withAlpha (0.25f), 0.0f, filtArea.getY(),
                                                 velvet::ui::accentB.withAlpha (0.0f), 0.0f, filtArea.getBottom(), false));
        g.fillPath (fill);
        g.setColour (velvet::ui::accentB);
        g.strokePath (resp, juce::PathStrokeType (1.8f));

        g.setFont (velvet::design::captionFont (10.5f));
        g.setColour (velvet::design::ink::muted());
        g.drawText (T ("DALGA"), scopeArea.withHeight (14.0f), juce::Justification::topLeft);
        g.drawText (T ("FİLTRE  ") + juce::String (juce::roundToInt (fc)) + " Hz", filtArea.withHeight (14.0f), juce::Justification::topLeft);
        g.drawText (juce::String (proc.getActiveVoices()) + T (" ses"), filtArea.withHeight (14.0f), juce::Justification::topRight);
    }

private:
    void timerCallback() override
    {
        std::array<float, VelvetSynthAudioProcessor::kScopeSize> buf {};
        proc.copyScope (buf.data(), (int) buf.size());
        // find a rising zero crossing in the older half so the trace stands still
        int start = 0;
        const int window = (int) display.size();
        for (int i = (int) buf.size() - window - 1; i > 1; --i)
            if (buf[(size_t) (i - 1)] < 0.0f && buf[(size_t) i] >= 0.0f) { start = i; break; }
        float peak = 0.0f;
        for (int i = 0; i < window; ++i)
        {
            display[(size_t) i] = buf[(size_t) (start + i)];
            peak = juce::jmax (peak, std::abs (display[(size_t) i]));
        }
        const float target = peak > 0.001f ? juce::jlimit (1.0f, 12.0f, 0.9f / peak) : gain;
        gain += (target - gain) * 0.15f;
        repaint();
    }

    VelvetSynthAudioProcessor& proc;
    std::array<float, 900> display {};
    float gain = 1.0f;
};

//==============================================================================
class SynthKeyboard : public juce::MidiKeyboardComponent
{
public:
    explicit SynthKeyboard (VelvetSynthAudioProcessor& p)
        : juce::MidiKeyboardComponent (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard), proc (p)
    {
        setAvailableRange (24, 96);
        setScrollButtonsVisible (false);
        setBlackNoteLengthProportion (0.62f);
        setOctaveForMiddleC (4);
        setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, juce::Colour (0xff3a3850));
        setColour (juce::MidiKeyboardComponent::shadowColourId, juce::Colours::black.withAlpha (0.25f));
        refresher.callback = [this] { repaint(); };
        refresher.startTimerHz (30);
    }

    ~SynthKeyboard() override { refresher.stopTimer(); }

    void drawWhiteNote (int note, juce::Graphics& g, juce::Rectangle<float> area, bool isDown, bool isOver,
                        juce::Colour, juce::Colour) override
    {
        const float lv = juce::jmin (1.0f, proc.getNoteLevel (note) * 3.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffeceaf4), area.getX(), area.getY(),
                                                 juce::Colour (0xffc4c1d4), area.getX(), area.getBottom(), false));
        g.fillRect (area);

        if (isDown || lv > 0.01f)
        {
            const float k = isDown ? 1.0f : lv;
            g.setGradientFill (juce::ColourGradient (velvet::ui::accentA.withAlpha (0.95f * k), area.getX(), area.getBottom(),
                                                     velvet::ui::accentB.withAlpha (0.25f * k), area.getX(), area.getY(), false));
            g.fillRect (area);
        }
        else if (isOver)
        {
            g.setColour (velvet::ui::accentA.withAlpha (0.15f));
            g.fillRect (area);
        }

        g.setColour (juce::Colour (0xff3a3850));
        g.drawLine (area.getRight(), area.getY(), area.getRight(), area.getBottom(), 1.0f);

        if (note % 12 == 0)
        {
            g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
            g.setColour (juce::Colour (0xff4a4860));
            g.drawText ("C" + juce::String (note / 12 - 1), area.withTop (area.getBottom() - 16.0f), juce::Justification::centred);
        }
    }

    void drawBlackNote (int note, juce::Graphics& g, juce::Rectangle<float> area, bool isDown, bool isOver, juce::Colour) override
    {
        const float lv = juce::jmin (1.0f, proc.getNoteLevel (note) * 3.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2a2838), area.getX(), area.getY(),
                                                 juce::Colour (0xff0c0b12), area.getX(), area.getBottom(), false));
        g.fillRoundedRectangle (area.withTrimmedTop (-4.0f), 3.0f);

        if (isDown || lv > 0.01f)
        {
            const float k = isDown ? 1.0f : lv;
            g.setColour (velvet::ui::accentA.withAlpha (0.85f * k));
            g.fillRoundedRectangle (area.reduced (2.0f, 0.0f).withTrimmedBottom (2.0f), 2.5f);
        }
        else if (isOver)
        {
            g.setColour (velvet::ui::accentA.withAlpha (0.2f));
            g.fillRoundedRectangle (area, 3.0f);
        }
    }

private:
    struct Refresher : juce::Timer
    {
        std::function<void()> callback;
        void timerCallback() override { if (callback) callback(); }
    };

    VelvetSynthAudioProcessor& proc;
    Refresher refresher;
};

//==============================================================================
// Small LED-style meter for LFO / envelopes
class ModLeds : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit ModLeds (VelvetSynthAudioProcessor& p) : proc (p) { startTimerHz (30); }
    ~ModLeds() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        const float vals[5] = { 0.5f + 0.5f * proc.getLfoValue(), 0.5f + 0.5f * proc.getLfo2Value(),
                                proc.getFilterEnvValue(), proc.getAmpEnvValue(), proc.getModEnvValue() };
        const char* names[5] = { "LFO", "LFO2", "F.ENV", "A.ENV", "M.ENV" };
        const float w = b.getWidth() / 5.0f;
        for (int i = 0; i < 5; ++i)
        {
            auto cell = juce::Rectangle<float> (b.getX() + (float) i * w, b.getY(), w, b.getHeight());
            const auto led = juce::Rectangle<float> (9.0f, 9.0f).withCentre ({ cell.getCentreX(), cell.getY() + 8.0f });
            const float v = juce::jlimit (0.0f, 1.0f, vals[i]);
            g.setColour (velvet::ui::accentA.withAlpha (0.12f + 0.88f * v));
            g.fillEllipse (led);
            g.setColour (velvet::ui::accentA.withAlpha (0.3f * v));
            g.fillEllipse (led.expanded (4.0f * v));
            g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
            g.setColour (juce::Colours::white.withAlpha (0.4f));
            g.drawText (names[i], cell.withTop (cell.getY() + 16.0f), juce::Justification::centredTop);
        }
    }

private:
    void timerCallback() override { repaint(); }
    VelvetSynthAudioProcessor& proc;
};
