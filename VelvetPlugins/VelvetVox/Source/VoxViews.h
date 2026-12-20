#pragma once

// Velvet Vox – learn button, EQ / spectrum view, module chain strip, meters

#include "PluginProcessor.h"
#include "UI.h"
#include "VoxArtists.h"

namespace voxui
{
using namespace velvet::ui;

inline juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }

//==============================================================================
class LearnButton : public juce::Component, private juce::Timer
{
public:
    explicit LearnButton (VelvetVoxAudioProcessor& p) : proc (p) { setMouseCursor (juce::MouseCursor::PointingHandCursor); startTimerHz (30); }
    ~LearnButton() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (3.0f);
        const float r = 18.0f;
        const auto st = proc.getLearnState();
        const bool busy = st != VelvetVoxAudioProcessor::LearnState::idle;

        // glow
        g.setColour (accentA.withAlpha ((busy ? 0.25f + 0.15f * std::sin (t * 5.0f) : 0.12f) + 0.1f * hover));
        g.fillRoundedRectangle (b.expanded (3.0f), r + 3.0f);
        g.setColour (panelDark);
        g.fillRoundedRectangle (b, r);

        if (st == VelvetVoxAudioProcessor::LearnState::listening)
        {
            const float prog = proc.getLearnProgress();
            g.setGradientFill (juce::ColourGradient (accentA.withAlpha (0.55f), b.getX(), 0.0f, accentB.withAlpha (0.55f), b.getRight(), 0.0f, false));
            g.saveState();
            g.reduceClipRegion (b.withWidth (b.getWidth() * prog).toNearestInt());
            g.fillRoundedRectangle (b, r);
            g.restoreState();
        }
        else if (st == VelvetVoxAudioProcessor::LearnState::idle)
        {
            g.setGradientFill (juce::ColourGradient (accentA.withAlpha (0.35f + 0.2f * hover), b.getX(), b.getY(), accentB.withAlpha (0.25f + 0.2f * hover), b.getRight(), b.getBottom(), false));
            g.fillRoundedRectangle (b, r);
        }
        g.setColour (accentA.withAlpha (0.7f + 0.3f * hover));
        g.drawRoundedRectangle (b, r, 1.4f);

        // mic icon or wave
        const auto icon = juce::Rectangle<float> (b.getX() + 18.0f, b.getCentreY() - 20.0f, 30.0f, 40.0f);
        if (st == VelvetVoxAudioProcessor::LearnState::analysing)
        {
            juce::Path arc;
            const auto c = icon.getCentre();
            arc.addCentredArc (c.x, c.y, 13.0f, 13.0f, t * 6.0f, 0.0f, 4.2f, true);
            g.setColour (juce::Colours::white);
            g.strokePath (arc, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        else
        {
            g.setColour (juce::Colours::white);
            const auto cap = juce::Rectangle<float> (icon.getCentreX() - 6.0f, icon.getY() + 2.0f, 12.0f, 22.0f);
            g.fillRoundedRectangle (cap, 6.0f);
            juce::Path u;
            u.addCentredArc (icon.getCentreX(), cap.getBottom() - 8.0f, 11.0f, 11.0f, 0.0f, juce::MathConstants<float>::pi * 0.5f, juce::MathConstants<float>::pi * 1.5f, true);
            g.strokePath (u, juce::PathStrokeType (2.0f));
            g.drawLine (icon.getCentreX(), cap.getBottom() + 3.0f, icon.getCentreX(), icon.getBottom() - 2.0f, 2.0f);
            if (st == VelvetVoxAudioProcessor::LearnState::listening)
                for (int i = 0; i < 3; ++i)
                {
                    const float a = 0.5f + 0.5f * std::sin (t * 6.0f - (float) i);
                    g.setColour (juce::Colours::white.withAlpha (a));
                    juce::Path w;
                    w.addCentredArc (icon.getCentreX(), cap.getCentreY(), 16.0f + 5.0f * (float) i, 16.0f + 5.0f * (float) i, 0.0f, 0.5f, 1.2f, true);
                    g.strokePath (w, juce::PathStrokeType (1.5f));
                }
        }

        auto text = b.withTrimmedLeft (60.0f).reduced (6.0f, 10.0f);
        g.setColour (juce::Colours::white);
        g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
        juce::String big, small;
        switch (st)
        {
            case VelvetVoxAudioProcessor::LearnState::idle:      big = "LEARN"; small = proc.hasProfile() ? u8 ("Tekrar dinlemek için bas") : u8 ("Bas ve vokali 8 sn çal"); break;
            case VelvetVoxAudioProcessor::LearnState::listening: big = u8 ("DİNLİYOR"); small = juce::String (proc.getLearnSeconds(), 1) + " / " + juce::String ((int) VelvetVoxAudioProcessor::kLearnTarget) + u8 (" sn şarkı · bitirmek için bas"); break;
            case VelvetVoxAudioProcessor::LearnState::analysing: big = "ANALIZ"; small = u8 ("Zincir kuruluyor..."); break;
        }
        g.drawText (big, text.removeFromTop (text.getHeight() * 0.58f), juce::Justification::bottomLeft);
        g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (0.7f));
        g.drawText (small, text, juce::Justification::topLeft);
    }

    void mouseUp (const juce::MouseEvent& e) override { if (getLocalBounds().contains (e.getPosition())) proc.toggleLearn(); }
    void mouseEnter (const juce::MouseEvent&) override { over = true; }
    void mouseExit (const juce::MouseEvent&) override { over = false; }

private:
    void timerCallback() override
    {
        t += 1.0f / 30.0f;
        hover += ((over ? 1.0f : 0.0f) - hover) * 0.25f;
        repaint();
    }
    VelvetVoxAudioProcessor& proc;
    float t = 0.0f, hover = 0.0f;
    bool over = false;
};

//==============================================================================
// Learned spectrum, the EQ curve of the chain and the predicted result.
class CurveView : public juce::Component
{
public:
    explicit CurveView (VelvetVoxAudioProcessor& p) : proc (p) {}

    void refresh()
    {
        const auto s = settingsFromParams();
        const std::array<float, 13> key { s.cleanOn ? 1.0f : 0.0f, s.toneOn ? 1.0f : 0.0f, s.hpfHz, s.mudHz, s.mudDb, s.nasalHz, s.nasalDb,
                                          s.harshHz, s.harshDb, s.bodyDb, s.presenceHz, s.presenceDb, s.airDb };
        if (key != lastKey || proc.getProfileVersion() != lastVersion)
        {
            last = s; lastKey = key; lastVersion = proc.getProfileVersion();
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        g.setColour (panelDark.withAlpha (0.92f));
        g.fillRoundedRectangle (b, 14.0f);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawRoundedRectangle (b.reduced (0.5f), 14.0f, 1.0f);

        const auto r = b.reduced (16.0f, 14.0f).withTrimmedBottom (12.0f);
        auto xOf = [&] (float hz) { return r.getX() + std::log (hz / 40.0f) / std::log (18000.0f / 40.0f) * r.getWidth(); };
        auto yOf = [&] (float db) { return r.getCentreY() - db / 18.0f * r.getHeight() * 0.5f; };

        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        for (float hz : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
        {
            const float x = xOf (hz);
            g.setColour (juce::Colours::white.withAlpha (0.05f));
            g.drawVerticalLine (juce::roundToInt (x), r.getY(), r.getBottom());
            g.setColour (juce::Colours::white.withAlpha (0.3f));
            g.drawText (hz >= 1000.0f ? juce::String ((int) (hz / 1000.0f)) + "k" : juce::String ((int) hz), juce::Rectangle<float> (x - 20.0f, r.getBottom() + 2.0f, 40.0f, 12.0f), juce::Justification::centred);
        }
        for (float db : { -12.0f, -6.0f, 0.0f, 6.0f, 12.0f })
        {
            g.setColour (juce::Colours::white.withAlpha (db == 0.0f ? 0.1f : 0.04f));
            g.drawHorizontalLine (juce::roundToInt (yOf (db)), r.getX(), r.getRight());
        }

        // EQ magnitude of the chain
        const auto& s = last;
        auto band = [] (bool on, int type, float f, float gdb, float q, int slope = 1)
        { veq::BandParams bp; bp.on = on; bp.type = type; bp.freq = f; bp.gain = gdb; bp.q = q; bp.slope = slope; return bp; };
        const veq::BandParams bands[] = {
            band (s.cleanOn && s.hpfHz > 20.5f, veq::LowCut, s.hpfHz, 0, 0.707f, 1),
            band (s.cleanOn, veq::Bell, s.mudHz, s.mudDb, 1.3f), band (s.cleanOn, veq::Bell, s.nasalHz, s.nasalDb, 1.8f),
            band (s.cleanOn, veq::Bell, s.harshHz, s.harshDb, 2.5f),
            band (s.toneOn, veq::LowShelf, 180.0f, s.bodyDb, 0.7f), band (s.toneOn, veq::Bell, s.presenceHz, s.presenceDb, 0.9f),
            band (s.toneOn, veq::HighShelf, 11000.0f, s.airDb, 0.7f) };
        auto eqDb = [&] (float hz)
        {
            double m = 1.0;
            for (const auto& bp : bands) if (bp.on) m *= veq::bandMagnitude (bp, hz, 48000.0);
            return (float) (20.0 * std::log10 (m + 1e-9));
        };

        // learned (or typical) vocal spectrum, centred around 0 dB
        const auto prof = proc.hasProfile() ? proc.getProfile() : vox::defaultProfile();
        auto specAt = [&] (float hz)
        {
            const float pos = std::log2 (hz / vox::kBand0) * 6.0f;
            const int i = juce::jlimit (0, vox::kBands - 2, (int) pos);
            const float f = juce::jlimit (0.0f, 1.0f, pos - (float) i);
            return prof.spec[(size_t) i] + f * (prof.spec[(size_t) i + 1] - prof.spec[(size_t) i]);
        };
        float ref = 0.0f; int rc = 0;
        for (float hz = 300.0f; hz <= 3000.0f; hz *= 1.1f) { ref += specAt (hz); ++rc; }
        ref /= (float) juce::jmax (1, rc);

        juce::Path before, after, curve;
        bool startedB = false;
        for (float x = r.getX(); x <= r.getRight(); x += 2.0f)
        {
            const float hz = 40.0f * std::pow (18000.0f / 40.0f, (x - r.getX()) / r.getWidth());
            const float sp = juce::jlimit (-40.0f, 20.0f, specAt (hz) - ref + 4.0f);
            const float eq = eqDb (hz);
            const float yb = juce::jlimit (r.getY(), r.getBottom(), yOf (sp * 0.6f - 4.0f));
            const float ya = juce::jlimit (r.getY(), r.getBottom(), yOf ((sp + eq) * 0.6f - 4.0f));
            const float yc = juce::jlimit (r.getY(), r.getBottom(), yOf (eq));
            if (! startedB) { before.startNewSubPath (x, r.getBottom()); before.lineTo (x, yb); after.startNewSubPath (x, ya); curve.startNewSubPath (x, yc); startedB = true; }
            else { before.lineTo (x, yb); after.lineTo (x, ya); curve.lineTo (x, yc); }
        }
        before.lineTo (r.getRight(), r.getBottom()); before.closeSubPath();
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.fillPath (before);
        g.setColour (juce::Colours::white.withAlpha (0.18f));
        g.strokePath (before, juce::PathStrokeType (1.0f));
        g.setColour (accentB.withAlpha (0.75f));
        g.strokePath (after, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved));
        for (int i = 3; i >= 1; --i)
        {
            g.setColour (accentA.withAlpha (0.06f * (float) (4 - i)));
            g.strokePath (curve, juce::PathStrokeType (2.0f + 3.0f * (float) i, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        g.setColour (accentA);
        g.strokePath (curve, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // band dots
        auto dot = [&] (bool on, float hz, float gdb, const char* name)
        {
            if (! on || std::abs (gdb) < 0.25f) return;
            const auto c = juce::Point<float> (xOf (hz), yOf (eqDb (hz)));
            g.setColour (accentA.withAlpha (0.35f)); g.fillEllipse (juce::Rectangle<float> (14.0f, 14.0f).withCentre (c));
            g.setColour (juce::Colours::white); g.fillEllipse (juce::Rectangle<float> (6.0f, 6.0f).withCentre (c));
            g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
            g.setColour (juce::Colours::white.withAlpha (0.6f));
            g.drawText (name, juce::Rectangle<float> (c.x - 40.0f, gdb > 0 ? c.y - 22.0f : c.y + 8.0f, 80.0f, 12.0f), juce::Justification::centred);
        };
        dot (s.cleanOn, s.mudHz, s.mudDb, "MUD");     dot (s.cleanOn, s.nasalHz, s.nasalDb, "NASAL");
        dot (s.cleanOn, s.harshHz, s.harshDb, "HARSH"); dot (s.toneOn, 180.0f, s.bodyDb, "BODY");
        dot (s.toneOn, s.presenceHz, s.presenceDb, "PRESENCE"); dot (s.toneOn, 11000.0f, s.airDb, "AIR");

        // legend
        g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        auto lg = juce::Rectangle<float> (r.getRight() - 360.0f, b.getY() + 6.0f, 356.0f, 14.0f);
        g.setColour (juce::Colours::white.withAlpha (0.45f));
        g.drawText (proc.hasProfile() ? u8 ("SENİN SESİN") : u8 ("TİPİK VOKAL"), lg.removeFromLeft (110.0f), juce::Justification::centredRight);
        g.setColour (accentB.withAlpha (0.9f)); g.drawText (u8 ("ZİNCİRDEN SONRA"), lg.removeFromLeft (130.0f), juce::Justification::centredRight);
        g.setColour (accentA); g.drawText ("EQ", lg, juce::Justification::centredRight);
    }

private:
    vox::Settings settingsFromParams() const
    {
        vox::Settings s;
        auto f = [this] (const char* id) { return proc.getParam (id); };
        s.cleanOn = f ("clean_on") > 0.5f; s.toneOn = f ("tone_on") > 0.5f;
        s.hpfHz = f ("hpf"); s.mudHz = f ("mud_f"); s.mudDb = f ("mud_g"); s.nasalHz = f ("nasal_f"); s.nasalDb = f ("nasal_g");
        s.harshHz = f ("harsh_f"); s.harshDb = f ("harsh_g"); s.bodyDb = f ("body"); s.presenceHz = f ("pres_f");
        s.presenceDb = f ("pres_g"); s.airDb = f ("air");
        return s;
    }
    VelvetVoxAudioProcessor& proc;
    vox::Settings last;
    std::array<float, 13> lastKey {};
    int lastVersion = -1;
};

//==============================================================================
// One module of the chain: name, power switch, a meter and one line of what it does right now.
class ModuleCard : public juce::Component, private juce::Timer
{
public:
    ModuleCard (VelvetVoxAudioProcessor& p, const juce::String& name, const char* onId, int index)
        : proc (p), title (name), idx (index),
          attachment (*p.apvts.getParameter (onId), [this] (float v) { on = v > 0.5f; repaint(); }, nullptr)
    {
        attachment.sendInitialUpdate();
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        startTimerHz (30);
    }
    ~ModuleCard() override { stopTimer(); }

    std::function<void (int)> onSelect;
    std::function<float()> meter;          // dB of reduction (0 = idle), or < 0 for none
    std::function<juce::String()> info;
    bool selected = false;

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (2.0f);
        const float onA = onAmt;
        if (selected)
        {
            g.setColour (accentA.withAlpha (0.18f));
            g.fillRoundedRectangle (b.expanded (2.0f), 12.0f);
        }
        g.setColour (panelDark.interpolatedWith (juce::Colour (0xff2c1528), 0.6f * onA + 0.2f * hover));
        g.fillRoundedRectangle (b, 10.0f);
        g.setColour ((selected ? accentA : juce::Colours::white).withAlpha (selected ? 0.9f : 0.08f + 0.1f * hover));
        g.drawRoundedRectangle (b, 10.0f, selected ? 1.6f : 1.0f);

        // power dot
        const auto pw = powerArea().toFloat();
        g.setColour (accentA.withAlpha (0.25f * onA));
        g.fillEllipse (pw.expanded (3.0f));
        g.setColour (juce::Colours::white.withAlpha (0.2f).interpolatedWith (accentA, onA));
        g.fillEllipse (pw.reduced (3.0f));

        g.setFont (juce::FontOptions (getWidth() < 125 ? 11.5f : 12.5f, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (0.4f + 0.55f * onA));
        g.drawText (title, b.withTrimmedLeft (34.0f).withHeight (30.0f).translated (0.0f, 4.0f), juce::Justification::centredLeft);

        g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (0.35f + 0.3f * onA));
        g.drawFittedText (infoText, b.reduced (10.0f, 0.0f).withTrimmedTop (34.0f).withHeight (16.0f).toNearestInt(), juce::Justification::centredLeft, 1);

        // meter
        const auto m = juce::Rectangle<float> (b.getX() + 10.0f, b.getBottom() - 14.0f, b.getWidth() - 20.0f, 4.0f);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.fillRoundedRectangle (m, 2.0f);
        if (meterVal > 0.05f)
        {
            g.setGradientFill (juce::ColourGradient (accentB, m.getX(), 0.0f, accentA, m.getRight(), 0.0f, false));
            g.fillRoundedRectangle (m.withWidth (m.getWidth() * juce::jlimit (0.0f, 1.0f, meterVal / 18.0f)), 2.0f);
        }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! getLocalBounds().contains (e.getPosition())) return;
        if (powerArea().expanded (4).contains (e.getPosition()))
            attachment.setValueAsCompleteGesture (on ? 0.0f : 1.0f);
        else if (onSelect)
            onSelect (idx);
    }
    void mouseEnter (const juce::MouseEvent&) override { over = true; }
    void mouseExit (const juce::MouseEvent&) override { over = false; }

private:
    juce::Rectangle<int> powerArea() const { return { 10, 12, 18, 18 }; }

    void timerCallback() override
    {
        hover += ((over ? 1.0f : 0.0f) - hover) * 0.25f;
        onAmt += ((on ? 1.0f : 0.0f) - onAmt) * 0.25f;
        const float v = meter ? meter() : 0.0f;
        meterVal = v > meterVal ? v : meterVal * 0.9f;
        if (info) infoText = info();
        repaint();
    }

    VelvetVoxAudioProcessor& proc;
    juce::String title, infoText;
    int idx;
    bool on = true, over = false;
    float onAmt = 1.0f, hover = 0.0f, meterVal = 0.0f;
    juce::ParameterAttachment attachment;
};

//==============================================================================
// Pill that shows the chosen artist preset; a click lists the 10 artists of the current style.
class ArtistButton : public juce::Component
{
public:
    explicit ArtistButton (VelvetVoxAudioProcessor& p)
        : proc (p), attachment (*p.apvts.getParameter ("artist"), [this] (float v) { value = juce::roundToInt (v); repaint(); }, nullptr)
    {
        attachment.sendInitialUpdate();
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (1.0f);
        const float r = b.getHeight() * 0.5f;
        g.setColour (panelDark);
        g.fillRoundedRectangle (b, r);
        g.setColour (accentA.withAlpha (over ? 0.7f : 0.35f));
        g.drawRoundedRectangle (b, r, 1.0f);
        const auto* a = vox::artistFor (value, (int) proc.getParam ("style"));
        g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (0.45f));
        g.drawText (u8 ("SANATÇI"), b.withWidth (78.0f), juce::Justification::centred);
        g.setFont (juce::FontOptions (13.5f, juce::Font::bold));
        g.setColour (a != nullptr ? accentA : juce::Colours::white.withAlpha (0.75f));
        g.drawText (a != nullptr ? u8 (a->name) : u8 ("Stil ayarı"), b.withTrimmedLeft (78.0f).withTrimmedRight (24.0f), juce::Justification::centredLeft);
        juce::Path t; const float x = b.getRight() - 16.0f, y = b.getCentreY();
        t.addTriangle (x - 5.0f, y - 3.0f, x + 5.0f, y - 3.0f, x, y + 3.0f);
        g.setColour (juce::Colours::white.withAlpha (0.6f));
        g.fillPath (t);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! getLocalBounds().contains (e.getPosition())) return;
        const int style = (int) proc.getParam ("style");
        juce::PopupMenu m;
        m.addSectionHeader (VelvetVoxAudioProcessor::styleNames[style].toUpperCase() + u8 (" · EN ÇOK DİNLENEN 10"));
        m.addItem (1, u8 ("Stil ayarı (sanatçısız)"), true, value == 0);
        int count = 0;
        bool extraHeader = false;
        const auto& list = vox::artists();
        for (int i = 0; i < (int) list.size(); ++i)
            if (list[(size_t) i].style == style)
            {
                if (i >= vox::kTopListSize && ! extraHeader)   // artists added on request, after the top 10
                {
                    m.addSectionHeader (u8 ("İSTEK ÜZERİNE EKLENENLER"));
                    extraHeader = true;
                }
                m.addItem (i + 2, u8 (list[(size_t) i].name) + (list[(size_t) i].documented ? u8 ("   · kaynaklı") : juce::String()), true, value == i + 1);
                ++count;
            }
        if (count == 0) m.addItem (-1, u8 ("Bu stilde sanatçı ayarı yok"), false, false);
        juce::Component::SafePointer<ArtistButton> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe] (int res)
        {
            if (safe != nullptr && res > 0) safe->attachment.setValueAsCompleteGesture ((float) (res - 1));
        });
    }
    void mouseEnter (const juce::MouseEvent&) override { over = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { over = false; repaint(); }
    void refresh() { repaint(); }

private:
    VelvetVoxAudioProcessor& proc;
    juce::ParameterAttachment attachment;
    int value = 0;
    bool over = false;
};

//==============================================================================
class LevelMeter : public juce::Component, private juce::Timer
{
public:
    LevelMeter (std::atomic<float>& src, const char* name) : source (src), label (name) { startTimerHz (30); }
    ~LevelMeter() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        auto bar = b.withTrimmedBottom (16.0f).withSizeKeepingCentre (8.0f, b.getHeight() - 16.0f);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.fillRoundedRectangle (bar, 4.0f);
        const float frac = juce::jlimit (0.0f, 1.0f, (level + 60.0f) / 60.0f);
        auto fill = bar.withTop (bar.getBottom() - bar.getHeight() * frac);
        g.setGradientFill (juce::ColourGradient (accentA, 0.0f, bar.getY(), accentB, 0.0f, bar.getBottom(), false));
        g.fillRoundedRectangle (fill, 4.0f);
        if (level > -1.0f) { g.setColour (juce::Colours::red.withAlpha (0.8f)); g.fillRoundedRectangle (bar.withHeight (5.0f), 2.0f); }
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (0.45f));
        g.drawText (label, b.withTop (b.getBottom() - 14.0f), juce::Justification::centred);
    }

private:
    void timerCallback() override
    {
        const float v = source.load();
        level = v > level ? v : level - 1.2f;
        repaint();
    }
    std::atomic<float>& source;
    juce::String label;
    float level = -100.0f;
};

} // namespace voxui
