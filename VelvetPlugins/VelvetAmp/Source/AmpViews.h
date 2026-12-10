#pragma once

// Velvet Amp – browser, amp face, rig chain, tuner

#include "PluginProcessor.h"
#include "UI.h"

namespace vav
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
        g.setColour (on ? accentB.withAlpha (0.22f) : juce::Colours::white.withAlpha (over ? 0.08f : 0.03f));
        g.fillEllipse (b);
        g.setColour (on ? accentB : juce::Colours::white.withAlpha (0.35f));
        const auto c = b.getCentre(); const float r = b.getWidth() * 0.26f;
        juce::Path arc; arc.addCentredArc (c.x, c.y, r, r, 0.0f, 0.75f, juce::MathConstants<float>::twoPi - 0.75f, true);
        g.strokePath (arc, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.drawLine (c.x, c.y - r * 1.25f, c.x, c.y - r * 0.15f, 1.6f);
    }
};

//==============================================================================
// Capture browser: category tabs, search, list. Click loads into the amp or pedal slot.
class Browser : public juce::Component, private juce::ListBoxModel, private juce::Timer
{
public:
    explicit Browser (VelvetAmpAudioProcessor& p) : proc (p)
    {
        for (int i = 0; i < (int) cats.size(); ++i)
        {
            auto* b = tabs.add (new juce::TextButton (cats[(size_t) i]));
            b->setClickingTogglesState (true);
            b->setRadioGroupId (77);
            b->onClick = [this, i] { category = i; refilter(); };
            addAndMakeVisible (b);
        }
        tabs[0]->setToggleState (true, juce::dontSendNotification);
        search.setTextToShowWhenEmpty ("Search amps, pedals, authors...", juce::Colours::white.withAlpha (0.35f));
        search.setColour (juce::TextEditor::backgroundColourId, juce::Colours::black.withAlpha (0.35f));
        search.setColour (juce::TextEditor::outlineColourId, juce::Colours::white.withAlpha (0.08f));
        search.setColour (juce::TextEditor::focusedOutlineColourId, accentA.withAlpha (0.6f));
        search.onTextChange = [this] { refilter(); };
        addAndMakeVisible (search);
        list.setModel (this);
        list.setRowHeight (40);
        list.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
        addAndMakeVisible (list);
        folderButton.onClick = [] { va::CaptureLibrary::userDir().startAsProcess(); };
        rescanButton.onClick = [this] { proc.library().scan(); refilter(); };
        folderButton.setTooltip ("Put your own .nam captures here (e.g. from TONE3000), then press Rescan");
        addAndMakeVisible (folderButton);
        addAndMakeVisible (rescanButton);
        refilter();
        startTimerHz (4);
    }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        g.setColour (panelDark.withAlpha (0.92f));
        g.fillRoundedRectangle (b, 14.0f);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawRoundedRectangle (b.reduced (0.5f), 14.0f, 1.0f);
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.setColour (accentA);
        g.drawText ("TONE BROWSER", b.reduced (16.0f, 12.0f).withHeight (18.0f), juce::Justification::centredLeft);
        g.setFont (juce::FontOptions (10.5f));
        g.setColour (juce::Colours::white.withAlpha (0.4f));
        g.drawText (juce::String ((int) shown.size()) + " tones", b.reduced (16.0f, 12.0f).withHeight (18.0f), juce::Justification::centredRight);
        g.setFont (juce::FontOptions (9.5f));
        g.setColour (juce::Colours::white.withAlpha (0.3f));
        g.drawFittedText ("Captures: NAM community (GPL-3.0). Names describe the gear that was captured.",
                          getLocalBounds().removeFromBottom (54).removeFromTop (22).reduced (14, 0), juce::Justification::centred, 2);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (12, 10);
        r.removeFromTop (26);
        const int perRow = 4, rows = ((int) cats.size() + perRow - 1) / perRow;
        for (int row = 0; row < rows; ++row)
        {
            auto line = r.removeFromTop (28);
            const int w = line.getWidth() / perRow;
            for (int c = 0; c < perRow; ++c)
            {
                const int i = row * perRow + c;
                if (i < (int) cats.size()) tabs[i]->setBounds (line.removeFromLeft (w).reduced (2, 2));
            }
        }
        r.removeFromTop (6);
        search.setBounds (r.removeFromTop (30));
        r.removeFromTop (6);
        auto bottom = r.removeFromBottom (30);
        rescanButton.setBounds (bottom.removeFromRight (90).reduced (2, 0));
        folderButton.setBounds (bottom.reduced (2, 0));
        r.removeFromBottom (26);
        list.setBounds (r);
    }

private:
    struct Entry { int kind; int index; juce::String id, name, author, category; bool cab; };   // kind 0 velvet amp, 1 velvet pedal, 2 capture

    int getNumRows() override { return (int) shown.size(); }

    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override
    {
        if (row < 0 || row >= (int) shown.size()) return;
        const auto& e = shown[(size_t) row];
        const bool loaded = isLoaded (e);
        auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (2.0f, 2.0f);
        g.setColour (loaded ? accentA.withAlpha (0.18f) : (selected ? juce::Colours::white.withAlpha (0.06f) : juce::Colours::transparentBlack));
        g.fillRoundedRectangle (r, 8.0f);
        if (loaded) { g.setColour (accentA); g.fillRoundedRectangle (r.withWidth (3.0f), 1.5f); }
        auto t = r.reduced (12.0f, 3.0f);
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (loaded ? 1.0f : 0.85f));
        g.drawText (e.name, t.removeFromTop (19.0f), juce::Justification::centredLeft, true);
        g.setFont (juce::FontOptions (10.5f));
        g.setColour (juce::Colours::white.withAlpha (0.45f));
        juce::String sub = e.kind == 2 ? (e.author.isNotEmpty() ? "by " + e.author + "  |  " : juce::String()) + e.category : juce::String (e.kind == 0 ? "Velvet amp model" : "Velvet pedal model");
        if (e.cab) sub << "  |  cab included";
        g.drawText (sub, t, juce::Justification::centredLeft, true);
    }

    void listBoxItemClicked (int row, const juce::MouseEvent&) override
    {
        if (row < 0 || row >= (int) shown.size()) return;
        const auto& e = shown[(size_t) row];
        if (e.kind == 0) proc.setParam ("amp", (float) e.index);
        else if (e.kind == 1) proc.setParam ("pedal", (float) e.index);
        else if (e.category == "Pedal") proc.loadPedalCapture (e.id);
        else proc.loadAmpCapture (e.id);
        list.repaint();
    }

    bool isLoaded (const Entry& e) const
    {
        const int amp = (int) proc.getParam ("amp"), pedal = (int) proc.getParam ("pedal");
        if (e.kind == 0) return amp == e.index;
        if (e.kind == 1) return pedal == e.index;
        if (e.category == "Pedal") return pedal == 4 && proc.pedalSlot().getId() == e.id;
        return amp == 4 && proc.ampSlot().getId() == e.id;
    }

    void refilter()
    {
        shown.clear();
        const auto q = search.getText().trim();
        const juce::String cat = cats[(size_t) category];
        auto match = [&] (const juce::String& s) { return q.isEmpty() || s.containsIgnoreCase (q); };
        if (cat == "Velvet" || q.isNotEmpty())
        {
            const char* amps[4] = { "Velvet Clean", "Velvet Crunch", "Velvet Lead", "Velvet Modern" };
            const char* peds[3] = { "Velvet Overdrive", "Velvet Distortion", "Velvet Fuzz" };
            for (int i = 0; i < 4; ++i) if (match (amps[i])) shown.push_back ({ 0, i, {}, amps[i], "Velvet", "Amp", false });
            for (int i = 0; i < 3; ++i) if (match (peds[i])) shown.push_back ({ 1, i + 1, {}, peds[i], "Velvet", "Pedal", false });
        }
        for (const auto& c : proc.library().all())
        {
            if (q.isEmpty() && c.category != cat) continue;
            if (q.isNotEmpty() && ! (match (c.name) || match (c.author) || match (c.category))) continue;
            shown.push_back ({ 2, 0, c.id, c.name, c.author, c.category, c.cab });
        }
        list.updateContent();
        list.repaint();
        repaint();
    }

    void timerCallback() override { list.repaint(); }

    VelvetAmpAudioProcessor& proc;
    const std::vector<juce::String> cats { "Velvet", "Clean", "Crunch", "High Gain", "Pedal", "Bass", "User" };
    juce::OwnedArray<juce::TextButton> tabs;
    juce::TextEditor search;
    juce::ListBox list;
    juce::TextButton folderButton { "OPEN MY CAPTURES FOLDER" }, rescanButton { "RESCAN" };
    std::vector<Entry> shown;
    int category = 0;
};

//==============================================================================
// Amp face: name of the loaded amp, tubes, live waveform, meters, CPU.
class AmpFace : public juce::Component, private juce::Timer
{
public:
    explicit AmpFace (VelvetAmpAudioProcessor& p) : proc (p) { startTimerHz (40); }
    ~AmpFace() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        // grill cloth
        g.setColour (panelDark.withAlpha (0.95f));
        g.fillRoundedRectangle (b, 14.0f);
        g.saveState();
        g.reduceClipRegion (b.toNearestInt());
        g.setColour (juce::Colours::white.withAlpha (0.018f));
        for (float x = b.getX() - b.getHeight(); x < b.getRight(); x += 7.0f) g.drawLine (x, b.getBottom(), x + b.getHeight(), b.getY(), 1.0f);
        g.restoreState();
        g.setColour (accentA.withAlpha (0.35f));
        g.drawRoundedRectangle (b.reduced (1.0f), 14.0f, 1.4f);

        auto r = b.reduced (20.0f, 16.0f);
        auto left = r.removeFromLeft (r.getWidth() * 0.42f);
        auto meters = r.removeFromRight (64.0f);
        r.removeFromLeft (12.0f);

        // name plate
        const int amp = (int) proc.getParam ("amp"), pedal = (int) proc.getParam ("pedal");
        juce::String title, sub;
        if (amp == 4)
        {
            title = proc.ampSlot().getName().isNotEmpty() ? proc.ampSlot().getName() : juce::String ("Choose a capture");
            if (auto* c = proc.library().find (proc.ampSlot().getId())) sub = "Capture by " + (c->author.isNotEmpty() ? c->author : juce::String ("you")) + "  |  " + c->category;
            if (proc.ampSlot().isLoading()) sub = "Loading...";
        }
        else { title = "Velvet " + VelvetAmpAudioProcessor::ampNames[amp]; sub = "Velvet tube amp model"; }
        juce::String pedalLine = pedal == 0 ? juce::String ("No pedal") : pedal == 4 ? "Pedal: " + (proc.pedalSlot().getName().isNotEmpty() ? proc.pedalSlot().getName() : juce::String ("choose a capture"))
                                                                            : "Pedal: Velvet " + VelvetAmpAudioProcessor::pedalNames[pedal];
        g.setColour (accentA);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText ("AMP", left.removeFromTop (16.0f), juce::Justification::centredLeft);
        g.setColour (juce::Colours::white);
        g.setFont (juce::FontOptions (26.0f, juce::Font::bold));
        g.drawFittedText (title, left.removeFromTop (64.0f).toNearestInt(), juce::Justification::topLeft, 2, 0.8f);
        g.setFont (juce::FontOptions (12.0f));
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.drawText (sub, left.removeFromTop (18.0f), juce::Justification::centredLeft, true);
        g.drawText (pedalLine, left.removeFromTop (18.0f), juce::Justification::centredLeft, true);
        if (proc.cabIsBypassedByCapture())
        {
            g.setColour (accentB.withAlpha (0.8f));
            g.drawText ("Cab is part of this capture: cab block bypassed", left.removeFromTop (18.0f), juce::Justification::centredLeft, true);
        }
        // tubes along the bottom of the name plate
        auto tubes = left.removeFromBottom (juce::jmin (70.0f, left.getHeight()));
        const int nT = 4; const float tw = tubes.getWidth() / 6.0f;
        for (int i = 0; i < nT; ++i)
        {
            auto t = juce::Rectangle<float> (tubes.getX() + tw * (float) i * 1.15f, tubes.getY(), tw * 0.8f, tubes.getHeight());
            const float glow = juce::jlimit (0.0f, 1.0f, 0.3f + 0.6f * heat + 0.04f * std::sin ((float) tick * 0.2f + (float) i));
            const auto c = juce::Point<float> (t.getCentreX(), t.getY() + t.getHeight() * 0.5f);
            juce::ColourGradient cg (juce::Colour (0xffffb35c).withAlpha (0.85f * glow), c.x, c.y, juce::Colour (0xffff6a1f).withAlpha (0.0f), c.x + t.getWidth(), c.y, true);
            g.setGradientFill (cg);
            g.fillEllipse (juce::Rectangle<float> (t.getWidth() * 1.8f, t.getHeight() * 0.9f).withCentre (c));
            juce::Path glass; glass.addRoundedRectangle (t.getX(), t.getY(), t.getWidth(), t.getHeight() - 8.0f, t.getWidth() * 0.5f, t.getWidth() * 0.5f, true, true, false, false);
            g.setColour (juce::Colours::white.withAlpha (0.22f));
            g.strokePath (glass, juce::PathStrokeType (1.0f));
            g.setColour (juce::Colour (0xff2a2622));
            g.fillRoundedRectangle (t.withTrimmedTop (t.getHeight() - 9.0f), 2.0f);
        }

        // scope
        g.setColour (juce::Colours::black.withAlpha (0.4f));
        g.fillRoundedRectangle (r, 10.0f);
        int start = 0;
        for (int i = dv::kScope - 1300; i > 1; --i) if (sOut[(size_t) i - 1] < 0.0f && sOut[(size_t) i] >= 0.0f) { start = i; break; }
        const int len = juce::jmin (dv::kScope - start, 1300);
        float pkI = 1.0e-4f, pkO = 1.0e-4f;
        for (int i = 0; i < dv::kScope; ++i) { pkI = juce::jmax (pkI, std::abs (sIn[(size_t) i])); pkO = juce::jmax (pkO, std::abs (sOut[(size_t) i])); }
        auto path = [&] (const std::array<float, dv::kScope>& s, float norm)
        {
            juce::Path p;
            for (int i = 0; i < len; ++i)
            {
                const float x = r.getX() + 8.0f + (r.getWidth() - 16.0f) * (float) i / (float) juce::jmax (1, len - 1);
                const float y = r.getCentreY() - juce::jlimit (-1.0f, 1.0f, s[(size_t) (start + i)] / norm) * r.getHeight() * 0.4f;
                if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
            }
            return p;
        };
        if (len > 32)
        {
            g.setColour (juce::Colours::white.withAlpha (0.25f));
            g.strokePath (path (sIn, pkI), juce::PathStrokeType (1.0f));
            auto o = path (sOut, pkO);
            g.setColour (accentA.withAlpha (0.25f));
            g.strokePath (o, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (juce::Colour (0xffffe2a6));
            g.strokePath (o, juce::PathStrokeType (1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (0.38f));
        g.drawText ("GUITAR IN", r.reduced (10.0f, 6.0f), juce::Justification::topLeft);
        g.setColour (accentA.withAlpha (0.8f));
        g.drawText ("AMP OUT", r.reduced (10.0f, 6.0f), juce::Justification::topRight);
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.drawText ("CPU " + juce::String (juce::roundToInt (cpu * 100.0f)) + " %", r.reduced (10.0f, 6.0f), juce::Justification::bottomRight);

        // meters
        auto meter = [&] (juce::Rectangle<float> mr, float lv, const char* label)
        {
            g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
            g.setColour (juce::Colours::white.withAlpha (0.4f));
            g.drawText (label, mr.removeFromBottom (14.0f), juce::Justification::centred);
            auto bar = mr.withSizeKeepingCentre (8.0f, mr.getHeight());
            g.setColour (juce::Colours::white.withAlpha (0.07f));
            g.fillRoundedRectangle (bar, 4.0f);
            const float t = juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (lv, -60.0f) + 60.0f) / 60.0f);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffff4a3a), bar.getX(), bar.getY(), accentB, bar.getX(), bar.getBottom(), false));
            g.fillRoundedRectangle (bar.withTrimmedTop (bar.getHeight() * (1.0f - t)), 4.0f);
            if (lv > 0.98f) { g.setColour (juce::Colour (0xffff4a3a)); g.fillEllipse (bar.getCentreX() - 4.0f, bar.getY() - 12.0f, 8.0f, 8.0f); }
        };
        meter (meters.removeFromLeft (meters.getWidth() * 0.5f), inLv, "IN");
        meter (meters, outLv, "OUT");
    }

private:
    void timerCallback() override
    {
        heat += (proc.uiHeat.load() - heat) * 0.2f;
        inLv = juce::jmax (proc.uiInPeak.load(), inLv * 0.88f);
        outLv = juce::jmax (proc.uiOutPeak.load(), outLv * 0.88f);
        cpu += (proc.uiCpu.load() - cpu) * 0.1f;
        for (int i = 0; i < dv::kScope; ++i) { sIn[(size_t) i] = proc.uiScopeIn[(size_t) i].load(); sOut[(size_t) i] = proc.uiScopeOut[(size_t) i].load(); }
        ++tick;
        repaint();
    }
    VelvetAmpAudioProcessor& proc;
    std::array<float, dv::kScope> sIn {}, sOut {};
    float heat = 0.0f, inLv = 0.0f, outLv = 0.0f, cpu = 0.0f;
    int tick = 0;
};

//==============================================================================
// Rig chain: blocks are tabs that pick which controls are shown below.
class ChainStrip : public juce::Component, private juce::Timer
{
public:
    std::function<void (int)> onSelect;
    explicit ChainStrip (VelvetAmpAudioProcessor& p) : proc (p) { setMouseCursor (juce::MouseCursor::PointingHandCursor); startTimerHz (15); }
    void setSelected (int i) { selected = i; repaint(); }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        const float gap = 18.0f, w = (r.getWidth() - gap * (float) (kN - 1)) / (float) kN;
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        for (int i = 0; i < kN; ++i)
        {
            auto c = juce::Rectangle<float> (r.getX() + (float) i * (w + gap), r.getY(), w, r.getHeight());
            const bool on = isOn (i), sel = i == selected;
            g.setColour (sel ? accentA.withAlpha (0.22f) : (on ? juce::Colours::white.withAlpha (0.06f) : juce::Colours::white.withAlpha (0.025f)));
            g.fillRoundedRectangle (c, 10.0f);
            g.setColour (sel ? accentA : (on ? accentA.withAlpha (0.45f) : juce::Colours::white.withAlpha (0.12f)));
            g.drawRoundedRectangle (c.reduced (0.5f), 10.0f, sel ? 1.8f : 1.0f);
            // status light
            g.setColour (on ? accentB : juce::Colours::white.withAlpha (0.15f));
            g.fillEllipse (c.getX() + 10.0f, c.getCentreY() - 4.0f, 8.0f, 8.0f);
            g.setColour (juce::Colours::white.withAlpha (on ? 0.95f : 0.4f));
            g.drawText (names[i], c.withTrimmedLeft (24.0f).withTrimmedRight (6.0f).withTrimmedBottom (c.getHeight() * 0.42f), juce::Justification::bottomLeft);
            g.setFont (juce::FontOptions (10.0f));
            g.setColour (juce::Colours::white.withAlpha (0.45f));
            g.drawText (detail (i), c.withTrimmedLeft (24.0f).withTrimmedRight (6.0f).withTrimmedTop (c.getHeight() * 0.56f), juce::Justification::topLeft, true);
            g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
            if (i < kN - 1)
            {
                const float ax = c.getRight() + 4.0f, ay = c.getCentreY();
                juce::Path a; a.startNewSubPath (ax, ay); a.lineTo (ax + gap - 8.0f, ay);
                a.startNewSubPath (ax + gap - 13.0f, ay - 4.0f); a.lineTo (ax + gap - 8.0f, ay); a.lineTo (ax + gap - 13.0f, ay + 4.0f);
                g.setColour (juce::Colours::white.withAlpha (0.28f));
                g.strokePath (a, juce::PathStrokeType (1.2f));
            }
        }
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const float gap = 18.0f, w = ((float) getWidth() - gap * (float) (kN - 1)) / (float) kN;
        const int i = juce::jlimit (0, kN - 1, (int) ((float) e.x / (w + gap)));
        selected = i; repaint();
        if (onSelect) onSelect (i);
    }
    static constexpr int kN = 7;

private:
    bool isOn (int i) const
    {
        switch (i)
        {
            case 1: return (int) proc.getParam ("pedal") != 0;
            case 3: return proc.getParam ("cabon") > 0.5f && ! proc.cabIsBypassedByCapture();
            case 4: return proc.getParam ("dlyon") > 0.5f;
            case 5: return proc.getParam ("revon") > 0.5f;
            default: return true;
        }
    }
    juce::String detail (int i) const
    {
        switch (i)
        {
            case 0: return proc.getParam ("gateon") > 0.5f ? "Gate on" : "Gate off";
            case 1: { const int p = (int) proc.getParam ("pedal"); return p == 4 ? proc.pedalSlot().getName() : VelvetAmpAudioProcessor::pedalNames[p]; }
            case 2: { const int a = (int) proc.getParam ("amp"); return a == 4 ? proc.ampSlot().getName() : "Velvet " + VelvetAmpAudioProcessor::ampNames[a]; }
            case 3: return proc.cabIsBypassedByCapture() ? juce::String ("In capture") : ((int) proc.getParam ("cab") == 4 ? proc.getUserIRName() : VelvetAmpAudioProcessor::cabNames[(int) proc.getParam ("cab")]);
            case 4: return VelvetAmpAudioProcessor::delayModes[(int) proc.getParam ("dlymode")];
            case 5: return VelvetAmpAudioProcessor::reverbModes[(int) proc.getParam ("revmode")];
            default: return juce::String (proc.getParam ("out"), 1) + " dB";
        }
    }
    void timerCallback() override { repaint(); }
    VelvetAmpAudioProcessor& proc;
    int selected = 2;
    const char* names[kN] = { "INPUT", "PEDAL", "AMP", "CABINET", "DELAY", "REVERB", "OUTPUT" };
};

//==============================================================================
class TunerView : public juce::Component, private juce::Timer
{
public:
    explicit TunerView (VelvetAmpAudioProcessor& p) : proc (p) { startTimerHz (20); }
    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (b, 10.0f);
        auto r = b.reduced (10.0f, 4.0f);
        auto noteR = r.removeFromLeft (56.0f);
        const bool has = hz > 0.0f;
        const bool inTune = has && std::abs (cents) < 3.0f;
        g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
        g.setColour (has ? (inTune ? accentB : juce::Colours::white) : juce::Colours::white.withAlpha (0.25f));
        g.drawText (has ? note : juce::String ("--"), noteR, juce::Justification::centred);
        // cents scale
        auto scale = r.reduced (6.0f, 0.0f);
        const float cy = scale.getCentreY();
        g.setColour (juce::Colours::white.withAlpha (0.15f));
        for (int c = -50; c <= 50; c += 10)
        {
            const float x = scale.getX() + scale.getWidth() * (float) (c + 50) / 100.0f;
            g.drawLine (x, cy - (c == 0 ? 9.0f : 4.0f), x, cy + (c == 0 ? 9.0f : 4.0f), c == 0 ? 1.6f : 1.0f);
        }
        if (has)
        {
            const float x = scale.getX() + scale.getWidth() * (juce::jlimit (-50.0f, 50.0f, shownCents) + 50.0f) / 100.0f;
            g.setColour (inTune ? accentB : accentA);
            g.fillRoundedRectangle (juce::Rectangle<float> (4.0f, 20.0f).withCentre ({ x, cy }), 2.0f);
        }
        g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.drawText ("TUNER", scale.removeFromBottom (10.0f), juce::Justification::centredRight);
    }
private:
    void timerCallback() override
    {
        float lv = 0.0f;
        const float f = proc.tuner.detect (lv);
        if (f > 0.0f) { hz = f; note = va::noteName (f, cents); shownCents += (cents - shownCents) * 0.4f; holdTicks = 10; }
        else if (--holdTicks <= 0) hz = 0.0f;
        repaint();
    }
    VelvetAmpAudioProcessor& proc;
    float hz = 0.0f, cents = 0.0f, shownCents = 0.0f; int holdTicks = 0;
    juce::String note;
};

} // namespace vav
