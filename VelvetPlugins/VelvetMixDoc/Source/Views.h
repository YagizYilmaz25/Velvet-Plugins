#pragma once
// Velvet Mix Doktoru – look and widgets: score, numbers, spectrum / loudness / stereo plots, finding cards.

#include <juce_gui_extra/juce_gui_extra.h>
#include "Advice.h"

#define TR(s) juce::String::fromUTF8 (s)

namespace vmu
{
const juce::Colour bg (0xff0f1116), panel (0xff161a21), panel2 (0xff1c212a), line (0xff262c36), text (0xffe9e7ef), dim (0xff8d93a3),
                   accent (0xfff2b544), accent2 (0xff6fd0ff), good (0xff7ee2a8), warn (0xfff2b544), bad (0xffff6b6b), refCol (0xffb48cff);

inline juce::Colour sevColour (int s) { return s >= 2 ? bad : s == 1 ? warn : good; }
inline juce::String sevName (int s) { return s >= 2 ? TR ("Sorun") : s == 1 ? TR ("Bakılmalı") : TR ("İyi"); }
inline juce::String sevUpper (int s) { return s >= 2 ? TR ("SORUN") : s == 1 ? TR ("BAKILMALI") : TR ("İYİ"); }
inline juce::String U (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }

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
        setColour (juce::ResizableWindow::backgroundColourId, bg);
        setColour (juce::AlertWindow::backgroundColourId, panel2);
        setColour (juce::AlertWindow::textColourId, text);
        setColour (juce::ScrollBar::thumbColourId, line.brighter (0.3f));
        setColour (juce::ToggleButton::textColourId, text);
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
};

//==============================================================================
// Score ring, summary, category tiles and the key numbers.
class Overview : public juce::Component
{
public:
    void set (const vmd::Measurements* m, const vmd::Report* r, const vmd::Measurements* ref) { M = m; R = r; Ref = ref; repaint(); }
    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        g.setColour (panel); g.fillRoundedRectangle (b, 12.0f);
        auto a = b.reduced (18.0f, 14.0f);
        if (M == nullptr || R == nullptr || ! M->valid)
        {
            g.setColour (dim); g.setFont (juce::FontOptions (15.0f));
            g.drawFittedText (TR ("Şarkını sürükle ya da \"Şarkı aç\"a bas.\n\nİstersen beğendiğin bir şarkıyı \"Referans ekle\" ile yanına koy: kendi şarkını onunla karşılaştırırım."), a.toNearestInt(), juce::Justification::centred, 6);
            return;
        }
        // score ring
        auto top = a.removeFromTop (128.0f);
        auto ring = top.removeFromLeft (128.0f).reduced (6.0f);
        const float sc = R->score / 100.0f;
        const juce::Colour rc = R->score >= 80 ? good : R->score >= 55 ? warn : bad;
        juce::Path bgArc; bgArc.addCentredArc (ring.getCentreX(), ring.getCentreY(), ring.getWidth() * 0.5f - 6, ring.getHeight() * 0.5f - 6, 0, -2.4f, 2.4f, true);
        g.setColour (line); g.strokePath (bgArc, juce::PathStrokeType (9.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        juce::Path arc; arc.addCentredArc (ring.getCentreX(), ring.getCentreY(), ring.getWidth() * 0.5f - 6, ring.getHeight() * 0.5f - 6, 0, -2.4f, -2.4f + 4.8f * sc, true);
        g.setColour (rc); g.strokePath (arc, juce::PathStrokeType (9.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (text); g.setFont (juce::FontOptions (34.0f, juce::Font::bold));
        g.drawText (juce::String (R->score), ring.withTrimmedBottom (14), juce::Justification::centred);
        g.setColour (dim); g.setFont (juce::FontOptions (11.0f));
        g.drawText (TR ("puan"), ring.withTrimmedTop (44), juce::Justification::centred);
        top.removeFromLeft (14.0f);
        g.setColour (text); g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
        g.drawFittedText (R->looksLikeMix ? TR ("Mix (master öncesi) olarak değerlendirildi") : TR ("Bitmiş master olarak değerlendirildi"), top.removeFromTop (44).toNearestInt(), juce::Justification::bottomLeft, 2);
        g.setColour (dim); g.setFont (juce::FontOptions (13.5f));
        g.drawFittedText (U (R->summary), top.toNearestInt(), juce::Justification::topLeft, 4);
        a.removeFromTop (12.0f);
        // category tiles
        auto tiles = a.removeFromTop (54.0f);
        const float tw = tiles.getWidth() / 5.0f;
        for (int c = 0; c < 5; ++c)
        {
            auto t = tiles.withX (tiles.getX() + c * tw).withWidth (tw).reduced (3.0f, 0.0f);
            const int s = R->catSeverity[(size_t) c];
            g.setColour (sevColour (s).withAlpha (0.14f)); g.fillRoundedRectangle (t, 8.0f);
            g.setColour (sevColour (s)); g.fillRoundedRectangle (t.withHeight (3.0f), 1.5f);
            g.setColour (text); g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
            g.drawFittedText (U (vmd::catName ((vmd::Cat) c)), t.reduced (4, 4).withTrimmedBottom (18).toNearestInt(), juce::Justification::centred, 2);
            g.setColour (sevColour (s)); g.setFont (juce::FontOptions (11.5f));
            g.drawText (sevName (s), t.withTrimmedTop (32), juce::Justification::centred);
        }
        a.removeFromTop (14.0f);
        // numbers
        struct Num { juce::String name, val, refVal; };
        auto f1 = [] (double v) { return juce::String (v, 1); };
        std::vector<Num> nums {
            { TR ("Ses yüksekliği"), f1 (M->integratedLufs) + " LUFS", Ref ? f1 (Ref->integratedLufs) : juce::String() },
            { "True peak", f1 (M->truePeakDb) + " dBTP", Ref ? f1 (Ref->truePeakDb) : juce::String() },
            { TR ("Dinamik (PLR)"), f1 (M->plr) + " dB", Ref ? f1 (Ref->plr) : juce::String() },
            { TR ("Ses aralığı (LRA)"), f1 (M->lra) + " LU", Ref ? f1 (Ref->lra) : juce::String() },
            { TR ("Stereo korelasyon"), juce::String (M->correlation, 2), Ref ? juce::String (Ref->correlation, 2) : juce::String() },
            { TR ("Genişlik (yan kanal)"), f1 (std::max (-60.0, M->sideToMidDb)) + " dB", Ref ? f1 (std::max (-60.0, Ref->sideToMidDb)) : juce::String() },
            { "Spotify / YouTube", M->integratedLufs > -14 ? f1 (-(M->integratedLufs + 14)) + TR (" dB kısılır") : TR ("kısılmaz"), juce::String() },
            { "Tempo", juce::String (M->song.bpm, 0) + " BPM  |  " + juce::String ((int) M->song.sections.size()) + TR (" bölüm"), Ref ? juce::String (Ref->song.bpm, 0) : juce::String() },
        };
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        if (Ref) { g.setColour (refCol); g.drawText (TR ("REFERANS"), a.removeFromTop (16).withTrimmedLeft (a.getWidth() - 80), juce::Justification::centredRight); }
        const float rh = std::min (30.0f, a.getHeight() / (float) nums.size());
        for (auto& n : nums)
        {
            auto r = a.removeFromTop (rh);
            g.setColour (line); g.drawHorizontalLine ((int) r.getBottom(), r.getX(), r.getRight());
            g.setColour (dim); g.setFont (juce::FontOptions (13.0f));
            g.drawText (n.name, r, juce::Justification::centredLeft);
            g.setColour (text); g.setFont (juce::FontOptions (13.5f, juce::Font::bold));
            g.drawText (n.val, r.withTrimmedRight (Ref ? 86.0f : 0.0f), juce::Justification::centredRight);
            if (Ref && n.refVal.isNotEmpty()) { g.setColour (refCol); g.setFont (juce::FontOptions (13.0f)); g.drawText (n.refVal, r, juce::Justification::centredRight); }
        }
    }
private:
    const vmd::Measurements* M = nullptr; const vmd::Report* R = nullptr; const vmd::Measurements* Ref = nullptr;
};

//==============================================================================
class Plot : public juce::Component
{
public:
    enum Mode { Spectrum, Loudness, Stereo };
    std::function<void (double)> onSeek;
    void set (const vmd::Measurements* m, const vmd::Measurements* ref, int genreIndex, bool mix) { M = m; Ref = ref; genre = genreIndex; isMix = mix; repaint(); }
    void setMode (Mode m) { mode = m; repaint(); }
    Mode getMode() const { return mode; }
    void setMarker (float hz, float t) { markHz = hz; markT = t; repaint(); }
    void setPlayhead (double t) { if (std::abs (t - playhead) > 0.05) { playhead = t; if (mode == Loudness) repaint(); } }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        g.setColour (panel); g.fillRoundedRectangle (b, 12.0f);
        area = b.reduced (46.0f, 18.0f).withTrimmedBottom (14.0f).withTrimmedRight (-30.0f);
        if (M == nullptr || ! M->valid) return;
        if (mode == Spectrum) spectrum (g);
        else if (mode == Loudness) loudness (g);
        else stereo (g);
    }
    void mouseDown (const juce::MouseEvent& e) override { if (mode == Loudness && M && onSeek) onSeek (juce::jlimit (0.0, M->duration, (e.position.x - area.getX()) / area.getWidth() * M->duration)); }
    void mouseDrag (const juce::MouseEvent& e) override { mouseDown (e); }

private:
    float xHz (double hz) const { return area.getX() + (float) (std::log (hz / 20.0) / std::log (1000.0)) * area.getWidth(); }
    float yDb (double db, double lo, double hi) const { return area.getBottom() - (float) ((db - lo) / (hi - lo)) * area.getHeight(); }

    static std::vector<float> smooth (const std::vector<float>& v, int half)
    {
        std::vector<float> o (v.size());
        for (size_t i = 0; i < v.size(); ++i)
        {
            double s = 0; int c = 0;
            for (long k = (long) i - half; k <= (long) i + half; ++k) if (k >= 0 && k < (long) v.size()) { s += std::pow (10.0, v[(size_t) k] / 10.0); ++c; }
            o[i] = (float) (10.0 * std::log10 (s / c + 1e-20));
        }
        return o;
    }

    void spectrum (juce::Graphics& g)
    {
        const double lo = -36, hi = 16;
        g.setFont (juce::FontOptions (10.5f));
        for (double hz : { 20.0, 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0, 20000.0 })
        {
            const float x = xHz (hz);
            g.setColour (line); g.drawVerticalLine ((int) x, area.getY(), area.getBottom());
            g.setColour (dim); g.drawText (hz >= 1000 ? juce::String (hz / 1000, 0) + "k" : juce::String (hz, 0), juce::Rectangle<float> (x - 20, area.getBottom() + 2, 40, 12), juce::Justification::centred);
        }
        for (double d = -30; d <= 10; d += 10)
        {
            const float y = yDb (d, lo, hi);
            g.setColour (line.withAlpha (0.6f)); g.drawHorizontalLine ((int) y, area.getX(), area.getRight());
            g.setColour (dim); g.drawText (juce::String (d, 0), juce::Rectangle<float> (area.getX() - 40, y - 6, 34, 12), juce::Justification::centredRight);
        }
        // target band (octave targets, interpolated on a log axis)
        const auto& T = vmd::genreTargets()[(size_t) genre];
        juce::Path band; juce::Path upper, lower;
        std::vector<juce::Point<float>> up, dn;
        for (double hz = 22; hz <= 19000; hz *= 1.06)
        {
            const double o = std::log2 (hz / 31.5);
            const int i0 = juce::jlimit (0, 8, (int) std::floor (o)); const double f = juce::jlimit (0.0, 1.0, o - i0);
            const double v = T.octave[(size_t) i0] * (1 - f) + T.octave[(size_t) i0 + 1] * f;
            const double tol = (hz < 45 || hz > 11000) ? 4.5 : 3.0;
            up.push_back ({ xHz (hz), yDb (v + tol, lo, hi) }); dn.push_back ({ xHz (hz), yDb (v - tol, lo, hi) });
        }
        band.startNewSubPath (up[0]); for (auto& p : up) band.lineTo (p); for (auto it = dn.rbegin(); it != dn.rend(); ++it) band.lineTo (*it); band.closeSubPath();
        g.setColour (good.withAlpha (0.10f)); g.fillPath (band);
        g.setColour (good.withAlpha (0.35f)); g.strokePath (band, juce::PathStrokeType (1.0f));
        auto curve = [&] (const vmd::Measurements& m, juce::Colour c, float w)
        {
            auto s = smooth (m.fineDb, 3);
            juce::Path p; bool st = false;
            for (size_t i = 0; i < s.size(); ++i)
            {
                const float x = xHz (m.fineHz[i]), y = yDb (juce::jlimit (lo - 5, hi + 5, (double) s[i]), lo, hi);
                if (! st) { p.startNewSubPath (x, y); st = true; } else p.lineTo (x, y);
            }
            g.setColour (c); g.strokePath (p, juce::PathStrokeType (w, juce::PathStrokeType::curved));
        };
        if (Ref && Ref->valid) curve (*Ref, refCol.withAlpha (0.85f), 1.6f);
        curve (*M, accent2, 2.2f);
        if (markHz > 0) { const float x = xHz (markHz); g.setColour (accent.withAlpha (0.8f)); g.fillRect (x - 1.0f, area.getY(), 2.0f, area.getHeight()); }
        legend (g, { { TR ("Senin şarkın"), accent2 }, { TR ("Tür hedefi: ") + U (T.name), good }, { TR ("Referans"), Ref ? refCol : juce::Colours::transparentBlack } });
    }

    void loudness (juce::Graphics& g)
    {
        const double lo = -40, hi = -2;
        const double dur = M->duration;
        g.setFont (juce::FontOptions (10.5f));
        for (double d = -35; d <= -5; d += 5)
        {
            const float y = yDb (d, lo, hi);
            g.setColour (line.withAlpha (0.6f)); g.drawHorizontalLine ((int) y, area.getX(), area.getRight());
            g.setColour (dim); g.drawText (juce::String (d, 0), juce::Rectangle<float> (area.getX() - 40, y - 6, 34, 12), juce::Justification::centredRight);
        }
        for (double t = 0; t <= dur; t += 30)
        {
            const float x = area.getX() + (float) (t / dur) * area.getWidth();
            g.setColour (line); g.drawVerticalLine ((int) x, area.getY(), area.getBottom());
            g.setColour (dim); g.drawText (U (vmd::fmtTime (t)), juce::Rectangle<float> (x - 20, area.getBottom() + 2, 40, 12), juce::Justification::centred);
        }
        // sections
        const auto& A = M->song;
        for (auto& S : A.sections)
        {
            const float x0 = area.getX() + (float) (A.barStart (S.startBar) / dur) * area.getWidth();
            const float x1 = area.getX() + (float) (A.barStart (S.startBar + S.numBars) / dur) * area.getWidth();
            const juce::Colour c = S.label == "Chorus" ? accent : S.label == "Verse" ? accent2 : S.label == "Intro" || S.label == "Outro" ? dim : refCol;
            g.setColour (c.withAlpha (0.10f)); g.fillRect (juce::Rectangle<float> (x0, area.getY(), x1 - x0, area.getHeight()));
            g.setColour (c); g.fillRect (juce::Rectangle<float> (x0 + 1, area.getY(), x1 - x0 - 2, 3.0f));
            static const std::map<std::string, const char*> tr { { "Chorus", "Nakarat" }, { "Verse", "Kıta" }, { "Intro", "Giriş" }, { "Outro", "Bitiş" }, { "Bridge", "Köprü" }, { "PreChorus", "Ön nakarat" } };
            g.setColour (text.withAlpha (0.8f)); g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
            if (x1 - x0 > 40) g.drawText (TR (tr.count (S.label) ? tr.at (S.label) : S.label.c_str()), juce::Rectangle<float> (x0 + 4, area.getY() + 4, x1 - x0 - 6, 14), juce::Justification::left);
        }
        // targets
        const auto& T = vmd::genreTargets()[(size_t) genre];
        if (! isMix)
        {
            g.setColour (good.withAlpha (0.10f));
            g.fillRect (juce::Rectangle<float>::leftTopRightBottom (area.getX(), yDb (T.masterHi, lo, hi), area.getRight(), yDb (T.masterLo, lo, hi)));
        }
        const float y14 = yDb (-14, lo, hi);
        g.setColour (accent2.withAlpha (0.5f));
        const float dash[] = { 5, 4 };
        g.drawDashedLine (juce::Line<float> (area.getX(), y14, area.getRight(), y14), dash, 2, 1.0f);
        g.setColour (accent2.withAlpha (0.8f)); g.setFont (juce::FontOptions (10.5f));
        g.drawText ("Spotify -14", juce::Rectangle<float> (area.getRight() - 80, y14 - 14, 78, 12), juce::Justification::right);
        auto curve = [&] (const vmd::Measurements& m, juce::Colour c, float w)
        {
            juce::Path p; bool st = false;
            for (size_t i = 0; i < m.shortTerm.size(); ++i)
            {
                const double t = 3.0 + i * m.shortTermStep;   // window end
                if (t > dur) break;
                const float x = area.getX() + (float) (t / dur) * area.getWidth();
                const float y = yDb (juce::jlimit (lo, hi, (double) m.shortTerm[i]), lo, hi);
                if (! st) { p.startNewSubPath (x, y); st = true; } else p.lineTo (x, y);
            }
            g.setColour (c); g.strokePath (p, juce::PathStrokeType (w, juce::PathStrokeType::curved));
        };
        if (Ref && Ref->valid) curve (*Ref, refCol.withAlpha (0.6f), 1.4f);
        curve (*M, accent2, 2.2f);
        const float yi = yDb (M->integratedLufs, lo, hi);
        g.setColour (text.withAlpha (0.7f)); g.drawHorizontalLine ((int) yi, area.getX(), area.getRight());
        g.setColour (text); g.drawText (TR ("ortalama ") + juce::String (M->integratedLufs, 1), juce::Rectangle<float> (area.getX() + 6, yi - 14, 140, 12), juce::Justification::left);
        if (markT >= 0) { const float x = area.getX() + (float) (markT / dur) * area.getWidth(); g.setColour (accent.withAlpha (0.8f)); g.fillRect (x - 1.0f, area.getY(), 2.0f, area.getHeight()); }
        const float px = area.getX() + (float) (playhead / dur) * area.getWidth();
        g.setColour (juce::Colours::white.withAlpha (0.9f)); g.fillRect (px - 1.0f, area.getY(), 2.0f, area.getHeight());
        legend (g, { { TR ("Kısa süreli ses yüksekliği (LUFS)"), accent2 }, { isMix ? juce::String() : TR ("Tür hedefi"), isMix ? juce::Colours::transparentBlack : good }, { TR ("Referans"), Ref ? refCol : juce::Colours::transparentBlack } });
    }

    void stereo (juce::Graphics& g)
    {
        const auto& bs = M->bandStereo;
        if (bs.empty()) return;
        auto inner = area.withTrimmedTop (30.0f);
        auto top = inner.withHeight (inner.getHeight() * 0.48f);
        auto bottom = inner.withTrimmedTop (inner.getHeight() * 0.6f);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.setColour (dim); g.drawText (TR ("GENİŞLİK (yan kanal / orta, dB)"), top.withHeight (14).translated (0, -14), juce::Justification::left);
        g.drawText (TR ("KORELASYON (+1 mono uyumlu, 0 geniş, - faz sorunu)"), bottom.withHeight (14).translated (0, -16), juce::Justification::left);
        const float bw = area.getWidth() / (float) bs.size();
        for (size_t i = 0; i < bs.size(); ++i)
        {
            const float x = area.getX() + i * bw;
            // width bar: -30 dB .. 0 dB
            const float w = (float) juce::jlimit (0.0, 1.0, (bs[i].sideToMidDb + 30.0) / 30.0);
            auto bar = juce::Rectangle<float> (x + bw * 0.2f, top.getBottom() - top.getHeight() * w, bw * (Ref ? 0.3f : 0.6f), top.getHeight() * w);
            const bool lowBand = i < 3;
            g.setColour ((lowBand && bs[i].sideToMidDb > -8) ? bad : accent2); g.fillRoundedRectangle (bar, 3.0f);
            if (Ref && i < Ref->bandStereo.size())
            {
                const float wr = (float) juce::jlimit (0.0, 1.0, (Ref->bandStereo[i].sideToMidDb + 30.0) / 30.0);
                g.setColour (refCol); g.fillRoundedRectangle (juce::Rectangle<float> (x + bw * 0.52f, top.getBottom() - top.getHeight() * wr, bw * 0.3f, top.getHeight() * wr), 3.0f);
            }
            // correlation dot
            const float c = juce::jlimit (-1.0f, 1.0f, bs[i].corr);
            const float cy = bottom.getCentreY() - c * bottom.getHeight() * 0.5f;
            g.setColour (line); g.drawVerticalLine ((int) (x + bw * 0.5f), bottom.getY(), bottom.getBottom());
            g.setColour (c < 0 ? bad : c < 0.5f ? warn : good); g.fillEllipse (x + bw * 0.5f - 6, cy - 6, 12, 12);
            g.setColour (dim); g.setFont (juce::FontOptions (10.5f));
            const float hz = vmd::octaveCentres()[i];
            g.drawText (hz >= 1000 ? juce::String (hz / 1000, 0) + "k" : juce::String (hz, 0), juce::Rectangle<float> (x, area.getBottom() + 2, bw, 12), juce::Justification::centred);
        }
        g.setColour (line); g.drawHorizontalLine ((int) bottom.getCentreY(), area.getX(), area.getRight());
        legend (g, { { TR ("Senin şarkın"), accent2 }, { TR ("Referans"), Ref ? refCol : juce::Colours::transparentBlack }, { TR ("Bas yanlarda (sorun)"), bad } });
    }

    void legend (juce::Graphics& g, std::initializer_list<std::pair<juce::String, juce::Colour>> items)
    {
        float x = area.getX();
        g.setFont (juce::FontOptions (11.0f));
        for (auto& [name, c] : items)
        {
            if (c.isTransparent() || name.isEmpty()) continue;
            g.setColour (c); g.fillRoundedRectangle (x, 4.0f, 10.0f, 10.0f, 2.0f);
            g.setColour (dim); g.drawText (name, juce::Rectangle<float> (x + 14, 2, 300, 14), juce::Justification::left);
            x += 24 + g.getCurrentFont().getStringWidthFloat (name);
        }
    }

    const vmd::Measurements* M = nullptr; const vmd::Measurements* Ref = nullptr;
    int genre = 0; bool isMix = false;
    Mode mode = Spectrum;
    float markHz = 0, markT = -1;
    double playhead = 0;
    juce::Rectangle<float> area;
};

//==============================================================================
class FindingCard : public juce::Component
{
public:
    std::function<void()> onClick;
    vmd::Finding f;
    bool selected = false;
    explicit FindingCard (const vmd::Finding& fi) : f (fi) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }

    int heightFor (int w) const
    {
        juce::AttributedString a = build();
        juce::TextLayout tl; tl.createLayout (a, (float) w - 44.0f);
        return (int) std::ceil (tl.getHeight()) + 26;
    }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (0.0f, 3.0f);
        g.setColour (selected ? panel2.brighter (0.05f) : panel2); g.fillRoundedRectangle (r, 10.0f);
        if (selected) { g.setColour (accent.withAlpha (0.7f)); g.drawRoundedRectangle (r, 10.0f, 1.2f); }
        const auto c = sevColour (f.severity);
        g.setColour (c); g.fillRoundedRectangle (r.withWidth (4.0f).reduced (0.0f, 8.0f), 2.0f);
        juce::TextLayout tl; tl.createLayout (build(), r.getWidth() - 44.0f);
        tl.draw (g, r.reduced (24.0f, 10.0f).withTrimmedRight (-4.0f));
    }
    void mouseUp (const juce::MouseEvent&) override { if (onClick) onClick(); }

private:
    juce::AttributedString build() const
    {
        juce::AttributedString a;
        a.setWordWrap (juce::AttributedString::byWord);
        const auto c = sevColour (f.severity);
        a.append (sevUpper (f.severity) + "  |  " + U (vmd::catName (f.cat)) + "\n", juce::FontOptions (10.5f, juce::Font::bold), c);
        a.append (U (f.title) + "\n", juce::FontOptions (15.5f, juce::Font::bold), text);
        a.append (U (f.detail) + "\n", juce::FontOptions (13.0f), dim.brighter (0.25f));
        if (! f.fix.empty()) { a.append (TR ("Ne yapmalı: "), juce::FontOptions (13.0f, juce::Font::bold), accent); a.append (U (f.fix), juce::FontOptions (13.0f), text); }
        return a;
    }
};
} // namespace vmu
