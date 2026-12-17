// Velvet Drummer – listens to a song and writes a drum part (MIDI) in the chosen style.
#include <juce_audio_utils/juce_audio_utils.h>
#include "Views.h"

using namespace vdu;

static juce::String versionString() { return "1.2.0"; }

//==============================================================================
// Meters offered in the ÖLÇÜ menu: { menu text, meter }
struct MeterPreset { const char* label; int num, den; std::vector<int> groups; };
static const std::vector<MeterPreset>& simpleMeters()
{
    static const std::vector<MeterPreset> m {
        { "2/4", 2, 4, {} }, { "3/4", 3, 4, {} }, { "4/4", 4, 4, {} }, { "5/4 (3+2)", 5, 4, { 3, 2 } }, { "5/4 (2+3)", 5, 4, { 2, 3 } },
        { "6/4", 6, 4, {} }, { "7/4 (4+3)", 7, 4, { 2, 2, 3 } }, { "2/2 (alla breve)", 2, 2, {} } };
    return m;
}
static const std::vector<MeterPreset>& compoundMeters()
{
    static const std::vector<MeterPreset> m { { "6/8", 6, 8, {} }, { "9/8 (3+3+3)", 9, 8, { 3, 3, 3 } }, { "12/8", 12, 8, {} } };
    return m;
}
static const std::vector<MeterPreset>& aksakMeters()
{
    static const std::vector<MeterPreset> m {
        { "5/8 (2+3) Türk aksağı", 5, 8, { 2, 3 } }, { "5/8 (3+2)", 5, 8, { 3, 2 } },
        { "7/8 (2+2+3)", 7, 8, { 2, 2, 3 } }, { "7/8 (3+2+2) Devr-i Hindî", 7, 8, { 3, 2, 2 } }, { "7/8 (2+3+2)", 7, 8, { 2, 3, 2 } },
        { "8/8 (3+3+2)", 8, 8, { 3, 3, 2 } }, { "9/8 (2+2+2+3) Aksak / Roman", 9, 8, { 2, 2, 2, 3 } },
        { "10/8 (3+2+2+3) Aksak semâî", 10, 8, { 3, 2, 2, 3 } }, { "10/8 (2+3+2+3)", 10, 8, { 2, 3, 2, 3 } },
        { "11/8 (2+2+3+2+2)", 11, 8, { 2, 2, 3, 2, 2 } }, { "10/16 (3+2+2+3) Curcuna", 10, 16, { 3, 2, 2, 3 } } };
    return m;
}
static vdr::Meter meterOf (const MeterPreset& p) { vdr::Meter m; m.num = p.num; m.den = p.den; m.groups = p.groups; return m; }

//==============================================================================
class MainComponent : public juce::AudioAppComponent, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    MainComponent()
    {
        setLookAndFeel (&lnf);
        formats.registerBasicFormats();

        addAndMakeVisible (openButton); openButton.getProperties().set ("primary", true);
        openButton.onClick = [this] { chooseSong(); };
        addAndMakeVisible (bpmEdit);
        bpmEdit.setTextToShowWhenEmpty (TR ("Oto"), dim);
        bpmEdit.setJustification (juce::Justification::centred);
        bpmEdit.setInputRestrictions (6, "0123456789.,");
        bpmEdit.onReturnKey = [this] { reanalyse(); };
        bpmEdit.onFocusLost = [this] { if (bpmEdit.getText() != lastBpmText) reanalyse(); };
        for (auto* b : { &doubleButton, &halfButton, &analyseButton }) addAndMakeVisible (b);
        doubleButton.onClick = [this] { if (hasAnalysis) { bpmEdit.setText (fmtBpm (analysis.bpm * 2)); reanalyse(); } };
        halfButton.onClick = [this] { if (hasAnalysis) { bpmEdit.setText (fmtBpm (analysis.bpm / 2)); reanalyse(); } };
        analyseButton.onClick = [this] { reanalyse(); };
        doubleButton.setTooltip (TR ("Tempo yarı/çift bulunduysa düzelt"));
        halfButton.setTooltip (TR ("Tempo yarı/çift bulunduysa düzelt"));
        addAndMakeVisible (meterButton);
        meterButton.onClick = [this] { showMeterMenu(); };
        meterButton.setTooltip (TR ("Ölçü (zaman imzası): Oto şarkıdan bulmaya çalışır, istediğini seçebilirsin."));
        updateMeterButton();

        const auto& G = vdr::genres();
        for (int i = 0; i < (int) G.size(); ++i)
        {
            auto* b = genreButtons.add (new juce::TextButton (TR (G[(size_t) i].name)));
            b->setClickingTogglesState (true); b->setRadioGroupId (77);
            b->onClick = [this, i] { if (genreButtons[i]->getToggleState()) setGenre (i); };
            addAndMakeVisible (b);
        }
        genreButtons[0]->setToggleState (true, juce::dontSendNotification);

        for (auto* k : { &complexity, &fills, &humanize, &follow, &swing })
        {
            addAndMakeVisible (k);
            k->s.onValueChange = [this, k] { k->repaint(); scheduleRegenerate(); };
        }
        swing.fmt = [] (double v) { return v < 0.02 ? TR ("Türe göre") : juce::String (juce::roundToInt (v * 100)) + " %"; };
        swing.s.setValue (0.0, juce::dontSendNotification);
        for (auto* t : { &introTacet, &endHit }) { addAndMakeVisible (t); t->onClick = [this] { scheduleRegenerate(); }; }
        addAndMakeVisible (lofiToggle); lofiToggle.setColour (juce::ToggleButton::textColourId, text);
        lofiToggle.setTooltip (TR ("Önizleme bateri sesine plak tozu: boğuk tizler, hafif çıtırtı. MIDI'yi etkilemez."));
        endHit.setToggleState (true, juce::dontSendNotification);
        for (auto* t : { &introTacet, &endHit }) { t->setColour (juce::ToggleButton::textColourId, text); }
        addAndMakeVisible (variationButton);
        variationButton.onClick = [this] { seed = seed * 1103515245u + 12345u; regenerate(); };

        addAndMakeVisible (playButton); playButton.getProperties().set ("primary", true);
        playButton.onClick = [this] { togglePlay(); };
        addAndMakeVisible (toStartButton); toStartButton.onClick = [this] { position.store (0.0); timeline.setPlayhead (0.0); };
        for (auto* s : { &songVol, &drumVol })
        {
            s->setSliderStyle (juce::Slider::LinearHorizontal); s->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            s->setRange (0.0, 1.0, 0.001);
            s->setColour (juce::Slider::trackColourId, accent); s->setColour (juce::Slider::backgroundColourId, line); s->setColour (juce::Slider::thumbColourId, text);
            addAndMakeVisible (s);
        }
        songVol.setValue (0.8); drumVol.setValue (0.8);
        addAndMakeVisible (soloDrums); soloDrums.setColour (juce::ToggleButton::textColourId, text);

        addAndMakeVisible (dragMidi);
        dragMidi.makeFile = [this] { return writeMidiTemp(); };
        addAndMakeVisible (saveMidiButton); saveMidiButton.onClick = [this] { saveMidi(); };
        addAndMakeVisible (saveWavButton); saveWavButton.onClick = [this] { saveDrumWav(); };

        addAndMakeVisible (timeline);
        timeline.onSeek = [this] (double t) { position.store (t); timeline.setPlayhead (t); };
        timeline.onSectionClick = [this] (int i, juce::Point<int> at) { editSection (i, at); };

        addAndMakeVisible (progress);
        progress.setColour (juce::ProgressBar::foregroundColourId, accent);
        progress.setColour (juce::ProgressBar::backgroundColourId, panel2);
        progress.setVisible (false);

        updateEnabled();
        setSize (1360, 860);
        setAudioChannels (0, 2);
        startTimerHz (30);
    }

    ~MainComponent() override
    {
        stopTimer();
        if (worker) worker->stopThread (5000);
        shutdownAudio();
        setLookAndFeel (nullptr);
    }

    //==========================================================================
    void prepareToPlay (int, double sampleRate) override
    {
        deviceRate = sampleRate;
        kit.prepare (sampleRate);
        lofi.prepare (sampleRate);
        for (auto& i : interp) i.reset();
        scratchL.resize (8192); scratchR.resize (8192);
    }
    void releaseResources() override {}

    void getNextAudioBlock (const juce::AudioSourceChannelInfo& info) override
    {
        info.clearActiveBufferRegion();
        if (! playing.load()) return;
        const juce::SpinLock::ScopedTryLockType tl (songLock);
        if (! tl.isLocked() || song.getNumSamples() == 0) return;
        const int n = info.numSamples;
        auto* L = info.buffer->getWritePointer (0, info.startSample);
        auto* R = info.buffer->getNumChannels() > 1 ? info.buffer->getWritePointer (1, info.startSample) : nullptr;
        const double t0 = position.load();
        const double ratio = songRate / deviceRate;
        // song
        const float sv = soloDrums.getToggleState() ? 0.0f : (float) songVol.getValue();
        const long s0 = (long) std::floor (t0 * songRate);
        if (s0 < song.getNumSamples())
        {
            for (int c = 0; c < 2; ++c)
            {
                const int src = juce::jmin (c, song.getNumChannels() - 1);
                const int avail = (int) (song.getNumSamples() - s0);
                const float* in = song.getReadPointer (src, (int) s0);
                float* out = c == 0 ? scratchL.data() : scratchR.data();
                std::fill (out, out + n, 0.0f);
                if (std::abs (ratio - 1.0) < 1e-9) std::copy (in, in + juce::jmin (n, avail), out);
                else { interp[c].reset(); interp[c].process (ratio, in, out, n, avail, 0); }
            }
            for (int i = 0; i < n; ++i) { L[i] += scratchL[(size_t) i] * sv; if (R) R[i] += scratchR[(size_t) i] * sv; }
        }
        // drums
        auto ns = std::atomic_load (&notes);
        if (ns)
        {
            std::fill (scratchL.begin(), scratchL.begin() + n, 0.0f); std::fill (scratchR.begin(), scratchR.begin() + n, 0.0f);
            kit.render (*ns, t0, scratchL.data(), scratchR.data(), n, (float) drumVol.getValue() * 0.9f);
            if (lofiToggle.getToggleState()) lofi.process (scratchL.data(), scratchR.data(), n);
            for (int i = 0; i < n; ++i) { L[i] += scratchL[(size_t) i]; if (R) R[i] += scratchR[(size_t) i]; }
        }
        for (int i = 0; i < n; ++i) { L[i] = std::tanh (L[i]); if (R) R[i] = std::tanh (R[i]); }
        if (! R) {}
        const double t1 = t0 + n / deviceRate;
        position.store (t1);
        if (t1 > songLength + 1.0) { playing.store (false); position.store (0.0); }
    }

    //==========================================================================
    void paint (juce::Graphics& g) override
    {
        g.fillAll (bg);
        g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.08f), 0, 0, accent.withAlpha (0.0f), 600, 0, true));
        g.fillRect (getLocalBounds().removeFromTop (220));
        auto head = getLocalBounds().reduced (24, 0).removeFromTop (70);
        juce::AttributedString t;
        t.append ("VELVET ", juce::FontOptions (28.0f, juce::Font::bold), accent);
        t.append ("DRUMMER", juce::FontOptions (28.0f), text);
        t.draw (g, head.removeFromLeft (330).toFloat().withTrimmedTop (10));
        g.setColour (dim); g.setFont (juce::FontOptions (14.0f));
        g.drawText (songName.isEmpty() ? TR ("Şarkıyı dinler, seçtiğin türde bateri yazar.") : songName, head.withTrimmedRight (200), juce::Justification::centredLeft);

        g.setColour (panel); g.fillRoundedRectangle (bottomPanel.toFloat(), 12.0f);
        // labels
        g.setColour (dim); g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText ("BPM", bpmLabel, juce::Justification::centredRight);
        g.drawText (TR ("ÖLÇÜ"), meterLabel, juce::Justification::centredRight);
        g.setColour (text); g.setFont (juce::FontOptions (14.0f));
        g.drawFittedText (statusText, statusArea, juce::Justification::centredLeft, 2);
        g.setColour (dim); g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText (TR ("TÜR"), genreLabel, juce::Justification::centredLeft);
        g.drawText (TR ("ŞARKI"), songVolLabel, juce::Justification::centredLeft);
        g.drawText (TR ("BATERİ"), drumVolLabel, juce::Justification::centredLeft);
        g.setColour (dim); g.setFont (juce::FontOptions (11.0f));
        g.drawText (TR ("Bölüme tıkla: türünü ve yoğunluğunu değiştir.  Tekerlek: yakınlaştır.  Boşluk: çal / durdur."), hintArea, juce::Justification::centredLeft);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (24, 0);
        auto head = r.removeFromTop (70);
        openButton.setBounds (head.removeFromRight (180).withSizeKeepingCentre (180, 40));
        // tempo row
        auto row = r.removeFromTop (46);
        bpmLabel = row.removeFromLeft (40);
        row.removeFromLeft (8);
        bpmEdit.setBounds (row.removeFromLeft (80).reduced (0, 6));
        row.removeFromLeft (6);
        halfButton.setBounds (row.removeFromLeft (44).reduced (0, 6));
        doubleButton.setBounds (row.removeFromLeft (44).reduced (2, 6));
        row.removeFromLeft (8);
        analyseButton.setBounds (row.removeFromLeft (130).reduced (0, 6));
        row.removeFromLeft (8);
        meterLabel = row.removeFromLeft (50);
        row.removeFromLeft (8);
        meterButton.setBounds (row.removeFromLeft (190).reduced (0, 6));
        row.removeFromLeft (16);
        progress.setBounds (row.removeFromRight (220).reduced (0, 12));
        statusArea = row;
        r.removeFromTop (6);
        // genres
        auto gr = r.removeFromTop (44);
        genreLabel = gr.removeFromLeft (44);
        const int gw = gr.getWidth() / genreButtons.size();
        for (auto* b : genreButtons) b->setBounds (gr.removeFromLeft (gw).reduced (3, 3));
        r.removeFromTop (10);
        // bottom
        bottomPanel = r.removeFromBottom (168);
        r.removeFromBottom (10);
        hintArea = r.removeFromBottom (18);
        timeline.setBounds (r);
        auto bp = bottomPanel.reduced (16, 10);
        auto knobs = bp.removeFromLeft (470);
        for (auto* k : { &complexity, &fills, &humanize, &follow, &swing }) k->setBounds (knobs.removeFromLeft (94));
        bp.removeFromLeft (10);
        auto opts = bp.removeFromLeft (190);
        introTacet.setBounds (opts.removeFromTop (30));
        endHit.setBounds (opts.removeFromTop (30));
        lofiToggle.setBounds (opts.removeFromTop (30));
        opts.removeFromTop (6);
        variationButton.setBounds (opts.removeFromTop (40));
        bp.removeFromLeft (20);
        auto tr = bp.removeFromLeft (260);
        auto tbtn = tr.removeFromTop (52);
        toStartButton.setBounds (tbtn.removeFromLeft (52).reduced (0, 4));
        tbtn.removeFromLeft (8);
        playButton.setBounds (tbtn.reduced (0, 4));
        tr.removeFromTop (8);
        auto sv = tr.removeFromTop (26); songVolLabel = sv.removeFromLeft (60); songVol.setBounds (sv);
        auto dv = tr.removeFromTop (26); drumVolLabel = dv.removeFromLeft (60); drumVol.setBounds (dv);
        soloDrums.setBounds (tr.removeFromTop (26));
        bp.removeFromLeft (20);
        auto ex = bp;
        dragMidi.setBounds (ex.removeFromTop (80));
        ex.removeFromTop (8);
        saveMidiButton.setBounds (ex.removeFromLeft (ex.getWidth() / 2).reduced (0, 4).withTrimmedRight (4));
        saveWavButton.setBounds (ex.reduced (0, 4).withTrimmedLeft (4));
    }

    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k == juce::KeyPress::spaceKey && ! bpmEdit.hasKeyboardFocus (true)) { togglePlay(); return true; }
        return false;
    }

    // drag & drop songs
    bool isInterestedInFileDrag (const juce::StringArray& files) override
    {
        for (auto& f : files) if (formats.findFormatForFileExtension (juce::File (f).getFileExtension()) != nullptr) return true;
        return false;
    }
    void filesDropped (const juce::StringArray& files, int, int) override
    {
        for (auto& f : files) if (formats.findFormatForFileExtension (juce::File (f).getFileExtension()) != nullptr) { loadSong (juce::File (f)); return; }
    }

   #ifdef VELVET_DRUMMER_RENDER
    void testLoad (const juce::File& f) { loadSong (f); }
    void testGenre (int g) { genreButtons[g]->setToggleState (true, juce::dontSendNotification); setGenre (g); }
    void testMeter (const juce::String& m) { if (m == "auto") setMeterAuto(); else { vdr::Meter x; if (vdr::Meter::parse (m.toStdString(), x)) setMeter (x); } }
    juce::String testStatus() const { return statusText; }
    std::vector<uint8_t> testMidi() const { return midiBytes(); }
    juce::String testExportName() const { return exportName(); }
    bool testBusy() const { return worker && worker->isThreadRunning(); }
    void testPlayhead (double t) { position.store (t); timeline.setPlayhead (t); }
    void testZoom (double a, double span) { timeline.setView (a, span); }
   #endif

private:
    //==========================================================================
    static juce::String fmtBpm (double b) { return juce::String (b, std::abs (b - std::round (b)) < 0.05 ? 0 : 1); }

    void chooseSong()
    {
        chooser = std::make_unique<juce::FileChooser> (TR ("Şarkı seç"), juce::File::getSpecialLocation (juce::File::userMusicDirectory), formats.getWildcardForAllFormats());
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc) { if (fc.getResult().existsAsFile()) loadSong (fc.getResult()); });
    }

    void loadSong (const juce::File& f)
    {
        std::unique_ptr<juce::AudioFormatReader> rd (formats.createReaderFor (f));
        if (rd == nullptr) { showError (TR ("Bu dosya açılamadı.")); return; }
        if (rd->lengthInSamples > (juce::int64) rd->sampleRate * 60 * 20) { showError (TR ("Şarkı 20 dakikadan uzun olamaz.")); return; }
        juce::AudioBuffer<float> b ((int) juce::jmin (2u, rd->numChannels), (int) rd->lengthInSamples);
        rd->read (&b, 0, b.getNumSamples(), 0, true, b.getNumChannels() > 1);
        playing.store (false);
        {
            const juce::SpinLock::ScopedLockType sl (songLock);
            song = std::move (b);
            songRate = rd->sampleRate;
            songLength = song.getNumSamples() / songRate;
        }
        position.store (0.0);
        songFile = f;
        songName = f.getFileNameWithoutExtension();
        // overview peaks (~4000 points)
        const int np = 4000;
        std::vector<float> pk ((size_t) np, 0.0f);
        float gmax = 1e-6f;
        for (int c = 0; c < song.getNumChannels(); ++c)
        {
            const float* d = song.getReadPointer (c);
            for (int i = 0; i < song.getNumSamples(); ++i) { auto& p = pk[(size_t) ((juce::int64) i * np / song.getNumSamples())]; p = std::max (p, std::abs (d[i])); }
        }
        for (auto v : pk) gmax = std::max (gmax, v);
        for (auto& v : pk) v /= gmax;
        timeline.setSong (pk, songLength);
        timeline.setView (0.0, songLength);
        std::atomic_store (&notes, std::shared_ptr<const std::vector<vdr::Note>>());
        timeline.setNotes (nullptr);
        hasAnalysis = false;
        bpmEdit.clear();
        reanalyse();
        repaint();
    }

    void reanalyse()
    {
        if (song.getNumSamples() == 0) return;
        if (worker && worker->isThreadRunning()) { pendingReanalyse = true; return; }
        lastBpmText = bpmEdit.getText();
        double hint = bpmEdit.getText().replaceCharacter (',', '.').getDoubleValue();
        if (hint < 30 || hint > 300) hint = 0;
        // mono copy for the worker
        std::vector<float> mono ((size_t) song.getNumSamples());
        for (int c = 0; c < song.getNumChannels(); ++c)
        {
            const float* d = song.getReadPointer (c);
            for (size_t i = 0; i < mono.size(); ++i) mono[i] += d[i] / (float) song.getNumChannels();
        }
        const auto req = meterRequest();
        analysedRequest = req;
        statusText = TR ("Şarkı dinleniyor...");
        progress.setVisible (true); progressValue = 0.0;
        updateEnabled();
        repaint();
        const double rate = songRate;
        juce::Component::SafePointer<MainComponent> safe (this);
        worker = std::make_unique<Fn> ([safe, mono = std::move (mono), rate, hint, req]
        {
            vdr::Analyzer an;
            vdr::AnalysisOptions o; o.bpmHint = hint; o.meter = req.meter; o.autoMeter = req.autoMeter;
            o.progress = [safe] (float p) { juce::MessageManager::callAsync ([safe, p] { if (safe) safe->progressValue = p; }); };
            auto A = std::make_shared<vdr::Analysis> (an.analyse (mono, rate, o));
            juce::MessageManager::callAsync ([safe, A] { if (safe) safe->analysisDone (*A); });
        });
        worker->startThread();
    }

    void analysisDone (const vdr::Analysis& A)
    {
        analysis = A;
        hasAnalysis = true;
        progress.setVisible (false);
        timeline.setAnalysis (&analysis);
        if (bpmEdit.getText().isEmpty()) bpmEdit.setTextToShowWhenEmpty (fmtBpm (analysis.bpm) + TR (" (oto)"), dim);
        updateStatus();
        regenerate();
        updateEnabled();
        if (pendingReanalyse) { pendingReanalyse = false; reanalyse(); }
    }

    void updateStatus()
    {
        if (! hasAnalysis) return;
        juce::String meter = juce::String (analysis.meter.text (true)) + (analysis.meterGuessed ? TR (" (oto)") : juce::String());
        int chorus = 0; for (auto& S : analysis.sections) chorus += S.label == "Chorus";
        statusText = fmtBpm (analysis.bpm) + " BPM  |  " + meter + "  |  " + juce::String (analysis.numBars) + TR (" ölçü  |  ")
                   + juce::String ((int) analysis.sections.size()) + TR (" bölüm, ") + juce::String (chorus) + TR (" nakarat")
                   + (analysis.constantTempo ? juce::String() : TR ("  |  tempo değişken: bateri şarkıyı takip ediyor"));
        updateMeterButton();
        repaint();
    }

    void setGenre (int g)
    {
        genre = g;
        lofiToggle.setToggleState (vdr::genres()[(size_t) g].lofi, juce::dontSendNotification);
        if (meterRequest() != analysedRequest && song.getNumSamples() > 0) { reanalyse(); return; }
        regenerate();
    }

    //==========================================================================
    // Meter: the user's choice always wins. "Oto" listens for 4/4, 3/4 or 6/8, except for a style whose own
    // patterns are not a 4/4 bar (Roman 9/8), which then keeps its own meter.
    struct MeterRequest
    {
        vdr::Meter meter; bool autoMeter = true;
        bool operator== (const MeterRequest& o) const { return autoMeter == o.autoMeter && (autoMeter || meter == o.meter); }
        bool operator!= (const MeterRequest& o) const { return ! (*this == o); }
    };
    MeterRequest meterRequest() const
    {
        MeterRequest r;
        const auto& G = vdr::genres()[(size_t) genre];
        if (! meterAuto) { r.meter = userMeter; r.autoMeter = false; }
        else if (G.native.steps() != 16) { r.meter = G.native; r.autoMeter = false; }
        return r;
    }
    void setMeter (const vdr::Meter& m)
    {
        if (! m.valid()) return;
        meterAuto = false; userMeter = m;
        updateMeterButton();
        if (meterRequest() != analysedRequest && song.getNumSamples() > 0) reanalyse();
    }
    void setMeterAuto()
    {
        meterAuto = true;
        updateMeterButton();
        if (meterRequest() != analysedRequest && song.getNumSamples() > 0) reanalyse();
    }
    void updateMeterButton()
    {
        juce::String t;
        if (! meterAuto) t = userMeter.text (true);
        else
        {
            t = TR ("Oto");
            const auto req = meterRequest();
            if (hasAnalysis && analysedRequest == req) t << ": " << analysis.meter.text (true);
            else if (! req.autoMeter) t << ": " << req.meter.text (true);
        }
        meterButton.setButtonText (t);
    }
    void showMeterMenu()
    {
        juce::PopupMenu m, simple, compound, aksak;
        const auto cur = meterRequest();
        auto isCur = [&] (const vdr::Meter& x) { return ! meterAuto && cur.meter == x; };
        auto fill = [&] (juce::PopupMenu& pm, const std::vector<MeterPreset>& list, int base)
        {
            for (size_t i = 0; i < list.size(); ++i) pm.addItem (base + (int) i, TR (list[i].label), true, isCur (meterOf (list[i])));
        };
        fill (simple, simpleMeters(), 100);
        fill (compound, compoundMeters(), 200);
        fill (aksak, aksakMeters(), 300);
        m.addItem (1, TR ("Oto (şarkıdan bul)"), true, meterAuto);
        m.addSeparator();
        m.addSubMenu (TR ("Düz ölçüler (2/4, 3/4, 4/4, 5/4 ...)"), simple);
        m.addSubMenu (TR ("Bileşik ölçüler (6/8, 9/8, 12/8)"), compound);
        m.addSubMenu (TR ("Aksak / Türk ölçüleri (5/8, 7/8, 9/8, 10/8 ...)"), aksak);
        m.addSeparator();
        m.addItem (2, TR ("Özel ölçü yaz..."), true, ! meterAuto && ! isPreset (userMeter));
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&meterButton), [this] (int r)
        {
            if (r == 1) setMeterAuto();
            else if (r == 2) showCustomMeter();
            else if (r >= 100 && r < 100 + (int) simpleMeters().size()) setMeter (meterOf (simpleMeters()[(size_t) r - 100]));
            else if (r >= 200 && r < 200 + (int) compoundMeters().size()) setMeter (meterOf (compoundMeters()[(size_t) r - 200]));
            else if (r >= 300 && r < 300 + (int) aksakMeters().size()) setMeter (meterOf (aksakMeters()[(size_t) r - 300]));
        });
    }
    static bool isPreset (const vdr::Meter& x)
    {
        for (auto* list : { &simpleMeters(), &compoundMeters(), &aksakMeters() })
            for (auto& p : *list) if (meterOf (p) == x) return true;
        return false;
    }
    void showCustomMeter (const juce::String& error = {})
    {
        meterDialog = std::make_unique<juce::AlertWindow> (TR ("Özel ölçü"),
            TR ("Pay / payda yaz, istersen vuruş gruplarını da: 7/8 2+2+3, 11/8 3+3+2+3, 15/16 ...\nPayda 2, 4, 8 ya da 16 olabilir.")
                + (error.isNotEmpty() ? "\n\n" + error : juce::String()),
            juce::MessageBoxIconType::NoIcon, this);
        const auto start = meterAuto ? juce::String ("7/8 2+2+3") : juce::String (userMeter.num) + "/" + juce::String (userMeter.den) + " " + juce::String (userMeter.groupText());
        meterDialog->addTextEditor ("m", start, TR ("Ölçü"));
        meterDialog->addButton (TR ("Tamam"), 1, juce::KeyPress (juce::KeyPress::returnKey));
        meterDialog->addButton (TR ("Vazgeç"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
        juce::Component::SafePointer<MainComponent> safe (this);
        meterDialog->enterModalState (true, juce::ModalCallbackFunction::create ([safe] (int r)
        {
            if (! safe || ! safe->meterDialog) return;
            const auto txt = safe->meterDialog->getTextEditorContents ("m");
            safe->meterDialog.reset();
            if (r != 1) return;
            vdr::Meter x;
            if (vdr::Meter::parse (txt.toStdString(), x)) safe->setMeter (x);
            else safe->showCustomMeter (TR ("\"") + txt + TR ("\" anlaşılamadı. Örnek: 7/8 2+2+3 (grupların toplamı paya eşit olmalı)."));
        }), false);
    }

    void scheduleRegenerate() { regenPending = true; }

    void regenerate()
    {
        regenPending = false;
        if (! hasAnalysis) return;
        vdr::GenOptions o;
        o.genre = genre; o.complexity = (float) complexity.s.getValue(); o.fills = (float) fills.s.getValue();
        o.humanize = (float) humanize.s.getValue(); o.follow = (float) follow.s.getValue();
        o.swing = swing.s.getValue() < 0.02 ? -1.0f : (float) swing.s.getValue();
        o.seed = seed; o.introTacet = introTacet.getToggleState(); o.endHit = endHit.getToggleState();
        vdr::Generator gen;
        auto n = std::make_shared<const std::vector<vdr::Note>> (gen.generate (analysis, o));
        std::atomic_store (&notes, n);
        timeline.setNotes (n);
        updateEnabled();
    }

    void editSection (int i, juce::Point<int>)
    {
        if (i < 0 || i >= (int) analysis.sections.size()) return;
        const auto& S = analysis.sections[(size_t) i];
        juce::PopupMenu m, lab, lvl;
        static const char* labels[] = { "Intro", "Verse", "PreChorus", "Chorus", "Bridge", "Outro" };
        for (int k = 0; k < 6; ++k) lab.addItem (100 + k, sectionName (labels[k]), true, S.label == labels[k]);
        for (int k = 0; k < 4; ++k) lvl.addItem (200 + k, levelName (k), true, S.intensity == k);
        m.addSectionHeader (sectionName (S.label) + "  |  " + juce::String (S.startBar + 1) + ". " + TR ("ölçü"));
        m.addSubMenu (TR ("Bölüm türü"), lab);
        m.addSubMenu (TR ("Bateri yoğunluğu"), lvl);
        m.addSeparator();
        m.addItem (300, TR ("Bu bölümden çal"));
        m.addItem (301, TR ("Bölümü ikiye böl"), S.numBars >= 4);
        m.addItem (302, TR ("Sonraki bölümle birleştir"), i + 1 < (int) analysis.sections.size());
        m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [this, i] (int r)
        {
            if (r == 0 || i >= (int) analysis.sections.size()) return;
            auto& S2 = analysis.sections[(size_t) i];
            if (r >= 100 && r < 106) { S2.label = labels[r - 100]; if (S2.label == "Chorus") S2.intensity = 3; }
            else if (r >= 200 && r < 204) S2.intensity = r - 200;
            else if (r == 300) { position.store (analysis.barStart (S2.startBar)); playing.store (true); }
            else if (r == 301)
            {
                vdr::Section b2 = S2; const int half = (S2.numBars / 2 + 1) / 2 * 2 > 0 ? S2.numBars / 2 : 1;
                b2.startBar = S2.startBar + half; b2.numBars = S2.numBars - half; S2.numBars = half;
                analysis.sections.insert (analysis.sections.begin() + i + 1, b2);
            }
            else if (r == 302) { S2.numBars += analysis.sections[(size_t) i + 1].numBars; analysis.sections.erase (analysis.sections.begin() + i + 1); }
            updateStatus();
            regenerate();
            timeline.repaint();
        });
    }

    void togglePlay()
    {
        if (song.getNumSamples() == 0) return;
        playing.store (! playing.load());
    }

    //==========================================================================
    juce::String exportName() const
    {
        const auto& G = vdr::genres()[(size_t) genre];
        const juce::String meter = analysis.meter.isPlain44() || analysis.meter == G.native ? juce::String()
                                 : " " + juce::String (analysis.meter.num) + "-" + juce::String (analysis.meter.den);
        return (songName.isNotEmpty() ? songName : juce::String ("Velvet Drummer")) + " - " + TR (G.name) + meter + " " + fmtBpm (analysis.bpm) + " BPM";
    }
    std::vector<uint8_t> midiBytes() const
    {
        auto n = std::atomic_load (&notes);
        return n ? vdr::writeMidi (*n, analysis, analysis.bpm) : std::vector<uint8_t>();
    }
    juce::File writeMidiTemp()
    {
        auto bytes = midiBytes();
        if (bytes.empty()) return {};
        auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("Velvet Drummer");
        dir.createDirectory();
        auto f = dir.getChildFile (juce::File::createLegalFileName (exportName()) + ".mid");
        f.replaceWithData (bytes.data(), bytes.size());
        return f;
    }
    void saveMidi()
    {
        auto bytes = midiBytes();
        if (bytes.empty()) return;
        auto start = (songFile.existsAsFile() ? songFile.getParentDirectory() : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory))
                         .getChildFile (juce::File::createLegalFileName (exportName()) + ".mid");
        chooser = std::make_unique<juce::FileChooser> (TR ("MIDI kaydet"), start, "*.mid");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                              [bytes] (const juce::FileChooser& fc) { auto f = fc.getResult(); if (f != juce::File()) f.withFileExtension ("mid").replaceWithData (bytes.data(), bytes.size()); });
    }
    void saveDrumWav()
    {
        auto n = std::atomic_load (&notes);
        if (! n) return;
        auto start = (songFile.existsAsFile() ? songFile.getParentDirectory() : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory))
                         .getChildFile (juce::File::createLegalFileName (exportName()) + ".wav");
        chooser = std::make_unique<juce::FileChooser> (TR ("Bateri sesini kaydet (WAV)"), start, "*.wav");
        const double len = songLength + 3.0;
        const bool dusty = lofiToggle.getToggleState();
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                              [n, len, dusty] (const juce::FileChooser& fc)
        {
            auto f = fc.getResult().withFileExtension ("wav");
            if (fc.getResult() == juce::File()) return;
            const double sr = 48000;
            vdr::DrumKit k; k.prepare (sr);
            juce::AudioBuffer<float> b (2, (int) (len * sr)); b.clear();
            for (int i = 0; i < b.getNumSamples(); i += 4096)
                k.render (*n, i / sr, b.getWritePointer (0, i), b.getWritePointer (1, i), juce::jmin (4096, b.getNumSamples() - i), 0.8f);
            if (dusty) { vdr::LofiFx fx; fx.prepare (sr); fx.process (b.getWritePointer (0), b.getWritePointer (1), b.getNumSamples()); }
            for (int c = 0; c < 2; ++c) { auto* d = b.getWritePointer (c); for (int i = 0; i < b.getNumSamples(); ++i) d[i] = std::tanh (d[i]); }
            f.deleteFile();
            std::unique_ptr<juce::OutputStream> os (f.createOutputStream().release());
            juce::WavAudioFormat wav;
            if (auto* w = wav.createWriterFor (os.get(), sr, 2, 24, {}, 0)) { os.release(); std::unique_ptr<juce::AudioFormatWriter> wr (w); wr->writeFromAudioSampleBuffer (b, 0, b.getNumSamples()); }
        });
    }

    void showError (const juce::String& msg)
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Velvet Drummer", msg);
    }

    void updateEnabled()
    {
        const bool busy = worker && worker->isThreadRunning();
        const bool haveNotes = std::atomic_load (&notes) != nullptr;
        for (auto* b : { &doubleButton, &halfButton, &analyseButton }) b->setEnabled (song.getNumSamples() > 0 && ! busy);
        updateMeterButton();
        for (auto* b : { &saveMidiButton, &saveWavButton, &variationButton, &playButton, &toStartButton }) b->setEnabled (haveNotes || (b == &playButton && song.getNumSamples() > 0));
        dragMidi.enabledFlag = haveNotes; dragMidi.repaint();
    }

    void timerCallback() override
    {
        if (regenPending) regenerate();
        const double p = position.load();
        timeline.setPlayhead (p);
        if (playing.load()) timeline.followPlayhead (p);
        playButton.setButtonText (playing.load() ? TR ("Durdur") : TR ("Çal"));
        if (progress.isVisible()) progress.repaint();
        static bool wasBusy = false;
        const bool busy = worker && worker->isThreadRunning();
        if (busy != wasBusy) { wasBusy = busy; updateEnabled(); }
    }

    struct Fn : juce::Thread
    {
        explicit Fn (std::function<void()> f) : juce::Thread ("analysis"), fn (std::move (f)) {}
        void run() override { fn(); }
        std::function<void()> fn;
    };

    //==========================================================================
    LnF lnf;
    juce::AudioFormatManager formats;
    juce::TextButton openButton { TR ("Şarkı aç") }, doubleButton { "x2" }, halfButton { TR ("÷2") }, analyseButton { TR ("Yeniden dinle") };
    juce::TextEditor bpmEdit;
    juce::TextButton meterButton { TR ("Oto") };
    std::unique_ptr<juce::AlertWindow> meterDialog;
    juce::OwnedArray<juce::TextButton> genreButtons;
    Knob complexity { TR ("KARMAŞIKLIK"), 0.5 }, fills { TR ("ATAK / FILL"), 0.6 }, humanize { TR ("İNSAN HİSSİ"), 0.35 },
         follow { TR ("ŞARKIYI TAKİP"), 0.4 }, swing { "SWING", 0.0 };
    juce::ToggleButton introTacet { TR ("Girişte bateri susmalı") }, endHit { TR ("Bitiş vuruşu") }, soloDrums { TR ("Sadece bateriyi dinle") },
                       lofiToggle { TR ("Plak sesi (lo-fi önizleme)") };
    vdr::LofiFx lofi;
    juce::TextButton variationButton { TR ("Başka bir varyasyon") }, playButton { TR ("Çal") }, toStartButton { TR ("|<") };
    juce::Slider songVol, drumVol;
    DragMidi dragMidi;
    juce::TextButton saveMidiButton { TR ("MIDI kaydet") }, saveWavButton { TR ("Bateri sesini WAV kaydet") };
    Timeline timeline;
    double progressValue = 0.0;
    juce::ProgressBar progress { progressValue };
    juce::Rectangle<int> bpmLabel, meterLabel, statusArea, genreLabel, bottomPanel, hintArea, songVolLabel, drumVolLabel;
    juce::String statusText, songName, lastBpmText;
    juce::File songFile;
    std::unique_ptr<juce::FileChooser> chooser;

    juce::AudioBuffer<float> song;
    juce::SpinLock songLock;
    double songRate = 44100, songLength = 0, deviceRate = 48000;
    std::atomic<double> position { 0.0 };
    std::atomic<bool> playing { false };
    juce::LagrangeInterpolator interp[2];
    std::vector<float> scratchL, scratchR;
    vdr::DrumKit kit;

    vdr::Analysis analysis;
    bool hasAnalysis = false, pendingReanalyse = false, regenPending = false;
    int genre = 0;
    vdr::Meter userMeter;
    bool meterAuto = true;
    MeterRequest analysedRequest;
    uint32_t seed = 1;
    std::shared_ptr<const std::vector<vdr::Note>> notes;
    std::unique_ptr<Fn> worker;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};

//==============================================================================
class VelvetDrummerApplication : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return "Velvet Drummer"; }
    const juce::String getApplicationVersion() override { return versionString(); }
    bool moreThanOneInstanceAllowed() override { return true; }
    void initialise (const juce::String&) override { window = std::make_unique<Window>(); }
    void shutdown() override { window = nullptr; }
    void systemRequestedQuit() override { quit(); }

    struct Window : juce::DocumentWindow
    {
        Window() : juce::DocumentWindow ("Velvet Drummer", bg, juce::DocumentWindow::allButtons)
        {
            setUsingNativeTitleBar (true);
            setContentOwned (new MainComponent(), true);
            setResizable (true, true);
            setResizeLimits (1100, 720, 4000, 3000);
            centreWithSize (getWidth(), getHeight());
            setVisible (true);
        }
        void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }
    };
    std::unique_ptr<Window> window;
};

#ifdef VELVET_DRUMMER_RENDER
#include VELVET_DRUMMER_RENDER
#else
START_JUCE_APPLICATION (VelvetDrummerApplication)
#endif
