// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Etape 12 : bibliotheque (SQLite), tags (TagLib), import de dossiers.

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <juce_audio_formats/juce_audio_formats.h>

#include "MusicLibrary/LibraryScanner.h"
#include "MusicLibrary/MusicLibrary.h"
#include "MusicLibrary/TagReader.h"

using Catch::Approx;
using docdj::LibraryQuery;
using docdj::MusicLibrary;
using docdj::TrackTags;

namespace
{
    struct TempFolder
    {
        juce::File folder = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                .getChildFile ("docdj-tests-" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt64()));
        TempFolder() { folder.createDirectory(); }
        ~TempFolder() { folder.deleteRecursively(); }
    };

    TrackTags tags (const char* title, const char* artist, const char* genre, double seconds)
    {
        TrackTags t;
        t.title = juce::String::fromUTF8 (title);
        t.artist = juce::String::fromUTF8 (artist);
        t.genre = genre;
        t.durationSeconds = seconds;
        return t;
    }

    void writeWav (const juce::File& file, double seconds, const juce::StringPairArray& metadata = {})
    {
        juce::WavAudioFormat wav;
        juce::AudioBuffer<float> audio (2, (int) (seconds * 44100));
        audio.clear();
        file.deleteFile();
        std::unique_ptr<juce::OutputStream> out (file.createOutputStream());
        std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (out.get(), 44100.0, 2, 16, metadata, 0));
        REQUIRE (writer != nullptr);
        out.release();
        writer->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples());
    }
}

TEST_CASE ("Bibliothèque : ajout, recherche, tri, analyse et hot cues", "[bibliotheque]")
{
    TempFolder temp;
    MusicLibrary library;
    REQUIRE (library.open (temp.folder.getChildFile ("library.db")));

    const auto a = temp.folder.getChildFile ("a.mp3"), b = temp.folder.getChildFile ("b.flac"), c = temp.folder.getChildFile ("c.wav");
    REQUIRE (library.addTracks ({ { a, tags ("Njoo Karibu", "DOC ART", "Afrobeat", 210) },
                                  { b, tags ("Esprit Mabe", "DOC ART", "Afrobeat", 185) },
                                  { c, tags ("Kizomba Night", "Autre", "Kizomba", 240) } }) == 3);
    REQUIRE (library.countTracks() == 3);

    // Un deuxième ajout du même fichier met à jour les tags sans doubler le morceau.
    REQUIRE (library.addTracks ({ { c, tags ("Kizomba Nights", "Autre", "Kizomba", 240) } }) == 0);
    REQUIRE (library.getTrack (c)->title == "Kizomba Nights");

    LibraryQuery q;
    q.search = "doc afro";
    REQUIRE (library.query (q).size() == 2);
    q.search = "kizomba";
    REQUIRE (library.query (q).size() == 1);

    library.saveAnalysis (a, 101.0, 0.12, juce::String::fromUTF8 ("8A · Am"));
    library.saveAnalysis (b, 96.5, 0.3, juce::String::fromUTF8 ("10B · D"));
    q = {};
    q.sortColumn = "bpm";
    q.ascending = false;
    const auto sorted = library.query (q);
    REQUIRE (sorted.size() == 3);
    REQUIRE (sorted[0].path == a.getFullPathName());
    REQUIRE (sorted[0].bpm == Approx (101.0));
    REQUIRE (sorted[0].analyzed);
    REQUIRE (sorted[0].key == juce::String::fromUTF8 ("8A · Am"));
    REQUIRE (sorted[2].bpm == 0.0);

    std::array<double, 8> cues { 1.5, -1.0, 30.25, -1.0, -1.0, -1.0, -1.0, 99.0 };
    library.saveHotCues (b, cues);
    const auto stored = library.getTrack (b)->hotCues;
    for (size_t i = 0; i < 8; ++i)
        REQUIRE (stored[i] == Approx (cues[i]));

    library.saveBeatgrid (b, 97.0, 0.25);
    REQUIRE (library.getTrack (b)->bpm == Approx (97.0));
    REQUIRE (library.getTrack (b)->key == juce::String::fromUTF8 ("10B · D"));   // la tonalité reste
}

TEST_CASE ("Bibliothèque : historique et playlists", "[bibliotheque]")
{
    TempFolder temp;
    MusicLibrary library;
    REQUIRE (library.open (temp.folder.getChildFile ("library.db")));

    const auto a = temp.folder.getChildFile ("a.mp3"), b = temp.folder.getChildFile ("b.mp3");
    library.addTracks ({ { a, tags ("A", "X", "", 100) }, { b, tags ("B", "Y", "", 100) } });

    library.markPlayed (a);
    library.markPlayed (b);
    library.markPlayed (a);
    LibraryQuery history;
    history.source = LibraryQuery::Source::history;
    const auto played = library.query (history);
    REQUIRE (played.size() == 3);
    REQUIRE (library.getTrack (a)->playCount == 2);

    const auto id = library.createPlaylist ("Mariage samedi");
    REQUIRE (id > 0);
    library.addToPlaylist (id, { library.getTrack (b)->id, library.getTrack (a)->id });
    library.addToPlaylist (id, { library.getTrack (b)->id });   // déjà dedans : pas de doublon

    LibraryQuery inList;
    inList.source = LibraryQuery::Source::playlist;
    inList.playlistId = id;
    auto content = library.query (inList);
    REQUIRE (content.size() == 2);
    REQUIRE (content[0].title == "B");   // ordre d'ajout

    REQUIRE (library.getPlaylists().size() == 1);
    REQUIRE (library.getPlaylists()[0].count == 2);
    library.renamePlaylist (id, "Mariage");
    REQUIRE (library.getPlaylists()[0].name == "Mariage");

    library.removeFromPlaylist (id, { library.getTrack (b)->id });
    REQUIRE (library.query (inList).size() == 1);

    library.removeTracks ({ library.getTrack (a)->id });   // retire aussi de la playlist et de l'historique
    REQUIRE (library.countTracks() == 1);
    REQUIRE (library.query (inList).empty());
    REQUIRE (library.query (history).size() == 1);

    library.deletePlaylist (id);
    REQUIRE (library.getPlaylists().empty());
}

TEST_CASE ("Tags : titre et artiste lus dans le fichier, sinon le nom du fichier", "[bibliotheque][tags]")
{
    TempFolder temp;
    const auto tagged = temp.folder.getChildFile ("piste01.wav");
    juce::StringPairArray metadata;
    metadata.set (juce::WavAudioFormat::riffInfoTitle, "Mon titre");
    metadata.set (juce::WavAudioFormat::riffInfoArtist, "DOC ART");
    writeWav (tagged, 2.0, metadata);

    const auto read = docdj::readTags (tagged);
    REQUIRE (read.title == "Mon titre");
    REQUIRE (read.artist == "DOC ART");
    REQUIRE (read.durationSeconds == Approx (2.0).margin (0.01));

    const auto plain = temp.folder.getChildFile ("Sans tag.wav");
    writeWav (plain, 1.0);
    REQUIRE (docdj::readTags (plain).title == "Sans tag");
    REQUIRE (docdj::readTags (temp.folder.getChildFile ("absent.mp3")).title == "absent");
}

TEST_CASE ("Import : les fichiers audio d'un dossier et de ses sous-dossiers", "[bibliotheque][import]")
{
    TempFolder temp;
    const auto music = temp.folder.getChildFile ("Musique");
    music.getChildFile ("Afrobeat").createDirectory();
    writeWav (music.getChildFile ("un.wav"), 0.5);
    writeWav (music.getChildFile ("Afrobeat").getChildFile ("deux.wav"), 0.5);
    writeWav (music.getChildFile ("Afrobeat").getChildFile ("trois.wav"), 0.5);
    music.getChildFile ("notes.txt").replaceWithText ("pas de la musique");

    MusicLibrary library;
    REQUIRE (library.open (temp.folder.getChildFile ("library.db")));
    docdj::LibraryScanner scanner (library, juce::StringArray { ".wav", ".mp3" });
    scanner.scan ({ music });

    for (int i = 0; i < 100 && (scanner.isScanning() || library.countTracks() < 3); ++i)
        juce::Thread::sleep (50);
    REQUIRE (library.countTracks() == 3);
}
