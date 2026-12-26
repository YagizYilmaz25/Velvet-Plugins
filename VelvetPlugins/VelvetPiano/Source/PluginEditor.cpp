#include "PluginEditor.h"

using P = VelvetPianoAudioProcessor;

VelvetPianoAudioProcessorEditor::VelvetPianoAudioProcessorEditor (P& p)
    : AudioProcessorEditor (&p), proc (p), presetBar (p), cards (p), keyboard (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (presetBar);
    addAndMakeVisible (cards);
    addAndMakeVisible (keyboard);
    auto& s = p.apvts;
    tone.init (*this, s, "tone", "TONE");                 dynamics.init (*this, s, "dynamics", "DYNAMICS");
    release.init (*this, s, "release", "RELEASE");        mechanics.init (*this, s, "mechanics", "MECHANICS");
    width.init (*this, s, "width", "WIDTH");              reverb.init (*this, s, "reverb", "ROOM");
    felt.init (*this, s, "felt", "FELT");                 age.init (*this, s, "age", "AGE");
    tune.init (*this, s, "tune", "A4 TUNING");            out.init (*this, s, "out", "OUTPUT");
    resonance.init (*this, s, "resonance", "RESONANCE");  stretch.init (*this, s, "stretch", "STRETCH");
    lid.init (*this, s, "lid", "LID");
    tone.slider.getProperties().set ("bipolar", true);

    velCurve = std::make_unique<velvet::ui::SegmentedControl> (*s.getParameter ("velcurve"), P::velCurveNames);
    perspective = std::make_unique<velvet::ui::SegmentedControl> (*s.getParameter ("perspective"), P::perspectiveNames);
    addAndMakeVisible (*velCurve); addAndMakeVisible (*perspective);
    for (auto* l : { &velLabel, &perspLabel })
    {
        l->setFont (velvet::design::captionFont (10.5f));
        l->setColour (juce::Label::textColourId, velvet::design::ink::muted());
        l->setJustificationType (juce::Justification::centredRight);
        addAndMakeVisible (*l);
    }
    velLabel.setText ("TOUCH", juce::dontSendNotification);
    perspLabel.setText ("PERSPECTIVE", juce::dontSendNotification);

    // tooltips (what it does + what you hear)
    auto tip = [] (K& k, const char* t) { k.slider.setTooltip (juce::String::fromUTF8 (t)); };
    tip (tone, "Ton: sola çevirince koyu ve yumuşak, sağa çevirince parlak ve öne çıkan piyano.");
    tip (dynamics, "Dinamik: yumuşak ve sert vuruş arasındaki ses farkı. Az = her nota yakın seviyede (pop), çok = klasik piyano gibi geniş.");
    tip (release, "Damper süresi: tuşu bırakınca telin ne kadar sürede susacağı. Az = kısa ve kuru, çok = uzun ve yumuşak bitiş.");
    tip (mechanics, "Mekanik: tuş bırakma ve pedal sesleri. Az = temiz, çok = mikrofonun dibinde gerçek piyano hissi.");
    tip (resonance, "Rezonans: pedala basınca diğer tellerin birlikte titreşmesi ve tel bırakılırken kalan harmonikler. Çok = dolgun, açılan bir akor.");
    tip (stretch, "Stretch akort: gerçek akortçular gibi basları biraz pes, tizleri biraz tiz akort eder. 0 = tam eşit akort (synth'lerle birlikte), 100 = konser piyanosu.");
    tip (width, "Genişlik: stereo görüntü. 0 = mono, 100 = doğal, 150 = çok geniş.");
    tip (reverb, "Oda: salon yankısının miktarı. Kuru stüdyo sesinden geniş konser salonuna.");
    tip (lid, "Kapak: kapalı kapak = koyu ve yakın, tam açık kapak = havadar ve parlak, salonu daha çok uyandırır. 50 = nötr.");
    tip (felt, "Keçe (Soft modu): çekiç ile tel arasındaki keçe kalınlığı. Çok = boğuk, fısıltı gibi piyano.");
    tip (age, "Yaş (Lo-Fi modu): kaset dalgalanması, plak cızırtısı, boğuk tizler. Çok = eski kayıt.");
    tip (tune, "A4 akort frekansı (440 Hz standart). Eski kayıtlara uymak için 432 ya da 442 gibi değerler.");
    tip (out, "Çıkış seviyesi.");
    velLabel.setTooltip (juce::String::fromUTF8 ("Tuşe: klavyenin hassasiyeti. Light = hafif dokunuş da dolgun çalar, Heavy = sert basmak gerekir, Fixed = her nota aynı güçte."));
    perspLabel.setTooltip (juce::String::fromUTF8 ("Perspektif: Player = piyanistin kulağı (baslar solda), Audience = dinleyici yerinden (baslar sağda)."));

    setSize (1180, 716);
    startTimerHz (30);
}

VelvetPianoAudioProcessorEditor::~VelvetPianoAudioProcessorEditor() { stopTimer(); setLookAndFeel (nullptr); }

void VelvetPianoAudioProcessorEditor::timerCallback()
{
    const int mode = (int) proc.getParam ("mode");
    felt.dim (mode == 2);
    age.dim (mode == 3);
    for (auto* k : { &tone, &dynamics, &release, &mechanics, &width, &reverb, &tune, &out, &resonance, &stretch, &lid }) k->dim (true);
    if (mode != lastMode)
    {
        lastMode = mode;
        const auto c = pv::modeColour (mode);
        for (auto* k : { &tone, &dynamics, &release, &mechanics, &width, &reverb, &felt, &age, &tune, &out, &resonance, &stretch, &lid })
            k->slider.setAccent (c, velvet::ui::accentB);
        velCurve->setColours (c, velvet::ui::accentB); perspective->setColours (c, velvet::ui::accentB);
        repaint();
    }
}

void VelvetPianoAudioProcessorEditor::paint (juce::Graphics& g)
{
    velvet::paintBackground (g, getLocalBounds().toFloat(), "SEDEF");
    // a soft wash of the current piano's colour from the top-right
    const auto c = pv::modeColour (juce::jmax (0, lastMode));
    g.setGradientFill (juce::ColourGradient (c.withAlpha (0.10f), (float) getWidth(), 0.0f, c.withAlpha (0.0f), (float) getWidth() - 520.0f, 0.0f, true));
    g.fillRect (getLocalBounds());
    for (const auto& [t, r] : groups) velvet::paintGroup (g, r, t);
    g.setFont (juce::FontOptions (10.0f));
    g.setColour (juce::Colours::white.withAlpha (0.28f));
    g.drawText ("Grand samples: Salamander Grand Piano by Alexander Holm (CC-BY 3.0)  |  Upright: FreePats Upright KW (CC0)",
                getLocalBounds().removeFromBottom (20).reduced (18, 0), juce::Justification::centredRight);
}

void VelvetPianoAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (18, 0);
    auto header = area.removeFromTop (60).reduced (0, 14);
    presetBar.setBounds (header.removeFromRight (280));
    area.removeFromTop (6);
    cards.setBounds (area.removeFromTop (178));
    area.removeFromTop (14);
    keyboard.setBounds (area.removeFromTop (178));
    area.removeFromTop (10);
    {
        auto strip = area.removeFromTop (30);
        auto left = strip.removeFromLeft (strip.getWidth() / 2);
        velLabel.setBounds (left.removeFromLeft (90)); left.removeFromLeft (10);
        velCurve->setBounds (left.removeFromLeft (330).reduced (0, 3));
        perspLabel.setBounds (strip.removeFromLeft (130)); strip.removeFromLeft (10);
        perspective->setBounds (strip.removeFromLeft (220).reduced (0, 3));
    }
    area.removeFromTop (12);
    area.removeFromBottom (22);
    auto inner = [] (juce::Rectangle<int> g) { return g.reduced (6, 4).withTrimmedTop (22); };
    auto r = velvet::splitGroups (area, { 4, 2, 3, 2, 2 });
    groups = { { "SOUND", r[0] }, { "STRINGS", r[1] }, { "SPACE", r[2] }, { "CHARACTER", r[3] }, { "MASTER", r[4] } };
    velvet::placeRow (inner (r[0]), { &tone, &dynamics, &release, &mechanics });
    velvet::placeRow (inner (r[1]), { &resonance, &stretch });
    velvet::placeRow (inner (r[2]), { &width, &reverb, &lid });
    velvet::placeRow (inner (r[3]), { &felt, &age });
    velvet::placeRow (inner (r[4]), { &tune, &out });
}
