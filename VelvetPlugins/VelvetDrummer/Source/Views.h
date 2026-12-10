#pragma once
// Velvet Drummer – look and widgets: timeline (waveform, sections, drum lanes), knobs, buttons.

#include <juce_gui_extra/juce_gui_extra.h>
#include "DrumKit.h"

#define TR(s) juce::String::fromUTF8 (s)

namespace vdu
{
const juce::Colour bg (0xff0f1116), panel (0xff161a21), panel2 (0xff1c212a), line (0xff262c36), text (0xffe9e7ef), dim (0xff8d93a3),
                   accent (0xfff2b544), accent2 (0xff6fd0ff), good (0xff7ee2a8);

inline juce::Colour sectionColour (const std::string& label)
{
    if (label == "Chorus") return juce::Colour (0xfff2b544);
    if (label == "Verse") return juce::Colour (0xff6fd0ff);
    if (label == "PreChorus") return juce::Colour (0xffb48cff);
    if (label == "Bridge") return juce::Colour (0xffff7a8a);
    if (label == "Intro") return juce::Colour (0xff7ee2a8);
    if (label == "Outro") return juce::Colour (0xff9aa3b5);
    return juce::Colour (0xff9aa3b5);
}
inline juce::String sectionName (const std::string& label)
{
    if (label == "Chorus") return TR ("Nakarat");
    if (label == "Verse") return TR ("Kıta");
    if (label == "PreChorus") return TR ("Ön nakarat");
    if (label == "Bridge") return TR ("Köprü");
    if (label == "Intro") return TR ("Giriş");
    if (label == "Outro") return TR ("Bitiş");
    return label;
}
inline juce::String levelName (int l)
{
    static const char* n[] = { "Sessiz", "Hafif", "Orta", "Dolu" };
    return TR (n[juce::jlimit (0, 3, l)]);
}

//==============================================================================
class LnF : public juce::LookAndFeel_V4
{
public:
    LnF()
    {
        setColour (juce::PopupMenu::backgroundColourId, panel2);
        setColour (juce::PopupMenu::textColourId, text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, accent.withAlpha (0.25f));
        setColour (juce::PopupMenu::highlightedTextColourId, text);
        setColour (juce::PopupMenu::headerTextColourId, accent);
        setColour (juce::TextEditor::backgroundColourId, panel2);
        setColour (juce::TextEditor::textColourId, text);
        setColour (juce::TextEditor::outlineColourId, line);
        setColour (juce::TextEditor::focusedOutlineColourId, accent);
        setColour (juce::CaretComponent::caretColourId, accent);
        setColour (juce::Slider::textBoxTextColourId, text);
        setColour (juce::ResizableWindow::backgroundColourId, bg);
        setColour (juce::AlertWindow::backgroundColourId, panel2);
        setColour (juce::AlertWindow::textColourId, text);
    }
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s) override
    {
        const float d = (float) juce::jmin (w, h) - 8.0f;
        auto r = juce::Rectangle<float> (d, d).withCentre ({ x + w * 0.5f, y + h * 0.5f });
        const auto c = r.getCentre(); const float rad = d * 0.5f;
        juce::Path track; track.addCentredArc (c.x, c.y, rad - 3, rad - 3, 0, a0, a1, true);
        g.setColour (line); g.strokePath (track, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        const float ang = a0 + pos * (a1 - a0);
        juce::Path val; val.addCentredArc (c.x, c.y, rad - 3, rad - 3, 0, a0, ang, true);
        g.setColour (s.findColour (juce::Slider::rotarySliderFillColourId));
        g.strokePath (val, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (panel2); g.fillEllipse (r.reduced (8));
        g.setColour (text);
        g.drawLine (c.x + std::sin (ang) * (rad * 0.25f), c.y - std::cos (ang) * (rad * 0.25f), c.x + std::sin (ang) * (rad - 11), c.y - std::cos (ang) * (rad - 11), 2.2f);
    }
    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (1.0f);
        const bool on = b.getToggleState();
        const bool primary = b.getProperties()["primary"];
        juce::Colour fill = primary ? accent : (on ? accent.withAlpha (0.22f) : panel2);
        if (over) fill = fill.brighter (0.08f);
        if (down) fill = fill.darker (0.15f);
        if (! b.isEnabled()) fill = fill.withMultipliedAlpha (0.4f);
        g.setColour (fill); g.fillRoundedRectangle (r, 8.0f);
        g.setColour (on ? accent : line); g.drawRoundedRectangle (r, 8.0f, 1.0f);
    }
    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool) override
    {
        const bool primary = b.getProperties()["primary"];
        g.setColour ((primary ? juce::Colour (0xff111111) : (b.getToggleState() ? accent : text)).withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.45f));
        g.setFont (juce::FontOptions (13.5f, juce::Font::bold));
        g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (6, 2), juce::Justification::centred, 2);
    }
    void drawTickBox (juce::Graphics& g, juce::Component&, float x, float y, float w, float h, bool ticked, bool, bool, bool) override
    {
        auto r = juce::Rectangle<float> (x, y, w, h).reduced (1);
        g.setColour (ticked ? accent : panel2); g.fillRoundedRectangle (r, 4);
        g.setColour (ticked ? accent : line); g.drawRoundedRectangle (r, 4, 1);
        if (ticked) { juce::Path p; p.startNewSubPath (r.getX() + r.getWidth() * 0.22f, r.getCentreY()); p.lineTo (r.getX() + r.getWidth() * 0.42f, r.getBottom() - r.getHeight() * 0.25f); p.lineTo (r.getRight() - r.getWidth() * 0.2f, r.getY() + r.getHeight() * 0.25f);
                      g.setColour (juce::Colour (0xff111111)); g.strokePath (p, juce::PathStrokeType (2.2f)); }
    }
    juce::Font getPopupMenuFont() override { return juce::FontOptions (14.0f); }
};

//==============================================================================
struct Knob : juce::Component
{
    juce::Slider s { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox };
    juce::String name; std::function<juce::String (double)> fmt;
    Knob (const juce::String& n, double v, std::function<juce::String (double)> f = {}) : name (n), fmt (std::move (f))
    {
        s.setRange (0.0, 1.0, 0.001); s.setValue (v, juce::dontSendNotification);
        s.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        s.setColour (juce::Slider::rotarySliderFillColourId, accent);
        s.setDoubleClickReturnValue (true, v);
        s.onValueChange = [this] { repaint(); };
        addAndMakeVisible (s);
    }
    void resized() override { s.setBounds (getLocalBounds().withTrimmedTop (18).withTrimmedBottom (16)); }
    void paint (juce::Graphics& g) override
    {
        g.setColour (dim); g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
        g.drawText (name, getLocalBounds().removeFromTop (16), juce::Justification::centred);
        g.setColour (text); g.setFont (juce::FontOptions (12.0f));
        g.drawText (fmt ? fmt (s.getValue()) : juce::String (juce::roundToInt (s.getValue() * 100)) + " %", getLocalBounds().removeFromBottom (15), juce::Justification::centred);
    }
};

//==============================================================================
// Overview of the song: waveform, bar grid, sections (click to edit), drum lanes, playhead.
class Timeline : public juce::Component, public juce::SettableTooltipClient
{
public:
    std::function<void (double)> onSeek;
    std::function<void (int, juce::Point<int>)> onSectionClick;

    void setSong (std::vector<float> peaksIn, double lengthSec) { peaks = std::move (peaksIn); length = std::max (0.1, lengthSec); repaint(); }
    void setAnalysis (const vdr::Analysis* a) { A = a; repaint(); }
    void setNotes (std::shared_ptr<const std::vector<vdr::Note>> n) { notes = std::move (n); repaint(); }
    void setPlayhead (double t) { if (std::abs (t - playhead) > 0.004) { playhead = t; repaint(); } }
    void setView (double startSec, double spanSec) { viewStart = startSec; viewSpan = spanSec; repaint(); }
    double getViewStart() const { return viewStart; }
    double getViewSpan() const { return viewSpan > 0 ? viewSpan : length; }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        g.setColour (panel); g.fillRoundedRectangle (b, 12.0f);
        auto area = b.reduced (14.0f, 10.0f);
        auto secRow = area.removeFromTop (34.0f);
        area.removeFromTop (6.0f);
        auto wave = area.removeFromTop (area.getHeight() * 0.38f);
        area.removeFromTop (8.0f);
        auto lanes = area;
        laneArea = lanes; waveArea = wave; sectionArea = secRow;
        if (peaks.empty())
        {
            g.setColour (dim); g.setFont (juce::FontOptions (17.0f));
            g.drawFittedText (TR ("Şarkını buraya sürükle ya da yukarıdan \"Şarkı aç\"a bas.\nWAV, MP3, FLAC, AIFF, OGG"), getLocalBounds(), juce::Justification::centred, 3);
            return;
        }
        // bars
        if (A != nullptr)
        {
            for (int bar = 0; bar <= A->numBars; ++bar)
            {
                const float x = xOf (A->barStart (bar));
                if (x < area.getX() - 1 || x > area.getRight() + 1) continue;
                const bool four = bar % 4 == 0;
                g.setColour (line.withAlpha (four ? 0.9f : 0.45f));
                g.drawVerticalLine ((int) x, wave.getY(), lanes.getBottom());
                if (four && pxPerSec() * A->barLength() * 4 > 30)
                {
                    g.setColour (dim.withAlpha (0.8f)); g.setFont (juce::FontOptions (10.0f));
                    g.drawText (juce::String (bar + 1), juce::Rectangle<float> (x + 2, wave.getY(), 30, 12), juce::Justification::left);
                }
            }
            // sections
            for (size_t i = 0; i < A->sections.size(); ++i)
            {
                const auto& S = A->sections[i];
                const float x0 = juce::jmax (secRow.getX(), xOf (A->barStart (S.startBar))), x1 = juce::jmin (secRow.getRight(), xOf (A->barStart (S.startBar + S.numBars)));
                if (x1 <= x0) continue;
                auto r = juce::Rectangle<float> (x0 + 1, secRow.getY(), x1 - x0 - 2, secRow.getHeight());
                const auto c = sectionColour (S.label);
                g.setColour (c.withAlpha (0.18f + 0.06f * (float) S.intensity)); g.fillRoundedRectangle (r, 6.0f);
                g.setColour (c); g.fillRoundedRectangle (r.withHeight (3.0f), 1.5f);
                g.setColour (text); g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
                if (r.getWidth() > 40)
                {
                    g.drawText (sectionName (S.label), r.reduced (6, 0).withTrimmedTop (3).withHeight (17), juce::Justification::centredLeft);
                    g.setColour (dim); g.setFont (juce::FontOptions (10.5f));
                    g.drawText (levelName (S.intensity) + "  |  " + juce::String (S.numBars) + TR (" ölçü"), r.reduced (6, 0).withTrimmedTop (18), juce::Justification::centredLeft);
                }
            }
        }
        // waveform
        {
            g.setColour (accent2.withAlpha (0.55f));
            const int w = (int) wave.getWidth();
            for (int px = 0; px < w; ++px)
            {
                const double t0 = viewStart + (double) px / w * getViewSpan(), t1 = viewStart + (double) (px + 1) / w * getViewSpan();
                const int i0 = juce::jlimit (0, (int) peaks.size() - 1, (int) (t0 / length * peaks.size()));
                const int i1 = juce::jlimit (i0 + 1, (int) peaks.size(), (int) (t1 / length * peaks.size()) + 1);
                float m = 0; for (int i = i0; i < i1; ++i) m = std::max (m, peaks[(size_t) i]);
                const float hh = m * wave.getHeight() * 0.48f;
                g.fillRect (wave.getX() + px, wave.getCentreY() - hh, 1.0f, std::max (1.0f, hh * 2));
            }
        }
        // drum lanes
        static const char* laneNames[] = { "Zil", "Hi-hat", "Ride", "Tom", "Trampet", "Kick" };
        const int nl = 6;
        const float lh = lanes.getHeight() / nl;
        for (int l = 0; l < nl; ++l)
        {
            auto r = lanes.withY (lanes.getY() + l * lh).withHeight (lh);
            g.setColour (l % 2 ? panel : panel2.withAlpha (0.6f)); g.fillRect (r);
            g.setColour (dim); g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
            g.drawText (TR (laneNames[l]), r.withWidth (60).translated (4, 0), juce::Justification::centredLeft);
        }
        if (notes)
        {
            for (auto& n : *notes)
            {
                const int l = laneOf (n.pitch);
                if (l < 0) continue;
                const float x = xOf (n.time);
                if (x < lanes.getX() + 56 || x > lanes.getRight()) continue;
                const float a = 0.35f + 0.65f * n.vel / 127.0f;
                const juce::Colour c = l == 5 ? accent : l == 4 ? juce::Colour (0xffff7a8a) : l == 3 ? juce::Colour (0xffb48cff) : l == 0 ? juce::Colour (0xfff7e08a) : accent2;
                const float hh = lh * (0.3f + 0.5f * n.vel / 127.0f);
                g.setColour (c.withAlpha (a));
                g.fillRoundedRectangle (x - 1.0f, lanes.getY() + l * lh + (lh - hh) * 0.5f, std::max (2.0f, (float) (pxPerSec() * 0.03)), hh, 1.0f);
            }
        }
        // playhead
        const float px = xOf (playhead);
        if (px >= area.getX() && px <= area.getRight())
        {
            g.setColour (juce::Colours::white.withAlpha (0.9f));
            g.fillRect (px - 1.0f, secRow.getY(), 2.0f, lanes.getBottom() - secRow.getY());
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (A != nullptr && sectionArea.contains (e.position))
        {
            const double t = tOf (e.position.x);
            for (size_t i = 0; i < A->sections.size(); ++i)
            {
                const auto& S = A->sections[i];
                if (t >= A->barStart (S.startBar) && t < A->barStart (S.startBar + S.numBars)) { if (onSectionClick) onSectionClick ((int) i, e.getScreenPosition()); return; }
            }
        }
        if (! peaks.empty() && onSeek) onSeek (juce::jlimit (0.0, length, tOf (e.position.x)));
    }
    void mouseDrag (const juce::MouseEvent& e) override { if (! sectionArea.contains (e.mouseDownPosition) && ! peaks.empty() && onSeek) onSeek (juce::jlimit (0.0, length, tOf (e.position.x))); }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (peaks.empty()) return;
        const double span = getViewSpan();
        if (e.mods.isCtrlDown() || e.mods.isCommandDown() || std::abs (w.deltaY) > std::abs (w.deltaX) * 1.5)
        {
            // zoom around the mouse
            const double at = tOf (e.position.x);
            const double ns = juce::jlimit (4.0, length, span * (w.deltaY > 0 ? 0.8 : 1.25));
            viewStart = juce::jlimit (0.0, std::max (0.0, length - ns), at - (at - viewStart) * ns / span);
            viewSpan = ns;
        }
        else viewStart = juce::jlimit (0.0, std::max (0.0, length - span), viewStart - w.deltaX * span * 0.5);
        repaint();
    }

    void followPlayhead (double t)
    {
        const double span = getViewSpan();
        if (span >= length - 0.01) return;
        if (t > viewStart + span * 0.85 || t < viewStart) { viewStart = juce::jlimit (0.0, length - span, t - span * 0.15); repaint(); }
    }

private:
    static int laneOf (int p)
    {
        switch (p)
        {
            case vdr::Crash: case vdr::Crash2: case vdr::China: return 0;
            case vdr::HatClosed: case vdr::HatOpen: case vdr::HatPedal: case vdr::Shaker: return 1;
            case vdr::Ride: case vdr::RideBell: case vdr::Cowbell: return 2;
            case vdr::TomHigh: case vdr::TomMid: case vdr::TomLow: case vdr::TomFloor: return 3;
            case vdr::Snare: case vdr::SideStick: case vdr::Clap: return 4;
            case vdr::Kick: return 5;
            default: return -1;
        }
    }
    double pxPerSec() const { return (laneArea.getWidth() > 0 ? laneArea.getWidth() : (float) getWidth()) / getViewSpan(); }
    float xOf (double t) const { auto a = laneArea.getWidth() > 0 ? laneArea : getLocalBounds().toFloat(); return a.getX() + (float) ((t - viewStart) / getViewSpan() * a.getWidth()); }
    double tOf (float x) const { auto a = laneArea.getWidth() > 0 ? laneArea : getLocalBounds().toFloat(); return viewStart + (x - a.getX()) / a.getWidth() * getViewSpan(); }

    std::vector<float> peaks;
    double length = 1, playhead = 0, viewStart = 0, viewSpan = 0;
    const vdr::Analysis* A = nullptr;
    std::shared_ptr<const std::vector<vdr::Note>> notes;
    juce::Rectangle<float> laneArea, waveArea, sectionArea;
};

//==============================================================================
// Drag the MIDI straight into the DAW.
class DragMidi : public juce::Component
{
public:
    std::function<juce::File()> makeFile;
    bool enabledFlag = false;
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (1);
        g.setColour (enabledFlag ? accent.withAlpha (hover ? 0.3f : 0.18f) : panel2); g.fillRoundedRectangle (r, 10);
        g.setColour (enabledFlag ? accent : line);
        const float dash[] = { 6.0f, 4.0f };
        juce::Path p; p.addRoundedRectangle (r, 10);
        juce::PathStrokeType (1.5f).createDashedStroke (p, p, dash, 2);
        g.fillPath (p);
        g.setColour (enabledFlag ? text : dim); g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        g.drawFittedText (TR ("MIDI'yi FL Studio'ya sürükle"), getLocalBounds().reduced (8), juce::Justification::centred, 2);
    }
    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! enabledFlag || dragging || e.getDistanceFromDragStart() < 6 || ! makeFile) return;
        auto f = makeFile();
        if (! f.existsAsFile()) return;
        dragging = true;
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this, [this] { dragging = false; });
    }
    void mouseUp (const juce::MouseEvent&) override { dragging = false; }
private:
    bool hover = false, dragging = false;
};
} // namespace vdu
