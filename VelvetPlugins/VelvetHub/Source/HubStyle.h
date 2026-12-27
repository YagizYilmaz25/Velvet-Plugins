#pragma once
// Velvet Hub – look: colours, type, easing, menu / scrollbar / text field styling.
// Everything here belongs to the hub alone. The plugins keep their own look (Shared/VelvetDesign.h).

#include "HubModel.h"
#include "HubAssets.h"
#include "../../Shared/VelvetDesign.h"

namespace hubui
{
inline juce::String tr (const char* utf8) { return juce::String::fromUTF8 (utf8); }

//==============================================================================
// Neutral, nearly black surfaces; warm white ink; one quiet gold. A product's own colour appears
// only as light in its mark and behind its picture, never as a filled area.
namespace col
{
    inline const juce::Colour bg        { 0xff09090b };
    inline const juce::Colour tile      { 0xff131316 };
    inline const juce::Colour raised    { 0xff1d1d21 };
    inline const juce::Colour ink       { 0xfff6f4f0 };
    inline const juce::Colour ink2      { 0xffa9a7ab };   // secondary text, 8:1 on bg
    inline const juce::Colour ink3      { 0xff85838a };   // tertiary text, 5:1 on bg
    inline const juce::Colour line      { 0x14ffffff };
    inline const juce::Colour gold      { 0xffecc06c };
    inline const juce::Colour bad       { 0xffff9384 };
}

//==============================================================================
struct DisplayFonts
{
    DisplayFonts()
    {
        semibold = juce::Typeface::createSystemTypefaceFor (HubAssets::InterDisplaySemiBold_ttf, (size_t) HubAssets::InterDisplaySemiBold_ttfSize);
        medium   = juce::Typeface::createSystemTypefaceFor (HubAssets::InterDisplayMedium_ttf, (size_t) HubAssets::InterDisplayMedium_ttfSize);
    }
    juce::Typeface::Ptr semibold, medium;
};

using Weight = velvet::design::Weight;

// Large type: Inter Display, tightened as it grows. px = real letter size (em).
inline juce::Font display (float px, bool semi = true)
{
    juce::SharedResourcePointer<DisplayFonts> f;
    return juce::Font (juce::FontOptions (semi ? f->semibold : f->medium).withPointHeight (px).withKerningFactor (px >= 40.0f ? -0.018f : -0.01f));
}
// Text sizes: Inter.
inline juce::Font inter (float px, Weight w = Weight::regular)
{
    juce::SharedResourcePointer<velvet::design::FontSet> f;
    return juce::Font (juce::FontOptions (f->get (w)).withPointHeight (px).withKerningFactor (px < 13.0f ? 0.004f : -0.004f));
}
inline float widthOf (const juce::Font& f, const juce::String& s) { return juce::GlyphArrangement::getStringWidth (f, s); }

// One line of text placed by its optical box, clipped with "…" when it does not fit.
inline void drawLine (juce::Graphics& g, const juce::String& s, const juce::Font& f, juce::Colour c, juce::Rectangle<float> r,
                      juce::Justification j = juce::Justification::centredLeft)
{
    g.setFont (f); g.setColour (c); g.drawText (s, r, j, true);
}

// A wrapped paragraph; returns its height. draw = false only measures.
inline float paragraph (juce::Graphics* g, const juce::String& s, const juce::Font& f, juce::Colour c, juce::Rectangle<float> r,
                        float lineGap = 1.45f, juce::Justification j = juce::Justification::topLeft, bool balanced = false)
{
    juce::AttributedString as;
    as.append (s, f, c);
    as.setJustification (j);
    as.setWordWrap (juce::AttributedString::byWord);
    as.setLineSpacing (juce::jmax (0.0f, f.getHeightInPoints() * lineGap - f.getHeight()));
    juce::TextLayout tl;
    if (balanced) tl.createLayoutWithBalancedLineLengths (as, r.getWidth()); else tl.createLayout (as, r.getWidth());
    if (g != nullptr) tl.draw (*g, r.withHeight (juce::jmax (r.getHeight(), tl.getHeight() + 4.0f)));
    return tl.getHeight();
}

//==============================================================================
inline float ease (float t)     { t = juce::jlimit (0.0f, 1.0f, t); return 1.0f - std::pow (1.0f - t, 4.0f); }          // quick start, long settle
inline float easeBoth (float t) { t = juce::jlimit (0.0f, 1.0f, t); return t < 0.5f ? 8.0f * t * t * t * t : 1.0f - std::pow (-2.0f * t + 2.0f, 4.0f) * 0.5f; }
inline float ramp (float t, float a, float b) { return juce::jlimit (0.0f, 1.0f, (t - a) / (b - a)); }
inline float mix (float a, float b, float t) { return a + (b - a) * t; }
inline juce::Rectangle<float> mix (juce::Rectangle<float> a, juce::Rectangle<float> b, float t)
{
    return { mix (a.getX(), b.getX(), t), mix (a.getY(), b.getY(), t), mix (a.getWidth(), b.getWidth(), t), mix (a.getHeight(), b.getHeight(), t) };
}

// People who switched animations off in the system settings get none here either.
inline bool reducedMotion()
{
   #if JUCE_WINDOWS
    BOOL on = TRUE;
    if (SystemParametersInfoW (SPI_GETCLIENTAREAANIMATION, 0, &on, 0) && ! on) return true;
   #endif
    static const bool env = juce::SystemStats::getEnvironmentVariable ("VELVET_HUB_NO_MOTION", {}) == "1";
    return env;
}

// Averages the source down to exactly w x h pixels (crisp product pictures at any window size).
// Every picture the hub keeps is made here. On Windows it lives in plain memory like the window itself:
// copying Direct2D pictures back costs time (idle CPU went from 0.8 to 0.3 %, memory from 74 to 68 MB).
inline juce::Image picture (juce::Image::PixelFormat format, int w, int h, bool clear)
{
   #if JUCE_WINDOWS
    return juce::Image (format, juce::jmax (1, w), juce::jmax (1, h), clear, juce::SoftwareImageType());
   #else
    return juce::Image (format, juce::jmax (1, w), juce::jmax (1, h), clear);
   #endif
}
#if JUCE_MAC
constexpr auto solidFormat = juce::Image::ARGB;   // Core Graphics is made for 32 bit pictures
#else
constexpr auto solidFormat = juce::Image::RGB;    // a plain copy when drawn
#endif
inline juce::Image shrink (const juce::Image& src, int w, int h)
{
    if (! src.isValid() || w <= 0 || h <= 0) return {};
    // Plain memory pictures all the way: macOS's own 24 bit ones came back with stray lines in them.
    const juce::SoftwareImageType plain;
    auto cur = plain.convert (src).convertedToFormat (juce::Image::RGB);
    while (cur.getWidth() >= w * 2 && cur.getHeight() >= h * 2)
    {
        juce::Image half (juce::Image::RGB, cur.getWidth() / 2, cur.getHeight() / 2, false, plain);
        const juce::Image::BitmapData a (cur, juce::Image::BitmapData::readOnly);
        juce::Image::BitmapData b (half, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < half.getHeight(); ++y)
            for (int x = 0; x < half.getWidth(); ++x)
            {
                const auto* p0 = a.getPixelPointer (x * 2, y * 2); const auto* p1 = a.getPixelPointer (x * 2, y * 2 + 1);
                auto* q = b.getPixelPointer (x, y);
                for (int c = 0; c < 3; ++c) q[c] = (juce::uint8) ((p0[c] + p0[c + a.pixelStride] + p1[c] + p1[c + a.pixelStride] + 2) / 4);
            }
        cur = half;
    }
    if (cur.getWidth() != w || cur.getHeight() != h) cur = cur.rescaled (w, h, juce::Graphics::highResamplingQuality);
    return cur.convertedToFormat (solidFormat);
}

// The real screen of a product (packed into the hub), or nothing for a product added after this hub build.
inline juce::Image productShot (const juce::String& id)
{
    int size = 0;
    if (auto* d = HubAssets::getNamedResource ((id + "_jpg").toRawUTF8(), size)) return juce::ImageCache::getFromMemory (d, size);
    return {};
}

inline juce::String shortName (const hub::Product& p) { return p.name.startsWith ("Velvet ") ? p.name.substring (7) : p.name; }
inline juce::String shortLine (const hub::Product& p)
{
    if (p.shortText.isNotEmpty()) return p.shortText;
    const auto s = p.tagline.upToFirstOccurrenceOf (":", false, false).upToFirstOccurrenceOf (". ", false, false).trim();
    return s.isEmpty() ? s : (s.endsWithChar ('.') ? s : s + ".");
}
inline juce::String sizeText (juce::int64 bytes) { return hub::formatSize (bytes).replaceCharacter ('.', ','); }
// "Velvet X 2.0.1: text" -> "text", first letter upper case
inline juce::String notesText (const hub::Product& p)
{
    auto n = p.notes.trim();
    const auto head = n.upToFirstOccurrenceOf (":", false, false);
    if (head.isNotEmpty() && head.length() < 90 && n.startsWith (p.name)) n = n.fromFirstOccurrenceOf (":", false, false).trim();
    return (n.startsWith ("i") ? tr ("İ") : n.substring (0, 1).toUpperCase()) + n.substring (1);
}

// The news in one complete, short sentence (the lists); the product page shows everything.
inline juce::String newsLine (const hub::Product& p)
{
    auto n = notesText (p);
    // a release that only changed a name: what the one before it brought is the news
    for (auto* mark : { "Önceki sürümün yenilikleri:", "Önceki sürümden:" })
        if (n.contains (tr (mark))) n = n.fromFirstOccurrenceOf (tr (mark), false, false).trim();
    if (n.startsWith ("Velvet ") && n.substring (0, 50).containsChar (':')) n = n.fromFirstOccurrenceOf (":", false, false).trim();
    // end at the last full stop, semicolon or comma outside brackets that still keeps it short
    int depth = 0, cut = -1, bracket = -1;
    for (int i = 0; i < n.length(); ++i)
    {
        const auto c = n[i]; if (c == '(' && depth == 0 && bracket < 0 && i > 8) bracket = i;
        depth += c == '(' ? 1 : c == ')' ? -1 : 0;
        const bool last = i + 1 >= n.length();
        if (depth == 0 && (last || n[i + 1] == ' ') && (c == '.' || c == ';' || c == ',' || last))
        {
            if (i > 92 && cut > 0) break;
            const bool stop = c == '.' || c == ';' || last;
            if (i > 92 && ! stop) break;
            cut = last && c != '.' ? i + 1 : i;
            if (stop && i > 34) break;
        }
        if (i > 92 && (cut > 0 || bracket > 0)) break;
    }
    if (cut < 0) cut = bracket;
    if (cut > 0) n = n.substring (0, cut);
    n = n.trim().trimCharactersAtEnd (".;,");
    if (n.isEmpty()) return shortLine (p);
    const auto first = n.substring (0, 1); return (first == "i" ? tr ("İ") : first == tr ("ı") ? juce::String ("I") : first.toUpperCase()) + n.substring (1) + ".";
}

//==============================================================================
// Menus, scrollbars, text field, tooltips.
struct HubLookAndFeel : velvet::design::LookAndFeel
{
    HubLookAndFeel()
    {
        velvet::design::Palette p;
        p.bgTop = p.bgBottom = col::bg; p.panel = col::raised; p.accent = col::ink; p.accent2 = col::gold;
        setPalette (p);
        setColour (juce::TextEditor::backgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
        setColour (juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::TextEditor::textColourId, col::ink);
        setColour (juce::TextEditor::highlightColourId, col::gold.withAlpha (0.32f));
        setColour (juce::TextEditor::highlightedTextColourId, col::ink);
        setColour (juce::CaretComponent::caretColourId, col::gold);
        setColour (juce::PopupMenu::backgroundColourId, col::raised.withAlpha (0.98f));   // not opaque, so its corners can be round
    }
    void fillTextEditorBackground (juce::Graphics&, int, int, juce::TextEditor&) override {}
    void drawTextEditorOutline (juce::Graphics&, int, int, juce::TextEditor&) override {}

    void drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int w, int h, bool vertical, int start, int size, bool over, bool down) override
    {
        if (! vertical || size <= 0) return;
        auto r = juce::Rectangle<int> (x, start, w, size).toFloat().reduced (over || down ? 2.0f : 3.0f, 3.0f);
        juce::ignoreUnused (y, h);
        g.setColour (juce::Colours::white.withAlpha (down ? 0.42f : over ? 0.32f : 0.16f));
        g.fillRoundedRectangle (r, r.getWidth() * 0.5f);
    }
    int getMinimumScrollbarThumbSize (juce::ScrollBar&) override { return 48; }

    int getPopupMenuBorderSize() override { return 7; }
    int getMenuWindowFlags() override { return 0; }
    void getIdealPopupMenuItemSize (const juce::String& t, bool sep, int, int& w, int& h) override
    {
        h = sep ? 13 : 34;
        w = sep ? 60 : juce::roundToInt (widthOf (inter (13.5f), t)) + 56;
    }
    void drawPopupMenuBackgroundWithOptions (juce::Graphics& g, int w, int h, const juce::PopupMenu::Options&) override
    {
        if (! juce::Desktop::canUseSemiTransparentWindows()) g.fillAll (col::bg);
        auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h);
        g.setColour (col::raised); g.fillRoundedRectangle (r, 13.0f);
        g.setColour (juce::Colours::white.withAlpha (0.10f)); g.drawRoundedRectangle (r.reduced (0.5f), 12.5f, 1.0f);
    }
    void drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area, bool sep, bool active, bool high, bool, bool, const juce::String& t,
                            const juce::String&, const juce::Drawable*, const juce::Colour*) override
    {
        auto r = area.toFloat();
        if (sep) { g.setColour (col::line); g.fillRect (r.withSizeKeepingCentre (r.getWidth() - 20.0f, 1.0f)); return; }
        if (high && active) { g.setColour (juce::Colours::white.withAlpha (0.10f)); g.fillRoundedRectangle (r.reduced (7.0f, 1.0f), 8.0f); }
        drawLine (g, t, inter (13.5f), active ? col::ink : col::ink3, r.reduced (20.0f, 0.0f));
    }

    juce::Rectangle<int> getTooltipBounds (const juce::String& t, juce::Point<int> pos, juce::Rectangle<int> parent) override
    {
        const auto w = juce::roundToInt (widthOf (inter (12.5f), t)) + 24, h = 30;
        return juce::Rectangle<int> (pos.x - w / 2, pos.y + 22, w, h).constrainedWithin (parent.reduced (6));
    }
    void drawTooltip (juce::Graphics& g, const juce::String& t, int w, int h) override
    {
        g.fillAll (col::raised);
        g.setColour (juce::Colours::white.withAlpha (0.10f)); g.drawRect (0, 0, w, h, 1);
        drawLine (g, t, inter (12.5f), col::ink, juce::Rectangle<float> (0, 0, (float) w, (float) h), juce::Justification::centred);
    }
};
} // namespace hubui
