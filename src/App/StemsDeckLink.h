// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "AudioEngine/AudioEngine.h"
#include "DeckManager/DeckManager.h"
#include "StemsEngine/StemsService.h"

namespace docdj
{
    /** Relie les decks aux stems : un nouveau morceau repart sans stems (et ceux du cache sont
        relus tout de suite) ; des stems prêts vont au deck s'il a toujours le même morceau. */
    class StemsDeckLink final : private Deck::Listener
    {
    public:
        StemsDeckLink (DeckManager& decks, AudioEngine& engine, StemsService& stems);
        ~StemsDeckLink() override;

    private:
        void deckChanged (Deck& deck) override;

        DeckManager& decks;
        AudioEngine& engine;
        StemsService& stems;
        std::array<std::shared_ptr<const LoadedTrack>, kMaxDecks> current;

        JUCE_DECLARE_NON_COPYABLE (StemsDeckLink)
    };
}
