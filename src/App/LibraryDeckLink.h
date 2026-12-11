// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <array>
#include <optional>

#include "AudioEngine/AudioEngine.h"
#include "DeckManager/DeckManager.h"
#include "MusicLibrary/MusicLibrary.h"
#include "TrackAnalyzer/AnalysisService.h"

namespace docdj
{
    /** Relie les decks à la bibliothèque et à l'analyse :
        - un morceau chargé entre dans la bibliothèque ; sa grille, sa tonalité et ses hot cues
          enregistrés sont remis sur le deck (dès que le thread audio a le morceau) ;
        - un morceau jamais analysé l'est tout de suite, en priorité ;
        - les hot cues et la grille modifiés sur le deck sont enregistrés ;
        - un morceau qui joue entre dans l'historique. */
    class LibraryDeckLink final : private Deck::Listener, private juce::Timer
    {
    public:
        LibraryDeckLink (DeckManager& decks, AudioEngine& engine, MusicLibrary& library, AnalysisService& analysis);
        ~LibraryDeckLink() override;

        /** Résultat d'une analyse (thread de l'interface). */
        void analysed (const juce::File& file, const AnalysisResult& result);

    private:
        struct Slot
        {
            juce::File file;
            std::shared_ptr<const LoadedTrack> track;
            std::optional<TrackRecord> pending;   // à remettre sur le deck dès que possible
            std::array<double, 8> savedCues { -1, -1, -1, -1, -1, -1, -1, -1 };
            double savedBpm = 0.0, savedFirstBeat = 0.0;
            int settleTicks = 0;
            bool played = false;
        };

        void deckChanged (Deck& deck) override;
        void timerCallback() override;

        DeckManager& decks;
        AudioEngine& engine;
        MusicLibrary& library;
        AnalysisService& analysis;
        std::array<Slot, kMaxDecks> slots;

        JUCE_DECLARE_NON_COPYABLE (LibraryDeckLink)
    };
}
