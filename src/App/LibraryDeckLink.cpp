// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "App/LibraryDeckLink.h"

namespace docdj
{
    LibraryDeckLink::LibraryDeckLink (DeckManager& deckManager, AudioEngine& audioEngine, MusicLibrary& musicLibrary,
                                      AnalysisService& analysisService)
        : decks (deckManager), engine (audioEngine), library (musicLibrary), analysis (analysisService)
    {
        for (int i = 0; i < kMaxDecks; ++i)
            decks.getDeck (i).addListener (this);
        startTimerHz (10);
    }

    LibraryDeckLink::~LibraryDeckLink()
    {
        for (int i = 0; i < kMaxDecks; ++i)
            decks.getDeck (i).removeListener (this);
    }

    void LibraryDeckLink::deckChanged (Deck& deck)
    {
        auto& slot = slots[(size_t) deck.getIndex()];
        if (deck.getState() != Deck::State::loaded)
        {
            if (deck.getState() != Deck::State::loading || slot.track != nullptr)
                slot = {};
            return;
        }
        if (deck.getTrack() == slot.track)
            return;   // même morceau (ex. : la tonalité vient d'être affichée)

        slot = {};
        slot.track = deck.getTrack();
        slot.file = deck.getFile();

        auto record = library.getTrack (slot.file);
        if (! record.has_value() && library.isOpen())
        {
            TrackTags tags;
            tags.title = slot.track->info.title;
            tags.artist = slot.track->info.artist;
            tags.album = slot.track->info.album;
            tags.genre = slot.track->info.genre;
            tags.durationSeconds = slot.track->info.getDurationSeconds();
            library.addTrack (slot.file, tags);
            record = library.getTrack (slot.file);
        }

        if (record.has_value())
        {
            slot.pending = record;
            if (record->key.isNotEmpty())
                deck.setKey (record->key);
        }
        if (! record.has_value() || ! record->analyzed || record->bpm <= 0.0)
            analysis.analyse (slot.file, slot.track);
    }

    void LibraryDeckLink::analysed (const juce::File& file, const AnalysisResult& result)
    {
        if (! result.valid)
            return;
        library.saveAnalysis (file, result.bpm, result.firstBeat, result.key);

        for (int d = 0; d < kMaxDecks; ++d)
        {
            auto& slot = slots[(size_t) d];
            if (slot.track == nullptr || slot.file != file)
                continue;
            decks.getDeck (d).setKey (result.key);
            if (engine.getDeckState (d).nativeBpm > 0.0)
                continue;   // BPM déjà saisi à la main : on n'y touche pas
            if (! slot.pending.has_value())
                slot.pending = library.getTrack (file);
            if (slot.pending.has_value())
            {
                slot.pending->bpm = result.bpm;
                slot.pending->firstBeat = result.firstBeat;
            }
        }
    }

    void LibraryDeckLink::timerCallback()
    {
        for (int d = 0; d < kMaxDecks; ++d)
        {
            auto& slot = slots[(size_t) d];
            if (slot.track == nullptr || engine.getDeckTrack (d) != slot.track)
                continue;
            const auto state = engine.getDeckState (d);
            if (! state.hasTrack)
                continue;   // le thread audio n'a pas encore le morceau

            if (slot.pending.has_value())
            {
                const auto& r = *slot.pending;
                if (r.bpm > 0.0)
                    engine.setDeckBeatgrid (d, r.bpm, r.firstBeat);
                for (int i = 0; i < 8; ++i)
                    if (r.hotCues[(size_t) i] >= 0.0)
                        engine.setDeckHotCue (d, i, r.hotCues[(size_t) i]);
                slot.savedCues = r.hotCues;
                slot.savedBpm = r.bpm;
                slot.savedFirstBeat = r.firstBeat;
                slot.pending.reset();
                slot.settleTicks = 3;
                continue;
            }

            if (slot.settleTicks > 0)
            {
                --slot.settleTicks;
                continue;
            }

            bool cuesChanged = false;
            for (size_t i = 0; i < 8; ++i)
                cuesChanged = cuesChanged || std::abs (state.hotCues[i] - slot.savedCues[i]) > 1.0e-3;
            if (cuesChanged)
            {
                slot.savedCues = state.hotCues;
                library.saveHotCues (slot.file, slot.savedCues);
            }

            if (state.nativeBpm > 0.0 && (std::abs (state.nativeBpm - slot.savedBpm) > 1.0e-3
                                          || std::abs (state.firstBeat - slot.savedFirstBeat) > 1.0e-3))
            {
                slot.savedBpm = state.nativeBpm;
                slot.savedFirstBeat = state.firstBeat;
                library.saveBeatgrid (slot.file, slot.savedBpm, slot.savedFirstBeat);
            }

            if (state.playing && ! slot.played)
            {
                slot.played = true;
                library.markPlayed (slot.file);
            }
        }
    }
}
