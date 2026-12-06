// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "App/DeckAudioLink.h"

namespace docdj
{
    DeckAudioLink::DeckAudioLink (DeckManager& deckManager, AudioEngine& audioEngine)
        : decks (deckManager),
          engine (audioEngine)
    {
        for (int i = 0; i < kMaxDecks; ++i)
            decks.getDeck (i).addListener (this);
    }

    DeckAudioLink::~DeckAudioLink()
    {
        for (int i = 0; i < kMaxDecks; ++i)
            decks.getDeck (i).removeListener (this);
    }

    void DeckAudioLink::deckChanged (Deck& deck)
    {
        // Un deck qui charge, échoue ou se vide n'a plus de morceau à jouer.
        engine.setDeckTrack (deck.getIndex(),
                             deck.getState() == Deck::State::loaded ? deck.getTrack() : nullptr);
    }
}
