#include "PluginEditor.h"

namespace
{
    void styleCaption (juce::Label& l, const juce::String& text)
    {
        l.setText (text, juce::dontSendNotification);
        l.setJustificationType (juce::Justification::centred);
        l.setFont (juce::FontOptions (11.5f, juce::Font::bold));
        l.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.55f));
    }

    void addDoubleClickDefault (juce::Slider& s, juce::RangedAudioParameter* p)
    {
        if (p != nullptr)
            s.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
    }
}

//==============================================================================
// BandChips
//==============================================================================
int BandChips::indexAt (float x) const
{
    return juce::jlimit (0, veq::kNumBands - 1, (int) (x / (float) juce::jmax (1, getWidth()) * (float) veq::kNumBands));
}

void BandChips::mouseDown (const juce::MouseEvent& e)
{
    if (onSelect) onSelect (indexAt (e.position.x));
}

void BandChips::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int b = indexAt (e.position.x);
    if (auto* p = proc.apvts.getParameter (VelvetEQAudioProcessor::bandId (b, "on")))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->getValue() > 0.5f ? 0.0f : 1.0f);
        p->endChangeGesture();
    }
}

void BandChips::timerCallback()
{
    bool changed = false;
    for (int b = 0; b < veq::kNumBands; ++b)
    {
        auto step = [&changed] (float& v, float target)
        {
            if (std::abs (v - target) > 0.002f) { v += (target - v) * 0.18f; changed = true; }
        };
        step (onAnim[(size_t) b],    proc.getBand (b).on ? 1.0f : 0.0f);
        step (selAnim[(size_t) b],   b == selected ? 1.0f : 0.0f);
        step (hoverAnim[(size_t) b], b == hover ? 1.0f : 0.0f);
    }
    if (changed) repaint();
}

void BandChips::paint (juce::Graphics& g)
{
    const float segW = (float) getWidth() / (float) veq::kNumBands;
    const float h = (float) getHeight();

    for (int b = 0; b < veq::kNumBands; ++b)
    {
        const auto col = velvet::ui::bandColour (b);
        const float on = onAnim[(size_t) b], sel = selAnim[(size_t) b], hov = hoverAnim[(size_t) b];

        auto cell = juce::Rectangle<float> ((float) b * segW, 0.0f, segW, h).reduced (5.0f, 3.0f);
        const float r = cell.getHeight() * 0.5f;

        if (sel > 0.01f)
        {
            g.setColour (col.withAlpha (0.25f * sel));
            g.fillRoundedRectangle (cell.expanded (2.0f * sel), r + 2.0f);
        }

        g.setColour (velvet::ui::panelDark.interpolatedWith (col.darker (0.65f), 0.3f + 0.7f * on));
        g.fillRoundedRectangle (cell, r);
        g.setColour (col.withAlpha (0.25f + 0.5f * on + 0.25f * sel + 0.1f * hov));
        g.drawRoundedRectangle (cell.reduced (0.5f), r, 1.0f + sel);

        // Status dot
        const auto dot = juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ cell.getX() + r + 2.0f, cell.getCentreY() });
        g.setColour (col.withAlpha (0.3f + 0.7f * on));
        g.fillEllipse (dot);

        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (0.45f + 0.35f * on + 0.2f * sel));
        g.drawText ("BAND " + juce::String (b + 1), cell.withTrimmedLeft (r + 6.0f), juce::Justification::centred);
    }
}

//==============================================================================
// BandPanel
//==============================================================================
BandPanel::BandPanel (VelvetEQAudioProcessor& p, int bandIndex)
    : proc (p), band (bandIndex), colour (velvet::ui::bandColour (bandIndex))
{
    auto id = [this] (const char* n) { return VelvetEQAudioProcessor::bandId (band, n); };

    power.setPowerColour (colour);
    addAndMakeVisible (power);
    powerAttachment = std::make_unique<APVTS::ButtonAttachment> (proc.apvts, id ("on"), power);

    typeControl  = std::make_unique<velvet::ui::SegmentedControl> (*proc.apvts.getParameter (id ("type")),
                       juce::StringArray { "Bell", "Lo Shelf", "Hi Shelf", "Lo Cut", "Hi Cut", "Notch", "Band" });
    slopeControl = std::make_unique<velvet::ui::SegmentedControl> (*proc.apvts.getParameter (id ("slope")),
                       juce::StringArray { "12", "24", "36", "48" });
    placeControl = std::make_unique<velvet::ui::SegmentedControl> (*proc.apvts.getParameter (id ("place")),
                       VelvetEQAudioProcessor::placementNames);

    for (auto* s : { typeControl.get(), slopeControl.get(), placeControl.get() })
    {
        s->setColours (colour, colour.brighter (0.4f));
        s->setFontSize (12.0f);
        addAndMakeVisible (*s);
    }

    struct K { velvet::ui::AnimatedKnob* knob; juce::Label* label; const char* param; const char* name; std::unique_ptr<APVTS::SliderAttachment>* att; };
    for (auto k : { K { &freqKnob, &freqLabel, "freq", "FREQUENCY", &freqAtt },
                    K { &gainKnob, &gainLabel, "gain", "GAIN", &gainAtt },
                    K { &qKnob,    &qLabel,    "q",    "Q", &qAtt } })
    {
        k.knob->setAccent (colour, colour.brighter (0.5f));
        styleCaption (*k.label, k.name);
        addAndMakeVisible (*k.knob);
        addAndMakeVisible (*k.label);
        *k.att = std::make_unique<APVTS::SliderAttachment> (proc.apvts, id (k.param), *k.knob);
        addDoubleClickDefault (*k.knob, proc.apvts.getParameter (id (k.param)));
    }
    gainKnob.getProperties().set ("bipolar", true);

    setAlpha (0.0f);
    startTimerHz (60);
}

void BandPanel::timerCallback()
{
    const auto bp = proc.getBand (band);

    fade += (1.0f - fade) * 0.2f;
    gainAlpha  += ((veq::hasGain (bp.type) ? 1.0f : 0.3f) - gainAlpha) * 0.2f;
    slopeAlpha += ((veq::isCut (bp.type)   ? 1.0f : 0.3f) - slopeAlpha) * 0.2f;

    setAlpha (fade);
    gainKnob.setAlpha (gainAlpha);
    gainLabel.setAlpha (gainAlpha);
    gainKnob.setEnabled (veq::hasGain (bp.type));
    slopeControl->setAlpha (slopeAlpha);
    slopeControl->setEnabled (veq::isCut (bp.type));

    repaint();
}

void BandPanel::paint (juce::Graphics& g)
{
    // Title
    g.setFont (juce::FontOptions (17.0f, juce::Font::bold));
    g.setColour (colour);
    g.drawText ("BAND " + juce::String (band + 1), juce::Rectangle<int> (48, 0, 100, 34), juce::Justification::centredLeft);

    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.setColour (juce::Colours::white.withAlpha (0.45f));
    g.drawText ("SLOPE (dB/oct)", slopeControl->getBounds().translated (0, -18).withHeight (16), juce::Justification::centredLeft);
    g.drawText ("STEREO PLACEMENT", placeControl->getBounds().translated (0, -18).withHeight (16), juce::Justification::centredLeft);
}

void BandPanel::resized()
{
    auto area = getLocalBounds();

    auto top = area.removeFromTop (34);
    power.setBounds (top.removeFromLeft (34));
    top.removeFromLeft (110);
    typeControl->setBounds (top.reduced (0, 2));

    area.removeFromTop (12);

    auto right = area.removeFromRight (250);
    right.removeFromTop (22);
    slopeControl->setBounds (right.removeFromTop (30));
    right.removeFromTop (30);
    placeControl->setBounds (right.removeFromTop (30));

    area.removeFromRight (16);
    const int kw = area.getWidth() / 3;
    for (auto [knob, label] : { std::pair<juce::Slider*, juce::Label*> { &freqKnob, &freqLabel },
                                std::pair<juce::Slider*, juce::Label*> { &gainKnob, &gainLabel },
                                std::pair<juce::Slider*, juce::Label*> { &qKnob,    &qLabel } })
    {
        auto cell = area.removeFromLeft (kw);
        label->setBounds (cell.removeFromTop (16));
        knob->setBounds (cell);
    }
}

//==============================================================================
// Editor
//==============================================================================
VelvetEQAudioProcessorEditor::VelvetEQAudioProcessorEditor (VelvetEQAudioProcessor& p)
    : AudioProcessorEditor (&p),
      processorRef (p),
      display (p),
      chips (p),
      analyzerControl (*p.apvts.getParameter ("analyzer"), juce::StringArray { "Off", "Pre", "Post", "Both" }),
      rangeControl    (*p.apvts.getParameter ("range"),    juce::StringArray { "6", "12", "24", "30" })
{
    setLookAndFeel (&lnf);

    addAndMakeVisible (display);
    addAndMakeVisible (chips);
    addAndMakeVisible (analyzerControl);
    addAndMakeVisible (rangeControl);

    display.onBandSelected = [this] (int b) { selectBand (b); };
    chips.onSelect         = [this] (int b) { selectBand (b); };

    // Start on the first active band, if any
    for (int b = 0; b < veq::kNumBands; ++b)
        if (processorRef.getBand (b).on) { selectedBand = b; break; }

    for (auto [knob, label, id, name, att] : {
             std::tuple<velvet::ui::AnimatedKnob*, juce::Label*, const char*, const char*, std::unique_ptr<APVTS::SliderAttachment>*>
                 { &outputKnob, &outputLabel, "output", "OUTPUT", &outputAtt },
             std::tuple<velvet::ui::AnimatedKnob*, juce::Label*, const char*, const char*, std::unique_ptr<APVTS::SliderAttachment>*>
                 { &scaleKnob, &scaleLabel, "scale", "GAIN SCALE", &scaleAtt } })
    {
        styleCaption (*label, name);
        addAndMakeVisible (*knob);
        addAndMakeVisible (*label);
        *att = std::make_unique<APVTS::SliderAttachment> (processorRef.apvts, id, *knob);
        addDoubleClickDefault (*knob, processorRef.apvts.getParameter (id));
    }
    outputKnob.getProperties().set ("bipolar", true);

    setSize (1060, 740);
    selectBand (selectedBand);
}

VelvetEQAudioProcessorEditor::~VelvetEQAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void VelvetEQAudioProcessorEditor::selectBand (int b)
{
    selectedBand = juce::jlimit (0, veq::kNumBands - 1, b);
    display.setSelectedBand (selectedBand);
    chips.setSelected (selectedBand);

    bandPanel = std::make_unique<BandPanel> (processorRef, selectedBand);
    addAndMakeVisible (*bandPanel);
    resized();
}

void VelvetEQAudioProcessorEditor::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();

    g.setGradientFill (juce::ColourGradient (velvet::ui::bgTop, 0.0f, 0.0f,
                                             velvet::ui::bgBottom, 0.0f, b.getHeight(), false));
    g.fillAll();
    g.setGradientFill (juce::ColourGradient (velvet::ui::accentA.withAlpha (0.13f), 0.0f, 0.0f,
                                             velvet::ui::accentA.withAlpha (0.0f), 460.0f, 0.0f, true));
    g.fillRect (b);
    g.setGradientFill (juce::ColourGradient (velvet::ui::accentB.withAlpha (0.07f), b.getRight(), b.getBottom(),
                                             velvet::ui::accentB.withAlpha (0.0f), b.getRight() - 520.0f, b.getBottom(), true));
    g.fillRect (b);

    juce::AttributedString title;
    title.append ("VELVET ", juce::FontOptions (26.0f, juce::Font::bold), velvet::ui::accentA);
    title.append ("EQ", juce::FontOptions (26.0f, juce::Font::plain), juce::Colours::white.withAlpha (0.85f));
    title.setJustification (juce::Justification::centredLeft);
    title.draw (g, juce::Rectangle<float> (24.0f, 8.0f, 300.0f, 44.0f));

    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.setColour (juce::Colours::white.withAlpha (0.45f));
    g.drawText ("ANALYZER", analyzerControl.getBounds().translated (-78, 0).withWidth (72), juce::Justification::centredRight);
    g.drawText ("RANGE dB", rangeControl.getBounds().translated (-78, 0).withWidth (72),    juce::Justification::centredRight);

    // Bottom panels
    auto drawPanel = [&g] (juce::Rectangle<int> r)
    {
        g.setColour (juce::Colours::white.withAlpha (0.025f));
        g.fillRoundedRectangle (r.toFloat(), 14.0f);
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.drawRoundedRectangle (r.toFloat(), 14.0f, 1.0f);
    };
    const int top = display.getBottom() + 12;
    drawPanel ({ 18, top, 742, getHeight() - top - 24 });
    drawPanel ({ 774, top, getWidth() - 774 - 18, getHeight() - top - 24 });

    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.drawText ("Double-click: add / remove band   |   Drag: freq & gain   |   Wheel: Q   |   Right-click: options   |   Shift: fine",
                juce::Rectangle<int> (0, getHeight() - 19, getWidth(), 14), juce::Justification::centred);
}

void VelvetEQAudioProcessorEditor::resized()
{
    auto area = getLocalBounds();

    auto header = area.removeFromTop (60).reduced (18, 14);
    rangeControl.setBounds (header.removeFromRight (200));
    header.removeFromRight (90);
    analyzerControl.setBounds (header.removeFromRight (260));

    area.removeFromTop (4);
    display.setBounds (area.removeFromTop (400).reduced (18, 0));

    const int top = display.getBottom() + 12;
    auto left = juce::Rectangle<int> (18, top, 742, getHeight() - top - 24).reduced (16, 12);
    chips.setBounds (left.removeFromTop (32));
    left.removeFromTop (14);
    if (bandPanel != nullptr)
        bandPanel->setBounds (left);

    auto right = juce::Rectangle<int> (774, top, getWidth() - 774 - 18, getHeight() - top - 24).reduced (14, 16);
    const int kw = right.getWidth() / 2;
    for (auto [knob, label] : { std::pair<juce::Slider*, juce::Label*> { &outputKnob, &outputLabel },
                                std::pair<juce::Slider*, juce::Label*> { &scaleKnob,  &scaleLabel } })
    {
        auto cell = right.removeFromLeft (kw).withSizeKeepingCentre (kw, juce::jmin (right.getHeight(), 170));
        label->setBounds (cell.removeFromTop (18));
        knob->setBounds (cell);
    }
}
