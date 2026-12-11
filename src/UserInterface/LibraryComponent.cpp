// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "UserInterface/LibraryComponent.h"

#include "AudioEngine/AudioEngine.h"
#include "Core/Text.h"
#include "DeckManager/DeckManager.h"
#include "UserInterface/Theme.h"
#include "UserInterface/Widgets.h"

namespace docdj
{
    namespace
    {
        enum Column { titleColumn = 1, artistColumn, bpmColumn, keyColumn, durationColumn, genreColumn, playsColumn };
        const char* sortNames[] = { "", "title", "artist", "bpm", "key", "duration", "genre", "plays" };
    }

    /** La liste des sources, à gauche : tous les morceaux, historique, puis les playlists. */
    class LibraryComponent::Sources final : public juce::ListBoxModel
    {
    public:
        explicit Sources (LibraryComponent& o) : owner (o) {}

        int getNumRows() override { return 2 + (int) owner.playlists.size(); }

        void paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected) override
        {
            if (selected)
                g.fillAll (theme::accent.withAlpha (0.25f));
            g.setColour (row < 2 ? theme::textPrimary : theme::textSecondary.brighter (0.3f));
            g.setFont (juce::FontOptions (13.0f, row < 2 ? juce::Font::bold : juce::Font::plain));
            juce::String text = row == 0 ? fr ("Tous les morceaux") : row == 1 ? fr ("Historique")
                                         : juce::String::fromUTF8 ("♪ ") + owner.playlists[(size_t) row - 2].name
                                               + " (" + juce::String (owner.playlists[(size_t) row - 2].count) + ")";
            g.drawText (text, 8, 0, width - 10, height, juce::Justification::centredLeft, true);
        }

        void selectedRowsChanged (int row) override
        {
            if (row < 0)
                return;
            owner.query.source = row == 0 ? LibraryQuery::Source::all : row == 1 ? LibraryQuery::Source::history
                                                                                 : LibraryQuery::Source::playlist;
            owner.query.playlistId = row >= 2 ? owner.playlists[(size_t) row - 2].id : 0;
            owner.refresh();
        }

        void listBoxItemClicked (int row, const juce::MouseEvent& e) override
        {
            if (row < 2 || ! e.mods.isPopupMenu() || owner.library == nullptr)
                return;
            const auto playlist = owner.playlists[(size_t) row - 2];
            juce::PopupMenu menu;
            menu.addItem (1, fr ("Renommer…"));
            menu.addItem (2, fr ("Supprimer la playlist"));
            menu.showMenuAsync ({}, [this, playlist] (int choice)
            {
                if (choice == 2)
                    owner.library->deletePlaylist (playlist.id);
                else if (choice == 1)
                {
                    auto* w = new juce::AlertWindow (fr ("Renommer la playlist"), {}, juce::MessageBoxIconType::NoIcon);
                    w->addTextEditor ("name", playlist.name);
                    w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
                    w->addButton (fr ("Annuler"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
                    w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w, id = playlist.id] (int r)
                    {
                        if (r == 1 && w->getTextEditorContents ("name").trim().isNotEmpty())
                            owner.library->renamePlaylist (id, w->getTextEditorContents ("name").trim());
                    }), true);
                }
            });
        }

        juce::var getDragSourceDescription (const juce::SparseSet<int>&) override { return {}; }

    private:
        LibraryComponent& owner;
    };

    LibraryComponent::LibraryComponent (AppServices& appServices)
        : services (appServices), library (appServices.library), sources (std::make_unique<Sources> (*this))
    {
        auto& header = table.getHeader();
        const auto flags = juce::TableHeaderComponent::defaultFlags;
        header.addColumn (fr ("Titre"), titleColumn, 260, 80, -1, flags);
        header.addColumn (fr ("Artiste"), artistColumn, 170, 60, -1, flags);
        header.addColumn ("BPM", bpmColumn, 64, 50, 90, flags);
        header.addColumn (fr ("Tonalité"), keyColumn, 78, 50, 110, flags);
        header.addColumn (fr ("Durée"), durationColumn, 60, 50, 90, flags);
        header.addColumn (fr ("Genre"), genreColumn, 110, 50, -1, flags);
        header.addColumn (fr ("Lect."), playsColumn, 48, 40, 70, flags);
        header.setColour (juce::TableHeaderComponent::backgroundColourId, theme::panelRaised);
        header.setColour (juce::TableHeaderComponent::textColourId, theme::textSecondary);
        table.setColour (juce::ListBox::backgroundColourId, theme::panel);
        table.setRowHeight (22);
        table.setMultipleSelectionEnabled (true);
        addAndMakeVisible (table);

        sourceList = std::make_unique<juce::ListBox> ("sources", sources.get());
        sourceList->setColour (juce::ListBox::backgroundColourId, theme::panel);
        sourceList->setRowHeight (22);
        addAndMakeVisible (*sourceList);

        search.setTextToShowWhenEmpty (fr ("Rechercher (titre, artiste, genre, tonalité…)"), theme::textSecondary);
        search.setColour (juce::TextEditor::backgroundColourId, theme::background);
        search.setColour (juce::TextEditor::outlineColourId, theme::border);
        search.onTextChange = [this] { startTimer (200); };
        addAndMakeVisible (search);

        auto setUp = [this] (juce::TextButton& b, const juce::String& text, const juce::String& tip, std::function<void()> f)
        {
            b.setButtonText (text);
            b.setTooltip (tip);
            ui::styleButton (b, theme::accent);
            b.onClick = std::move (f);
            addAndMakeVisible (b);
        };
        setUp (importButton, fr ("Importer…"), fr ("Ajouter des dossiers ou des morceaux (ou glissez-les ici)"), [this] { importFolders(); });
        setUp (newPlaylistButton, fr ("+ Playlist"), fr ("Nouvelle playlist"), [this]
        {
            if (library == nullptr)
                return;
            auto* w = new juce::AlertWindow (fr ("Nouvelle playlist"), {}, juce::MessageBoxIconType::NoIcon);
            w->addTextEditor ("name", fr ("Ma playlist"));
            w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
            w->addButton (fr ("Annuler"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
            w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w] (int r)
            {
                if (r == 1 && w->getTextEditorContents ("name").trim().isNotEmpty())
                    library->createPlaylist (w->getTextEditorContents ("name").trim());
            }), true);
        });
        setUp (expandButton, juce::String::fromUTF8 ("⤢"), fr ("Agrandir / réduire la bibliothèque"), [this]
        {
            if (onToggleExpanded)
                onToggleExpanded();
        });

        if (library != nullptr)
            library->addChangeListener (this);
        sourceList->selectRow (0);
        refresh();
        startTimer (500);
    }

    LibraryComponent::~LibraryComponent()
    {
        if (library != nullptr)
            library->removeChangeListener (this);
    }

    void LibraryComponent::refresh()
    {
        if (library == nullptr)
            return;
        query.search = search.getText();
        rows = library->query (query);
        playlists = library->getPlaylists();
        sourceList->updateContent();
        table.updateContent();
        repaint();
    }

    void LibraryComponent::changeListenerCallback (juce::ChangeBroadcaster*)
    {
        refreshPending = true;   // regroupé : la bibliothèque peut changer très souvent pendant un import
    }

    void LibraryComponent::timerCallback()
    {
        if (search.getText() != query.search || refreshPending)
        {
            refreshPending = false;
            refresh();
        }
        startTimer (500);

        juce::String text;
        if (library == nullptr)
            text = fr ("Bibliothèque indisponible");
        else
        {
            text << juce::String (library->countTracks()) << fr (" morceaux");
            if (services.scanner != nullptr && services.scanner->isScanning())
                text << fr (" · import : ") << services.scanner->getDoneCount() << " / " << services.scanner->getFoundCount();
            if (services.analysis != nullptr && services.analysis->getPendingCount() > 0)
                text << fr (" · analyse : ") << services.analysis->getPendingCount() << fr (" en attente");
        }
        if (text != status)
        {
            status = text;
            repaint();
        }
    }

    void LibraryComponent::paint (juce::Graphics& g)
    {
        ui::paintPanel (g, getLocalBounds(), theme::neutral, fr ("BIBLIOTHÈQUE"));
        const auto titleRow = getLocalBounds().reduced (theme::gap / 2).reduced (10, 6).removeFromTop (18);
        g.setColour (theme::textSecondary);
        g.setFont (juce::FontOptions (11.5f));
        g.drawText (status, titleRow.withTrimmedLeft (110).withTrimmedRight (34), juce::Justification::centredLeft, true);
    }

    void LibraryComponent::resized()
    {
        auto area = ui::panelContent (getLocalBounds(), true);
        auto titleRow = getLocalBounds().reduced (theme::gap / 2).reduced (10, 6).removeFromTop (18);
        expandButton.setBounds (titleRow.removeFromRight (26));

        auto top = area.removeFromTop (24);
        importButton.setBounds (top.removeFromRight (90).reduced (1, 0));
        newPlaylistButton.setBounds (top.removeFromRight (90).reduced (1, 0));
        top.removeFromRight (6);
        search.setBounds (top);
        area.removeFromTop (4);

        sourceList->setBounds (area.removeFromLeft (juce::jlimit (120, 200, area.getWidth() / 6)));
        area.removeFromLeft (4);
        table.setBounds (area);
    }

    void LibraryComponent::paintRowBackground (juce::Graphics& g, int row, int, int, bool selected)
    {
        if (selected)
            g.fillAll (theme::accent.withAlpha (0.3f));
        else if (row % 2 == 1)
            g.fillAll (theme::panelRaised.withAlpha (0.5f));
    }

    void LibraryComponent::paintCell (juce::Graphics& g, int row, int column, int width, int height, bool)
    {
        if (row < 0 || row >= (int) rows.size())
            return;
        const auto& t = rows[(size_t) row];
        juce::String text;
        switch (column)
        {
            case titleColumn:    text = t.title; break;
            case artistColumn:   text = t.artist; break;
            case bpmColumn:      text = t.bpm > 0.0 ? juce::String (t.bpm, 2) : juce::String(); break;
            case keyColumn:      text = t.key; break;
            case durationColumn: text = t.duration > 0.0 ? ui::formatClock (t.duration).upToLastOccurrenceOf (".", false, false) : juce::String(); break;
            case genreColumn:    text = t.genre; break;
            case playsColumn:    text = t.playCount > 0 ? juce::String (t.playCount) : juce::String(); break;
            default: break;
        }
        const bool missing = column == titleColumn && ! juce::File (t.path).existsAsFile();
        g.setColour (missing ? theme::error : column == titleColumn ? theme::textPrimary : theme::textSecondary.brighter (0.2f));
        g.setFont (juce::FontOptions (13.0f));
        g.drawText (text, 4, 0, width - 6, height,
                    column == bpmColumn || column == durationColumn || column == playsColumn ? juce::Justification::centredRight
                                                                                               : juce::Justification::centredLeft, true);
    }

    void LibraryComponent::sortOrderChanged (int columnId, bool ascending)
    {
        query.sortColumn = columnId > 0 && columnId < 8 ? sortNames[columnId] : "";
        query.ascending = ascending;
        refresh();
    }

    void LibraryComponent::cellDoubleClicked (int row, int, const juce::MouseEvent&)
    {
        if (row >= 0 && row < (int) rows.size())
            loadOnFreeDeck (rows[(size_t) row]);
    }

    void LibraryComponent::cellClicked (int row, int, const juce::MouseEvent& e)
    {
        if (e.mods.isPopupMenu())
            showTrackMenu (row);
    }

    juce::var LibraryComponent::getDragSourceDescription (const juce::SparseSet<int>& selected)
    {
        if (selected.isEmpty() || selected[0] >= (int) rows.size())
            return {};
        return "track:" + rows[(size_t) selected[0]].path;
    }

    void LibraryComponent::moveSelection (int delta)
    {
        if (rows.empty())
            return;
        const auto row = juce::jlimit (0, (int) rows.size() - 1, juce::jmax (0, table.getSelectedRow()) + delta);
        table.selectRow (row);
        table.scrollToEnsureRowIsOnscreen (row);
    }

    void LibraryComponent::loadSelected (int deck)
    {
        const auto row = table.getSelectedRow();
        if (row >= 0 && row < (int) rows.size() && loadOnDeck)
            loadOnDeck (deck, rows[(size_t) row].getFile());
    }

    void LibraryComponent::loadOnFreeDeck (const TrackRecord& track)
    {
        if (! loadOnDeck)
            return;
        for (int d = 0; d < kDefaultActiveDecks; ++d)
            if (services.engine == nullptr || ! services.engine->getDeckState (d).playing)
                if (loadOnDeck (d, track.getFile()))
                    return;
    }

    std::vector<juce::int64> LibraryComponent::selectedIds() const
    {
        std::vector<juce::int64> ids;
        const auto selected = table.getSelectedRows();
        for (int i = 0; i < selected.size(); ++i)
            if (selected[i] < (int) rows.size())
                ids.push_back (rows[(size_t) selected[i]].id);
        return ids;
    }

    void LibraryComponent::showTrackMenu (int row)
    {
        if (row < 0 || row >= (int) rows.size() || library == nullptr)
            return;
        if (! table.isRowSelected (row))
            table.selectRow (row);
        const auto track = rows[(size_t) row];
        const auto ids = selectedIds();

        juce::PopupMenu menu, toPlaylist;
        menu.addItem (1, fr ("Charger sur le Deck A"));
        menu.addItem (2, fr ("Charger sur le Deck B"));
        menu.addSeparator();
        for (size_t i = 0; i < playlists.size(); ++i)
            toPlaylist.addItem (100 + (int) i, playlists[i].name);
        menu.addSubMenu (fr ("Ajouter à la playlist"), toPlaylist, ! playlists.empty());
        if (query.source == LibraryQuery::Source::playlist)
            menu.addItem (3, fr ("Retirer de cette playlist"));
        menu.addItem (4, fr ("Analyser (BPM, grille, tonalité)"), services.analysis != nullptr);
        menu.addItem (5, fr ("Montrer le fichier"));
        menu.addSeparator();
        menu.addItem (6, fr ("Retirer de la bibliothèque (le fichier reste sur le disque)"));

        menu.showMenuAsync ({}, [this, track, ids] (int choice)
        {
            if (choice == 1 || choice == 2)
            {
                if (loadOnDeck)
                    loadOnDeck (choice - 1, track.getFile());
            }
            else if (choice == 3)
                library->removeFromPlaylist (query.playlistId, ids);
            else if (choice == 4)
            {
                for (const auto& r : rows)
                    if (std::find (ids.begin(), ids.end(), r.id) != ids.end())
                        services.analysis->analyse (r.getFile());
            }
            else if (choice == 5)
                track.getFile().revealToUser();
            else if (choice == 6)
                library->removeTracks (ids);
            else if (choice >= 100 && choice - 100 < (int) playlists.size())
                library->addToPlaylist (playlists[(size_t) choice - 100].id, ids);
        });
    }

    void LibraryComponent::importFolders()
    {
        if (services.scanner == nullptr)
            return;
        chooser = std::make_unique<juce::FileChooser> (fr ("Importer des dossiers ou des morceaux"),
                                                       juce::File::getSpecialLocation (juce::File::userMusicDirectory));
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories
                                  | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems,
                              [this] (const juce::FileChooser& c)
                              {
                                  if (c.getResults().isEmpty())
                                      return;
                                  services.scanner->scan (c.getResults());
                              });
    }

    void LibraryComponent::filesDropped (const juce::StringArray& files, int, int)
    {
        if (services.scanner == nullptr)
            return;
        juce::Array<juce::File> list;
        for (const auto& f : files)
            if (juce::File::isAbsolutePath (f))
                list.add (juce::File (f));
        services.scanner->scan (list);
    }
}
