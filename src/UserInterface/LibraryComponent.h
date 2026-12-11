// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "MusicLibrary/LibraryScanner.h"
#include "MusicLibrary/MusicLibrary.h"
#include "TrackAnalyzer/AnalysisService.h"
#include "UserInterface/AppServices.h"

namespace docdj
{
    /** La bibliothèque à l'écran : à gauche l'explorateur (bibliothèque : tous les morceaux, historique,
        playlists ; ordinateur : dossiers du Mac, disques externes), au centre le tableau triable avec
        recherche. Import de dossiers (bouton, menu ou glisser-déposer), chargement sur un deck
        (double-clic, menu ou glisser vers le deck), glisser vers les pads SAMPLER, playlists, analyse. */
    class LibraryComponent final : public juce::Component,
                                   public juce::FileDragAndDropTarget,
                                   private juce::TableListBoxModel,
                                   private juce::ChangeListener,
                                   private juce::Timer
    {
    public:
        explicit LibraryComponent (AppServices& services);
        ~LibraryComponent() override;

        /** Charge un morceau sur un deck (renvoie false si c'est impossible, ex. : le deck joue). */
        std::function<bool (int deck, const juce::File& file)> loadOnDeck;
        /** Agrandit ou réduit la bibliothèque (bouton ⤢). */
        std::function<void()> onToggleExpanded;

        /** MIDI : parcourir la liste et charger le morceau choisi. */
        void moveSelection (int delta);
        void loadSelected (int deck);

        void paint (juce::Graphics&) override;
        void resized() override;

        bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
        void filesDropped (const juce::StringArray& files, int, int) override;

    private:
        class ExplorerItem;
        friend class ExplorerItem;

        // TableListBoxModel
        int getNumRows() override { return (int) rows.size(); }
        void paintRowBackground (juce::Graphics&, int row, int width, int height, bool selected) override;
        void paintCell (juce::Graphics&, int row, int column, int width, int height, bool selected) override;
        void sortOrderChanged (int columnId, bool ascending) override;
        void cellDoubleClicked (int row, int column, const juce::MouseEvent&) override;
        void cellClicked (int row, int column, const juce::MouseEvent&) override;
        juce::var getDragSourceDescription (const juce::SparseSet<int>& selectedRows) override;

        void changeListenerCallback (juce::ChangeBroadcaster*) override;
        void timerCallback() override;

        void refresh();
        void rebuildPlaylists();
        void showFolder (const juce::File& folder);
        void showLibrarySource (LibraryQuery::Source source, juce::int64 playlistId);
        void importFolders();
        void showTrackMenu (int row);
        void loadOnFreeDeck (const TrackRecord& track);
        std::vector<juce::int64> selectedIds() const;

        AppServices& services;
        MusicLibrary* library;
        LibraryQuery query;
        std::vector<TrackRecord> rows;
        std::vector<PlaylistInfo> playlists;

        juce::TreeView explorer;
        std::unique_ptr<ExplorerItem> explorerRoot;
        ExplorerItem* playlistsItem = nullptr;
        bool folderMode = false;
        juce::File currentFolder;
        juce::TableListBox table { {}, this };
        juce::TextEditor search;
        juce::TextButton importButton, newPlaylistButton, expandButton;
        juce::String status;
        std::unique_ptr<juce::FileChooser> chooser;
        bool refreshPending = false;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LibraryComponent)
    };
}
