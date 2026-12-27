#pragma once

// Velvet Yakamoz – preset browser (2.1): search, categories, genre / character tags, favourites, user presets.
// The library model (PresetLibrary) is shared with the header's previous / next buttons, which step through the
// browser's current filtered list. List boxes paint only the visible rows, so 400+ entries stay instant.

#include "PluginProcessor.h"
#include "UI.h"
#include "SynthViews.h"
#include <set>

//==============================================================================
class PresetLibrary
{
public:
    struct Entry
    {
        int program = -1;                 // factory program, or -1 for a user preset
        juce::File file;                  // user preset file
        juce::String name, category, tags, desc;
        std::string hay;                  // folded search text
        juce::String key() const { return program >= 0 ? "factory:" + name : "user:" + file.getFileName(); }
        bool isUser() const { return program < 0; }
    };

    static constexpr const char* kAll = "*all";
    static constexpr const char* kFavourites = "*fav";
    static constexpr const char* kUser = "*user";

    PresetLibrary() { loadFavourites(); rebuild(); }

    void rebuild()
    {
        entries.clear();
        const auto& list = vsynth::factoryPresets();
        for (int i = 0; i < (int) list.size(); ++i)
        {
            const auto& fp = list[(size_t) i];
            Entry e;
            e.program = i;
            e.name = juce::String::fromUTF8 (fp.name);
            e.category = juce::String::fromUTF8 (fp.category);
            e.tags = juce::String::fromUTF8 (fp.tags);
            e.desc = juce::String::fromUTF8 (fp.desc);
            e.hay = vsynth::presetHaystack (fp.name, fp.category, fp.tags, fp.desc);
            entries.push_back (std::move (e));
        }
        auto files = VelvetSynthAudioProcessor::userPresetFolder().findChildFiles (juce::File::findFiles, false, "*.vsynth");
        files.sort();
        for (const auto& f : files)
        {
            Entry e;
            e.file = f;
            e.name = f.getFileNameWithoutExtension();
            e.category = kUser;
            e.desc = T ("Kendi kaydettiğin preset (Belgeler/Velvet Synth/Presets).");
            e.hay = vsynth::presetHaystack (e.name.toRawUTF8(), "", "", T ("benim kendi kullanıcı").toRawUTF8());
            entries.push_back (std::move (e));
        }
        applyFilter();
    }

    void applyFilter()
    {
        filtered.clear();
        const std::string q = query.toStdString();
        for (int i = 0; i < (int) entries.size(); ++i)
        {
            const auto& e = entries[(size_t) i];
            if (category == kFavourites) { if (! isFavourite (e)) continue; }
            else if (category == kUser) { if (! e.isUser()) continue; }
            else if (category != kAll && e.category != category) continue;
            bool tagsOk = true;
            for (const auto& t : tags)
                if (! vsynth::hasTag (e.tags.toRawUTF8(), t.toRawUTF8())) { tagsOk = false; break; }
            if (! tagsOk) continue;
            if (q.size() > 0 && ! vsynth::matchesQuery (e.hay, q)) continue;
            filtered.push_back (i);
        }
    }

    bool hasFilter() const { return query.isNotEmpty() || category != kAll || ! tags.empty(); }
    int countIn (const juce::String& cat) const
    {
        int n = 0;
        for (const auto& e : entries)
            if (cat == kAll || (cat == kFavourites && isFavourite (e)) || (cat == kUser && e.isUser()) || e.category == cat) ++n;
        return n;
    }

    // favourites: Documents/Velvet Synth/favourites.xml
    static juce::File favouritesFile()
    {
        return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Velvet Synth").getChildFile ("favourites.xml");
    }
    bool isFavourite (const Entry& e) const { return favourites.count (e.key()) > 0; }
    void toggleFavourite (const Entry& e)
    {
        const auto k = e.key();
        if (favourites.count (k) > 0) favourites.erase (k); else favourites.insert (k);
        saveFavourites();
    }
    void loadFavourites()
    {
        favourites.clear();
        if (auto xml = juce::XmlDocument::parse (favouritesFile()))
            for (auto* c : xml->getChildIterator())
                if (c->hasTagName ("FAVOURITE")) favourites.insert (c->getStringAttribute ("id"));
    }
    void saveFavourites() const
    {
        juce::XmlElement root ("VELVET_SYNTH_FAVOURITES");
        for (const auto& k : favourites) root.createNewChildElement ("FAVOURITE")->setAttribute ("id", k);
        favouritesFile().getParentDirectory().createDirectory();
        root.writeTo (favouritesFile());
    }

    // the entry index that matches the processor's current sound, or -1
    int currentEntry (const VelvetSynthAudioProcessor& p) const
    {
        const auto name = p.getPresetName();
        const int prog = const_cast<VelvetSynthAudioProcessor&> (p).getCurrentProgram();
        for (int i = 0; i < (int) entries.size(); ++i)
            if (entries[(size_t) i].program == prog && entries[(size_t) i].name == name) return i;
        for (int i = 0; i < (int) entries.size(); ++i)
            if (entries[(size_t) i].isUser() && entries[(size_t) i].name == name) return i;
        return -1;
    }

    static juce::String categoryLabel (const juce::String& id)
    {
        if (id == kUser) return T ("Benim presetlerim");
        if (const char* l = vsynth::labelFor (vsynth::presetCategories(), id.toStdString())) return T (l);
        return id;
    }
    static juce::String tagLabel (const juce::String& id)
    {
        if (const char* l = vsynth::labelFor (vsynth::genreTags(), id.toStdString())) return T (l);
        if (const char* l = vsynth::labelFor (vsynth::characterTags(), id.toStdString())) return T (l);
        return id;
    }

    std::vector<Entry> entries;
    std::vector<int> filtered;
    juce::String query, category { kAll };
    std::set<juce::String> tags;

private:
    std::set<juce::String> favourites;
};

//==============================================================================
// Flow of toggle chips (genre and character tags)
class TagChips : public juce::Component, public juce::SettableTooltipClient
{
public:
    std::function<void()> onChange;

    explicit TagChips (PresetLibrary& l) : lib (l)
    {
        for (const auto& t : vsynth::genreTags())     chips.push_back ({ t.id, T (t.label), true, {} });
        for (const auto& t : vsynth::characterTags()) chips.push_back ({ t.id, T (t.label), false, {} });
        setTooltip (T ("Etiketler: bir ya da birkaç tür ve karakter seç; yalnız hepsini taşıyan presetler listelenir. Tekrar tıklayınca kalkar."));
    }

    int layoutHeight (int width)
    {
        juce::Font f (velvet::design::font (11.5f, velvet::design::Weight::semibold));
        const float x0 = 64.0f;
        float x = x0, y = 0.0f;
        bool lastGenre = true;
        for (auto& c : chips)
        {
            if (c.genre != lastGenre) { x = x0; y += 30.0f; lastGenre = c.genre; }
            juce::GlyphArrangement ga;
            ga.addLineOfText (f, c.label, 0.0f, 0.0f);
            const float w = ga.getBoundingBox (0, -1, true).getWidth() + 20.0f;
            if (x + w > (float) width && x > x0) { x = x0; y += 27.0f; }
            c.bounds = { x, y + 2.0f, w, 23.0f };
            x += w + 5.0f;
        }
        return juce::roundToInt (y + 28.0f);
    }

    void resized() override { layoutHeight (getWidth()); }

    void paint (juce::Graphics& g) override
    {
        g.setFont (velvet::design::captionFont (9.5f));
        g.setColour (velvet::design::ink::muted());
        bool first = true, lastGenre = true;
        for (const auto& c : chips)
            if (first || c.genre != lastGenre)
            {
                g.drawText (c.genre ? T ("TÜR") : T ("KARAKTER"), juce::Rectangle<float> (0.0f, c.bounds.getY(), 60.0f, c.bounds.getHeight()),
                            juce::Justification::centredLeft);
                first = false; lastGenre = c.genre;
            }
        g.setFont (velvet::design::font (11.5f, velvet::design::Weight::semibold));
        for (int i = 0; i < (int) chips.size(); ++i)
        {
            const auto& c = chips[(size_t) i];
            const bool on = lib.tags.count (c.id) > 0;
            const auto r = c.bounds;
            if (on)
            {
                g.setGradientFill (juce::ColourGradient (velvet::ui::accentA.withAlpha (0.9f), r.getX(), r.getY(),
                                                         velvet::ui::accentB.withAlpha (0.9f), r.getRight(), r.getBottom(), false));
                g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
            }
            else
            {
                g.setColour (juce::Colours::black.withAlpha (0.3f));
                g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
                g.setColour (juce::Colours::white.withAlpha (i == hover ? 0.3f : 0.1f));
                g.drawRoundedRectangle (r.reduced (0.5f), r.getHeight() * 0.5f, 1.0f);
            }
            g.setColour (on ? velvet::design::ink::onAccent() : velvet::design::ink::secondary());
            g.drawText (c.label, r, juce::Justification::centred);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int i = chipAt (e.position);
        if (i < 0) return;
        const auto& id = chips[(size_t) i].id;
        if (lib.tags.count (id) > 0) lib.tags.erase (id); else lib.tags.insert (id);
        repaint();
        if (onChange) onChange();
    }
    void mouseMove (const juce::MouseEvent& e) override { const int i = chipAt (e.position); if (i != hover) { hover = i; repaint(); } }
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }

private:
    struct Chip { juce::String id, label; bool genre; juce::Rectangle<float> bounds; };
    int chipAt (juce::Point<float> p) const
    {
        for (int i = 0; i < (int) chips.size(); ++i) if (chips[(size_t) i].bounds.contains (p)) return i;
        return -1;
    }
    PresetLibrary& lib;
    std::vector<Chip> chips;
    int hover = -1;
};

//==============================================================================
class PresetBrowser : public juce::Component
{
public:
    std::function<void (const PresetLibrary::Entry&)> onLoad;   // preview / load an entry
    std::function<void()> onClose;

    PresetBrowser (VelvetSynthAudioProcessor& p, PresetLibrary& l)
        : proc (p), lib (l), chips (l), categoryModel (*this), resultModel (*this)
    {
        setWantsKeyboardFocus (true);

        search.setTextToShowWhenEmpty (T ("Ara: isim, tür, etiket ya da açıklama (ör. \"koyu bas\", \"synthwave lead\")"),
                                       velvet::design::ink::faint());
        search.setFont (velvet::design::font (14.0f));
        search.setColour (juce::TextEditor::backgroundColourId, juce::Colours::black.withAlpha (0.35f));
        search.setColour (juce::TextEditor::outlineColourId, juce::Colours::white.withAlpha (0.10f));
        search.setColour (juce::TextEditor::focusedOutlineColourId, velvet::ui::accentA.withAlpha (0.6f));
        search.setColour (juce::TextEditor::textColourId, velvet::design::ink::primary());
        search.setIndents (12, 10);
        search.setTooltip (T ("Yazdıkça liste süzülür. Büyük/küçük harf ve Türkçe harfler fark etmez (\"isik\" = \"Işık\"). "
                              "Oklar seçer ve dinletir, Enter yükleyip kapatır, Esc kapatır."));
        search.onTextChange = [this] { lib.query = search.getText(); refresh (true); };
        search.onKey = [this] (const juce::KeyPress& k) { return handleKey (k); };
        addAndMakeVisible (search);

        for (auto* b : { &clearButton, &closeButton, &loadButton, &favButton, &prevButton, &nextButton })
            addAndMakeVisible (*b);
        clearButton.setButtonText (T ("FİLTRELERİ TEMİZLE"));
        closeButton.setButtonText (T ("KAPAT"));
        loadButton.setButtonText (T ("YÜKLE VE KAPAT"));
        favButton.setButtonText (T ("FAVORİ"));
        prevButton.setButtonText ("<");
        nextButton.setButtonText (">");
        clearButton.setTooltip (T ("Aramayı, kategoriyi ve etiketleri sıfırlar."));
        closeButton.setTooltip (T ("Tarayıcıyı kapatır (Esc). Son seçtiğin preset yüklü kalır."));
        loadButton.setTooltip (T ("Seçili preseti yükler ve tarayıcıyı kapatır (Enter ya da çift tık)."));
        favButton.setTooltip (T ("Seçili preseti favorilere ekler ya da çıkarır (listede yıldıza tıklamak da aynı işi yapar)."));
        prevButton.setTooltip (T ("Listede bir önceki preset."));
        nextButton.setTooltip (T ("Listede bir sonraki preset."));
        clearButton.onClick = [this] { lib.query.clear(); lib.tags.clear(); lib.category = PresetLibrary::kAll; search.clear(); refresh (true); };
        closeButton.onClick = [this] { if (onClose) onClose(); };
        loadButton.onClick  = [this] { loadSelected(); if (onClose) onClose(); };
        favButton.onClick   = [this] { if (auto* e = selectedEntry()) { lib.toggleFavourite (*e); refresh (false); } };
        prevButton.onClick  = [this] { step (-1); };
        nextButton.onClick  = [this] { step (+1); };

        categories.setModel (&categoryModel);
        categories.setRowHeight (26);
        categories.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
        categories.setOutlineThickness (0);
        categories.setWantsKeyboardFocus (false);
        addAndMakeVisible (categories);

        results.setModel (&resultModel);
        results.setRowHeight (25);
        results.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
        results.setOutlineThickness (0);
        results.setWantsKeyboardFocus (false);
        results.getViewport()->setScrollBarThickness (9);
        addAndMakeVisible (results);

        chips.onChange = [this] { refresh (true); };
        addAndMakeVisible (chips);
    }

    // type into the search box (used by the snapshot tool)
    void setSearchText (const juce::String& text) { search.setText (text, true); }

    // call when the browser opens: fresh user presets / favourites, select the current sound
    void open()
    {
        lib.loadFavourites();
        lib.rebuild();
        refresh (false);
        const int cur = lib.currentEntry (proc);
        for (int r = 0; r < (int) lib.filtered.size(); ++r)
            if (lib.filtered[(size_t) r] == cur) { selectRow (r, false); break; }
        search.grabKeyboardFocus();
    }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        g.setColour (juce::Colour (0xf20d0c15));
        g.fillRoundedRectangle (b, 14.0f);
        velvet::design::paintPanel (g, b, velvet::ui::makePalette(), 14.0f, 0.6f);

        velvet::design::paintPanel (g, catArea.toFloat(), velvet::ui::makePalette(), 10.0f);
        velvet::design::paintPanel (g, listArea.toFloat(), velvet::ui::makePalette(), 10.0f);
        velvet::design::paintPanel (g, infoArea.toFloat(), velvet::ui::makePalette(), 10.0f);

        g.setFont (velvet::design::captionFont (10.0f));
        g.setColour (velvet::ui::accentA.interpolatedWith (juce::Colours::white, 0.35f).withAlpha (0.85f));
        g.drawText (T ("KATEGORİ"), catArea.withHeight (26).translated (14, 2), juce::Justification::centredLeft);
        g.drawText (T ("PRESETLER  ·  ") + juce::String ((int) lib.filtered.size()) + " / " + juce::String ((int) lib.entries.size()),
                    listArea.withHeight (26).translated (14, 2), juce::Justification::centredLeft);
        g.drawText (T ("SEÇİLİ"), infoArea.withHeight (26).translated (14, 2), juce::Justification::centredLeft);

        // info panel
        auto info = infoArea.reduced (16, 0).withTrimmedTop (34).withTrimmedBottom (96);
        if (const auto* e = selectedEntry())
        {
            g.setColour (velvet::design::ink::primary());
            g.setFont (velvet::design::font (19.0f, velvet::design::Weight::semibold));
            g.drawFittedText (e->name, info.removeFromTop (48), juce::Justification::topLeft, 2);
            g.setFont (velvet::design::captionFont (10.5f));
            g.setColour (velvet::ui::accentB);
            g.drawText (PresetLibrary::categoryLabel (e->category).toUpperCase(), info.removeFromTop (18), juce::Justification::centredLeft);
            info.removeFromTop (6);
            juce::String tagText;
            for (const auto& t : juce::StringArray::fromTokens (e->tags, " ", ""))
                if (t.isNotEmpty()) tagText << (tagText.isEmpty() ? "" : "  ·  ") << PresetLibrary::tagLabel (t);
            g.setFont (velvet::design::font (12.0f));
            g.setColour (velvet::design::ink::secondary());
            g.drawFittedText (tagText, info.removeFromTop (40), juce::Justification::topLeft, 3);
            info.removeFromTop (8);
            g.setFont (velvet::design::font (14.0f));
            g.setColour (velvet::design::ink::primary().withAlpha (0.85f));
            g.drawFittedText (e->desc, info.removeFromTop (110), juce::Justification::topLeft, 6);
            if (lib.isFavourite (*e))
            {
                g.setColour (velvet::ui::accentA);
                g.fillPath (starPath (juce::Rectangle<float> (16.0f, 16.0f).withPosition ((float) infoArea.getRight() - 32.0f, (float) infoArea.getY() + 8.0f)));
            }
        }
        else
        {
            g.setFont (velvet::design::font (13.0f));
            g.setColour (velvet::design::ink::muted());
            g.drawFittedText (lib.filtered.empty() ? T ("Bu filtreye uyan preset yok. Etiketleri azalt ya da aramayı değiştir.")
                                                   : T ("Bir presete tıkla: hemen yüklenir ve klavyeden çalıp dinleyebilirsin."),
                              info, juce::Justification::topLeft, 4);
        }
        g.setFont (velvet::design::font (11.0f));
        g.setColour (velvet::design::ink::faint());
        g.drawFittedText (T ("Tek tık: dinle  ·  Çift tık / Enter: yükle ve kapat  ·  Oklar: gez  ·  Esc: kapat"),
                          juce::Rectangle<int> (infoArea.getX() + 14, infoArea.getBottom() - 122, infoArea.getWidth() - 28, 34), juce::Justification::centredLeft, 2);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (14);
        auto top = r.removeFromTop (38);
        closeButton.setBounds (top.removeFromRight (96));
        top.removeFromRight (8);
        clearButton.setBounds (top.removeFromRight (170));
        top.removeFromRight (12);
        search.setBounds (top);
        r.removeFromTop (12);

        catArea = r.removeFromLeft (230);
        r.removeFromLeft (12);
        infoArea = r.removeFromRight (300);
        r.removeFromRight (12);
        const int chipsH = chips.layoutHeight (r.getWidth());
        chips.setBounds (r.removeFromTop (chipsH));
        r.removeFromTop (8);
        listArea = r;

        categories.setBounds (catArea.reduced (8, 0).withTrimmedTop (30).withTrimmedBottom (8));
        results.setBounds (listArea.reduced (8, 0).withTrimmedTop (30).withTrimmedBottom (8));

        auto ib = infoArea.reduced (14).withTrimmedTop (infoArea.getHeight() - 28 - 68);
        auto row1 = ib.removeFromTop (30);
        prevButton.setBounds (row1.removeFromLeft (36));
        row1.removeFromLeft (6);
        nextButton.setBounds (row1.removeFromLeft (36));
        row1.removeFromLeft (8);
        favButton.setBounds (row1);
        ib.removeFromTop (8);
        loadButton.setBounds (ib.removeFromTop (30));
    }

    bool keyPressed (const juce::KeyPress& k) override { return handleKey (k); }

    // previous / next in the filtered list (also used by the header arrows)
    void step (int delta)
    {
        if (lib.filtered.empty()) return;
        int row = results.getSelectedRow();
        if (row < 0)
        {
            const int cur = lib.currentEntry (proc);
            for (int i = 0; i < (int) lib.filtered.size(); ++i) if (lib.filtered[(size_t) i] == cur) row = i;
        }
        const int n = (int) lib.filtered.size();
        row = row < 0 ? (delta > 0 ? 0 : n - 1) : ((row + delta) % n + n) % n;
        selectRow (row, true);
    }

private:
    // a single-line search box that hands navigation keys to the browser
    struct SearchBox : public juce::TextEditor
    {
        std::function<bool (const juce::KeyPress&)> onKey;
        bool keyPressed (const juce::KeyPress& k) override
        {
            if (onKey && (k == juce::KeyPress::upKey || k == juce::KeyPress::downKey || k == juce::KeyPress::returnKey
                          || k == juce::KeyPress::escapeKey || k == juce::KeyPress::pageUpKey || k == juce::KeyPress::pageDownKey))
                return onKey (k);
            return juce::TextEditor::keyPressed (k);
        }
    };

    struct CategoryModel : public juce::ListBoxModel
    {
        explicit CategoryModel (PresetBrowser& o) : owner (o) {}
        std::vector<juce::String> ids;
        void rebuild()
        {
            ids = { PresetLibrary::kAll, PresetLibrary::kFavourites, PresetLibrary::kUser };
            for (const auto& c : vsynth::presetCategories()) ids.push_back (c.id);
        }
        int getNumRows() override { return (int) ids.size(); }
        void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool) override
        {
            if (row < 0 || row >= (int) ids.size()) return;
            const auto& id = ids[(size_t) row];
            const bool sel = owner.lib.category == id;
            const auto r = juce::Rectangle<float> (0.0f, 1.0f, (float) w, (float) h - 2.0f);
            if (sel)
            {
                g.setColour (velvet::ui::accentA.withAlpha (0.16f));
                g.fillRoundedRectangle (r, 6.0f);
                g.setColour (velvet::ui::accentA);
                g.fillRoundedRectangle (r.withWidth (3.0f).reduced (0.0f, 5.0f), 1.5f);
            }
            juce::String label = id == PresetLibrary::kAll ? T ("Tümü") : (id == PresetLibrary::kFavourites ? T ("Favoriler") : PresetLibrary::categoryLabel (id));
            g.setFont (velvet::design::font (13.0f, sel ? velvet::design::Weight::semibold : velvet::design::Weight::regular));
            g.setColour (sel ? velvet::design::ink::primary() : velvet::design::ink::secondary());
            g.drawText (label, r.withTrimmedLeft (12.0f), juce::Justification::centredLeft);
            g.setColour (velvet::design::ink::faint());
            g.setFont (velvet::design::font (11.0f));
            g.drawText (juce::String (owner.lib.countIn (id)), r.withTrimmedRight (8.0f), juce::Justification::centredRight);
            if (id == PresetLibrary::kFavourites)
            {
                g.setColour (velvet::ui::accentA.withAlpha (0.8f));
                g.fillPath (starPath (juce::Rectangle<float> (11.0f, 11.0f).withPosition (r.getRight() - 44.0f, r.getCentreY() - 5.5f)));
            }
            if (row == 2) { g.setColour (juce::Colours::white.withAlpha (0.06f)); g.fillRect (8.0f, (float) h - 1.0f, (float) w - 16.0f, 1.0f); }
        }
        void listBoxItemClicked (int row, const juce::MouseEvent&) override
        {
            if (row < 0 || row >= (int) ids.size()) return;
            owner.lib.category = ids[(size_t) row];
            owner.refresh (true);
        }
        PresetBrowser& owner;
    };

    struct ResultModel : public juce::ListBoxModel
    {
        explicit ResultModel (PresetBrowser& o) : owner (o) {}
        int getNumRows() override { return (int) owner.lib.filtered.size(); }
        void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override
        {
            const auto* e = owner.entryAt (row);
            if (e == nullptr) return;
            const auto r = juce::Rectangle<float> (0.0f, 1.0f, (float) w, (float) h - 2.0f);
            if (selected)
            {
                g.setGradientFill (juce::ColourGradient (velvet::ui::accentA.withAlpha (0.28f), 0.0f, 0.0f,
                                                         velvet::ui::accentB.withAlpha (0.14f), (float) w, 0.0f, false));
                g.fillRoundedRectangle (r, 6.0f);
            }
            else if (row % 2 == 1)
            {
                g.setColour (juce::Colours::white.withAlpha (0.018f));
                g.fillRoundedRectangle (r, 6.0f);
            }
            const bool fav = owner.lib.isFavourite (*e);
            const auto star = juce::Rectangle<float> (13.0f, 13.0f).withCentre ({ 15.0f, r.getCentreY() });
            if (fav) { g.setColour (velvet::ui::accentA); g.fillPath (starPath (star)); }
            else     { g.setColour (juce::Colours::white.withAlpha (0.22f)); g.strokePath (starPath (star), juce::PathStrokeType (1.0f)); }

            g.setFont (velvet::design::font (13.5f, selected ? velvet::design::Weight::semibold : velvet::design::Weight::regular));
            g.setColour (velvet::design::ink::primary().withAlpha (selected ? 1.0f : 0.86f));
            const float nameW = (float) w * 0.46f;
            g.drawText (e->name, juce::Rectangle<float> (32.0f, r.getY(), nameW - 34.0f, r.getHeight()), juce::Justification::centredLeft, true);
            g.setFont (velvet::design::font (11.5f));
            g.setColour (velvet::ui::accentB.withAlpha (0.8f));
            g.drawText (PresetLibrary::categoryLabel (e->category), juce::Rectangle<float> (nameW, r.getY(), (float) w * 0.18f, r.getHeight()),
                        juce::Justification::centredLeft, true);
            juce::String tagText;
            int n = 0;
            for (const auto& t : juce::StringArray::fromTokens (e->tags, " ", ""))
                if (t.isNotEmpty() && n++ < 3) tagText << (tagText.isEmpty() ? "" : ", ") << PresetLibrary::tagLabel (t);
            g.setColour (velvet::design::ink::muted());
            g.drawText (tagText, juce::Rectangle<float> (nameW + (float) w * 0.18f, r.getY(), (float) w * 0.36f - 8.0f, r.getHeight()),
                        juce::Justification::centredLeft, true);
        }
        void listBoxItemClicked (int row, const juce::MouseEvent& m) override
        {
            const auto* e = owner.entryAt (row);
            if (e == nullptr) return;
            if (m.position.x < 30.0f) { owner.lib.toggleFavourite (*e); owner.refresh (false); return; }
            owner.selectRow (row, true);
        }
        void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override
        {
            owner.selectRow (row, true);
            if (owner.onClose) owner.onClose();
        }
        juce::String getTooltipForRow (int row) override
        {
            const auto* e = owner.entryAt (row);
            return e != nullptr ? e->desc : juce::String();
        }
        void selectedRowsChanged (int) override { owner.repaint (owner.infoArea); }
        PresetBrowser& owner;
    };

    static juce::Path starPath (juce::Rectangle<float> r)
    {
        juce::Path p;
        p.addStar (r.getCentre(), 5, r.getWidth() * 0.22f, r.getWidth() * 0.5f, 0.0f);
        return p;
    }

    const PresetLibrary::Entry* entryAt (int row) const
    {
        if (row < 0 || row >= (int) lib.filtered.size()) return nullptr;
        return &lib.entries[(size_t) lib.filtered[(size_t) row]];
    }
    const PresetLibrary::Entry* selectedEntry() const { return entryAt (results.getSelectedRow()); }

    void selectRow (int row, bool load)
    {
        results.selectRow (row, false, true);
        results.scrollToEnsureRowIsOnscreen (row);
        if (load) loadSelected();
        repaint (infoArea);
    }

    void loadSelected()
    {
        if (const auto* e = selectedEntry())
            if (onLoad) onLoad (*e);
    }

    void refresh (bool filterChanged)
    {
        const auto* before = selectedEntry();
        const int keep = before != nullptr ? (int) (before - lib.entries.data()) : lib.currentEntry (proc);
        lib.applyFilter();
        categoryModel.rebuild();
        categories.updateContent();
        categories.repaint();
        results.updateContent();
        int row = -1;
        for (int i = 0; i < (int) lib.filtered.size(); ++i) if (lib.filtered[(size_t) i] == keep) row = i;
        if (row >= 0) results.selectRow (row, true, true);
        else results.deselectAllRows();
        if (filterChanged && row < 0) results.scrollToEnsureRowIsOnscreen (0);
        results.repaint();
        chips.repaint();
        repaint();
    }

    bool handleKey (const juce::KeyPress& k)
    {
        if (k == juce::KeyPress::escapeKey) { if (onClose) onClose(); return true; }
        if (k == juce::KeyPress::returnKey)
        {
            if (results.getSelectedRow() < 0 && ! lib.filtered.empty()) selectRow (0, true);
            else loadSelected();
            if (onClose) onClose();
            return true;
        }
        if (k == juce::KeyPress::downKey) { step (+1); return true; }
        if (k == juce::KeyPress::upKey)   { step (-1); return true; }
        if (k == juce::KeyPress::pageDownKey) { step (+10); return true; }
        if (k == juce::KeyPress::pageUpKey)   { step (-10); return true; }
        return false;
    }

    VelvetSynthAudioProcessor& proc;
    PresetLibrary& lib;
    SearchBox search;
    juce::TextButton clearButton, closeButton, loadButton, favButton, prevButton, nextButton;
    TagChips chips;
    CategoryModel categoryModel;
    ResultModel resultModel;
    juce::ListBox categories, results;
    juce::Rectangle<int> catArea, listArea, infoArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PresetBrowser)
};
