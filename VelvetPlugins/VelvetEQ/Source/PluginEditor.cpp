#include "PluginEditor.h"

namespace
{
    void styleCaption (juce::Label& l, const juce::String& text)
    {
        l.setText (text, juce::dontSendNotification);
        l.setJustificationType (juce::Justification::centred);
        l.setFont (velvet::design::captionFont (11.0f));
        l.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.55f));
        l.setInterceptsMouseClicks (false, false);
    }

    void addDoubleClickDefault (juce::Slider& s, juce::RangedAudioParameter* p)
    {
        if (p != nullptr)
            s.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
    }

    juce::String tr (const char* utf8) { return juce::String::fromUTF8 (utf8); }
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
            if (std::abs (v - target) > 0.002f) { v += (target - v) * 0.3f; changed = true; }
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

        const auto dot = juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ cell.getX() + r + 2.0f, cell.getCentreY() });
        g.setColour (col.withAlpha (0.3f + 0.7f * on));
        g.fillEllipse (dot);

        const auto bp = proc.getBand (b);
        g.setFont (velvet::design::font (12.0f, velvet::design::Weight::bold));
        g.setColour (juce::Colours::white.withAlpha (0.45f + 0.35f * on + 0.2f * sel));
        g.drawText (juce::String ("BAND ") + juce::String (b + 1) + (bp.dynOn && veq::canBeDynamic (bp.type) ? " D" : ""),
                    cell.withTrimmedLeft (r + 6.0f), juce::Justification::centred);
    }
}

//==============================================================================
// BandPanel
//==============================================================================
BandPanel::BandPanel (VelvetEQAudioProcessor& p, int bandIndex)
    : proc (p), band (bandIndex), colour (velvet::ui::bandColour (bandIndex)), solo (p, bandIndex, velvet::ui::bandColour (bandIndex))
{
    auto id = [this] (const char* n) { return VelvetEQAudioProcessor::bandId (band, n); };

    power.setPowerColour (colour);
    power.setTooltip (tr ("Bandı aç / kapat (tık yapmadan geçer)."));
    addAndMakeVisible (power);
    powerAttachment = std::make_unique<APVTS::ButtonAttachment> (proc.apvts, id ("on"), power);

    dynPower.setPowerColour (colour);
    dynPower.setTooltip (tr ("Dinamik bant: bölge yükselince kazanç RANGE kadar kendiliğinden değişir (ör. sadece sert anlarda 3 kHz'i kıs)."));
    addAndMakeVisible (dynPower);
    dynAttachment = std::make_unique<APVTS::ButtonAttachment> (proc.apvts, id ("dyn"), dynPower);

    typeControl  = std::make_unique<velvet::ui::SegmentedControl> (*proc.apvts.getParameter (id ("type")),
                       juce::StringArray { "Bell", "Lo Shelf", "Hi Shelf", "Lo Cut", "Hi Cut", "Notch", "Band", "Tilt" });
    std::vector<int> order (std::begin (VelvetEQAudioProcessor::slopeDisplayOrder), std::end (VelvetEQAudioProcessor::slopeDisplayOrder));
    juce::StringArray slopeLabels;
    for (int s : order) slopeLabels.add (juce::String (veq::slopeDbPerOct (s)));
    slopeControl = std::make_unique<velvet::ui::MappedSegmented> (*proc.apvts.getParameter (id ("slope")), slopeLabels, order);
    placeControl = std::make_unique<velvet::ui::SegmentedControl> (*proc.apvts.getParameter (id ("place")),
                       VelvetEQAudioProcessor::placementNames);

    for (auto* s : { typeControl.get(), placeControl.get() })
    {
        s->setColours (colour, colour.brighter (0.4f));
        s->setFontSize (12.0f);
        addAndMakeVisible (*s);
    }
    slopeControl->setColours (colour, colour.brighter (0.4f));
    addAndMakeVisible (*slopeControl);
    addAndMakeVisible (solo);

    struct K { velvet::ui::AnimatedKnob* knob; juce::Label* label; const char* param; const char* name; std::unique_ptr<APVTS::SliderAttachment>* att; const char* tip; };
    for (auto k : { K { &freqKnob,  &freqLabel,  "freq",  "FREQUENCY", &freqAtt,  "Bandın frekansı. Sola: daha bas, sağa: daha tiz bölge." },
                    K { &gainKnob,  &gainLabel,  "gain",  "GAIN",      &gainAtt,  "Yükselt (+) ya da kıs (-). Küçük hareketler (1-3 dB) en doğal sonucu verir." },
                    K { &qKnob,     &qLabel,     "q",     "Q",         &qAtt,     "Genişlik. Düşük Q: geniş, müzikal; yüksek Q: dar, cerrahi (çınlama avı)." },
                    K { &thrKnob,   &thrLabel,   "thr",   "THRESHOLD", &thrAtt,   "Dinamik bant bu seviyenin üstünde çalışır. Aşağı çektikçe daha sık devreye girer." },
                    K { &rangeKnob, &rangeLabel, "range", "RANGE",     &rangeAtt, "Bölge yükselince kazanç en fazla bu kadar değişir. Eksi: bastırır (de-esser gibi), artı: açar." },
                    K { &atkKnob,   &atkLabel,   "atk",   "ATTACK",    &atkAtt,   "Dinamik bandın tepkisi. Kısa: anlık sertlikleri yakalar, uzun: vuruşları geçirir." },
                    K { &relKnob,   &relLabel,   "rel",   "RELEASE",   &relAtt,   "Bant ne kadar sürede normale döner. Uzun: daha yumuşak, kısa: daha hızlı nefes alır." } })
    {
        k.knob->setAccent (colour, colour.brighter (0.5f));
        k.knob->setTooltip (tr (k.tip));
        styleCaption (*k.label, k.name);
        addAndMakeVisible (*k.knob);
        addAndMakeVisible (*k.label);
        *k.att = std::make_unique<APVTS::SliderAttachment> (proc.apvts, id (k.param), *k.knob);
        addDoubleClickDefault (*k.knob, proc.apvts.getParameter (id (k.param)));
    }
    gainKnob.getProperties().set ("bipolar", true);
    rangeKnob.getProperties().set ("bipolar", true);
    typeControl->setTooltip (tr ("Filtre tipi: Bell (çan), raf (shelf), kesici (cut), notch, bant geçiren ve Tilt (tüm sesi tiz ya da basa eğer)."));
    slopeControl->setTooltip (tr ("Kesicinin dikliği (dB/oktav). 6: çok yumuşak, 96: duvar gibi."));
    placeControl->setTooltip (tr ("Stereo: iki kanal birlikte. Mid: sadece ortadaki ses (vokal, bas). Side: sadece kenarlar (genişlik)."));

    setAlpha (0.0f);
    startTimerHz (30);
}

void BandPanel::timerCallback()
{
    const auto bp = proc.getBand (band);

    fade += (1.0f - fade) * 0.35f;
    gainAlpha  += ((veq::hasGain (bp.type) ? 1.0f : 0.3f) - gainAlpha) * 0.35f;
    slopeAlpha += ((veq::isCut (bp.type)   ? 1.0f : 0.3f) - slopeAlpha) * 0.35f;
    qAlpha     += ((veq::isFirstOrder (bp.type, bp.slope) ? 0.3f : 1.0f) - qAlpha) * 0.35f;
    const bool dynPossible = veq::canBeDynamic (bp.type);
    dynAlpha   += (((dynPossible && bp.dynOn) ? 1.0f : (dynPossible ? 0.45f : 0.2f)) - dynAlpha) * 0.35f;
    dynMeter   += (proc.dynamicDb[(size_t) band].load() - dynMeter) * 0.5f;

    setAlpha (fade);
    gainKnob.setAlpha (gainAlpha);
    gainLabel.setAlpha (gainAlpha);
    gainKnob.setEnabled (veq::hasGain (bp.type));
    qKnob.setAlpha (qAlpha);
    slopeControl->setAlpha (slopeAlpha);
    slopeControl->setEnabled (veq::isCut (bp.type));
    dynPower.setEnabled (dynPossible);
    for (juce::Component* c : { (juce::Component*) &thrKnob, (juce::Component*) &rangeKnob, (juce::Component*) &atkKnob, (juce::Component*) &relKnob,
                                (juce::Component*) &thrLabel, (juce::Component*) &rangeLabel, (juce::Component*) &atkLabel, (juce::Component*) &relLabel })
        c->setAlpha (dynAlpha);

    repaint();
}

void BandPanel::paint (juce::Graphics& g)
{
    g.setFont (velvet::design::font (17.0f, velvet::design::Weight::bold));
    g.setColour (colour);
    g.drawText ("BAND " + juce::String (band + 1), juce::Rectangle<int> (48, 0, 100, 34), juce::Justification::centredLeft);

    g.setFont (velvet::design::captionFont (10.5f));
    g.setColour (velvet::design::ink::muted());
    g.drawText ("SLOPE (dB/oct)", slopeControl->getBounds().translated (0, -18).withHeight (16), juce::Justification::centredLeft);
    g.drawText ("STEREO PLACEMENT", placeControl->getBounds().translated (0, -18).withHeight (16), juce::Justification::centredLeft);

    // dynamic section header + live meter
    const auto dynRow = dynPower.getBounds();
    g.setFont (velvet::design::captionFont (11.0f));
    g.setColour (colour.withAlpha (0.35f + 0.65f * dynAlpha));
    g.drawText ("DYNAMIC", juce::Rectangle<int> (dynRow.getRight() + 8, dynRow.getY(), 90, dynRow.getHeight()), juce::Justification::centredLeft);

    auto meter = juce::Rectangle<float> ((float) dynRow.getX(), (float) dynRow.getBottom() + 10.0f, 120.0f, 8.0f);
    g.setColour (juce::Colours::black.withAlpha (0.4f));
    g.fillRoundedRectangle (meter, 4.0f);
    const float range = juce::jmax (1.0f, std::abs (proc.getParam (VelvetEQAudioProcessor::bandId (band, "range"))));
    const float frac = juce::jlimit (0.0f, 1.0f, std::abs (dynMeter) / range);
    const float mid = meter.getCentreX();
    g.setColour (colour.withAlpha (0.9f));
    if (dynMeter < 0.0f) g.fillRoundedRectangle (meter.withLeft (mid - frac * meter.getWidth() * 0.5f).withRight (mid), 4.0f);
    else                 g.fillRoundedRectangle (meter.withLeft (mid).withWidth (frac * meter.getWidth() * 0.5f), 4.0f);
    g.setColour (juce::Colours::white.withAlpha (0.3f));
    g.fillRect (juce::Rectangle<float> (mid - 0.5f, meter.getY() - 2.0f, 1.0f, meter.getHeight() + 4.0f));
    g.setFont (velvet::design::font (11.0f, velvet::design::Weight::semibold));
    g.setColour (juce::Colours::white.withAlpha (0.7f * dynAlpha));
    g.drawText ((dynMeter > 0.05f ? "+" : "") + juce::String (dynMeter, 1) + " dB", meter.translated (0.0f, 12.0f).withHeight (14.0f).toNearestInt(),
                juce::Justification::centred);
}

void BandPanel::resized()
{
    auto area = getLocalBounds();

    auto top = area.removeFromTop (34);
    power.setBounds (top.removeFromLeft (34));
    top.removeFromLeft (110);
    solo.setBounds (top.removeFromRight (70).reduced (0, 4));
    top.removeFromRight (12);
    typeControl->setBounds (top.reduced (0, 2));

    area.removeFromTop (12);

    // static row
    auto row1 = area.removeFromTop (150);
    auto right = row1.removeFromRight (250);
    right.removeFromTop (22);
    slopeControl->setBounds (right.removeFromTop (30));
    right.removeFromTop (30);
    placeControl->setBounds (right.removeFromTop (30));

    row1.removeFromRight (16);
    const int kw = row1.getWidth() / 3;
    for (auto [knob, label] : { std::pair<juce::Slider*, juce::Label*> { &freqKnob, &freqLabel },
                                std::pair<juce::Slider*, juce::Label*> { &gainKnob, &gainLabel },
                                std::pair<juce::Slider*, juce::Label*> { &qKnob,    &qLabel } })
    {
        auto cell = row1.removeFromLeft (kw);
        label->setBounds (cell.removeFromTop (16));
        knob->setBounds (cell);
    }

    // dynamic row
    area.removeFromTop (10);
    auto row2 = area;
    auto left = row2.removeFromLeft (150);
    dynPower.setBounds (left.removeFromTop (34).removeFromLeft (34).translated (0, 14));
    const int dw = row2.getWidth() / 4;
    for (auto [knob, label] : { std::pair<juce::Slider*, juce::Label*> { &thrKnob,   &thrLabel },
                                std::pair<juce::Slider*, juce::Label*> { &rangeKnob, &rangeLabel },
                                std::pair<juce::Slider*, juce::Label*> { &atkKnob,   &atkLabel },
                                std::pair<juce::Slider*, juce::Label*> { &relKnob,   &relLabel } })
    {
        auto cell = row2.removeFromLeft (dw);
        label->setBounds (cell.removeFromTop (16));
        knob->setBounds (cell);
    }
}

//==============================================================================
// EqPanel
//==============================================================================
EqPanel::EqPanel (VelvetEQAudioProcessor& p, velvet::ui::VelvetLookAndFeel& l)
    : lnf (l),
      processorRef (p),
      display (p),
      chips (p),
      analyzerControl (*p.apvts.getParameter ("analyzer"), juce::StringArray { "Off", "Pre", "Post", "Both" }),
      rangeControl    (*p.apvts.getParameter ("range"),    juce::StringArray { "6", "12", "24", "30" })
{
    addAndMakeVisible (display);
    addAndMakeVisible (chips);
    addAndMakeVisible (analyzerControl);
    addAndMakeVisible (rangeControl);
    analyzerControl.setTooltip (tr ("Canlı spektrum: EQ'dan önceki (Pre), sonraki (Post) ses ya da ikisi."));
    rangeControl.setTooltip (tr ("Grafiğin dikey ölçeği (dB). Küçük hareketleri görmek için 6 ya da 12."));

    display.onBandSelected = [this] (int b) { selectBand (b); };
    chips.onSelect         = [this] (int b) { selectBand (b); };

    for (int b = 0; b < veq::kNumBands; ++b)
        if (processorRef.getBand (b).on) { selectedBand = b; break; }

    for (auto [knob, label, id, name, att, tip] : {
             std::tuple<velvet::ui::AnimatedKnob*, juce::Label*, const char*, const char*, std::unique_ptr<APVTS::SliderAttachment>*, const char*>
                 { &outputKnob, &outputLabel, "output", "OUTPUT", &outputAtt, "Çıkış seviyesi. EQ'lu ve EQ'suz hali aynı yükseklikte karşılaştırmak için kullan." },
             std::tuple<velvet::ui::AnimatedKnob*, juce::Label*, const char*, const char*, std::unique_ptr<APVTS::SliderAttachment>*, const char*>
                 { &scaleKnob, &scaleLabel, "scale", "GAIN SCALE", &scaleAtt, "Bütün bantların kazancını birlikte büyütür ya da küçültür. %50: etkinin yarısı, %0: düz." } })
    {
        styleCaption (*label, name);
        knob->setTooltip (tr (tip));
        addAndMakeVisible (*knob);
        addAndMakeVisible (*label);
        *att = std::make_unique<APVTS::SliderAttachment> (processorRef.apvts, id, *knob);
        addDoubleClickDefault (*knob, processorRef.apvts.getParameter (id));
    }
    outputKnob.getProperties().set ("bipolar", true);

    naturalButton.setTooltip (tr ("Natural: 10 kHz üstü bantlar analog EQ gibi doğru şekilde kalır (dijital 'sıkışma' yok). Kapalı: 1.x'teki klasik eğri."));
    autoGainButton.setTooltip (tr ("Auto Gain: EQ ses yüksekliğini değiştirdiyse çıkışı telafi eder; böylece 'daha yüksek = daha iyi' yanılgısı olmadan karşılaştırırsın."));
    addAndMakeVisible (naturalButton);
    addAndMakeVisible (autoGainButton);
    naturalAtt  = std::make_unique<APVTS::ButtonAttachment> (processorRef.apvts, "natural",  naturalButton);
    autoGainAtt = std::make_unique<APVTS::ButtonAttachment> (processorRef.apvts, "autogain", autoGainButton);

    for (auto* b : { &undoButton, &redoButton })
    {
        b->setColour (juce::TextButton::buttonColourId, juce::Colours::black.withAlpha (0.3f));
        b->setColour (juce::TextButton::textColourOffId, juce::Colours::white.withAlpha (0.7f));
        addAndMakeVisible (*b);
    }
    undoButton.onClick = [this] { processorRef.undo.undo(); };
    redoButton.onClick = [this] { processorRef.undo.redo(); };
    undoButton.setTooltip (tr ("Son değişikliği geri al."));
    redoButton.setTooltip (tr ("Geri alınanı yeniden yap."));

    setSize (kWidth, kHeight);
    selectBand (selectedBand);
}

void EqPanel::selectBand (int b)
{
    selectedBand = juce::jlimit (0, veq::kNumBands - 1, b);
    display.setSelectedBand (selectedBand);
    chips.setSelected (selectedBand);

    bandPanel = std::make_unique<BandPanel> (processorRef, selectedBand);
    addAndMakeVisible (*bandPanel);
    resized();
}

void EqPanel::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();

    velvet::design::paintBackdrop (g, b, lnf.palette());
    velvet::design::paintWordmark (g, juce::Rectangle<float> (24.0f, 8.0f, 300.0f, 44.0f), "CONTOUR", lnf.palette());

    g.setFont (velvet::design::captionFont (10.5f));
    g.setColour (velvet::design::ink::muted());
    g.drawText ("ANALYZER", analyzerControl.getBounds().translated (-78, 0).withWidth (72), juce::Justification::centredRight);
    g.drawText ("RANGE dB", rangeControl.getBounds().translated (-78, 0).withWidth (72),    juce::Justification::centredRight);

    auto drawPanel = [&g, this] (juce::Rectangle<int> r)
    {
        velvet::design::paintPanel (g, r.toFloat(), lnf.palette(), 14.0f);
    };
    const int top = display.getBottom() + 12;
    drawPanel ({ 18, top, 742, getHeight() - top - 24 });
    drawPanel ({ 774, top, getWidth() - 774 - 18, getHeight() - top - 24 });

    // captions next to the switches on the right panel
    g.setFont (velvet::design::captionFont (11.0f));
    g.setColour (juce::Colours::white.withAlpha (0.72f));
    g.drawText ("NATURAL", naturalButton.getBounds().translated (40, 0).withWidth (110), juce::Justification::centredLeft);
    g.drawText ("AUTO GAIN", autoGainButton.getBounds().translated (40, 0).withWidth (110), juce::Justification::centredLeft);
    const float ag = processorRef.autoGainApplied.load();
    if (processorRef.getParam ("autogain") > 0.5f)
    {
        g.setColour (velvet::design::ink::muted());
        g.drawText ((ag > 0.05f ? "+" : "") + juce::String (ag, 1) + " dB", autoGainButton.getBounds().translated (150, 0).withWidth (70),
                    juce::Justification::centredLeft);
    }

    g.setFont (velvet::design::captionFont (10.5f));
    g.setColour (velvet::design::ink::muted());
    g.drawText ("Double-click: add / remove band   |   Drag: freq & gain   |   Wheel: Q   |   Right-click: options   |   Shift: fine",
                juce::Rectangle<int> (0, getHeight() - 19, getWidth(), 14), juce::Justification::centred);
}

void EqPanel::resized()
{
    auto area = getLocalBounds();

    auto header = area.removeFromTop (60).reduced (18, 14);
    rangeControl.setBounds (header.removeFromRight (200));
    header.removeFromRight (90);
    analyzerControl.setBounds (header.removeFromRight (260));
    header.removeFromLeft (190);   // wordmark
    undoButton.setBounds (header.removeFromLeft (58).reduced (0, 2));
    header.removeFromLeft (6);
    redoButton.setBounds (header.removeFromLeft (58).reduced (0, 2));

    area.removeFromTop (4);
    display.setBounds (area.removeFromTop (400).reduced (18, 0));

    const int top = display.getBottom() + 12;
    auto left = juce::Rectangle<int> (18, top, 742, getHeight() - top - 24).reduced (16, 12);
    chips.setBounds (left.removeFromTop (32));
    left.removeFromTop (14);
    if (bandPanel != nullptr)
        bandPanel->setBounds (left);

    auto right = juce::Rectangle<int> (774, top, getWidth() - 774 - 18, getHeight() - top - 24).reduced (14, 16);
    auto knobs = right.removeFromTop (200);
    const int kw = knobs.getWidth() / 2;
    for (auto [knob, label] : { std::pair<juce::Slider*, juce::Label*> { &outputKnob, &outputLabel },
                                std::pair<juce::Slider*, juce::Label*> { &scaleKnob,  &scaleLabel } })
    {
        auto cell = knobs.removeFromLeft (kw).withSizeKeepingCentre (kw, juce::jmin (knobs.getHeight(), 170));
        label->setBounds (cell.removeFromTop (18));
        knob->setBounds (cell);
    }
    right.removeFromTop (16);
    naturalButton.setBounds (right.removeFromTop (34).withWidth (34).translated (14, 0));
    right.removeFromTop (14);
    autoGainButton.setBounds (right.removeFromTop (34).withWidth (34).translated (14, 0));
}

//==============================================================================
// Editor: scales the panel (55 % .. 160 %), keeps the aspect ratio, remembers the size
//==============================================================================
VelvetEQAudioProcessorEditor::VelvetEQAudioProcessorEditor (VelvetEQAudioProcessor& p)
    : AudioProcessorEditor (&p), processorRef (p), panel (p, lnf)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (panel);

    float scale = p.editorScale;
    if (scale <= 0.0f)
    {
        scale = 1.0f;
        if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        {
            const auto user = d->userArea;
            scale = juce::jmin (1.0f, (float) (user.getHeight() - 120) / (float) EqPanel::kHeight,
                                      (float) (user.getWidth() - 80) / (float) EqPanel::kWidth);
        }
        scale = juce::jlimit (0.6f, 1.0f, scale);
    }

    setResizable (true, true);
    setResizeLimits (juce::roundToInt (EqPanel::kWidth * 0.55f), juce::roundToInt (EqPanel::kHeight * 0.55f),
                     juce::roundToInt (EqPanel::kWidth * 1.6f),  juce::roundToInt (EqPanel::kHeight * 1.6f));
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) EqPanel::kWidth / (double) EqPanel::kHeight);
    setSize (juce::roundToInt (EqPanel::kWidth * scale), juce::roundToInt (EqPanel::kHeight * scale));
}

VelvetEQAudioProcessorEditor::~VelvetEQAudioProcessorEditor()
{
    processorRef.soloBand.store (-1);
    setLookAndFeel (nullptr);
}

void VelvetEQAudioProcessorEditor::resized()
{
    const float scale = (float) getWidth() / (float) EqPanel::kWidth;
    panel.setBounds (0, 0, EqPanel::kWidth, EqPanel::kHeight);
    panel.setTransform (juce::AffineTransform::scale (scale));
    processorRef.editorScale = scale;
}
