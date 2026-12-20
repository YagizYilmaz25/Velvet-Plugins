#include "PluginEditor.h"

namespace
{
    constexpr int kKnobUnit = 78;
}

SynthPanel::SynthPanel (VelvetSynthAudioProcessor& p)
    : processorRef (p),
      modeControl (*p.apvts.getParameter ("mode"), juce::StringArray { "POLY", "MONO", "UNISON", "PARA" }),
      scope (p),
      leds (p),
      keyboard (p)
{
    setLookAndFeel (&lnf);
    lnf.setColour (juce::ComboBox::backgroundColourId, velvet::ui::panelDark);
    lnf.setColour (juce::ComboBox::outlineColourId, juce::Colours::white.withAlpha (0.08f));
    lnf.setColour (juce::ComboBox::textColourId, juce::Colours::white.withAlpha (0.85f));
    lnf.setColour (juce::ComboBox::arrowColourId, velvet::ui::accentA);
    lnf.setColour (juce::TextButton::buttonColourId, velvet::ui::panelDark);
    lnf.setColour (juce::TextButton::buttonOnColourId, velvet::ui::accentA.darker (0.5f));
    lnf.setColour (juce::TextButton::textColourOffId, juce::Colours::white.withAlpha (0.8f));
    lnf.setColour (juce::TextButton::textColourOnId, juce::Colours::white);

    // ---- oscillators
    static const juce::StringArray ranges { "LO", "32'", "16'", "8'", "4'", "2'" };
    for (int o = 0; o < 4; ++o)
    {
        const juce::String n (o + 1);
        auto& row = oscRows[(size_t) o];
        row.wave  = std::make_unique<WaveSelector> (*p.apvts.getParameter ("o" + n + "wave"));
        row.range = std::make_unique<velvet::ui::SegmentedControl> (*p.apvts.getParameter ("o" + n + "range"), ranges);
        row.range->setFontSize (11.0f);
        addAndMakeVisible (*row.wave);
        addAndMakeVisible (*row.range);
        row.tune  = &addKnob ("o" + n + "tune",  T ("AKORT"), " st", true);
        row.level = &addKnob ("o" + n + "level", T ("SEVİYE"), " %");
    }

    // ---- mixer
    mixer.title = T ("MİKSER");
    mixer.knobs = { &addKnob ("noise", T ("GÜRÜLTÜ"), " %"), &addKnob ("mixdrive", T ("SICAKLIK"), " %") };
    mixer.extras = { { &addSegment ("noisecolor", { T ("BEYAZ"), T ("PEMBE") }), 110, 26, T ("GÜRÜLTÜ RENGİ") } };
    mixer.extraWidth = 120;

    // ---- filter
    filter.title = T ("FİLTRE  ·  24 dB LADDER");
    auto& cutoff = addKnob ("cutoff", T ("KESİM"), " Hz");
    cutoff.slider.setNumDecimalPlacesToDisplay (0);
    filter.knobs = { &cutoff, &addKnob ("reso", T ("REZONANS"), " %"), &addKnob ("envamt", T ("ZARF"), " %", true),
                     &addKnob ("keytrack", T ("KLAVYE"), " %"), &addKnob ("velfilter", T ("HIZ > FİLTRE"), " %") };

    // ---- envelopes
    fenv.title = T ("FİLTRE ZARFI");
    fenv.knobs = { &addKnob ("fa", "A", " s"), &addKnob ("fd", "D", " s"), &addKnob ("fs", "S", ""), &addKnob ("fr", "R", " s") };
    aenv.title = T ("SES ZARFI");
    aenv.knobs = { &addKnob ("aa", "A", " s"), &addKnob ("ad", "D", " s"), &addKnob ("as", "S", ""), &addKnob ("ar", "R", " s"),
                   &addKnob ("velamp", T ("HIZ > SES"), " %") };

    // ---- LFO
    lfo.title = "LFO";
    lfoDivBox.addItemList ({ "1/1", "1/2", "1/4", "1/4T", "1/8", "1/8T", "1/16", "1/16T", "1/32" }, 1);
    lfoDivBox.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (lfoDivBox);
    lfoDivAttachment = std::make_unique<APVTS::ComboBoxAttachment> (p.apvts, "lfodiv", lfoDivBox);
    lfo.extras = { { &addSegment ("lfowave", { "TRI", "KARE", "TES", "RMP", "S&H", "RND" }), 230, 26, T ("DALGA") },
                   { &addToggle ("lfosync", T ("TEMPO")), 108, 26, {} },
                   { &lfoDivBox, 108, 24, {} } };
    lfo.extraWidth = 236;
    auto& rate = addKnob ("lforate", T ("HIZ"), " Hz");
    lfo.knobs = { &rate, &addKnob ("lfopitch", T ("PERDE"), " %"), &addKnob ("lfofilter", T ("FİLTRE"), " %"),
                  &addKnob ("lfopw", T ("PULSE"), " %"), &addKnob ("lfoamp", T ("SES"), " %") };

    // ---- play
    play.title = T ("ÇALIM");
    play.extras = { { &addToggle ("legato", "LEGATO"), 100, 26, {} } };
    play.extraWidth = 108;
    play.knobs = { &addKnob ("glide", T ("KAYDIRMA"), " s"), &addKnob ("bend", "BEND", " st"),
                   &addKnob ("wheel", T ("MOD TEKERİ"), " %"), &addKnob ("atfilter", T ("BASKI"), " %") };

    // ---- character
    character.title = T ("KARAKTER");
    character.knobs = { &addKnob ("analog", T ("ANALOG KAYMA"), " %"), &addKnob ("unidetune", T ("UNISON AÇISI"), " %"),
                        &addKnob ("width", T ("GENİŞLİK"), " %") };
    auto& hpf = addKnob ("hpf", "HPF", " Hz");
    hpf.slider.setNumDecimalPlacesToDisplay (0);
    character.knobs.push_back (&hpf);

    // ---- effects
    fx.title = T ("EFEKTLER");
    fx.extras = { { &addToggle ("dist", "DRIVE"), 116, 26, {} },
                  { &addSegment ("chorus", { "YOK", "I", "II", "I+II" }), 116, 26, "CHORUS" } };
    fx.extraWidth = 124;
    fx.knobs = { &addKnob ("distdrive", "DRIVE", " %"), &addKnob ("disttone", "TON", " %"), &addKnob ("distlevel", T ("SEVİYE"), " %"),
                 &addKnob ("chorusmix", T ("CHORUS MİX"), " %") };

    // ---- echo + reverb
    space.title = T ("YANKI & REVERB");
    {
        auto& echoDiv = addSegment ("echodiv", { "1/16", "1/8T", "1/8", "1/8.", "1/4", "1/4.", "1/2" });
        echoDiv.setFontSize (10.0f);
        auto& verbType = addSegment ("verbtype", { "PLATE", "ODA", "SALON", "CHAMBER" });
        verbType.setFontSize (10.0f);
        space.extras = { { &echoDiv, 236, 26, T ("YANKI ZAMANI") },
                         { &verbType, 236, 26, T ("REVERB TİPİ") } };
    }
    space.extraWidth = 244;
    space.knobs = { &addKnob ("echomix", T ("YANKI"), " %"), &addKnob ("echofb", T ("TEKRAR"), " %"),
                    &addKnob ("echotone", T ("YANKI TONU"), " %"),
                    &addKnob ("verbmix", "REVERB", " %"), &addKnob ("verbdecay", T ("SÜRE"), " s") };

    // ---- arpeggiator
    arpGroup.title = T ("ARPEJ");
    auto& arpModeSeg = addSegment ("arpmode", { T ("YUKARI"), T ("AŞAĞI"), "Y-A", "RND", T ("SIRA") });
    arpModeSeg.setFontSize (9.5f);
    arpGroup.extras = { { &addToggle ("arp", T ("ARPEJ AÇIK")), 200, 26, {} },
                        { &arpModeSeg, 200, 24, {} },
                        { &addSegment ("arprate", { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" }), 200, 24, {} },
                        { &addToggle ("arplatch", T ("KİLİT")), 200, 24, {} } };
    arpGroup.extraWidth = 210;
    arpGroup.knobs = { &addKnob ("arpoct", T ("OKTAV"), ""), &addKnob ("arpgate", T ("UZUNLUK"), " %") };

    // ---- output
    output.title = T ("ÇIKIŞ");
    output.knobs = { &addKnob ("tune", T ("İNCE AKORT"), " c", true), &addKnob ("transpose", T ("TRANSPOZE"), " st", true),
                     &addKnob ("volume", T ("SES"), " dB") };

    // ---- header
    modeControl.setFontSize (12.0f);
    addAndMakeVisible (modeControl);

    for (auto* b : { &prevButton, &nextButton, &presetButton, &saveButton, &loadButton })
        addAndMakeVisible (*b);
    saveButton.setButtonText (T ("KAYDET"));
    loadButton.setButtonText (T ("AÇ"));
    prevButton.onClick   = [this] { stepPreset (-1); };
    nextButton.onClick   = [this] { stepPreset (+1); };
    presetButton.onClick = [this] { showPresetMenu(); };
    saveButton.onClick   = [this] { savePreset(); };
    loadButton.onClick   = [this] { loadPreset(); };

    addAndMakeVisible (scope);
    addAndMakeVisible (leds);
    addAndMakeVisible (keyboard);

    timerCallback();
    startTimerHz (10);
    setSize (kWidth, kHeight);
}

SynthPanel::~SynthPanel()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

SynthPanel::Knob& SynthPanel::addKnob (const juce::String& id, const juce::String& name,
                                                                                 const juce::String& suffix, bool bipolar)
{
    auto k = std::make_unique<Knob>();
    k->slider.setTextValueSuffix (suffix);
    k->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 18);
    if (bipolar) k->slider.getProperties().set ("bipolar", true);

    k->label.setText (name, juce::dontSendNotification);
    k->label.setJustificationType (juce::Justification::centred);
    k->label.setFont (juce::FontOptions (10.5f, juce::Font::bold));
    k->label.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.55f));

    addAndMakeVisible (k->slider);
    addAndMakeVisible (k->label);
    k->attachment = std::make_unique<APVTS::SliderAttachment> (processorRef.apvts, id, k->slider);

    if (auto* param = processorRef.apvts.getParameter (id))
        k->slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));

    knobs.push_back (std::move (k));
    return *knobs.back();
}

PillToggle& SynthPanel::addToggle (const juce::String& id, const juce::String& text)
{
    auto t = std::make_unique<PillToggle> (text);
    addAndMakeVisible (*t);
    toggleAttachments.push_back (std::make_unique<APVTS::ButtonAttachment> (processorRef.apvts, id, *t));
    toggles.push_back (std::move (t));
    return *toggles.back();
}

velvet::ui::SegmentedControl& SynthPanel::addSegment (const juce::String& id, const juce::StringArray& items)
{
    auto s = std::make_unique<velvet::ui::SegmentedControl> (*processorRef.apvts.getParameter (id), items);
    s->setFontSize (10.5f);
    addAndMakeVisible (*s);
    segments.push_back (std::move (s));
    return *segments.back();
}

//==============================================================================
void SynthPanel::timerCallback()
{
    const auto name = processorRef.getPresetName();
    if (name != shownPresetName)
    {
        shownPresetName = name;
        presetButton.setButtonText (name.isEmpty() ? "Init" : name);
    }
    lfoDivBox.setEnabled (processorRef.getParam ("lfosync") > 0.5f);
}

void SynthPanel::stepPreset (int delta)
{
    const int count = processorRef.getNumPrograms();
    const int next = ((processorRef.getCurrentProgram() + delta) % count + count) % count;
    processorRef.setCurrentProgram (next);
}

void SynthPanel::showPresetMenu()
{
    juce::PopupMenu menu;
    const auto& list = vsynth::factoryPresets();
    juce::String lastCat;
    juce::PopupMenu sub;
    std::vector<std::pair<juce::String, juce::PopupMenu>> cats;
    for (int i = 0; i < (int) list.size(); ++i)
    {
        const juce::String cat (list[(size_t) i].category);
        if (cats.empty() || cats.back().first != cat) cats.push_back ({ cat, {} });
        cats.back().second.addItem (i + 1, T (list[(size_t) i].name), true, i == processorRef.getCurrentProgram());
    }
    static const std::map<juce::String, juce::String> catNames {
        { "Init", T ("Başlangıç") }, { "Bass", "Bas" }, { "Lead", "Lead" }, { "Pad", "Pad" },
        { "Keys", T ("Klavye") }, { "Arp", "Arpej" }, { "FX", "Efekt" },
        { "Weeknd", T ("The Weeknd tarzı") }, { "Kavinsky", T ("Kavinsky tarzı") } };
    for (auto& c : cats)
    {
        const auto it = catNames.find (c.first);
        menu.addSubMenu (it != catNames.end() ? it->second : c.first, c.second);
    }

    // user presets
    const auto folder = VelvetSynthAudioProcessor::userPresetFolder();
    auto files = folder.findChildFiles (juce::File::findFiles, false, "*.vsynth");
    files.sort();
    if (! files.isEmpty())
    {
        juce::PopupMenu user;
        for (int i = 0; i < files.size(); ++i)
            user.addItem (1000 + i, files[i].getFileNameWithoutExtension());
        menu.addSeparator();
        menu.addSubMenu (T ("Benim presetlerim"), user);
    }

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (presetButton),
                        [this, files] (int result)
                        {
                            if (result >= 1000 && result - 1000 < files.size())
                                processorRef.loadUserPreset (files[result - 1000]);
                            else if (result > 0)
                                processorRef.setCurrentProgram (result - 1);
                        });
}

void SynthPanel::savePreset()
{
    const auto folder = VelvetSynthAudioProcessor::userPresetFolder();
    folder.createDirectory();
    chooser = std::make_unique<juce::FileChooser> (T ("Preseti kaydet"), folder.getChildFile (processorRef.getPresetName() + ".vsynth"), "*.vsynth");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this] (const juce::FileChooser& fc)
                          {
                              auto f = fc.getResult();
                              if (f == juce::File()) return;
                              f = f.withFileExtension ("vsynth");
                              processorRef.saveUserPreset (f, f.getFileNameWithoutExtension());
                          });
}

void SynthPanel::loadPreset()
{
    const auto folder = VelvetSynthAudioProcessor::userPresetFolder();
    chooser = std::make_unique<juce::FileChooser> (T ("Preset aç"), folder, "*.vsynth");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
                          {
                              const auto f = fc.getResult();
                              if (f.existsAsFile()) processorRef.loadUserPreset (f);
                          });
}

//==============================================================================
void SynthPanel::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();

    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff181726), 0.0f, 0.0f, juce::Colour (0xff09080f), 0.0f, b.getHeight(), false));
    g.fillAll();
    g.setGradientFill (juce::ColourGradient (velvet::ui::accentA.withAlpha (0.09f), 0.0f, 0.0f,
                                             velvet::ui::accentA.withAlpha (0.0f), 520.0f, 0.0f, true));
    g.fillRect (b);
    g.setGradientFill (juce::ColourGradient (velvet::ui::accentB.withAlpha (0.08f), b.getRight(), b.getBottom(),
                                             velvet::ui::accentB.withAlpha (0.0f), b.getRight() - 620.0f, b.getBottom(), true));
    g.fillRect (b);

    juce::AttributedString title;
    title.append ("VELVET ", juce::FontOptions (26.0f, juce::Font::bold), velvet::ui::accentA);
    title.append ("SYNTH", juce::FontOptions (26.0f, juce::Font::plain), juce::Colours::white.withAlpha (0.85f));
    title.setJustification (juce::Justification::centredLeft);
    title.draw (g, juce::Rectangle<float> (24.0f, 10.0f, 260.0f, 44.0f));

    g.setFont (juce::FontOptions (11.5f));
    g.setColour (juce::Colours::white.withAlpha (0.38f));
    g.drawText (T ("4 osilatörlü analog synth"), juce::Rectangle<int> (215, 10, 200, 44), juce::Justification::centredLeft);

    auto drawPanel = [&g] (juce::Rectangle<int> r, const juce::String& t)
    {
        const auto rf = r.toFloat();
        g.setColour (juce::Colours::white.withAlpha (0.025f));
        g.fillRoundedRectangle (rf, 12.0f);
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.drawRoundedRectangle (rf, 12.0f, 1.0f);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.setColour (velvet::ui::accentA.withAlpha (0.85f));
        g.drawText (t, rf.withHeight (22.0f).translated (12.0f, 4.0f), juce::Justification::centredLeft);
    };

    drawPanel (oscBounds, T ("OSİLATÖRLER"));
    // oscillator row numbers and column captions
    g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
    for (int o = 0; o < 4; ++o)
    {
        const auto wb = oscRows[(size_t) o].wave->getBounds();
        g.setColour (velvet::ui::accentA.withAlpha (0.8f));
        g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
        g.drawText (juce::String (o + 1), juce::Rectangle<int> (oscBounds.getX() + 8, wb.getY(), 22, wb.getHeight()), juce::Justification::centred);
    }

    for (auto* grp : { &mixer, &filter, &fenv, &aenv, &lfo, &play, &character, &fx, &space, &arpGroup, &output })
    {
        drawPanel (grp->bounds, grp->title);
        g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        for (const auto& e : grp->extras)
            if (e.caption.isNotEmpty())
                g.drawText (e.caption, e.comp->getBounds().translated (2, -14).withHeight (12), juce::Justification::centredLeft);
    }
}

void SynthPanel::layoutGroup (Group& grp)
{
    auto inner = grp.bounds.reduced (8, 6).withTrimmedTop (22);

    if (grp.extraWidth > 0)
    {
        auto col = inner.removeFromLeft (grp.extraWidth).reduced (4, 0);
        int total = 0;
        for (const auto& e : grp.extras) total += e.height + (e.caption.isNotEmpty() ? 14 : 0);
        const int gap = grp.extras.size() > 1 ? juce::jmax (4, (col.getHeight() - total) / (int) (grp.extras.size() + 1)) : 0;
        int y = col.getY() + (grp.extras.size() > 1 ? gap : (col.getHeight() - total) / 2);
        for (auto& e : grp.extras)
        {
            if (e.caption.isNotEmpty()) y += 14;
            const int w = juce::jmin (e.width, col.getWidth());
            e.comp->setBounds (col.getX() + (col.getWidth() - w) / 2, y, w, e.height);
            y += e.height + gap;
        }
    }

    if (grp.knobs.empty()) return;
    const int kw = inner.getWidth() / (int) grp.knobs.size();
    for (auto* k : grp.knobs)
    {
        auto cell = inner.removeFromLeft (kw);
        k->label.setBounds (cell.removeFromTop (15));
        k->slider.setBounds (cell.reduced (2, 0));
    }
}

void SynthPanel::layoutRow (juce::Rectangle<int> row, std::vector<Group*> gs)
{
    int totalUnits = 0;
    for (auto* gp : gs) totalUnits += (int) gp->knobs.size() * kKnobUnit + gp->extraWidth + 16;
    const int gap = 10;
    const float scale = (float) (row.getWidth() - gap * ((int) gs.size() - 1)) / (float) totalUnits;
    for (size_t i = 0; i < gs.size(); ++i)
    {
        const int units = (int) gs[i]->knobs.size() * kKnobUnit + gs[i]->extraWidth + 16;
        const int w = (i == gs.size() - 1) ? row.getWidth() : juce::roundToInt ((float) units * scale);
        gs[i]->bounds = row.removeFromLeft (w);
        row.removeFromLeft (gap);
        layoutGroup (*gs[i]);
    }
}

void SynthPanel::resized()
{
    auto area = getLocalBounds().reduced (16, 0);

    // ---- header
    auto header = area.removeFromTop (62);
    modeControl.setBounds (header.removeFromRight (340).withSizeKeepingCentre (340, 30));
    header.removeFromRight (24);
    auto pb = header.removeFromRight (500).withSizeKeepingCentre (500, 30);
    loadButton.setBounds (pb.removeFromRight (60));
    pb.removeFromRight (6);
    saveButton.setBounds (pb.removeFromRight (84));
    pb.removeFromRight (10);
    prevButton.setBounds (pb.removeFromLeft (32));
    nextButton.setBounds (pb.removeFromRight (32));
    presetButton.setBounds (pb.reduced (4, 0));

    // ---- bottom: scope + keyboard
    auto bottom = area.removeFromBottom (124).withTrimmedBottom (12);
    scope.setBounds (bottom.removeFromLeft (400));
    bottom.removeFromLeft (8);
    leds.setBounds (bottom.removeFromLeft (110).withSizeKeepingCentre (110, 40));
    bottom.removeFromLeft (6);
    keyboard.setBounds (bottom);
    keyboard.setKeyWidth ((float) keyboard.getWidth() / 43.0f);
    area.removeFromBottom (10);

    // ---- row A: oscillators | mixer | filter
    auto rowA = area.removeFromTop (262);
    area.removeFromTop (10);
    oscBounds = rowA.removeFromLeft (650);
    rowA.removeFromLeft (10);
    {
        auto inner = oscBounds.reduced (10, 4).withTrimmedTop (22);
        inner.removeFromLeft (26);
        auto captions = inner.removeFromTop (14);
        const int rowH = inner.getHeight() / 4;
        for (int o = 0; o < 4; ++o)
        {
            auto r = inner.removeFromTop (rowH);
            auto& row = oscRows[(size_t) o];
            row.wave->setBounds (r.removeFromLeft (186).withSizeKeepingCentre (186, 34));
            r.removeFromLeft (10);
            row.range->setBounds (r.removeFromLeft (180).withSizeKeepingCentre (180, 28));
            r.removeFromLeft (10);
            const int kw = r.getWidth() / 2;
            for (auto* k : { row.tune, row.level })
            {
                auto cell = r.removeFromLeft (kw);
                k->slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 58, 16);
                k->slider.setBounds (cell.reduced (0, 1));
                if (o == 0)
                    k->label.setBounds (juce::Rectangle<int> (cell.getX(), captions.getY(), cell.getWidth(), 14));
                else
                    k->label.setVisible (false);
                k->label.setJustificationType (juce::Justification::centredLeft);
            }
        }
    }
    mixer.bounds = rowA.removeFromLeft (290);
    layoutGroup (mixer);
    rowA.removeFromLeft (10);
    filter.bounds = rowA;
    {
        // big cutoff on the left, the other four in a 2x2 grid
        auto inner = filter.bounds.reduced (8, 6).withTrimmedTop (22);
        auto big = inner.removeFromLeft (inner.getWidth() * 2 / 5);
        filter.knobs[0]->label.setBounds (big.removeFromTop (16));
        filter.knobs[0]->slider.setBounds (big.reduced (4));
        filter.knobs[0]->label.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        const int cw = inner.getWidth() / 2, ch = inner.getHeight() / 2;
        for (int i = 1; i < 5; ++i)
        {
            auto cell = juce::Rectangle<int> (inner.getX() + ((i - 1) % 2) * cw, inner.getY() + ((i - 1) / 2) * ch, cw, ch);
            filter.knobs[(size_t) i]->label.setBounds (cell.removeFromTop (15));
            filter.knobs[(size_t) i]->slider.setBounds (cell.reduced (2, 0));
        }
    }

    // ---- three rows of knob groups
    const int rowH = (area.getHeight() - 20) / 3;
    auto rowB = area.removeFromTop (rowH);
    area.removeFromTop (10);
    auto rowC = area.removeFromTop (rowH);
    area.removeFromTop (10);
    auto rowD = area;
    layoutRow (rowB, { &fenv, &aenv, &lfo });
    layoutRow (rowC, { &fx, &space });
    layoutRow (rowD, { &play, &character, &arpGroup, &output });
}

//==============================================================================
VelvetSynthAudioProcessorEditor::VelvetSynthAudioProcessorEditor (VelvetSynthAudioProcessor& p)
    : AudioProcessorEditor (&p), processorRef (p), panel (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (panel);

    // default size: fit comfortably on the screen the host is on
    float scale = p.editorScale;
    if (scale <= 0.0f)
    {
        scale = 1.0f;
        if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        {
            const auto area = d->userArea;
            scale = juce::jmin (1.0f, (float) (area.getHeight() - 120) / (float) SynthPanel::kHeight,
                                      (float) (area.getWidth() - 80) / (float) SynthPanel::kWidth);
        }
        scale = juce::jlimit (0.6f, 1.0f, scale);
    }

    setResizable (true, true);
    setResizeLimits (juce::roundToInt (SynthPanel::kWidth * 0.55f), juce::roundToInt (SynthPanel::kHeight * 0.55f),
                     juce::roundToInt (SynthPanel::kWidth * 1.4f),  juce::roundToInt (SynthPanel::kHeight * 1.4f));
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) SynthPanel::kWidth / (double) SynthPanel::kHeight);
    setSize (juce::roundToInt (SynthPanel::kWidth * scale), juce::roundToInt (SynthPanel::kHeight * scale));
}

VelvetSynthAudioProcessorEditor::~VelvetSynthAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void VelvetSynthAudioProcessorEditor::resized()
{
    const float scale = (float) getWidth() / (float) SynthPanel::kWidth;
    panel.setBounds (0, 0, SynthPanel::kWidth, SynthPanel::kHeight);
    panel.setTransform (juce::AffineTransform::scale (scale));
    processorRef.editorScale = scale;
}
