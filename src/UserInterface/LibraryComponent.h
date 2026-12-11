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
    /** La bibliothèque à l'écran : sources (tous les morceaux, historique, playlists), recherche,
        tableau triable, import de dossiers (bouton ou glisser-déposer), chargement sur un deck
        (double-clic, menu ou glisser vers le deck), playlists et analyse. */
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
        class Sources;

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
        void importFolders();
        void showTrackMenu (int row);
        void loadOnFreeDeck (const TrackRecord& track);
        std::vector<juce::int64> selectedIds() const;

        AppServices& services;
        MusicLibrary* library;
        LibraryQuery query;
        std::vector<TrackRecord> rows;
        std::vector<PlaylistInfo> playlists;

        std::unique_ptr<Sources> sources;
        std::unique_ptr<juce::ListBox> sourceList;
        juce::TableListBox table { {}, this };
        juce::TextEditor search;
        juce::TextButton importButton, newPlaylistButton, expandButton;
        juce::String status;
        std::unique_ptr<juce::FileChooser> chooser;
        bool refreshPending = false;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LibraryComponent)
    };
}
