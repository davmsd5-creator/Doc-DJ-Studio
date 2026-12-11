// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "MusicLibrary/MusicLibrary.h"

#if JUCE_WINDOWS
 #include <winsqlite/winsqlite3.h>
#else
 #include <sqlite3.h>
#endif

namespace docdj
{
    namespace
    {
        /** Une requête préparée, libérée automatiquement. */
        struct Statement
        {
            sqlite3_stmt* stmt = nullptr;

            Statement (sqlite3* db, const juce::String& sql)
            {
                if (db != nullptr)
                    sqlite3_prepare_v2 (db, sql.toRawUTF8(), -1, &stmt, nullptr);
            }
            ~Statement() { sqlite3_finalize (stmt); }

            Statement& bind (int i, const juce::String& v) { sqlite3_bind_text (stmt, i, v.toRawUTF8(), -1, SQLITE_TRANSIENT); return *this; }
            Statement& bind (int i, double v)              { sqlite3_bind_double (stmt, i, v); return *this; }
            Statement& bind (int i, juce::int64 v)         { sqlite3_bind_int64 (stmt, i, v); return *this; }
            bool next()  { return stmt != nullptr && sqlite3_step (stmt) == SQLITE_ROW; }
            bool run()   { return stmt != nullptr && sqlite3_step (stmt) == SQLITE_DONE; }

            juce::String text (int c) const
            {
                const auto* t = reinterpret_cast<const char*> (sqlite3_column_text (stmt, c));
                return t != nullptr ? juce::String::fromUTF8 (t) : juce::String();
            }
            double real (int c) const          { return sqlite3_column_double (stmt, c); }
            juce::int64 integer (int c) const  { return sqlite3_column_int64 (stmt, c); }
        };

        juce::String encodeCues (const std::array<double, 8>& cues)
        {
            juce::StringArray parts;
            for (auto c : cues)
                parts.add (c < 0.0 ? "-1" : juce::String (c, 4));
            return parts.joinIntoString (";");
        }

        std::array<double, 8> decodeCues (const juce::String& text)
        {
            std::array<double, 8> cues;
            cues.fill (-1.0);
            const auto parts = juce::StringArray::fromTokens (text, ";", "");
            for (int i = 0; i < juce::jmin (8, parts.size()); ++i)
                cues[(size_t) i] = parts[i].getDoubleValue();
            return cues;
        }

        constexpr const char* trackColumns =
            "t.id, t.path, t.title, t.artist, t.album, t.genre, t.musical_key, t.duration, t.bpm, t.first_beat, "
            "t.analyzed, t.hot_cues, t.play_count, t.date_added, t.last_played";

        TrackRecord readTrack (const Statement& s)
        {
            TrackRecord r;
            r.id = s.integer (0);
            r.path = s.text (1);
            r.title = s.text (2);
            r.artist = s.text (3);
            r.album = s.text (4);
            r.genre = s.text (5);
            r.key = s.text (6);
            r.duration = s.real (7);
            r.bpm = s.real (8);
            r.firstBeat = s.real (9);
            r.analyzed = s.integer (10) != 0;
            r.hotCues = decodeCues (s.text (11));
            r.playCount = (int) s.integer (12);
            r.dateAdded = s.real (13);
            r.lastPlayed = s.real (14);
            return r;
        }

        double now() { return (double) juce::Time::currentTimeMillis(); }
    }

    MusicLibrary::MusicLibrary() = default;

    MusicLibrary::~MusicLibrary()
    {
        const std::lock_guard lock (mutex);
        if (db != nullptr)
            sqlite3_close (db);
    }

    juce::File MusicLibrary::getDefaultFile()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
            .getChildFile ("DOC DJ STUDIO").getChildFile ("library.db");
    }

    bool MusicLibrary::open (const juce::File& file)
    {
        const std::lock_guard lock (mutex);
        if (db != nullptr)
        {
            sqlite3_close (db);
            db = nullptr;
        }
        file.getParentDirectory().createDirectory();
        if (sqlite3_open (file.getFullPathName().toRawUTF8(), &db) != SQLITE_OK)
        {
            lastError = db != nullptr ? juce::String::fromUTF8 (sqlite3_errmsg (db)) : juce::String ("sqlite3_open");
            if (db != nullptr)
                sqlite3_close (db);
            db = nullptr;
            return false;
        }

        return execute ("PRAGMA journal_mode=WAL; PRAGMA foreign_keys=ON;"
                        "CREATE TABLE IF NOT EXISTS tracks ("
                        " id INTEGER PRIMARY KEY, path TEXT UNIQUE NOT NULL, title TEXT, artist TEXT, album TEXT,"
                        " genre TEXT, musical_key TEXT DEFAULT '', duration REAL DEFAULT 0, bpm REAL DEFAULT 0,"
                        " first_beat REAL DEFAULT 0, analyzed INTEGER DEFAULT 0, hot_cues TEXT DEFAULT '',"
                        " play_count INTEGER DEFAULT 0, date_added REAL DEFAULT 0, last_played REAL DEFAULT 0);"
                        "CREATE TABLE IF NOT EXISTS playlists (id INTEGER PRIMARY KEY, name TEXT NOT NULL);"
                        "CREATE TABLE IF NOT EXISTS playlist_tracks ("
                        " playlist_id INTEGER REFERENCES playlists(id) ON DELETE CASCADE,"
                        " track_id INTEGER REFERENCES tracks(id) ON DELETE CASCADE,"
                        " position INTEGER, PRIMARY KEY (playlist_id, track_id));"
                        "CREATE TABLE IF NOT EXISTS history ("
                        " id INTEGER PRIMARY KEY, track_id INTEGER REFERENCES tracks(id) ON DELETE CASCADE, played_at REAL);"
                        "PRAGMA user_version=1;");
    }

    bool MusicLibrary::isOpen() const
    {
        const std::lock_guard lock (mutex);
        return db != nullptr;
    }

    juce::String MusicLibrary::getLastError() const
    {
        const std::lock_guard lock (mutex);
        return lastError;
    }

    bool MusicLibrary::execute (const char* sql)
    {
        char* error = nullptr;
        if (db == nullptr || sqlite3_exec (db, sql, nullptr, nullptr, &error) != SQLITE_OK)
        {
            lastError = error != nullptr ? juce::String::fromUTF8 (error) : juce::String ("base fermée");
            sqlite3_free (error);
            return false;
        }
        return true;
    }

    juce::int64 MusicLibrary::insertOrUpdate (const juce::File& file, const TrackTags& tags)
    {
        Statement s (db, "INSERT INTO tracks (path, title, artist, album, genre, duration, date_added, bpm, musical_key)"
                         " VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9)"
                         " ON CONFLICT(path) DO UPDATE SET title=?2, artist=?3, album=?4, genre=?5, duration=?6");
        s.bind (1, file.getFullPathName()).bind (2, tags.title).bind (3, tags.artist).bind (4, tags.album)
         .bind (5, tags.genre).bind (6, tags.durationSeconds).bind (7, now()).bind (8, tags.bpm).bind (9, tags.key);
        if (! s.run())
            return 0;
        Statement id (db, "SELECT id FROM tracks WHERE path=?1");
        id.bind (1, file.getFullPathName());
        return id.next() ? id.integer (0) : 0;
    }

    int MusicLibrary::addTracks (const std::vector<std::pair<juce::File, TrackTags>>& tracks)
    {
        int added = 0;
        {
            const std::lock_guard lock (mutex);
            if (db == nullptr)
                return 0;
            const auto before = countTracks();
            execute ("BEGIN");
            for (const auto& [file, tags] : tracks)
                insertOrUpdate (file, tags);
            execute ("COMMIT");
            added = countTracks() - before;
        }
        sendChangeMessage();
        return added;
    }

    juce::int64 MusicLibrary::addTrack (const juce::File& file, const TrackTags& tags)
    {
        juce::int64 id = 0;
        {
            const std::lock_guard lock (mutex);
            id = insertOrUpdate (file, tags);
        }
        sendChangeMessage();
        return id;
    }

    std::optional<TrackRecord> MusicLibrary::getTrack (const juce::File& file) const
    {
        const std::lock_guard lock (mutex);
        Statement s (db, juce::String ("SELECT ") + trackColumns + " FROM tracks t WHERE t.path=?1");
        s.bind (1, file.getFullPathName());
        if (s.next())
            return readTrack (s);
        return std::nullopt;
    }

    std::vector<TrackRecord> MusicLibrary::query (const LibraryQuery& q) const
    {
        const std::lock_guard lock (mutex);
        juce::String sql ("SELECT ");
        sql << trackColumns << " FROM tracks t";
        if (q.source == LibraryQuery::Source::history)
            sql << " JOIN history h ON h.track_id = t.id";
        else if (q.source == LibraryQuery::Source::playlist)
            sql << " JOIN playlist_tracks p ON p.track_id = t.id AND p.playlist_id = ?1";

        const auto words = juce::StringArray::fromTokens (q.search.trim(), true);
        sql << " WHERE 1";
        for (int i = 0; i < words.size(); ++i)
        {
            const auto n = juce::String (i + 2);
            sql << " AND (t.title LIKE ?" << n << " OR t.artist LIKE ?" << n << " OR t.album LIKE ?" << n
                << " OR t.genre LIKE ?" << n << " OR t.musical_key LIKE ?" << n << ")";
        }

        static const std::pair<const char*, const char*> columns[] = {
            { "title", "t.title COLLATE NOCASE" }, { "artist", "t.artist COLLATE NOCASE" }, { "bpm", "t.bpm" },
            { "key", "t.musical_key" }, { "duration", "t.duration" }, { "genre", "t.genre COLLATE NOCASE" },
            { "added", "t.date_added" }, { "plays", "t.play_count" } };
        juce::String order;
        for (const auto& [name, column] : columns)
            if (q.sortColumn == name)
                order = column;
        if (order.isNotEmpty())
            sql << " ORDER BY " << order << (q.ascending ? " ASC" : " DESC");
        else if (q.source == LibraryQuery::Source::history)
            sql << " ORDER BY h.played_at DESC";
        else if (q.source == LibraryQuery::Source::playlist)
            sql << " ORDER BY p.position";
        else
            sql << " ORDER BY t.date_added DESC, t.id DESC";
        sql << " LIMIT 20000";

        Statement s (db, sql);
        if (q.source == LibraryQuery::Source::playlist)
            s.bind (1, q.playlistId);
        for (int i = 0; i < words.size(); ++i)
            s.bind (i + 2, "%" + words[i] + "%");

        std::vector<TrackRecord> result;
        while (s.next())
            result.push_back (readTrack (s));
        return result;
    }

    int MusicLibrary::countTracks() const
    {
        const std::lock_guard lock (mutex);
        Statement s (db, "SELECT COUNT(*) FROM tracks");
        return s.next() ? (int) s.integer (0) : 0;
    }

    void MusicLibrary::removeTracks (const std::vector<juce::int64>& ids)
    {
        {
            const std::lock_guard lock (mutex);
            execute ("BEGIN");
            for (auto id : ids)
            {
                Statement s (db, "DELETE FROM tracks WHERE id=?1");
                s.bind (1, id).run();
            }
            execute ("COMMIT");
        }
        sendChangeMessage();
    }

    void MusicLibrary::saveAnalysis (const juce::File& file, double bpm, double firstBeat, const juce::String& key)
    {
        {
            const std::lock_guard lock (mutex);
            Statement s (db, "UPDATE tracks SET bpm=?2, first_beat=?3, musical_key=?4, analyzed=1 WHERE path=?1");
            s.bind (1, file.getFullPathName()).bind (2, bpm).bind (3, firstBeat).bind (4, key).run();
        }
        sendChangeMessage();
    }

    void MusicLibrary::saveBeatgrid (const juce::File& file, double bpm, double firstBeat)
    {
        {
            const std::lock_guard lock (mutex);
            Statement s (db, "UPDATE tracks SET bpm=?2, first_beat=?3, analyzed=1 WHERE path=?1");
            s.bind (1, file.getFullPathName()).bind (2, bpm).bind (3, firstBeat).run();
        }
        sendChangeMessage();
    }

    void MusicLibrary::saveHotCues (const juce::File& file, const std::array<double, 8>& hotCues)
    {
        const std::lock_guard lock (mutex);
        Statement s (db, "UPDATE tracks SET hot_cues=?2 WHERE path=?1");
        s.bind (1, file.getFullPathName()).bind (2, encodeCues (hotCues)).run();
    }

    void MusicLibrary::markPlayed (const juce::File& file)
    {
        {
            const std::lock_guard lock (mutex);
            const auto time = now();
            Statement s (db, "UPDATE tracks SET play_count=play_count+1, last_played=?2 WHERE path=?1");
            s.bind (1, file.getFullPathName()).bind (2, time).run();
            Statement h (db, "INSERT INTO history (track_id, played_at) SELECT id, ?2 FROM tracks WHERE path=?1");
            h.bind (1, file.getFullPathName()).bind (2, time).run();
        }
        sendChangeMessage();
    }

    juce::int64 MusicLibrary::createPlaylist (const juce::String& name)
    {
        juce::int64 id = 0;
        {
            const std::lock_guard lock (mutex);
            Statement s (db, "INSERT INTO playlists (name) VALUES (?1)");
            if (s.bind (1, name).run())
                id = sqlite3_last_insert_rowid (db);
        }
        sendChangeMessage();
        return id;
    }

    void MusicLibrary::renamePlaylist (juce::int64 id, const juce::String& name)
    {
        {
            const std::lock_guard lock (mutex);
            Statement s (db, "UPDATE playlists SET name=?2 WHERE id=?1");
            s.bind (1, id).bind (2, name).run();
        }
        sendChangeMessage();
    }

    void MusicLibrary::deletePlaylist (juce::int64 id)
    {
        {
            const std::lock_guard lock (mutex);
            Statement s (db, "DELETE FROM playlists WHERE id=?1");
            s.bind (1, id).run();
        }
        sendChangeMessage();
    }

    std::vector<PlaylistInfo> MusicLibrary::getPlaylists() const
    {
        const std::lock_guard lock (mutex);
        Statement s (db, "SELECT p.id, p.name, COUNT(pt.track_id) FROM playlists p"
                         " LEFT JOIN playlist_tracks pt ON pt.playlist_id = p.id GROUP BY p.id ORDER BY p.name COLLATE NOCASE");
        std::vector<PlaylistInfo> result;
        while (s.next())
            result.push_back ({ s.integer (0), s.text (1), (int) s.integer (2) });
        return result;
    }

    void MusicLibrary::addToPlaylist (juce::int64 playlistId, const std::vector<juce::int64>& trackIds)
    {
        {
            const std::lock_guard lock (mutex);
            execute ("BEGIN");
            for (auto trackId : trackIds)
            {
                Statement s (db, "INSERT OR IGNORE INTO playlist_tracks (playlist_id, track_id, position)"
                                 " SELECT ?1, ?2, COALESCE(MAX(position), 0) + 1 FROM playlist_tracks WHERE playlist_id=?1");
                s.bind (1, playlistId).bind (2, trackId).run();
            }
            execute ("COMMIT");
        }
        sendChangeMessage();
    }

    void MusicLibrary::removeFromPlaylist (juce::int64 playlistId, const std::vector<juce::int64>& trackIds)
    {
        {
            const std::lock_guard lock (mutex);
            for (auto trackId : trackIds)
            {
                Statement s (db, "DELETE FROM playlist_tracks WHERE playlist_id=?1 AND track_id=?2");
                s.bind (1, playlistId).bind (2, trackId).run();
            }
        }
        sendChangeMessage();
    }
}
