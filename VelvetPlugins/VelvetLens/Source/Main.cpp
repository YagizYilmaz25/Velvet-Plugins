// Velvet Lens – listens to a finished mix or master and says what to fix.
#include <juce_audio_utils/juce_audio_utils.h>
#include "Views.h"

using namespace vmu;

static juce::String versionString() { return JUCE_APPLICATION_VERSION_STRING; }

//==============================================================================
class MainComponent : public juce::AudioAppComponent, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    MainComponent()
    {
        setLookAndFeel (&lnf);
        formats.registerBasicFormats();

        addAndMakeVisible (openButton); openButton.getProperties().set ("primary", true);
        openButton.onClick = [this] { choose (false); };
        addAndMakeVisible (refButton); refButton.onClick = [this] { if (ref.loaded) clearRef(); else choose (true); };

        const auto& G = vmd::genreTargets();
        for (int i = 0; i < (int) G.size(); ++i)
        {
            auto* b = genreButtons.add (new juce::TextButton (TR (G[(size_t) i].name)));
            b->setClickingTogglesState (true); b->setRadioGroupId (11);
            b->onClick = [this, i] { if (genreButtons[i]->getToggleState()) { genre = i; rebuildReport(); } };
            addAndMakeVisible (b);
        }
        genreButtons[0]->setToggleState (true, juce::dontSendNotification);
        const char* modes[] = { "Otomatik", "Mix", "Master" };
        for (int i = 0; i < 3; ++i)
        {
            auto* b = modeButtons.add (new juce::TextButton (TR (modes[i])));
            b->setClickingTogglesState (true); b->setRadioGroupId (12);
            b->onClick = [this, i] { if (modeButtons[i]->getToggleState()) { mode = i; rebuildReport(); } };
            addAndMakeVisible (b);
        }
        modeButtons[0]->setToggleState (true, juce::dontSendNotification);
        modeButtons[0]->setTooltip (TR ("Mix mi master mı, ses seviyesinden kendisi tahmin eder"));

        const char* tabs[] = { "Frekans", "Ses yüksekliği", "Stereo" };
        for (int i = 0; i < 3; ++i)
        {
            auto* b = tabButtons.add (new juce::TextButton (TR (tabs[i])));
            b->setClickingTogglesState (true); b->setRadioGroupId (13);
            b->onClick = [this, i] { if (tabButtons[i]->getToggleState()) plot.setMode ((Plot::Mode) i); };
            addAndMakeVisible (b);
        }
        tabButtons[0]->setToggleState (true, juce::dontSendNotification);

        addAndMakeVisible (overview);
        addAndMakeVisible (plot);
        plot.onSeek = [this] (double t) { position.store (t); };
        addAndMakeVisible (findingsView);
        findingsView.setViewedComponent (&findingsHolder, false);
        findingsView.setScrollBarsShown (true, false);
        findingsView.setScrollBarThickness (8);

        addAndMakeVisible (playButton); playButton.getProperties().set ("primary", true);
        playButton.onClick = [this] { if (mine.loaded) playing.store (! playing.load()); };
        addAndMakeVisible (abButton); abButton.setClickingTogglesState (true);
        abButton.onClick = [this] { abButton.setButtonText (abButton.getToggleState() ? TR ("Dinlenen: REFERANS") : TR ("Dinlenen: SENİN ŞARKIN")); };
        addAndMakeVisible (matchToggle); matchToggle.setToggleState (true, juce::dontSendNotification);
        matchToggle.setTooltip (TR ("İki şarkıyı aynı ses yüksekliğinde dinle: \"yüksek olan daha iyi\" yanılgısını önler."));
        addAndMakeVisible (spotifyToggle);
        spotifyToggle.setTooltip (TR ("Spotify ve YouTube'un yaptığı gibi -14 LUFS'a ayarlanmış halini dinle."));
        addAndMakeVisible (saveButton); saveButton.onClick = [this] { saveReport(); };
        addAndMakeVisible (progress);
        progress.setColour (juce::ProgressBar::foregroundColourId, accent);
        progress.setColour (juce::ProgressBar::backgroundColourId, panel2);
        progress.setVisible (false);

        abButton.setButtonText (TR ("Dinlenen: SENİN ŞARKIN"));
        updateEnabled();
        setSize (1400, 900);
        setAudioChannels (0, 2);
        startTimerHz (30);
    }
    ~MainComponent() override
    {
        stopTimer();
        for (auto* w : { &workerMine, &workerRef }) if (*w) (*w)->stopThread (8000);
        shutdownAudio();
        setLookAndFeel (nullptr);
    }

    //==========================================================================
    void prepareToPlay (int, double sr) override { deviceRate = sr; }
    void releaseResources() override {}
    void getNextAudioBlock (const juce::AudioSourceChannelInfo& info) override
    {
        info.clearActiveBufferRegion();
        if (! playing.load()) return;
        const juce::SpinLock::ScopedTryLockType tl (audioLock);
        if (! tl.isLocked()) return;
        const bool useRef = abButton.getToggleState() && ref.loaded;
        Track& T = useRef ? ref : mine;
        if (! T.loaded) return;
        // gain: loudness match (to the quieter of the two) and/or streaming normalisation
        double gainDb = 0;
        if (spotifyToggle.getToggleState()) gainDb = std::min (-14.0 - T.M.integratedLufs, -1.0 - T.M.truePeakDb);
        else if (matchToggle.getToggleState() && ref.loaded)
        {
            const double target = std::min (mine.M.integratedLufs, ref.M.integratedLufs);
            gainDb = target - T.M.integratedLufs;
        }
        const float g = juce::Decibels::decibelsToGain ((float) gainDb);
        const int n = info.numSamples;
        const double t0 = position.load();
        const double ratio = T.rate / deviceRate;
        const long s0 = (long) std::floor (t0 * T.rate);
        for (int c = 0; c < juce::jmin (2, info.buffer->getNumChannels()); ++c)
        {
            float* out = info.buffer->getWritePointer (c, info.startSample);
            const int src = juce::jmin (c, T.audio.getNumChannels() - 1);
            if (s0 >= T.audio.getNumSamples()) break;
            const int avail = (int) (T.audio.getNumSamples() - s0);
            const float* in = T.audio.getReadPointer (src, (int) s0);
            if (std::abs (ratio - 1.0) < 1e-9) { for (int i = 0; i < juce::jmin (n, avail); ++i) out[i] = in[i] * g; }
            else { interp[c].reset(); interp[c].process (ratio, in, out, n, avail, 0); for (int i = 0; i < n; ++i) out[i] *= g; }
        }
        position.store (t0 + n / deviceRate);
        if (t0 > T.audio.getNumSamples() / T.rate) { playing.store (false); position.store (0.0); }
    }

    //==========================================================================
    void paint (juce::Graphics& g) override
    {
        velvet::design::paintBackdrop (g, getLocalBounds().toFloat(), vmu::palette());
        auto head = getLocalBounds().reduced (24, 0).removeFromTop (70);
        velvet::design::paintWordmark (g, head.removeFromLeft (420).toFloat().withTrimmedTop (13).withHeight (44.0f), "MixCheck", vmu::palette());
        g.setColour (dim); g.setFont (juce::FontOptions (14.0f));
        juce::String line2 = mine.loaded ? mine.name : TR ("Şarkını dinler, eksiklerini söyler, nasıl düzelteceğini anlatır.");
        if (ref.loaded) line2 << TR ("   |   referans: ") << ref.name;
        g.drawText (line2, head.withTrimmedRight (420), juce::Justification::centredLeft);
        g.setColour (dim); g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText (TR ("TÜR"), genreLabel, juce::Justification::centredLeft);
        g.drawText (TR ("DOSYA"), modeLabel, juce::Justification::centredLeft);
        g.setColour (text); g.setFont (juce::FontOptions (13.5f));
        g.drawFittedText (status, statusArea, juce::Justification::centredLeft, 1);
        if (mine.loaded && reportItems == 0)
        {
            g.setColour (dim); g.setFont (juce::FontOptions (14.0f));
            g.drawText (TR ("Dinleniyor..."), findingsView.getBounds(), juce::Justification::centred);
        }
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (24, 0);
        auto head = r.removeFromTop (70);
        openButton.setBounds (head.removeFromRight (170).withSizeKeepingCentre (170, 40));
        head.removeFromRight (10);
        refButton.setBounds (head.removeFromRight (190).withSizeKeepingCentre (190, 40));
        auto row = r.removeFromTop (44);
        genreLabel = row.removeFromLeft (40);
        auto modes = row.removeFromRight (300);
        modeLabel = modes.removeFromLeft (52);
        for (auto* b : modeButtons) b->setBounds (modes.removeFromLeft (modes.getWidth() / juce::jmax (1, (int) (3 - modeButtons.indexOf (b)))).reduced (3, 4));
        row.removeFromRight (16);
        const int gw = row.getWidth() / genreButtons.size();
        for (auto* b : genreButtons) b->setBounds (row.removeFromLeft (gw).reduced (3, 4));
        r.removeFromTop (10);
        auto bottom = r.removeFromBottom (56);
        r.removeFromBottom (10);
        auto left = r.removeFromLeft (440);
        overview.setBounds (left);
        r.removeFromLeft (14);
        auto tabs = r.removeFromTop (36);
        for (auto* b : tabButtons) b->setBounds (tabs.removeFromLeft (150).reduced (0, 2).withTrimmedRight (6));
        progress.setBounds (tabs.removeFromRight (240).reduced (0, 8));
        r.removeFromTop (6);
        plot.setBounds (r.removeFromTop (juce::jmax (240, r.getHeight() * 44 / 100)));
        r.removeFromTop (10);
        findingsView.setBounds (r);
        layoutFindings();
        // transport
        auto b = bottom.reduced (0, 8);
        playButton.setBounds (b.removeFromLeft (110));
        b.removeFromLeft (10);
        abButton.setBounds (b.removeFromLeft (230));
        b.removeFromLeft (14);
        matchToggle.setBounds (b.removeFromLeft (230));
        spotifyToggle.setBounds (b.removeFromLeft (250));
        saveButton.setBounds (b.removeFromRight (170));
        statusArea = b.reduced (10, 0);
    }

    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k == juce::KeyPress::spaceKey) { if (mine.loaded) playing.store (! playing.load()); return true; }
        if (k.getTextCharacter() == 'a' || k.getTextCharacter() == 'A') { if (ref.loaded) { abButton.setToggleState (! abButton.getToggleState(), juce::sendNotification); } return true; }
        return false;
    }
    bool isInterestedInFileDrag (const juce::StringArray& files) override
    {
        for (auto& f : files) if (formats.findFormatForFileExtension (juce::File (f).getFileExtension()) != nullptr) return true;
        return false;
    }
    void filesDropped (const juce::StringArray& files, int x, int) override
    {
        juce::StringArray ok;
        for (auto& f : files) if (formats.findFormatForFileExtension (juce::File (f).getFileExtension()) != nullptr) ok.add (f);
        if (ok.isEmpty()) return;
        // two files: first = song, second = reference; dropping on the right half with a song loaded = reference
        if (ok.size() >= 2) { load (juce::File (ok[0]), false); load (juce::File (ok[1]), true); return; }
        load (juce::File (ok[0]), mine.loaded && x > getWidth() * 2 / 3);
    }

    // a file given on the command line ("Open with", dropped on the program's icon)
    void openFile (const juce::File& f, bool asRef) { load (f, asRef); }

   #ifdef VELVET_LENS_RENDER
    void testLoad (const juce::File& f, bool asRef) { load (f, asRef); }
    bool testBusy() const { return (workerMine && workerMine->isThreadRunning()) || (workerRef && workerRef->isThreadRunning()); }
    void testGenre (int g) { genreButtons[g]->setToggleState (true, juce::sendNotification); }
    void testTab (int t) { tabButtons[t]->setToggleState (true, juce::sendNotification); }
    void testSelect (int i) { if (i < cards.size()) cards[i]->onClick(); }
   #endif

private:
    struct Track
    {
        juce::AudioBuffer<float> audio;
        double rate = 44100;
        juce::String name;
        juce::File file;
        vmd::Measurements M;
        bool loaded = false, measured = false;
    };

    void choose (bool asRef)
    {
        chooser = std::make_unique<juce::FileChooser> (asRef ? TR ("Referans şarkı seç") : TR ("Şarkı seç"),
                                                       juce::File::getSpecialLocation (juce::File::userMusicDirectory), formats.getWildcardForAllFormats());
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this, asRef] (const juce::FileChooser& fc) { if (fc.getResult().existsAsFile()) load (fc.getResult(), asRef); });
    }

    void load (const juce::File& f, bool asRef)
    {
        std::unique_ptr<juce::AudioFormatReader> rd (formats.createReaderFor (f));
        if (rd == nullptr) { juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Velvet MixCheck", TR ("Bu dosya açılamadı.")); return; }
        if (rd->lengthInSamples > (juce::int64) rd->sampleRate * 60 * 20) { juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Velvet MixCheck", TR ("Şarkı 20 dakikadan uzun olamaz.")); return; }
        auto& W = asRef ? workerRef : workerMine;
        if (W && W->isThreadRunning()) return;
        juce::AudioBuffer<float> b (2, (int) rd->lengthInSamples);
        rd->read (&b, 0, b.getNumSamples(), 0, true, true);
        if (rd->numChannels == 1) b.copyFrom (1, 0, b, 0, 0, b.getNumSamples());
        playing.store (false);
        {
            const juce::SpinLock::ScopedLockType sl (audioLock);
            Track& T = asRef ? ref : mine;
            T.audio = std::move (b); T.rate = rd->sampleRate; T.name = f.getFileNameWithoutExtension(); T.file = f; T.loaded = true; T.measured = false;
        }
        if (! asRef) position.store (0.0);
        Track& T = asRef ? ref : mine;
        std::vector<float> L (T.audio.getReadPointer (0), T.audio.getReadPointer (0) + T.audio.getNumSamples());
        std::vector<float> R (T.audio.getReadPointer (1), T.audio.getReadPointer (1) + T.audio.getNumSamples());
        const double rate = T.rate;
        status = asRef ? TR ("Referans dinleniyor...") : TR ("Şarkı dinleniyor...");
        progress.setVisible (true); progressValue = 0;
        if (! asRef) { reportItems = 0; clearCards(); }
        updateEnabled();
        repaint();
        juce::Component::SafePointer<MainComponent> safe (this);
        W = std::make_unique<Fn> ([safe, L = std::move (L), R = std::move (R), rate, asRef]
        {
            vmd::Meter m;
            auto M = std::make_shared<vmd::Measurements> (m.measure (L, R, rate, [safe] (float p) { juce::MessageManager::callAsync ([safe, p] { if (safe) safe->progressValue = p; }); }));
            juce::MessageManager::callAsync ([safe, M, asRef] { if (safe) safe->measured (*M, asRef); });
        });
        W->startThread();
    }

    void measured (const vmd::Measurements& M, bool asRef)
    {
        Track& T = asRef ? ref : mine;
        T.M = M; T.measured = true;
        progress.setVisible (! ((! workerMine || ! workerMine->isThreadRunning()) && (! workerRef || ! workerRef->isThreadRunning())));
        if (! M.valid) status = TR ("Dosya çok kısa ya da boş.");
        rebuildReport();
        updateEnabled();
    }

    void clearRef()
    {
        playing.store (false);
        { const juce::SpinLock::ScopedLockType sl (audioLock); ref = Track(); }
        abButton.setToggleState (false, juce::dontSendNotification);
        abButton.setButtonText (TR ("Dinlenen: SENİN ŞARKIN"));
        rebuildReport();
        updateEnabled();
    }

    void rebuildReport()
    {
        if (! mine.measured || ! mine.M.valid) { overview.set (nullptr, nullptr, nullptr); plot.set (nullptr, nullptr, genre, false); repaint(); return; }
        const vmd::Measurements* r = (ref.loaded && ref.measured && ref.M.valid) ? &ref.M : nullptr;
        report = vmd::makeReport (mine.M, genre, mode, r);
        overview.set (&mine.M, &report, r);
        plot.set (&mine.M, r, genre, report.looksLikeMix);
        plot.setMarker (0, -1);
        clearCards();
        for (auto& f : report.findings)
        {
            auto* c = cards.add (new FindingCard (f));
            const int idx = cards.size() - 1;
            c->onClick = [this, idx] { selectCard (idx); };
            findingsHolder.addAndMakeVisible (c);
        }
        reportItems = (int) report.findings.size();
        status = juce::String (mine.M.integratedLufs, 1) + " LUFS  |  " + juce::String (mine.M.truePeakDb, 1) + " dBTP  |  " + U (vmd::fmtTime (mine.M.duration));
        layoutFindings();
        repaint();
    }

    void selectCard (int i)
    {
        for (int k = 0; k < cards.size(); ++k) { cards[k]->selected = k == i; cards[k]->repaint(); }
        const auto& f = cards[i]->f;
        plot.setMarker (f.freqHz, f.timeSec);
        if (f.freqHz > 0 && f.cat != vmd::Cat::Stereo) tabButtons[0]->setToggleState (true, juce::sendNotification);
        else if (f.cat == vmd::Cat::Stereo) tabButtons[2]->setToggleState (true, juce::sendNotification);
        else if (f.timeSec >= 0 || f.cat == vmd::Cat::Loudness || f.cat == vmd::Cat::Dynamics) tabButtons[1]->setToggleState (true, juce::sendNotification);
        if (f.timeSec >= 0) position.store (f.timeSec);
    }

    void clearCards() { findingsHolder.removeAllChildren(); cards.clear(); }
    void layoutFindings()
    {
        const int w = findingsView.getWidth() - 12;
        int y = 0;
        for (auto* c : cards) { const int h = c->heightFor (w); c->setBounds (0, y, w, h); y += h + 2; }
        findingsHolder.setSize (juce::jmax (1, w), juce::jmax (1, y));
    }

    void saveReport()
    {
        if (! mine.measured) return;
        juce::String txt;
        txt << "Velvet MixCheck " << versionString() << "\n" << mine.name << "\n";
        txt << TR ("Tür: ") << TR (vmd::genreTargets()[(size_t) genre].name) << "   " << TR ("Puan: ") << report.score << "/100\n";
        txt << juce::String (mine.M.integratedLufs, 1) << " LUFS, true peak " << juce::String (mine.M.truePeakDb, 1) << " dBTP, PLR " << juce::String (mine.M.plr, 1) << " dB, LRA " << juce::String (mine.M.lra, 1) << " LU\n";
        if (ref.measured) txt << TR ("Referans: ") << ref.name << " (" << juce::String (ref.M.integratedLufs, 1) << " LUFS)\n";
        txt << "\n" << U (report.summary) << "\n\n";
        for (auto& f : report.findings)
        {
            txt << "[" << sevName (f.severity) << "] " << U (vmd::catName (f.cat)) << ": " << U (f.title) << "\n" << U (f.detail) << "\n";
            if (! f.fix.empty()) txt << TR ("Ne yapmalı: ") << U (f.fix) << "\n";
            txt << "\n";
        }
        auto start = (mine.file.existsAsFile() ? mine.file.getParentDirectory() : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory))
                         .getChildFile (juce::File::createLegalFileName (mine.name + TR (" - Velvet MixCheck raporu.txt")));
        chooser = std::make_unique<juce::FileChooser> (TR ("Raporu kaydet"), start, "*.txt");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                              [txt] (const juce::FileChooser& fc) { auto f = fc.getResult(); if (f != juce::File()) f.withFileExtension ("txt").replaceWithText (txt, false, false, "\r\n"); });
    }

    void updateEnabled()
    {
        playButton.setEnabled (mine.loaded);
        abButton.setEnabled (ref.loaded);
        matchToggle.setEnabled (ref.loaded);
        saveButton.setEnabled (mine.measured);
        refButton.setButtonText (ref.loaded ? TR ("Referansı kaldır") : TR ("Referans ekle"));
    }

    void timerCallback() override
    {
        plot.setPlayhead (position.load());
        playButton.setButtonText (playing.load() ? TR ("Durdur") : TR ("Çal"));
        if (progress.isVisible()) progress.repaint();
    }

    struct Fn : juce::Thread
    {
        explicit Fn (std::function<void()> f) : juce::Thread ("measure"), fn (std::move (f)) {}
        void run() override { fn(); }
        std::function<void()> fn;
    };

    LnF lnf;
    juce::AudioFormatManager formats;
    juce::TextButton openButton { TR ("Şarkı aç") }, refButton { TR ("Referans ekle") };
    juce::OwnedArray<juce::TextButton> genreButtons, modeButtons, tabButtons;
    Overview overview;
    Plot plot;
    juce::Viewport findingsView;
    juce::Component findingsHolder;
    juce::OwnedArray<FindingCard> cards;
    juce::TextButton playButton { TR ("Çal") }, abButton, saveButton { TR ("Raporu kaydet") };
    juce::ToggleButton matchToggle { TR ("Ses seviyelerini eşitle") }, spotifyToggle { TR ("Spotify'daki gibi dinle (-14)") };
    double progressValue = 0;
    juce::ProgressBar progress { progressValue };
    juce::Rectangle<int> genreLabel, modeLabel, statusArea;
    juce::String status;
    std::unique_ptr<juce::FileChooser> chooser;

    Track mine, ref;
    juce::SpinLock audioLock;
    std::atomic<double> position { 0.0 };
    std::atomic<bool> playing { false };
    double deviceRate = 48000;
    juce::LagrangeInterpolator interp[2];
    vmd::Report report;
    int genre = 0, mode = 0, reportItems = 0;
    std::unique_ptr<Fn> workerMine, workerRef;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};

//==============================================================================
class VelvetLensApplication : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return "Velvet MixCheck"; }
    const juce::String getApplicationVersion() override { return versionString(); }
    bool moreThanOneInstanceAllowed() override { return true; }
    void initialise (const juce::String& commandLine) override
    {
        window = std::make_unique<Window>();
        // "Open with" / a file dropped on the program: the first file is the song, a second one the reference
        int n = 0;
        for (auto arg : juce::StringArray::fromTokens (commandLine, true))
        {
            const juce::File f (arg.unquoted());
            if (! f.existsAsFile()) continue;
            if (auto* mc = dynamic_cast<MainComponent*> (window->getContentComponent()))
                mc->openFile (f, n > 0);
            if (++n == 2) break;
        }
    }
    void shutdown() override { window = nullptr; }
    void systemRequestedQuit() override { quit(); }
    struct Window : juce::DocumentWindow
    {
        Window() : juce::DocumentWindow ("Velvet MixCheck", bg, juce::DocumentWindow::allButtons)
        {
            setUsingNativeTitleBar (true);
            setContentOwned (new MainComponent(), true);
            setResizable (true, true);
            setResizeLimits (1150, 760, 4000, 3000);
            centreWithSize (getWidth(), getHeight());
            setVisible (true);
        }
        void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }
    };
    std::unique_ptr<Window> window;
};

#ifdef VELVET_LENS_RENDER
#include VELVET_LENS_RENDER
#else
START_JUCE_APPLICATION (VelvetLensApplication)
#endif
