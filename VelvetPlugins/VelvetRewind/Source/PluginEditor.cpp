#include "PluginEditor.h"

namespace
{
    bool coloursClose (juce::Colour a, juce::Colour b)
    {
        return std::abs ((int) a.getRed()   - (int) b.getRed())   <= 2
            && std::abs ((int) a.getGreen() - (int) b.getGreen()) <= 2
            && std::abs ((int) a.getBlue()  - (int) b.getBlue())  <= 2;
    }
}

//==============================================================================
VelvetRewindAudioProcessorEditor::VelvetRewindAudioProcessorEditor (VelvetRewindAudioProcessor& p)
    : AudioProcessorEditor (&p), processorRef (p), panel (p, lnf)
{
    const auto theme = velvet::ui::themeFor ((int) processorRef.get ("color"));
    lnf.accent  = theme.accent;
    lnf.accent2 = theme.accent2;
    setLookAndFeel (&lnf);
    addAndMakeVisible (panel);

    const double savedScale = (double) processorRef.apvts.state.getProperty ("uiScale", 1.0);
    const double scale = juce::jlimit (0.6, 2.0, savedScale);

    setResizable (true, true);
    setResizeLimits (juce::roundToInt (RewindPanel::kWidth * 0.6), juce::roundToInt (RewindPanel::kHeight * 0.6),
                     juce::roundToInt (RewindPanel::kWidth * 2.0), juce::roundToInt (RewindPanel::kHeight * 2.0));
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) RewindPanel::kWidth / (double) RewindPanel::kHeight);
    setSize (juce::roundToInt (RewindPanel::kWidth * scale), juce::roundToInt (RewindPanel::kHeight * scale));
}

VelvetRewindAudioProcessorEditor::~VelvetRewindAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void VelvetRewindAudioProcessorEditor::resized()
{
    const float scale = (float) getWidth() / (float) RewindPanel::kWidth;
    panel.setBounds (0, 0, RewindPanel::kWidth, RewindPanel::kHeight);
    panel.setTransform (juce::AffineTransform::scale (scale));
    processorRef.apvts.state.setProperty ("uiScale", scale, nullptr);
}

//==============================================================================
RewindPanel::RewindPanel (VelvetRewindAudioProcessor& p, velvet::ui::VelvetLookAndFeel& l)
    : processorRef (p), lnf (l),
      display (p, l),
      modeControl  (*p.apvts.getParameter ("mode"),  VelvetRewindAudioProcessor::modeNames,  l),
      colorControl (*p.apvts.getParameter ("color"), VelvetRewindAudioProcessor::colorNames, l),
      syncControl  (*p.apvts.getParameter ("sync"),  VelvetRewindAudioProcessor::syncNames,  l),
      presetBar (p, l)
{
    addAndMakeVisible (display);
    addAndMakeVisible (modeControl);
    addAndMakeVisible (colorControl);
    addAndMakeVisible (syncControl);
    addAndMakeVisible (presetBar);

    spaceBox.addItemList (VelvetRewindAudioProcessor::spaceNames, 1);
    spaceBox.setTooltip ("Ters yankının mekânı. Room ve Ambience kısa ve sıkı, Hall ve Cathedral geniş ve yumuşak; "
                         "Plate ve Vintage Plate parlak ve yoğun, Shimmer bir oktav yukarıdan parıldar.");
    addAndMakeVisible (spaceBox);
    spaceAttachment = std::make_unique<APVTS::ComboBoxAttachment> (p.apvts, "space", spaceBox);

    auto caption = [this] (juce::Label& lab, const char* text, const char* tip)
    {
        lab.setText (text, juce::dontSendNotification);
        lab.setFont (velvet::design::captionFont (10.5f));
        lab.setColour (juce::Label::textColourId, velvet::design::ink::muted());
        lab.setJustificationType (juce::Justification::centredLeft);
        lab.setTooltip (tip);
        addAndMakeVisible (lab);
    };
    caption (spaceLabel, "SPACE", "Ters yankının hangi mekândan geldiği.");
    caption (colorLabel, "COLOR", "Dönem rengi: Modern temiz ve geniş; 1970s koyu ve sıcak; 1980s parlak ve dalgalı; Lo-Fi dar bantlı ve kirli.");
    caption (syncLabel,  "LENGTH SYNC", "Kabarmanın uzunluğunu şarkının temposuna kilitler. Free seçiliyken LENGTH düğmesi kullanılır.");

    struct Info { const char* id; const char* name; const char* suffix; const char* tip; };
    const Info infos[] = {
        // Row 1: the swell and its space
        { "length",    "LENGTH",    "", "Kabarmanın süresi (SYNC Free iken). Artırınca yankı notadan daha önce başlar ve daha uzun kabarır." },
        { "shape",     "SHAPE",     "", "Kabarma eğrisi. Düşükte yankı erken ve yumuşak yükselir; yüksekte uzun süre sessiz kalır, sonra notaya doğru patlar." },
        { "size",      "SIZE",      "", "Mekânın büyüklüğü. Artırınca yankı daha geniş, uzak ve havadar olur." },
        { "diffusion", "DIFFUSION", "", "Yankının yoğunluğu. Düşükte tek tek yansımalar duyulur; yüksekte pürüzsüz bir bulut olur." },
        { "motion",    "MOTION",    "", "Yankının içindeki hafif hareket. Artırınca kuyruk daha canlı ve geniş olur, çok yüksekte hafif dalgalanır." },
        { "damp",      "DAMP",      "", "Yankının içindeki tiz sönümü. Düşürünce yankı koyulaşır ve yumuşar, yükseltince parlak kalır." },
        { "tail",      "TAIL",      "", "Notadan sonra gelen normal (ileri) yankının seviyesi. 0'da yalnız ters kabarma duyulur." },
        { "duck",      "DUCKING",   "", "Kuru ses çalarken yankıyı kısar, boşluklarda açar. Vokali bulanıklaştırmadan büyük yankı kullanmanı sağlar." },
        { "lowcut",    "LOW CUT",   "", "Yankının altını keser. Artırınca çamur azalır, yankı inceleşir; vokalde 200-400 Hz iyi bir başlangıçtır." },
        { "highcut",   "HIGH CUT",  "", "Yankının üstünü keser. Düşürünce yankı koyulaşır ve arkaya çekilir; sibilans ve parlaklık azalır." },
        { "width",     "WIDTH",     "", "Yankının stereo genişliği. 0'da mono, 100'de tam geniş." },
        { "mix",       "MIX",       "", "Kuru ses ile yankının dengesi. Kanal üzerinde %25-40, aux/send kanalında %100 kullan." },
        { "output",    "OUTPUT",    "", "Çıkış seviyesi. Presetler arasında gezerken ses seviyesini eşitlemek için." },
    };

    for (const auto& info : infos)
    {
        auto k = std::make_unique<Knob>();
        k->id = info.id;
        k->slider.setTextValueSuffix (info.suffix);
        k->slider.setTooltip (info.tip);
        k->label.setTooltip (info.tip);

        k->label.setText (info.name, juce::dontSendNotification);
        k->label.setJustificationType (juce::Justification::centred);
        k->label.setFont (juce::FontOptions (11.5f, juce::Font::bold));
        k->label.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.55f));

        addAndMakeVisible (k->slider);
        addAndMakeVisible (k->label);

        k->attachment = std::make_unique<APVTS::SliderAttachment> (processorRef.apvts, info.id, k->slider);

        if (auto* param = processorRef.apvts.getParameter (info.id))
            k->slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));

        knobs.push_back (std::move (k));
    }

    setSize (kWidth, kHeight);
    startTimerHz (30);
}

RewindPanel::~RewindPanel()
{
    stopTimer();
}

void RewindPanel::timerCallback()
{
    // LENGTH is used only when SYNC is Free
    const bool free = (int) processorRef.get ("sync") == 0;
    for (auto& k : knobs)
        if (k->id == "length")
        {
            k->slider.setAlpha (free ? 1.0f : 0.35f);
            k->label.setText (free ? "LENGTH" : "LENGTH (SYNC)", juce::dontSendNotification);
        }

    // Smooth colour-theme transition when the Color mode changes
    const auto target = velvet::ui::themeFor ((int) processorRef.get ("color"));

    if (! coloursClose (lnf.accent, target.accent) || ! coloursClose (lnf.accent2, target.accent2))
    {
        lnf.accent  = lnf.accent.interpolatedWith  (target.accent,  0.2f);
        lnf.accent2 = lnf.accent2.interpolatedWith (target.accent2, 0.2f);

        if (coloursClose (lnf.accent, target.accent) && coloursClose (lnf.accent2, target.accent2))
        {
            lnf.accent  = target.accent;
            lnf.accent2 = target.accent2;
        }

        repaint();
    }
}

void RewindPanel::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();

    velvet::design::paintBackdrop (g, b, lnf.palette());

    velvet::design::paintWordmark (g, juce::Rectangle<float> (24.0f, 10.0f, 360.0f, 44.0f), "ReverseVerb", lnf.palette());

    // Section captions

    auto knobPanel = juce::Rectangle<float> (18.0f, (float) display.getBottom() + 12.0f,
                                             b.getWidth() - 36.0f, b.getHeight() - (float) display.getBottom() - 30.0f);
    velvet::design::paintPanel (g, (knobPanel).toFloat(), lnf.palette(), 14.0f);
}

void RewindPanel::resized()
{
    auto area = getLocalBounds();

    // Header: title (painted), presets, mode
    auto header = area.removeFromTop (64).reduced (18, 12);
    modeControl.setBounds (header.removeFromRight (230).reduced (0, 2));
    presetBar.setBounds (header.withSizeKeepingCentre (300, 36).translated (70, 0));

    // Selectors with captions above them
    auto selectors = area.removeFromTop (62).reduced (18, 4);
    auto captions = selectors.removeFromTop (16);
    auto place = [&] (juce::Component& c, juce::Label& lab, int w, int gap)
    {
        lab.setBounds (captions.removeFromLeft (w));
        c.setBounds (selectors.removeFromLeft (w).reduced (0, 2));
        captions.removeFromLeft (gap);
        selectors.removeFromLeft (gap);
    };
    place (spaceBox, spaceLabel, 190, 18);
    place (colorControl, colorLabel, 300, 18);
    syncLabel.setBounds (captions);
    syncControl.setBounds (selectors.reduced (0, 2));
    syncControl.setFontSize (11.0f);

    area.removeFromTop (6);
    display.setBounds (area.removeFromTop (190).reduced (18, 0));

    // Knobs: two rows of seven (13 knobs)
    auto knobArea = area.withTrimmedTop (18).reduced (40, 14);
    const int cols = 7;
    const int rowH = knobArea.getHeight() / 2;
    const int colW = knobArea.getWidth() / cols;

    for (int i = 0; i < (int) knobs.size(); ++i)
    {
        const int r = i / cols, c = i % cols;
        juce::Rectangle<int> cell (knobArea.getX() + c * colW, knobArea.getY() + r * rowH, colW, rowH);
        cell.reduce (8, 6);
        knobs[(size_t) i]->label.setBounds (cell.removeFromTop (16));
        knobs[(size_t) i]->slider.setBounds (cell);
    }
}
