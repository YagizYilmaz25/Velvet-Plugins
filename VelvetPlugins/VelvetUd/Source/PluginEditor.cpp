#include "PluginEditor.h"

VelvetUdAudioProcessorEditor::VelvetUdAudioProcessorEditor (VelvetUdAudioProcessor& p)
    : AudioProcessorEditor (&p),
      processorRef (p),
      makamSelector (*p.apvts.getParameter ("makam"), VelvetUdAudioProcessor::makamNames(), 6),
      kararSelector (*p.apvts.getParameter ("karar"), VelvetUdAudioProcessor::kararNames, 6),
      stringsView (p),
      keyboard (p),
      modeControl (*p.apvts.getParameter ("mode"), juce::StringArray { "Poly", "Legato", "Mono" })
{
    setLookAndFeel (&lnf);

    addAndMakeVisible (makamSelector);
    addAndMakeVisible (kararSelector);
    addAndMakeVisible (stringsView);
    addAndMakeVisible (keyboard);

    // Knobs, grouped
    Group risha { T ("MIZRAP"), {}, {}, 0 };
    risha.knobs = { &addKnob ("hardness", T ("SERTLİK"), " %"),
                    &addKnob ("pickpos",  T ("VURUŞ YERİ"), " %"),
                    &addKnob ("velsens",  T ("HASSASİYET"), " %"),
                    &addKnob ("humanize", T ("DOĞALLIK"), " %") };

    Group string { T ("TEL"), {}, {}, 0 };
    string.knobs = { &addKnob ("decay",   T ("ÇINLAMA"), " s"),
                     &addKnob ("finger",  T ("PARMAK"), " %"),
                     &addKnob ("damping", T ("SÖNÜM"), " %"),
                     &addKnob ("detune",  T ("ÇİFT TEL"), " c"),
                     &addKnob ("release", T ("BIRAKMA"), " s") };

    Group body { T ("GÖVDE & ODA"), {}, {}, 0 };
    body.knobs = { &addKnob ("body",  T ("GÖVDE"), " %"),
                   &addKnob ("symp",  T ("REZONANS"), " %"),
                   &addKnob ("room",  T ("ODA"), " %"),
                   &addKnob ("width", T ("GENİŞLİK"), " %") };

    Group play { T ("ÇALIM"), {}, {}, 190 };
    play.knobs = { &addKnob ("tremrate", T ("TREMOLO HIZI"), " Hz"),
                   &addKnob ("glide",    T ("KAYDIRMA"), " ms"),
                   &addKnob ("bend",     T ("BEND"), " st") };

    Group vib { T ("VİBRATO"), {}, {}, 0 };
    vib.knobs = { &addKnob ("vibdepth", T ("DERİNLİK"), " c"),
                  &addKnob ("vibrate",  T ("HIZ"), " Hz") };

    Group tune { T ("AKORT"), {}, {}, 0 };
    auto& transposeKnob = addKnob ("transpose", T ("TRANSPOZE"), " st");
    auto& fineKnob      = addKnob ("fine",      T ("İNCE AKORT"), " c");
    tune.knobs = { &transposeKnob, &fineKnob };
    transposeKnob.slider.getProperties().set ("bipolar", true);
    fineKnob.slider.getProperties().set ("bipolar", true);

    Group out { T ("ÇIKIŞ"), {}, {}, 0 };
    out.knobs = { &addKnob ("compress", T ("KOMPRESÖR"), " %"),
                  &addKnob ("volume",   T ("SES"), " dB") };

    groups = { risha, string, body, play, vib, tune, out };

    addAndMakeVisible (tremoloButton);
    tremoloAttachment = std::make_unique<APVTS::ButtonAttachment> (processorRef.apvts, "tremolo", tremoloButton);
    modeControl.setFontSize (12.0f);
    addAndMakeVisible (modeControl);


    setSize (1120, 800);
}

VelvetUdAudioProcessorEditor::~VelvetUdAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

VelvetUdAudioProcessorEditor::Knob& VelvetUdAudioProcessorEditor::addKnob (const char* id, const juce::String& name, const juce::String& suffix)
{
    auto k = std::make_unique<Knob>();
    k->slider.setTextValueSuffix (suffix);

    k->label.setText (name, juce::dontSendNotification);
    k->label.setJustificationType (juce::Justification::centred);
    k->label.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    k->label.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.55f));

    addAndMakeVisible (k->slider);
    addAndMakeVisible (k->label);
    k->attachment = std::make_unique<APVTS::SliderAttachment> (processorRef.apvts, id, k->slider);

    if (auto* param = processorRef.apvts.getParameter (id))
        k->slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));

    knobs.push_back (std::move (k));
    return *knobs.back();
}

void VelvetUdAudioProcessorEditor::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();

    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff221812), 0.0f, 0.0f, juce::Colour (0xff0c0907), 0.0f, b.getHeight(), false));
    g.fillAll();
    g.setGradientFill (juce::ColourGradient (velvet::ui::accentA.withAlpha (0.12f), 0.0f, 0.0f,
                                             velvet::ui::accentA.withAlpha (0.0f), 480.0f, 0.0f, true));
    g.fillRect (b);
    g.setGradientFill (juce::ColourGradient (velvet::ui::accentB.withAlpha (0.07f), b.getRight(), b.getBottom(),
                                             velvet::ui::accentB.withAlpha (0.0f), b.getRight() - 520.0f, b.getBottom(), true));
    g.fillRect (b);

    juce::AttributedString title;
    title.append ("VELVET ", juce::FontOptions (26.0f, juce::Font::bold), velvet::ui::accentA);
    title.append ("UD", juce::FontOptions (26.0f, juce::Font::plain), juce::Colours::white.withAlpha (0.85f));
    title.setJustification (juce::Justification::centredLeft);
    title.draw (g, juce::Rectangle<float> (24.0f, 8.0f, 300.0f, 44.0f));

    g.setFont (juce::FontOptions (12.0f));
    g.setColour (juce::Colours::white.withAlpha (0.4f));
    g.drawText (T ("Fiziksel modelleme ud  |  53 koma makam sistemi"), juce::Rectangle<int> (170, 8, 400, 44), juce::Justification::centredLeft);

    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.setColour (juce::Colours::white.withAlpha (0.45f));
    g.drawText ("MAKAM", makamSelector.getBounds().translated (4, -20).withHeight (16), juce::Justification::centredLeft);
    g.drawText ("KARAR", kararSelector.getBounds().translated (4, -20).withHeight (16), juce::Justification::centredLeft);

    for (const auto& grp : groups)
    {
        const auto r = grp.bounds.toFloat();
        g.setColour (juce::Colours::white.withAlpha (0.025f));
        g.fillRoundedRectangle (r, 12.0f);
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.drawRoundedRectangle (r, 12.0f, 1.0f);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.setColour (velvet::ui::accentA.withAlpha (0.8f));
        g.drawText (grp.title, r.withHeight (22.0f).translated (12.0f, 4.0f), juce::Justification::centredLeft);
    }
}

void VelvetUdAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (18, 0);
    area.removeFromTop (60);

    // Selectors
    auto sel = area.removeFromTop (100);
    sel.removeFromTop (22);
    makamSelector.setBounds (sel.removeFromLeft (660).withHeight (76));
    sel.removeFromLeft (40);
    kararSelector.setBounds (sel.withHeight (76));

    area.removeFromTop (8);
    stringsView.setBounds (area.removeFromTop (180));
    area.removeFromTop (12);

    keyboard.setBounds (area.removeFromBottom (118).withTrimmedBottom (14));
    keyboard.setKeyWidth ((float) keyboard.getWidth() / 29.0f);
    area.removeFromBottom (8);

    // Two rows of knob groups
    const int rowGap = 10;
    const int rowH = (area.getHeight() - rowGap) / 2;
    auto rowA = area.removeFromTop (rowH);
    area.removeFromTop (rowGap);
    auto rowB = area;

    auto layoutRow = [] (juce::Rectangle<int> row, std::vector<Group*> gs)
    {
        int totalUnits = 0;
        for (auto* gp : gs) totalUnits += (int) gp->knobs.size() * 100 + gp->extraWidth;
        const int gap = 10;
        const float scale = (float) (row.getWidth() - gap * ((int) gs.size() - 1)) / (float) totalUnits;
        for (size_t i = 0; i < gs.size(); ++i)
        {
            const int w = (i == gs.size() - 1) ? row.getWidth()
                                               : juce::roundToInt ((float) ((int) gs[i]->knobs.size() * 100 + gs[i]->extraWidth) * scale);
            gs[i]->bounds = row.removeFromLeft (w);
            row.removeFromLeft (gap);
        }
    };

    layoutRow (rowA, { &groups[0], &groups[1], &groups[2] });
    layoutRow (rowB, { &groups[3], &groups[4], &groups[5], &groups[6] });

    for (auto& grp : groups)
    {
        auto inner = grp.bounds.reduced (8, 6).withTrimmedTop (20);

        if (grp.extraWidth > 0)
        {
            auto extra = inner.removeFromLeft (grp.extraWidth).reduced (6, 0);
            const int h = 34;
            const int y = extra.getCentreY() - h - 4;
            tremoloButton.setBounds (extra.getX(), y, extra.getWidth(), h);
            modeControl.setBounds (extra.getX() + 4, y + h + 10, extra.getWidth() - 8, 28);
        }

        const int kw = inner.getWidth() / juce::jmax (1, (int) grp.knobs.size());
        for (auto* k : grp.knobs)
        {
            auto cell = inner.removeFromLeft (kw);
            k->label.setBounds (cell.removeFromTop (16));
            k->slider.setBounds (cell);
        }
    }
}
