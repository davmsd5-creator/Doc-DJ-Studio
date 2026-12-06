// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "AudioEngine/AudioEngine.h"
#include "DeckManager/DeckManager.h"

namespace docdj
{
    /** Relie les decks (côté interface) au moteur audio : dès qu'un morceau est prêt
        sur un deck, le moteur le reçoit ; quand le deck se vide, le moteur aussi. */
    class DeckAudioLink final : private Deck::Listener
    {
    public:
        DeckAudioLink (DeckManager& decks, AudioEngine& engine);
        ~DeckAudioLink() override;

    private:
        void deckChanged (Deck& deck) override;

        DeckManager& decks;
        AudioEngine& engine;

        JUCE_DECLARE_NON_COPYABLE (DeckAudioLink)
    };
}
