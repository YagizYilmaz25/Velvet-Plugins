#pragma once

// Shared helpers for Velvet effect plugins: parameter ranges, factory presets, preset bar.

#include <juce_audio_processors/juce_audio_processors.h>
#include "UI.h"

namespace velvet
{

inline juce::NormalisableRange<float> logRange (float lo, float hi)
{
    return { lo, hi,
             [] (float s, float e, float x) { return s * std::pow (e / s, x); },
             [] (float s, float e, float v) { return std::log (v / s) / std::log (e / s); },
             [] (float s, float e, float v) { return juce::jlimit (s, e, v); } };
}

inline juce::String hzText (float hz)
{
    return hz >= 1000.0f ? juce::String (hz / 1000.0f, 2) + " kHz" : juce::String (juce::roundToInt (hz)) + " Hz";
}

struct FactoryPreset
{
    const char* name;
    std::vector<std::pair<const char*, float>> values;   // plain units; choices by index
};

// Resets every parameter to its default, then applies the preset's values.
inline void applyFactoryPreset (juce::AudioProcessor& proc, juce::AudioProcessorValueTreeState& apvts, const FactoryPreset& preset)
{
    for (auto* p : proc.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            rp->setValueNotifyingHost (rp->getDefaultValue());
    for (const auto& [id, value] : preset.values)
        if (auto* rp = apvts.getParameter (id))
            rp->setValueNotifyingHost (rp->convertTo0to1 (value));
}

//==============================================================================
template <typename Processor>
class PresetBar : public juce::Component, private juce::Timer
{
public:
    explicit PresetBar (Processor& p) : proc (p) { setMouseCursor (juce::MouseCursor::PointingHandCursor); startTimerHz (15); }
    ~PresetBar() override { stopTimer(); }

    void paint (juce::Graphics& g) override
    {
        using namespace velvet::ui;
        const auto b = getLocalBounds().toFloat().reduced (1.0f);
        const float r = b.getHeight() * 0.5f;
        g.setColour (panelDark);
        g.fillRoundedRectangle (b, r);
        g.setColour (accentA.withAlpha (0.25f + 0.25f * hoverAmt));
        g.drawRoundedRectangle (b, r, 1.0f);

        auto arrow = [&] (juce::Rectangle<float> a, bool isLeft, bool hot)
        {
            juce::Path t;
            const auto c = a.getCentre();
            if (isLeft) t.addTriangle (c.x + 4, c.y - 6, c.x + 4, c.y + 6, c.x - 4, c.y);
            else        t.addTriangle (c.x - 4, c.y - 6, c.x - 4, c.y + 6, c.x + 4, c.y);
            g.setColour ((hot ? accentB : juce::Colours::white).withAlpha (hot ? 1.0f : 0.6f));
            g.fillPath (t);
        };
        arrow (arrowArea (true), true, hoverZone == 0);
        arrow (arrowArea (false), false, hoverZone == 2);

        g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (0.9f));
        g.drawText (proc.getProgramName (proc.getCurrentProgram()), b.reduced (36.0f, 0.0f), juce::Justification::centred);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int n = proc.getNumPrograms(), cur = proc.getCurrentProgram();
        if (arrowArea (true).contains (e.position))       proc.setCurrentProgram ((cur - 1 + n) % n);
        else if (arrowArea (false).contains (e.position)) proc.setCurrentProgram ((cur + 1) % n);
        else
        {
            juce::PopupMenu menu;
            menu.addSectionHeader ("PRESETS");
            for (int i = 0; i < n; ++i) menu.addItem (i + 1, proc.getProgramName (i), true, i == cur);
            juce::Component::SafePointer<PresetBar> safe (this);
            menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe] (int res)
            {
                if (safe != nullptr && res > 0) safe->proc.setCurrentProgram (res - 1);
            });
        }
        repaint();
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const int z = arrowArea (true).contains (e.position) ? 0 : (arrowArea (false).contains (e.position) ? 2 : 1);
        if (z != hoverZone) { hoverZone = z; repaint(); }
    }
    void mouseEnter (const juce::MouseEvent&) override { hovering = true; }
    void mouseExit (const juce::MouseEvent&) override  { hovering = false; hoverZone = 1; repaint(); }

private:
    juce::Rectangle<float> arrowArea (bool left) const
    {
        const auto b = getLocalBounds().toFloat();
        return left ? b.withWidth (34.0f) : b.withLeft (b.getRight() - 34.0f);
    }
    void timerCallback() override { hoverAmt += ((hovering ? 1.0f : 0.0f) - hoverAmt) * 0.3f; repaint(); }

    Processor& proc;
    float hoverAmt = 0.0f;
    bool hovering = false;
    int hoverZone = 1;
};

//==============================================================================
// Knob + caption, with an animated alpha for "inactive" dimming.
struct LabeledKnob
{
    velvet::ui::AnimatedKnob slider;
    juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    float alpha = 1.0f;

    void init (juce::Component& parent, juce::AudioProcessorValueTreeState& apvts, const char* id, const char* name)
    {
        label.setText (name, juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centred);
        label.setFont (juce::FontOptions (10.5f, juce::Font::bold));
        label.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.55f));
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 18);
        parent.addAndMakeVisible (slider);
        parent.addAndMakeVisible (label);
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, id, slider);
        if (auto* param = apvts.getParameter (id))
            slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    }

    void setBounds (juce::Rectangle<int> cell)
    {
        label.setBounds (cell.removeFromTop (16));
        slider.setBounds (cell.withSizeKeepingCentre (juce::jmin (cell.getWidth(), 112), cell.getHeight()));
    }

    void setVisible (bool v) { slider.setVisible (v); label.setVisible (v); }

    void dim (bool active)
    {
        alpha += ((active ? 1.0f : 0.3f) - alpha) * 0.3f;
        slider.setAlpha (alpha); label.setAlpha (alpha);
    }
};

inline void placeRow (juce::Rectangle<int> r, std::initializer_list<LabeledKnob*> ks)
{
    const int kw = r.getWidth() / (int) ks.size();
    for (auto* k : ks) k->setBounds (r.removeFromLeft (kw));
}

inline void paintBackground (juce::Graphics& g, juce::Rectangle<float> b, const juce::String& word)
{
    using namespace velvet::ui;
    g.setGradientFill (juce::ColourGradient (velvet::ui::bgTop, 0.0f, 0.0f, velvet::ui::bgBottom, 0.0f, b.getHeight(), false));
    g.fillAll();
    g.setGradientFill (juce::ColourGradient (accentA.withAlpha (0.13f), 0.0f, 0.0f, accentA.withAlpha (0.0f), 480.0f, 0.0f, true));
    g.fillRect (b);
    g.setGradientFill (juce::ColourGradient (accentB.withAlpha (0.08f), b.getRight(), b.getBottom(), accentB.withAlpha (0.0f), b.getRight() - 560.0f, b.getBottom(), true));
    g.fillRect (b);

    juce::AttributedString title;
    title.append ("VELVET ", juce::FontOptions (26.0f, juce::Font::bold), accentA);
    title.append (word, juce::FontOptions (26.0f, juce::Font::plain), juce::Colours::white.withAlpha (0.85f));
    title.setJustification (juce::Justification::centredLeft);
    title.draw (g, juce::Rectangle<float> (24.0f, 8.0f, 380.0f, 44.0f));
}

inline void paintGroup (juce::Graphics& g, juce::Rectangle<int> bounds, const juce::String& title)
{
    using namespace velvet::ui;
    const auto r = bounds.toFloat();
    g.setColour (juce::Colours::white.withAlpha (0.025f));
    g.fillRoundedRectangle (r, 12.0f);
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    g.drawRoundedRectangle (r, 12.0f, 1.0f);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.setColour (accentA.withAlpha (0.8f));
    g.drawText (title, r.withHeight (22.0f).translated (12.0f, 4.0f), juce::Justification::centredLeft);
}

// Splits a row into groups proportional to their knob counts.
inline std::vector<juce::Rectangle<int>> splitGroups (juce::Rectangle<int> row, std::initializer_list<int> units, int gap = 10)
{
    int total = 0; for (int u : units) total += u;
    const float unit = (float) (row.getWidth() - gap * ((int) units.size() - 1)) / (float) total;
    std::vector<juce::Rectangle<int>> out;
    int i = 0;
    for (int u : units)
    {
        out.push_back (i == (int) units.size() - 1 ? row : row.removeFromLeft (juce::roundToInt (unit * (float) u)));
        row.removeFromLeft (gap);
        ++i;
    }
    return out;
}

} // namespace velvet
