// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "App/StemsDeckLink.h"

namespace docdj
{
    StemsDeckLink::StemsDeckLink (DeckManager& deckManager, AudioEngine& audioEngine, StemsService& stemsService)
        : decks (deckManager), engine (audioEngine), stems (stemsService)
    {
        for (int i = 0; i < kMaxDecks; ++i)
            decks.getDeck (i).addListener (this);

        stems.onStemsReady = [this] (int deck, std::shared_ptr<const LoadedTrack> track, std::shared_ptr<const StemSet> set)
        {
            if (deck >= 0 && deck < kMaxDecks && decks.getDeck (deck).getTrack() == track)
                engine.setDeckStems (deck, std::move (set));
        };
    }

    StemsDeckLink::~StemsDeckLink()
    {
        stems.onStemsReady = nullptr;
        for (int i = 0; i < kMaxDecks; ++i)
            decks.getDeck (i).removeListener (this);
    }

    void StemsDeckLink::deckChanged (Deck& deck)
    {
        const auto d = deck.getIndex();
        const auto track = deck.getState() == Deck::State::loaded ? deck.getTrack() : nullptr;
        if (track == current[(size_t) d])
            return;
        current[(size_t) d] = track;

        stems.cancel (d);
        engine.setDeckStems (d, nullptr);
        if (track != nullptr && stems.hasCachedStems (track->info.file))
            stems.request (d, track, false);   // déjà préparés : relus du cache
    }
}
