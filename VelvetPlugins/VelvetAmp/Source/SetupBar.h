#pragma once

// Velvet Amp – preset bar with the user's own setups.
// The arrows step through the factory presets and then the saved setups; a click on the name opens
// a menu to load, save and manage setups. Everything happens inside the plugin window (no extra
// desktop windows), so it behaves the same in the standalone app and in FL Studio or any other DAW.

#include "PluginProcessor.h"
#include "UI.h"

namespace vav
{

//==============================================================================
// Small in-window dialog that asks for a setup name.
class SetupNameDialog : public juce::Component
{
public:
    std::function<void (const juce::String&)> onSave;

    SetupNameDialog()
    {
        using namespace velvet::ui;
        nameBox.setColour (juce::TextEditor::backgroundColourId, juce::Colours::black.withAlpha (0.45f));
        nameBox.setColour (juce::TextEditor::outlineColourId, juce::Colours::white.withAlpha (0.12f));
        nameBox.setColour (juce::TextEditor::focusedOutlineColourId, accentA.withAlpha (0.7f));
        nameBox.setFont (juce::FontOptions (16.0f));
        nameBox.setInputRestrictions (60, {});
        nameBox.onTextChange = [this] { refresh(); };
        nameBox.onReturnKey = [this] { save(); };
        nameBox.onEscapeKey = [this] { close(); };
        saveButton.onClick = [this] { save(); };
        cancelButton.onClick = [this] { close(); };
        for (auto* c : { (juce::Component*) &nameBox, (juce::Component*) &saveButton, (juce::Component*) &cancelButton })
            addAndMakeVisible (c);
        setInterceptsMouseClicks (true, true);
    }

    void open (const juce::String& suggested)
    {
        setVisible (true);
        toFront (true);
        nameBox.setText (suggested, false);
        nameBox.selectAll();
        nameBox.grabKeyboardFocus();
        refresh();
    }

    void close() { setVisible (false); }

    void paint (juce::Graphics& g) override
    {
        using namespace velvet::ui;
        g.fillAll (juce::Colours::black.withAlpha (0.55f));
        const auto box = boxArea().toFloat();
        g.setColour (panelDark.brighter (0.1f));
        g.fillRoundedRectangle (box, 14.0f);
        g.setColour (accentA.withAlpha (0.5f));
        g.drawRoundedRectangle (box, 14.0f, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.9f));
        g.setFont (juce::FontOptions (17.0f, juce::Font::bold));
        g.drawText ("SAVE SETUP", box.reduced (22.0f, 14.0f).removeFromTop (26.0f), juce::Justification::centredLeft);
        g.setFont (juce::FontOptions (12.0f));
        g.setColour (exists ? accentB : juce::Colours::white.withAlpha (0.45f));
        g.drawText (exists ? "A setup with this name exists. Replace overwrites it."
                           : "Saved to Documents/Velvet Amp/Setups, so it shows up in the app and in your DAW.",
                    box.reduced (22.0f, 0.0f).withTrimmedTop (112.0f).withHeight (20.0f), juce::Justification::centredLeft);
    }

    void resized() override
    {
        auto b = boxArea().reduced (22, 14);
        b.removeFromTop (34);
        nameBox.setBounds (b.removeFromTop (34));
        auto buttons = b.removeFromBottom (32);
        saveButton.setBounds (buttons.removeFromRight (110));
        buttons.removeFromRight (10);
        cancelButton.setBounds (buttons.removeFromRight (110));
    }

    void mouseDown (const juce::MouseEvent& e) override { if (! boxArea().contains (e.getPosition())) close(); }

private:
    juce::Rectangle<int> boxArea() const { return getLocalBounds().withSizeKeepingCentre (juce::jmin (520, getWidth() - 40), 190); }

    void refresh()
    {
        const auto name = nameBox.getText().trim();
        exists = name.isNotEmpty() && va::UserSetups::fileFor (name).existsAsFile();
        saveButton.setButtonText (exists ? "REPLACE" : "SAVE");
        saveButton.setEnabled (name.isNotEmpty());
        repaint();
    }

    void save()
    {
        const auto name = nameBox.getText().trim();
        if (name.isEmpty()) return;
        close();
        if (onSave) onSave (name);
    }

    juce::TextEditor nameBox;
    juce::TextButton saveButton { "SAVE" }, cancelButton { "CANCEL" };
    bool exists = false;
};

//==============================================================================
class SetupBar : public juce::Component, private juce::Timer
{
public:
    // the editor gives the dialog a place in the window
    std::function<void (const juce::String& suggested)> showSaveDialog;

    explicit SetupBar (VelvetAmpAudioProcessor& p) : proc (p)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        startTimerHz (15);
        // setups made before 1.3.0 (standalone app) show up in MY SETUPS without any extra step
        if (const int n = proc.importOldSetups (false); n > 0)
            flash (juce::String (n) + (n == 1 ? " old setup added to MY SETUPS" : " old setups added to MY SETUPS"));
    }
    ~SetupBar() override { stopTimer(); }

    void save (const juce::String& name)
    {
        flash (proc.saveUserSetup (name) ? "Saved" : "Could not save the setup");
    }

    void paint (juce::Graphics& g) override
    {
        using namespace velvet::ui;
        const auto b = getLocalBounds().toFloat().reduced (1.0f);
        const float r = b.getHeight() * 0.5f;
        g.setColour (panelDark);
        g.fillRoundedRectangle (b, r);
        g.setColour (accentA.withAlpha (0.25f + 0.25f * hoverAmt));
        g.drawRoundedRectangle (b, r, 1.0f);

        auto arrow = [&] (juce::Rectangle<float> a, bool isLeft, bool hot)
        {
            juce::Path t;
            const auto c = a.getCentre();
            if (isLeft) t.addTriangle (c.x + 4, c.y - 6, c.x + 4, c.y + 6, c.x - 4, c.y);
            else        t.addTriangle (c.x - 4, c.y - 6, c.x - 4, c.y + 6, c.x + 4, c.y);
            g.setColour ((hot ? accentB : juce::Colours::white).withAlpha (hot ? 1.0f : 0.6f));
            g.fillPath (t);
        };
        arrow (arrowArea (true), true, hoverZone == 0);
        arrow (arrowArea (false), false, hoverZone == 2);

        const bool showMsg = message.isNotEmpty() && juce::Time::getMillisecondCounter() < messageUntil;
        const auto user = proc.getUserSetupName();
        g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        g.setColour (showMsg ? accentB : (user.isNotEmpty() ? accentA.brighter (0.4f) : juce::Colours::white.withAlpha (0.9f)));
        g.drawFittedText (showMsg ? message : (user.isNotEmpty() ? user : proc.getProgramName (proc.getCurrentProgram())),
                          b.reduced (36.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (arrowArea (true).contains (e.position))       step (-1);
        else if (arrowArea (false).contains (e.position)) step (1);
        else showMenu();
        repaint();
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const int z = arrowArea (true).contains (e.position) ? 0 : (arrowArea (false).contains (e.position) ? 2 : 1);
        if (z != hoverZone) { hoverZone = z; repaint(); }
    }
    void mouseEnter (const juce::MouseEvent&) override { hovering = true; }
    void mouseExit (const juce::MouseEvent&) override  { hovering = false; hoverZone = 1; repaint(); }

private:
    enum { idSave = 1, idLoadFile, idImport, idFolder, idRescan, idFactory = 1000, idUser = 2000 };

    // factory presets first, then the user's setups
    void step (int dir)
    {
        const auto setups = va::UserSetups::list();
        const int n = proc.getNumPrograms(), total = n + setups.size();
        int pos = proc.getCurrentProgram();
        const auto user = proc.getUserSetupName();
        if (user.isNotEmpty())
            for (int k = 0; k < setups.size(); ++k)
                if (setups[k].getFileNameWithoutExtension() == user) { pos = n + k; break; }
        pos = (pos + dir + total) % total;
        if (pos < n) proc.selectFactoryPreset (pos);
        else loadSetup (setups[pos - n]);
    }

    void loadSetup (const juce::File& f)
    {
        if (! proc.loadUserSetup (f)) flash ("Not a Velvet Citadel setup");
    }

    void showMenu()
    {
        const auto setups = va::UserSetups::list();
        const auto user = proc.getUserSetupName();
        const int n = proc.getNumPrograms(), cur = proc.getCurrentProgram();

        juce::PopupMenu menu;
        menu.addSectionHeader ("MY SETUPS");
        if (setups.isEmpty()) menu.addItem (-1, "(none saved yet)", false);
        for (int k = 0; k < setups.size(); ++k)
            menu.addItem (idUser + k, setups[k].getFileNameWithoutExtension(), true, setups[k].getFileNameWithoutExtension() == user);
        menu.addSeparator();
        menu.addItem (idSave, "Save Setup...");
        menu.addItem (idLoadFile, "Load Setup File...");
        if (VelvetAmpAudioProcessor::hasStandaloneSetup())
            menu.addItem (idImport, "Load Last Standalone Setup");
        if (VelvetAmpAudioProcessor::hasStandaloneSetup())
            menu.addItem (idRescan, "Find Old Setups");
        menu.addItem (idFolder, "Open Setups Folder");
        menu.addSeparator();
        menu.addSectionHeader ("FACTORY PRESETS");
        for (int i = 0; i < n; ++i) menu.addItem (idFactory + i, proc.getProgramName (i), true, user.isEmpty() && i == cur);

        juce::Component::SafePointer<SetupBar> safe (this);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe, setups] (int res)
        {
            if (safe == nullptr || res <= 0) return;
            auto& self = *safe;
            if (res >= idUser)              self.loadSetup (setups[res - idUser]);
            else if (res >= idFactory)      self.proc.selectFactoryPreset (res - idFactory);
            else if (res == idSave)         { if (self.showSaveDialog) self.showSaveDialog (self.proc.getUserSetupName()); }
            else if (res == idLoadFile)     self.chooseFile();
            else if (res == idImport)       self.flash (self.proc.importStandaloneSetup() ? "Loaded - use Save Setup to keep it" : "No standalone setup found");
            else if (res == idRescan)
            {
                const int n = self.proc.importOldSetups (true);
                self.flash (n > 0 ? juce::String (n) + " old setup(s) added to MY SETUPS" : "No new old setups found");
            }
            else if (res == idFolder)       { va::UserSetups::dir().createDirectory(); va::UserSetups::dir().startAsProcess(); }
            self.repaint();
        });
    }

    void chooseFile()
    {
        auto start = va::UserSetups::dir();
        if (! start.isDirectory()) start = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
        chooser = std::make_unique<juce::FileChooser> ("Load a Velvet Citadel setup", start, "*");
        juce::Component::SafePointer<SetupBar> safe (this);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe] (const juce::FileChooser& fc)
        {
            if (safe == nullptr) return;
            const auto f = fc.getResult();
            if (! f.existsAsFile()) return;
            if (! safe->proc.loadUserSetup (f)) { safe->flash ("Not a Velvet Citadel setup"); return; }
            // a setup from elsewhere (e.g. saved with the standalone app's Options menu) is copied into the
            // setups folder once, so it is listed under MY SETUPS from now on, in the app and in the DAW
            const auto name = f.getFileNameWithoutExtension();
            if (! f.isAChildOf (va::UserSetups::dir()) && ! va::UserSetups::fileFor (name).existsAsFile())
                safe->proc.saveUserSetup (name);
            safe->repaint();
        });
    }

    void flash (const juce::String& m) { message = m; messageUntil = juce::Time::getMillisecondCounter() + 2500; repaint(); }

    juce::Rectangle<float> arrowArea (bool left) const
    {
        const auto b = getLocalBounds().toFloat();
        return left ? b.withWidth (34.0f) : b.withLeft (b.getRight() - 34.0f);
    }
    void timerCallback() override { hoverAmt += ((hovering ? 1.0f : 0.0f) - hoverAmt) * 0.3f; repaint(); }

    VelvetAmpAudioProcessor& proc;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::String message;
    juce::uint32 messageUntil = 0;
    float hoverAmt = 0.0f;
    bool hovering = false;
    int hoverZone = 1;
};

} // namespace vav
