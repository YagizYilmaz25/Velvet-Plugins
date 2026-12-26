#include "PluginEditor.h"

VelvetUdAudioProcessorEditor::VelvetUdAudioProcessorEditor (VelvetUdAudioProcessor& p)
    : AudioProcessorEditor (&p),
      processorRef (p),
      makamSelector (*p.apvts.getParameter ("makam"), VelvetUdAudioProcessor::makamNames(), 7),
      kararSelector (*p.apvts.getParameter ("karar"), VelvetUdAudioProcessor::kararNames, 6),
      stringsView (p),
      keyboard (p),
      modeControl (*p.apvts.getParameter ("mode"), juce::StringArray { "Poly", "Legato", "Mono" }),
      presetBar (p)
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


    addAndMakeVisible (presetBar);
    tuningInfo.setFont (juce::FontOptions (11.5f, juce::Font::bold));
    tuningInfo.setColour (juce::Label::textColourId, velvet::ui::accentA);
    tuningInfo.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (tuningInfo);
    infoTimer.fn = [this]
    {
        juce::String t;
        if (processorRef.isMtsActive()) t = T ("MTS-ESP akortu: ") + processorRef.getMtsScaleName();
        else if ((int) processorRef.getParam ("makam") == ud::kCustomMakam) t = T ("Özel: tuşun üstünde fare tekerleği = sent (Shift = 10), sağ tık = sıfırla");
        tuningInfo.setText (t, juce::dontSendNotification);
    };
    infoTimer.startTimerHz (4);

    // tooltips (Turkish: what it does, what you hear)
    const std::pair<const char*, const char*> tips[] = {
        { "hardness", "Mızrap sertliği: yumuşak mızrap koyu ve yuvarlak, sert mızrap parlak ve vurgulu." },
        { "pickpos", "Vuruş yeri: küçük = köprüye yakın (ince, tınlı), büyük = sapa doğru (dolgun, yumuşak)." },
        { "velsens", "Hassasiyet: tuşa basma kuvvetinin sese etkisi. Az = her nota aynı güçte." },
        { "humanize", "Doğallık: her vuruşta küçük akort, mızrap yeri ve zamanlama farkları; makine gibi değil, insan çalıyor gibi." },
        { "decay", "Çınlama: telin ne kadar uzun öttüğü." },
        { "finger", "Parmak: perdesiz sapta parmağın teli boğması. Çok = kısa ve tok, açık teller etkilenmez." },
        { "damping", "Sönüm: tizlerin ne kadar çabuk söndüğü. Çok = koyu, az = parlak ve metalik." },
        { "detune", "Çift tel: aynı kurstaki iki telin akort farkı (sent). Çok = koro gibi geniş, az = tek tel gibi temiz." },
        { "release", "Bırakma: tuşu bırakınca telin susma süresi." },
        { "body", "Gövde: ud teknesinin rezonansı. Çok = sıcak, tahta sesi." },
        { "symp", "Rezonans: boştaki tellerin birlikte titreşmesi (makamın perdelerine akortlu)." },
        { "room", "Oda: küçük, sıcak oda yankısı." },
        { "width", "Genişlik: stereo genişlik." },
        { "tremrate", "Tremolo hızı: saniyedeki mızrap sayısı (TREMOLO açıkken ya da mod tekerleği ile)." },
        { "glide", "Kaydırma: Legato/Mono modunda notalar arası glissando süresi; perdesiz sapta parmak kaydırma." },
        { "bend", "Pitch bend aralığı (yarım ses)." },
        { "vibdepth", "Vibrato derinliği: uzun notalarda parmak vibratosu (sent). Aftertouch ile artar." },
        { "vibrate", "Vibrato hızı." },
        { "transpose", "Bütün ud'u yarım ses adımlarıyla kaydırır." },
        { "fine", "İnce akort (sent)." },
        { "compress", "Kompresör: dinamikleri toparlar, ud miksin içinde öne çıkar." },
        { "volume", "Çıkış seviyesi." } };
    for (auto& k : knobs)
        for (const auto& [id, txt] : tips)
            if (k->attachment != nullptr && processorRef.apvts.getParameter (id) != nullptr
                && dynamic_cast<juce::RangedAudioParameter*> (processorRef.apvts.getParameter (id))->getParameterID() == id
                && k->slider.getProperties()["paramID"].toString() == id)
                k->slider.setTooltip (T (txt));
    tremoloButton.setTooltip (T ("Tremolo: tuşa basılı tuttukça mızrap aşağı-yukarı tekrar eder (Arap ve Türk ud çalımının temel tekniği)."));

    setSize (1120, 880);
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
    k->slider.getProperties().set ("paramID", juce::String (id));

    if (auto* param = processorRef.apvts.getParameter (id))
        k->slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));

    knobs.push_back (std::move (k));
    return *knobs.back();
}

void VelvetUdAudioProcessorEditor::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();

    velvet::design::paintBackdrop (g, b, lnf.palette());

    velvet::design::paintWordmark (g, juce::Rectangle<float> (24.0f, 8.0f, 300.0f, 44.0f), "UD", lnf.palette());

    g.setFont (juce::FontOptions (12.0f));
    g.setColour (juce::Colours::white.withAlpha (0.4f));
    g.drawText (T ("Fiziksel modelleme ud  |  53 koma makam sistemi"), juce::Rectangle<int> (170, 8, 400, 44), juce::Justification::centredLeft);

    g.setFont (velvet::design::captionFont (10.5f));
    g.setColour (velvet::design::ink::muted());
    g.drawText ("MAKAM", makamSelector.getBounds().translated (4, -20).withHeight (16), juce::Justification::centredLeft);
    g.drawText ("KARAR", kararSelector.getBounds().translated (4, -20).withHeight (16), juce::Justification::centredLeft);

    for (const auto& grp : groups)
    {
        const auto r = grp.bounds.toFloat();
        velvet::design::paintPanel (g, r, lnf.palette(), 12.0f);
        g.setColour (velvet::ui::accentA);
        g.fillRoundedRectangle (juce::Rectangle<float> (r.getX() + 13.0f, r.getY() + 11.0f, 3.0f, 10.0f), 1.5f);
        velvet::design::paintCaption (g, grp.title, r.withHeight (22.0f).translated (21.0f, 4.0f), juce::Justification::centredLeft,
                                      velvet::ui::accentA.interpolatedWith (juce::Colours::white, 0.35f).withAlpha (0.85f));
    }
}

void VelvetUdAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (18, 0);
    {
        auto header = area.removeFromTop (60).reduced (0, 14);
        presetBar.setBounds (header.removeFromRight (260));
        header.removeFromRight (16);
        tuningInfo.setBounds (header.removeFromRight (420));
    }

    // Selectors (22 makams: 4 rows of 7)
    auto sel = area.removeFromTop (178);
    sel.removeFromTop (22);
    makamSelector.setBounds (sel.removeFromLeft (720).withHeight (152));
    sel.removeFromLeft (30);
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
