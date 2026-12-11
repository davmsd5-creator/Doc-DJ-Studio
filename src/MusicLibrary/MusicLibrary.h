// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <array>
#include <mutex>
#include <optional>
#include <vector>

#include <juce_events/juce_events.h>

#include "MusicLibrary/TagReader.h"

struct sqlite3;

namespace docdj
{
    /** Un morceau de la bibliothèque. */
    struct TrackRecord
    {
        juce::int64 id = 0;
        juce::String path, title, artist, album, genre, key;
        double duration = 0.0, bpm = 0.0, firstBeat = 0.0;   // secondes, BPM d'origine
        bool analyzed = false;
        std::array<double, 8> hotCues { -1.0, -1.0, -1.0, -1.0, -1.0, -1.0, -1.0, -1.0 };   // secondes
        int playCount = 0;
        double dateAdded = 0.0, lastPlayed = 0.0;   // millisecondes depuis 1970

        juce::File getFile() const { return juce::File (path); }
    };

    struct PlaylistInfo
    {
        juce::int64 id = 0;
        juce::String name;
        int count = 0;
    };

    /** Ce qu'on affiche : tous les morceaux, l'historique ou une playlist, filtré et trié. */
    struct LibraryQuery
    {
        enum class Source { all, history, playlist };
        Source source = Source::all;
        juce::int64 playlistId = 0;
        juce::String search;          // mots cherchés dans titre, artiste, album, genre, tonalité
        juce::String sortColumn;      // title, artist, bpm, key, duration, genre, added, plays (vide : ordre naturel)
        bool ascending = true;
    };

    /** La bibliothèque musicale : une base SQLite dans le dossier de l'application.
        Toutes les méthodes peuvent être appelées depuis n'importe quel thread (un verrou les
        protège) ; jamais depuis le thread audio. Chaque changement envoie un message de
        changement (ChangeBroadcaster) pour rafraîchir l'affichage. */
    class MusicLibrary final : public juce::ChangeBroadcaster
    {
    public:
        MusicLibrary();
        ~MusicLibrary() override;

        /** Fichier par défaut : …/DOC DJ STUDIO/library.db dans les données de l'application. */
        static juce::File getDefaultFile();

        bool open (const juce::File& databaseFile);
        bool isOpen() const;
        juce::String getLastError() const;

        /** Ajoute des morceaux (ou met à jour leurs tags), en une seule transaction. Renvoie le nombre ajouté. */
        int addTracks (const std::vector<std::pair<juce::File, TrackTags>>& tracks);
        juce::int64 addTrack (const juce::File& file, const TrackTags& tags);

        std::optional<TrackRecord> getTrack (const juce::File& file) const;
        std::vector<TrackRecord> query (const LibraryQuery& query) const;
        int countTracks() const;
        void removeTracks (const std::vector<juce::int64>& ids);

        void saveAnalysis (const juce::File& file, double bpm, double firstBeat, const juce::String& key);
        void saveBeatgrid (const juce::File& file, double bpm, double firstBeat);
        void saveHotCues (const juce::File& file, const std::array<double, 8>& hotCues);
        void markPlayed (const juce::File& file);

        juce::int64 createPlaylist (const juce::String& name);
        void renamePlaylist (juce::int64 id, const juce::String& name);
        void deletePlaylist (juce::int64 id);
        std::vector<PlaylistInfo> getPlaylists() const;
        void addToPlaylist (juce::int64 playlistId, const std::vector<juce::int64>& trackIds);
        void removeFromPlaylist (juce::int64 playlistId, const std::vector<juce::int64>& trackIds);

    private:
        bool execute (const char* sql);
        juce::int64 insertOrUpdate (const juce::File& file, const TrackTags& tags);

        sqlite3* db = nullptr;
        mutable std::recursive_mutex mutex;
        juce::String lastError;

        JUCE_DECLARE_NON_COPYABLE (MusicLibrary)
    };
}
