#include "PluginEditor.h"

namespace
{
    juce::String tr (const char* utf8) { return juce::String::fromUTF8 (utf8); }
}

LimitPanel::LimitPanel (VelvetLimitAudioProcessor& p, velvet::ui::VelvetLookAndFeel& l)
    : lnf (l),
      processorRef (p),
      history (p, lnf),
      loudness (p, lnf),
      styleControl  (*p.apvts.getParameter ("style"),   VelvetLimitAudioProcessor::styleNames, lnf),
      ditherControl (*p.apvts.getParameter ("dither"),  VelvetLimitAudioProcessor::ditherNames, lnf),
      shapeControl  (*p.apvts.getParameter ("shaping"), VelvetLimitAudioProcessor::shapeNames, lnf),
      presetBar (p, lnf),
      autoRelChip  (*p.apvts.getParameter ("autorel"),  "AUTO RELEASE", lnf),
      truePeakChip (*p.apvts.getParameter ("truepeak"), "TRUE PEAK",    lnf),
      dcChip       (*p.apvts.getParameter ("dcfilter"), "DC FILTER",    lnf),
      matchChip    (*p.apvts.getParameter ("match"),    "LEVEL MATCH",  lnf),
      deltaChip    (*p.apvts.getParameter ("delta"),    "DELTA",        lnf)
{
    for (juce::Component* c : { (juce::Component*) &history, (juce::Component*) &loudness, (juce::Component*) &styleControl,
                                (juce::Component*) &ditherControl, (juce::Component*) &shapeControl,
                                (juce::Component*) &presetBar, (juce::Component*) &autoRelChip, (juce::Component*) &truePeakChip,
                                (juce::Component*) &dcChip, (juce::Component*) &matchChip, (juce::Component*) &deltaChip,
                                (juce::Component*) &undoButton, (juce::Component*) &redoButton })
        addAndMakeVisible (c);

    styleControl.setFontSize (11.0f);
    ditherControl.setFontSize (11.0f);
    shapeControl.setFontSize (11.0f);

    styleControl.setTooltip (tr ("Limiterin karakteri. Transparent: en temiz, en az renk. Balanced: çoğu şarkı için. "
                                 "Punchy: davul vuruşlarını korur. Aggressive: en yüksek ses, biraz sertlik. "
                                 "Modern: iki aşamalı bırakma, yüksek ama pompalamayan modern master. Safe: en uzun ileri bakış, en az bozulma (akustik, klasik)."));
    ditherControl.setTooltip (tr ("Son dışa aktarımın bit derinliği. 16 bit: CD / WAV 16 bit için açın, 24 bit: 24 bit WAV için. "
                                  "Off: 32 bit float veya sonrasında başka işlem varsa. Sadece en son eklentide açın."));
    shapeControl.setTooltip (tr ("Dither gürültüsünü kulağın az duyduğu tiz bölgeye iter. Optimized: 44.1/48 kHz'te en sessiz his. "
                                 "Basic: güvenli, hafif. None: düz (beyaz) gürültü."));
    autoRelChip.setTooltip (tr ("Kısa vuruşlardan sonra hızlı, yoğun bölümlerde yavaş bırakır: daha yüksek ses, daha az pompalama."));
    truePeakChip.setTooltip (tr ("Örnekler arasındaki (inter-sample) tepeleri de yakalar. MP3/AAC'ye çevrilince ve hoparlörde kırpılmayı önler. Açık bırakın."));
    dcChip.setTooltip (tr ("5 Hz altındaki DC kaymasını ve titreşimi temizler. Limitere boş yere baskı yapan görünmez enerjiyi atar."));
    matchChip.setTooltip (tr ("Çıkışı girişin ses yüksekliğine indirir: limitlemenin sesi gerçekten iyileştirip iyileştirmediğini dürüstçe karşılaştırırsın."));
    deltaChip.setTooltip (tr ("Sadece limiterin kestiği kısmı dinletir. Burada vokal veya melodi duyuyorsanız çok sıkıştırıyorsunuz."));

    struct Info { const char* id; const char* name; const char* suffix; const char* tip; };
    const Info infos[] = {
        { "gain",    "GAIN",         " dB",   "Limitere giren sesi yükseltir. Ne kadar çok, o kadar yüksek ve o kadar sıkışık. AUTO bunu hedefe göre ayarlar." },
        { "ceiling", "CEILING",      " dBTP", "Çıkışın asla geçmeyeceği tavan. Streaming için -1.0, kayıplı formatlarda yüksek sesli master için -1.0 ile -2.0, CD için -0.3." },
        { "release", "RELEASE",      " ms",   "Kısılan sesin ne hızla geri geldiği. Kısa: daha yüksek ama kirli/pompalayan. Uzun: temiz ama daha az yüksek." },
        { "clip",    "CLIP",         " %",    "Limiterden önce tepeleri yumuşakça kırpar. Davul ve 808'de daha fazla yükseklik ve vuruş, fazlası hafif distorsiyon." },
        { "link",    "STEREO LINK",  " %",    "Vuruş anında iki kanal birlikte mi kısılsın. 100: stereo görüntü sabit. Düşük: daha yüksek ama görüntü kayabilir." },
        { "rellink", "REL LINK",     " %",    "Bırakma aşamasında kanal bağlantısı. Düşürmek geniş mix'lerde kenarların nefes almasını sağlar; 100 en güvenli stereo." },
    };

    for (const auto& info : infos)
    {
        auto k = std::make_unique<Knob>();
        k->id = info.id;
        k->slider.setTextValueSuffix (info.suffix);
        k->slider.setTooltip (tr (info.tip));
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
    knobs[0]->slider.setNumDecimalPlacesToDisplay (1);
    knobs[1]->slider.setNumDecimalPlacesToDisplay (1);

    for (auto* b : { &undoButton, &redoButton })
    {
        b->setColour (juce::TextButton::buttonColourId, juce::Colours::black.withAlpha (0.3f));
        b->setColour (juce::TextButton::textColourOffId, juce::Colours::white.withAlpha (0.7f));
    }
    undoButton.setTooltip (tr ("Son değişikliği geri al"));
    redoButton.setTooltip (tr ("Geri alınanı yeniden yap"));
    undoButton.onClick = [this] { processorRef.undo.undo(); };
    redoButton.onClick = [this] { processorRef.undo.redo(); };

    setSize (kWidth, kHeight);
    startTimerHz (20);
}

LimitPanel::~LimitPanel()
{
    stopTimer();
}

void LimitPanel::timerCallback()
{
    const int style = (int) processorRef.get ("style");
    const bool forcedDual = vlim::styleForcesDualRelease (style);
    autoRelChip.setAlpha (forcedDual ? 0.45f : 1.0f);   // Modern and Safe always use both release stages
    const bool ditherOn = processorRef.get ("dither") > 0.5f;
    shapeControl.setAlpha (ditherOn ? 1.0f : 0.4f);
    for (auto& k : knobs)
        if (k->id == "rellink")
            k->slider.setAlpha (processorRef.get ("autorel") > 0.5f || forcedDual ? 1.0f : 0.4f);   // only the slow stage uses it
    undoButton.setEnabled (processorRef.undo.canUndo());
    redoButton.setEnabled (processorRef.undo.canRedo());
}

void LimitPanel::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    velvet::design::paintBackdrop (g, b, lnf.palette());
    velvet::design::paintWordmark (g, juce::Rectangle<float> (24.0f, 10.0f, 300.0f, 44.0f), "MasterLimiter", lnf.palette());

    g.setFont (velvet::design::captionFont (10.5f));
    g.setColour (velvet::design::ink::muted());
    g.drawText ("STYLE", styleControl.getBounds().translated (0, -16).withHeight (14), juce::Justification::centredLeft);

    velvet::design::paintPanel (g, knobPanel.toFloat(), lnf.palette(), 14.0f);
    velvet::design::paintPanel (g, exportPanel.toFloat(), lnf.palette(), 14.0f);

    g.setFont (velvet::design::captionFont (10.5f));
    g.setColour (velvet::design::ink::muted());
    g.drawText ("EXPORT", exportPanel.reduced (18, 0).withWidth (80), juce::Justification::centredLeft);
    g.drawText ("DITHER", ditherControl.getBounds().translated (-62, 0).withWidth (58), juce::Justification::centredRight);
    g.drawText ("SHAPING", shapeControl.getBounds().translated (-70, 0).withWidth (66), juce::Justification::centredRight);
}

void LimitPanel::resized()
{
    auto area = getLocalBounds();

    auto header = area.removeFromTop (78).reduced (18, 10);
    header.removeFromTop (14);
    styleControl.setBounds (header.removeFromRight (560).reduced (0, 4));
    header.removeFromRight (16);
    redoButton.setBounds (header.removeFromRight (58).reduced (0, 5));
    header.removeFromRight (6);
    undoButton.setBounds (header.removeFromRight (58).reduced (0, 5));
    header.removeFromLeft (232);   // wordmark ("MasterLimiter")
    presetBar.setBounds (header.withSizeKeepingCentre (juce::jmin (250, header.getWidth() - 10), 36));

    auto main = area.removeFromTop (380).reduced (18, 0);
    loudness.setBounds (main.removeFromRight (330));
    main.removeFromRight (12);
    history.setBounds (main);

    area.removeFromTop (12);
    exportPanel = area.removeFromBottom (64).reduced (18, 0).withTrimmedBottom (12);
    knobPanel = area.reduced (18, 0).withTrimmedBottom (10);

    {
        auto e = exportPanel.reduced (18, 10);
        e.removeFromLeft (100);
        auto shape = e.removeFromRight (290);
        shapeControl.setBounds (shape.withTrimmedLeft (74));
        e.removeFromRight (30);
        ditherControl.setBounds (e.removeFromRight (420).withTrimmedLeft (66));
    }

    // six knobs and five switches
    auto bottom = knobPanel.reduced (22, 14);
    auto chips = bottom.removeFromRight (170);
    const int chipH = 30, gap = (chips.getHeight() - 5 * chipH) / 6;
    int y = chips.getY() + gap;
    for (auto* c : { &autoRelChip, &truePeakChip, &dcChip, &matchChip, &deltaChip })
    {
        c->setBounds (chips.getX(), y, chips.getWidth(), chipH);
        y += chipH + gap;
    }

    bottom.removeFromRight (20);
    const int colW = bottom.getWidth() / (int) knobs.size();
    for (int i = 0; i < (int) knobs.size(); ++i)
    {
        juce::Rectangle<int> cell (bottom.getX() + i * colW, bottom.getY(), colW, bottom.getHeight());
        cell.reduce (6, 6);
        knobs[(size_t) i]->label.setBounds (cell.removeFromTop (16));
        knobs[(size_t) i]->slider.setBounds (cell);
    }
}

//==============================================================================
VelvetLimitAudioProcessorEditor::VelvetLimitAudioProcessorEditor (VelvetLimitAudioProcessor& p)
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
            scale = juce::jmin (1.0f, (float) (user.getHeight() - 120) / (float) LimitPanel::kHeight,
                                      (float) (user.getWidth() - 80) / (float) LimitPanel::kWidth);
        }
        scale = juce::jlimit (0.6f, 1.0f, scale);
    }

    setResizable (true, true);
    setResizeLimits (juce::roundToInt (LimitPanel::kWidth * 0.55f), juce::roundToInt (LimitPanel::kHeight * 0.55f),
                     juce::roundToInt (LimitPanel::kWidth * 1.6f),  juce::roundToInt (LimitPanel::kHeight * 1.6f));
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) LimitPanel::kWidth / (double) LimitPanel::kHeight);
    setSize (juce::roundToInt (LimitPanel::kWidth * scale), juce::roundToInt (LimitPanel::kHeight * scale));
}

VelvetLimitAudioProcessorEditor::~VelvetLimitAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void VelvetLimitAudioProcessorEditor::resized()
{
    const float scale = (float) getWidth() / (float) LimitPanel::kWidth;
    panel.setBounds (0, 0, LimitPanel::kWidth, LimitPanel::kHeight);
    panel.setTransform (juce::AffineTransform::scale (scale));
    processorRef.editorScale = scale;
}
