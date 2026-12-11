// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "UserInterface/LibraryComponent.h"

#include "StemsEngine/StemsService.h"

#include <algorithm>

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
    /** Un élément de l'explorateur : titre de groupe, source de la bibliothèque, playlist ou dossier. */
    class LibraryComponent::ExplorerItem final : public juce::TreeViewItem
    {
    public:
        enum Kind { root, header, allTracks, history, playlist, folder };

        ExplorerItem (LibraryComponent& o, Kind k, juce::String text, juce::int64 playlistId = 0, juce::File dir = {})
            : owner (o), kind (k), label (std::move (text)), id (playlistId), file (std::move (dir)) {}

        Kind kind;
        juce::int64 getId() const noexcept { return id; }

        bool mightContainSubItems() override
        {
            if (kind == root || kind == header)
                return true;
            if (kind != folder)
                return false;
            if (! checked)
            {
                checked = true;
                hasChildren = false;
                for (const auto& entry : juce::RangedDirectoryIterator (file, false, "*", juce::File::findDirectories))
                    if (! entry.isHidden())
                    {
                        hasChildren = true;
                        break;
                    }
            }
            return hasChildren;
        }

        bool canBeSelected() const override { return kind != root && kind != header; }
        juce::String getUniqueName() const override { return juce::String ((int) kind) + "|" + label + "|" + juce::String (id) + "|" + file.getFullPathName(); }
        int getItemHeight() const override { return kind == header ? 24 : 21; }

        void paintItem (juce::Graphics& g, int width, int height) override
        {
            if (isSelected())
                g.fillAll (theme::accent.withAlpha (0.25f));
            if (kind == header)
            {
                g.setColour (theme::textSecondary);
                g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
            }
            else
            {
                g.setColour (kind == folder || kind == playlist ? theme::textSecondary.brighter (0.4f) : theme::textPrimary);
                g.setFont (juce::FontOptions (12.5f, kind == allTracks || kind == history ? juce::Font::bold : juce::Font::plain));
            }
            const juce::String icon = kind == playlist ? juce::String::fromUTF8 ("♪ ") : juce::String();
            g.drawText (icon + label, 4, 0, width - 6, height, juce::Justification::centredLeft, true);
        }

        void itemOpennessChanged (bool isNowOpen) override
        {
            if (kind != folder || ! isNowOpen || getNumSubItems() > 0)
                return;
            juce::Array<juce::File> dirs;
            for (const auto& entry : juce::RangedDirectoryIterator (file, false, "*", juce::File::findDirectories))
                if (! entry.isHidden())
                    dirs.add (entry.getFile());
            dirs.sort();
            for (const auto& d : dirs)
                addSubItem (new ExplorerItem (owner, folder, d.getFileName(), 0, d));
        }

        void itemSelectionChanged (bool isNowSelected) override
        {
            if (! isNowSelected)
                return;
            switch (kind)
            {
                case allTracks: owner.showLibrarySource (LibraryQuery::Source::all, 0); break;
                case history:   owner.showLibrarySource (LibraryQuery::Source::history, 0); break;
                case playlist:  owner.showLibrarySource (LibraryQuery::Source::playlist, id); break;
                case folder:    owner.showFolder (file); break;
                default: break;
            }
        }

        void itemClicked (const juce::MouseEvent& e) override
        {
            if (! e.mods.isPopupMenu())
                return;
            if (kind == folder && owner.services.scanner != nullptr)
            {
                juce::PopupMenu menu;
                menu.addItem (fr ("Importer ce dossier dans la bibliothèque"), [this] { owner.services.scanner->scan ({ file }); });
                menu.addItem (fr ("Montrer dans le Finder"), [this] { file.revealToUser(); });
                menu.showMenuAsync ({});
            }
            else if (kind == playlist && owner.library != nullptr)
            {
                juce::PopupMenu menu;
                menu.addItem (1, fr ("Renommer…"));
                menu.addItem (2, fr ("Supprimer la playlist"));
                menu.showMenuAsync ({}, [this, playlistId = id, name = label] (int choice)
                {
                    if (choice == 2)
                        owner.library->deletePlaylist (playlistId);
                    else if (choice == 1)
                    {
                        auto* w = new juce::AlertWindow (fr ("Renommer la playlist"), {}, juce::MessageBoxIconType::NoIcon);
                        w->addTextEditor ("name", name.upToLastOccurrenceOf (" (", false, false));
                        w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
                        w->addButton (fr ("Annuler"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
                        w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w, playlistId] (int r)
                        {
                            if (r == 1 && w->getTextEditorContents ("name").trim().isNotEmpty())
                                owner.library->renamePlaylist (playlistId, w->getTextEditorContents ("name").trim());
                        }), true);
                    }
                });
            }
        }

        juce::var getDragSourceDescription() override
        {
            return kind == folder ? juce::var ("folder:" + file.getFullPathName()) : juce::var();
        }

    private:
        LibraryComponent& owner;
        juce::String label;
        juce::int64 id;
        juce::File file;
        bool checked = false, hasChildren = false;
    };

    LibraryComponent::LibraryComponent (AppServices& appServices)
        : services (appServices), library (appServices.library)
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

        // Explorateur : la bibliothèque, puis les dossiers de l'ordinateur.
        explorerRoot = std::make_unique<ExplorerItem> (*this, ExplorerItem::root, "root");
        auto* libraryHeader = new ExplorerItem (*this, ExplorerItem::header, fr ("BIBLIOTHÈQUE"));
        auto* allItem = new ExplorerItem (*this, ExplorerItem::allTracks, fr ("Tous les morceaux"));
        libraryHeader->addSubItem (allItem);
        libraryHeader->addSubItem (new ExplorerItem (*this, ExplorerItem::history, fr ("Historique")));
        explorerRoot->addSubItem (libraryHeader);
        playlistsItem = new ExplorerItem (*this, ExplorerItem::header, "PLAYLISTS");
        explorerRoot->addSubItem (playlistsItem);
        auto* computer = new ExplorerItem (*this, ExplorerItem::header, fr ("ORDINATEUR"));
        const std::pair<juce::File::SpecialLocationType, const char*> places[] = {
            { juce::File::userMusicDirectory, "Musique" }, { juce::File::userDesktopDirectory, "Bureau" },
            { juce::File::userDocumentsDirectory, "Documents" }, { juce::File::userHomeDirectory, "Dossier personnel" } };
        for (const auto& [where, name] : places)
            if (const auto dir = juce::File::getSpecialLocation (where); dir.isDirectory())
                computer->addSubItem (new ExplorerItem (*this, ExplorerItem::folder, fr (name), 0, dir));
        if (const auto downloads = juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Downloads"); downloads.isDirectory())
            computer->addSubItem (new ExplorerItem (*this, ExplorerItem::folder, fr ("Téléchargements"), 0, downloads), 1);
       #if JUCE_MAC
        if (const juce::File volumes ("/Volumes"); volumes.isDirectory())
            computer->addSubItem (new ExplorerItem (*this, ExplorerItem::folder, fr ("Disques (Volumes)"), 0, volumes));
       #else
        juce::Array<juce::File> roots;
        juce::File::findFileSystemRoots (roots);
        for (const auto& r : roots)
            computer->addSubItem (new ExplorerItem (*this, ExplorerItem::folder, r.getFullPathName(), 0, r));
       #endif
        explorerRoot->addSubItem (computer);
        explorer.setRootItem (explorerRoot.get());
        explorer.setRootItemVisible (false);
        explorer.setDefaultOpenness (false);
        explorer.setColour (juce::TreeView::backgroundColourId, theme::panel);
        explorer.setIndentSize (14);
        libraryHeader->setOpen (true);
        playlistsItem->setOpen (true);
        computer->setOpen (true);
        addAndMakeVisible (explorer);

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
        refresh();
        allItem->setSelected (true, true);
        startTimer (500);
    }

    LibraryComponent::~LibraryComponent()
    {
        explorer.setRootItem (nullptr);
        if (library != nullptr)
            library->removeChangeListener (this);
    }

    void LibraryComponent::refresh()
    {
        query.search = search.getText();
        if (folderMode)
        {
            // Dossier de l'ordinateur : ses fichiers audio, avec les infos de la bibliothèque s'il y est.
            rows.clear();
            const auto words = juce::StringArray::fromTokens (query.search.toLowerCase(), true);
            for (const auto& entry : juce::RangedDirectoryIterator (currentFolder, false, "*", juce::File::findFiles))
            {
                const auto f = entry.getFile();
                if (entry.isHidden() || ! juce::String ("wav;aif;aiff;mp3;flac;ogg;m4a;mp4;aac;wma").containsIgnoreCase (f.getFileExtension().trimCharactersAtStart (".")))
                    continue;
                TrackRecord record;
                if (library != nullptr)
                    if (auto known = library->getTrack (f))
                        record = *known;
                if (record.path.isEmpty())
                {
                    record.path = f.getFullPathName();
                    record.title = f.getFileNameWithoutExtension();
                }
                const auto text = (record.title + " " + record.artist + " " + record.genre + " " + record.key).toLowerCase();
                bool match = true;
                for (const auto& w : words)
                    match = match && text.contains (w);
                if (match)
                    rows.push_back (std::move (record));
            }
            const auto column = query.sortColumn;
            const auto ascending = query.ascending;
            std::stable_sort (rows.begin(), rows.end(), [column, ascending] (const TrackRecord& x, const TrackRecord& y)
            {
                int c = 0;
                if (column == "artist")        c = x.artist.compareNatural (y.artist);
                else if (column == "bpm")      c = x.bpm < y.bpm ? -1 : (x.bpm > y.bpm ? 1 : 0);
                else if (column == "key")      c = x.key.compareNatural (y.key);
                else if (column == "duration") c = x.duration < y.duration ? -1 : (x.duration > y.duration ? 1 : 0);
                else if (column == "genre")    c = x.genre.compareNatural (y.genre);
                else                           c = x.title.compareNatural (y.title);
                return ascending ? c < 0 : c > 0;
            });
        }
        else if (library != nullptr)
            rows = library->query (query);
        rebuildPlaylists();
        table.updateContent();
        repaint();
    }

    void LibraryComponent::rebuildPlaylists()
    {
        if (library == nullptr || playlistsItem == nullptr)
            return;
        const auto fresh = library->getPlaylists();
        bool same = fresh.size() == playlists.size() && playlistsItem->getNumSubItems() == (int) fresh.size();
        for (size_t i = 0; same && i < fresh.size(); ++i)
            same = fresh[i].id == playlists[i].id && fresh[i].name == playlists[i].name && fresh[i].count == playlists[i].count;
        playlists = fresh;
        if (same)
            return;
        const auto selectedId = ! folderMode && query.source == LibraryQuery::Source::playlist ? query.playlistId : (juce::int64) -1;
        playlistsItem->clearSubItems();
        for (const auto& p : playlists)
        {
            auto* item = new ExplorerItem (*this, ExplorerItem::playlist, p.name + " (" + juce::String (p.count) + ")", p.id);
            playlistsItem->addSubItem (item);
            if (p.id == selectedId)
                item->setSelected (true, true, juce::dontSendNotification);
        }
    }

    void LibraryComponent::showFolder (const juce::File& folder)
    {
        folderMode = true;
        currentFolder = folder;
        refresh();
    }

    void LibraryComponent::showLibrarySource (LibraryQuery::Source source, juce::int64 playlistId)
    {
        folderMode = false;
        query.source = source;
        query.playlistId = playlistId;
        refresh();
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
            if (services.stems != nullptr && services.stems->getPreparationPending() > 0)
            {
                const auto prep = services.stems->getPreparationStatus();
                text << fr (" · stems à préparer : ") << services.stems->getPreparationPending();
                if (prep.state == StemsService::State::separating || prep.state == StemsService::State::downloading)
                    text << " (" << juce::roundToInt (prep.progress * 100.0f) << " %)";
            }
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

        explorer.setBounds (area.removeFromLeft (juce::jlimit (150, 260, area.getWidth() / 4)));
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
        auto ids = selectedIds();
        ids.erase (std::remove (ids.begin(), ids.end(), (juce::int64) 0), ids.end());   // fichiers hors bibliothèque

        juce::PopupMenu menu, toPlaylist;
        menu.addItem (1, fr ("Charger sur le Deck A"));
        menu.addItem (2, fr ("Charger sur le Deck B"));
        menu.addSeparator();
        for (size_t i = 0; i < playlists.size(); ++i)
            toPlaylist.addItem (100 + (int) i, playlists[i].name);
        menu.addSubMenu (fr ("Ajouter à la playlist"), toPlaylist, ! playlists.empty() && ! ids.empty());
        if (folderMode)
            menu.addItem (7, fr ("Ajouter à la bibliothèque"), services.scanner != nullptr);
        menu.addItem (8, fr ("Préparer les stems à l'avance (en arrière-plan)"), services.stems != nullptr);
        if (services.stems != nullptr && services.stems->getPreparationPending() > 0)
            menu.addItem (9, fr ("Arrêter la préparation des stems"));
        if (! folderMode && query.source == LibraryQuery::Source::playlist)
            menu.addItem (3, fr ("Retirer de cette playlist"));
        menu.addItem (4, fr ("Analyser (BPM, grille, tonalité)"), services.analysis != nullptr);
        menu.addItem (5, fr ("Montrer le fichier"));
        menu.addSeparator();
        menu.addItem (6, fr ("Retirer de la bibliothèque (le fichier reste sur le disque)"), ! ids.empty());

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
            else if (choice == 8)
            {
                juce::Array<juce::File> files;
                for (int i = 0; i < (int) rows.size(); ++i)
                    if (table.isRowSelected (i))
                        files.add (rows[(size_t) i].getFile());
                services.stems->prepareFiles (files);
            }
            else if (choice == 9)
                services.stems->cancelPreparation();
            else if (choice == 7)
            {
                juce::Array<juce::File> files;
                for (int i = 0; i < (int) rows.size(); ++i)
                    if (table.isRowSelected (i))
                        files.add (rows[(size_t) i].getFile());
                services.scanner->scan (files);
            }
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
