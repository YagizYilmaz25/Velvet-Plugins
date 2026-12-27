#include "PluginEditor.h"

using P = VelvetTuneAudioProcessor;
using tuneui::u8;

namespace
{
    juce::String keyText (int key, int scale)
    {
        if (key < 0) return "-";
        return juce::String (vtune::noteName (key)) + " " + juce::String::fromUTF8 (vtune::scales()[(size_t) juce::jlimit (0, (int) vtune::scales().size() - 1, scale)].name).toLowerCase();
    }
}

VelvetTuneAudioProcessorEditor::VelvetTuneAudioProcessorEditor (P& p)
    : AudioProcessorEditor (&p), proc (p), presetBar (p),
      modeControl (*p.apvts.getParameter ("mode"), P::modeNames),
      rangeControl (*p.apvts.getParameter ("range"), P::rangeNames),
      graph (p), note (p),
      formantKeep (*p.apvts.getParameter ("formant_keep"), u8 ("Formantı koru")),
      midiToggle (*p.apvts.getParameter ("midi"), u8 ("MIDI ile nota seç"))
{
    setLookAndFeel (&lnf);
    for (juce::Component* c : { (juce::Component*) &presetBar, (juce::Component*) &modeControl, (juce::Component*) &rangeControl,
                                (juce::Component*) &graph, (juce::Component*) &note, (juce::Component*) &formantKeep,
                                (juce::Component*) &midiToggle, (juce::Component*) &keyBox, (juce::Component*) &scaleBox,
                                (juce::Component*) &lockButton })
        addAndMakeVisible (*c);
    modeControl.setFontSize (12.5f);
    rangeControl.setFontSize (12.0f);

    keyBox.addItemList (P::keyNames(), 1);
    scaleBox.addItemList (P::scaleNames(), 1);
    tuneui::styleCombo (keyBox);
    tuneui::styleCombo (scaleBox);
    keyAttach = std::make_unique<juce::ComboBoxParameterAttachment> (*p.apvts.getParameter ("key"), keyBox);
    scaleAttach = std::make_unique<juce::ComboBoxParameterAttachment> (*p.apvts.getParameter ("scale"), scaleBox);

    lockButton.setButtonText (u8 ("Duyduğum tonu sabitle"));
    lockButton.setColour (juce::TextButton::buttonColourId, velvet::ui::panelDark);
    lockButton.setColour (juce::TextButton::textColourOffId, velvet::ui::accentA);
    lockButton.onClick = [this] { proc.lockDetectedKey(); };

    auto& s = p.apvts;
    speed.init (*this, s, "speed", "HIZ");
    humanize.init (*this, s, "humanize", "INSANSI");
    amount.init (*this, s, "amount", "MIKTAR");
    transpose.init (*this, s, "transpose", "TRANSPOZE");
    fine.init (*this, s, "fine", "INCE AYAR");
    formant.init (*this, s, "formant", "FORMANT");
    ref.init (*this, s, "ref", "A4");
    flex.init (*this, s, "flex", "FLEX");
    vibrato.init (*this, s, "vibrato", "VIBRATO");
    tracking.init (*this, s, "tracking", "TAKIP");
    vibrato.slider.getProperties().set ("bipolar", true);
    tracking.label.setText (u8 ("TAKİP"), juce::dontSendNotification);
    vibrato.label.setText (u8 ("VİBRATO"), juce::dontSendNotification);
    auto tip = [] (K& k, const char* t) { k.slider.setTooltip (juce::String::fromUTF8 (t)); };
    tip (speed, "Notaya ne kadar hızlı çekilsin. 0 ms = sert robot sesi, 10-50 ms = doğal düzeltme, 100 ms+ = çok hafif.");
    tip (humanize, "Uzun tutulan notalarda düzeltmeyi yavaşlatır: kısa notalar düzelir, uzun notalar doğal kalır.");
    tip (amount, "Düzeltmenin ne kadarı uygulansın. %100 tam, %50 yarı yolda bırakır.");
    tip (flex, "Sadece doğru notaya zaten yakın olan kısımları düzeltir; kaymalar, süslemeler, bilerek kayan notalar serbest kalır. 0 = her nota.");
    tip (vibrato, "Şarkıcının kendi vibratosu: eksi azaltır (-%100 tamamen düz), artı çoğaltır. Sert tune'da bile vibratoyu geri getirir.");
    tip (tracking, "Algılama seçiciliği. Düşük = sadece net notalar (tık/pop azalır), yüksek = nefesli, fısıltılı ya da gürültülü seste de takip eder.");
    tip (transpose, "Sesi yarım ton adımlarıyla kaydırır (-12/+12 = bir oktav).");
    tip (fine, "Cent cinsinden ince kaydırma (100 cent = yarım ton).");
    tip (formant, "Sesin tınısını (gırtlak boyu) perdeden bağımsız değiştirir: eksi kalın/büyük, artı ince/küçük.");
    tip (ref, "A4 notasının frekansı. Çoğu şarkı 440 Hz; eski kayıtlar ya da enstrümanlar farklı olabilir.");
    for (auto* k : { &transpose, &fine, &formant }) k->slider.getProperties().set ("bipolar", true);
    speed.slider.setAccent (velvet::ui::accentB, velvet::ui::accentA);
    // captions with Turkish letters (init() takes plain ASCII)
    humanize.label.setText (u8 ("İNSANSI"), juce::dontSendNotification);
    amount.label.setText (u8 ("MİKTAR"), juce::dontSendNotification);
    fine.label.setText (u8 ("İNCE AYAR"), juce::dontSendNotification);

    setSize (1180, 680);
    startTimerHz (10);
    timerCallback();
}

VelvetTuneAudioProcessorEditor::~VelvetTuneAudioProcessorEditor() { stopTimer(); setLookAndFeel (nullptr); }

void VelvetTuneAudioProcessorEditor::timerCallback()
{
    auto& e = proc.getEngine();
    juce::String heard = e.foundKey() >= 0 ? keyText (e.foundKey(), e.foundMinor() ? vtune::kScaleMinor : vtune::kScaleMajor)
                                           : u8 ("dinliyorum...");
    juce::String used;
    if (proc.getParam ("midi") > 0.5f && proc.heldMidiMask() != 0) used = u8 ("MIDI notaları");
    else if (e.shownKey() < 0) used = u8 ("kromatik (ton bulunana kadar)");
    else used = keyText (e.shownKey(), e.shownScale());
    const bool low = (int) proc.getParam ("mode") == 1;
    const int lat = vtune::Engine::latencyFor (proc.getSampleRate() > 0 ? proc.getSampleRate() : 44100.0, low);
    const juce::String latency = u8 ("Gecikme ") + juce::String (juce::roundToInt (1000.0 * lat / (proc.getSampleRate() > 0 ? proc.getSampleRate() : 44100.0)))
                                 + (low ? u8 (" ms: kayıtta dinlemek için") : u8 (" ms: FL Studio otomatik telafi eder"));
    if (heard != heardText || used != usedText || latency != latencyText)
    {
        heardText = heard; usedText = used; latencyText = latency;
        repaint();
    }
    lockButton.setEnabled (e.foundKey() >= 0);
    formant.dim (true);
}

void VelvetTuneAudioProcessorEditor::paint (juce::Graphics& g)
{
    velvet::paintBackground (g, getLocalBounds().toFloat(), "PitchFix");

    velvet::paintGroup (g, keyArea, "TON");
    velvet::paintGroup (g, voiceArea, "SES");
    velvet::paintGroup (g, correctArea, u8 ("DÜZELTME"));
    velvet::paintGroup (g, pitchArea, "PERDE");
    velvet::paintGroup (g, formantArea, "FORMANT");
    velvet::paintGroup (g, refArea, juce::String::fromUTF8 ("ALGILAMA"));

    g.setFont (juce::FontOptions (11.5f));
    auto info = keyArea.reduced (16, 0).withTrimmedTop (keyArea.getHeight() - 52).withHeight (18);
    g.setColour (juce::Colours::white.withAlpha (0.55f));
    g.drawText (u8 ("Duyduğum: ") + heardText, info, juce::Justification::centredLeft);
    g.setColour (velvet::ui::accentA.withAlpha (0.85f));
    g.drawText (u8 ("Kullanılan: ") + usedText, info.translated (0, 18), juce::Justification::centredLeft);

    g.setFont (juce::FontOptions (11.0f));
    g.setColour (juce::Colours::white.withAlpha (0.4f));
    g.drawText (latencyText, getLocalBounds().removeFromBottom (22).reduced (24, 0), juce::Justification::centredRight);
    g.drawText (u8 ("Ses aralığı: sesin hangi bölgede, algılama ona göre"), getLocalBounds().removeFromBottom (22).reduced (24, 0), juce::Justification::centredLeft);
}

void VelvetTuneAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (18, 0);
    auto header = area.removeFromTop (60).reduced (0, 14);
    modeControl.setBounds (header.removeFromRight (220));
    header.removeFromRight (20);
    presetBar.setBounds (header.removeFromRight (300));

    area.removeFromTop (4);
    auto top = area.removeFromTop (160);
    keyArea = top.removeFromLeft (360);
    top.removeFromLeft (12);
    voiceArea = top.removeFromRight (300);
    top.removeFromRight (12);
    note.setBounds (top);

    {
        auto r = keyArea.reduced (14, 8).withTrimmedTop (22);
        auto row = r.removeFromTop (32);
        keyBox.setBounds (row.removeFromLeft (90));
        row.removeFromLeft (8);
        scaleBox.setBounds (row);
        r.removeFromTop (8);
        lockButton.setBounds (r.removeFromTop (26).removeFromLeft (200));
    }
    {
        auto r = voiceArea.reduced (14, 8).withTrimmedTop (24);
        rangeControl.setBounds (r.removeFromTop (32));
        r.removeFromTop (12);
        midiToggle.setBounds (r.removeFromTop (30).removeFromLeft (190));
    }

    area.removeFromTop (12);
    graph.setBounds (area.removeFromTop (240));
    area.removeFromTop (12);

    auto bottom = area.withTrimmedBottom (26);
    auto groups = velvet::splitGroups (bottom, { 5, 2, 3, 2 }, 12);
    correctArea = groups[0]; pitchArea = groups[1]; formantArea = groups[2]; refArea = groups[3];
    auto inner = [] (juce::Rectangle<int> g) { return g.reduced (8, 6).withTrimmedTop (22); };
    velvet::placeRow (inner (correctArea), { &speed, &humanize, &flex, &vibrato, &amount });
    velvet::placeRow (inner (pitchArea), { &transpose, &fine });
    auto fa = inner (formantArea);
    formantKeep.setBounds (fa.removeFromRight (130).withSizeKeepingCentre (126, 30));
    velvet::placeRow (fa, { &formant });
    velvet::placeRow (inner (refArea), { &tracking, &ref });
}
