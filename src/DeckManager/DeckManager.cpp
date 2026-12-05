// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "DeckManager/DeckManager.h"

namespace docdj
{
    DeckManager::DeckManager (TrackLoadingService::Dispatcher dispatcher)
        : loader (std::move (dispatcher))
    {
        for (size_t i = 0; i < decks.size(); ++i)
            decks[i] = std::make_unique<Deck> ((int) i, loader);
    }

    DeckManager::~DeckManager()
    {
        // Les decks d'abord : ils annulent leurs chargements, puis le service attend ses threads.
        for (auto& deck : decks)
            deck = nullptr;
    }

    Deck& DeckManager::getDeck (int index) noexcept
    {
        jassert (index >= 0 && index < kMaxDecks);
        return *decks[(size_t) juce::jlimit (0, kMaxDecks - 1, index)];
    }
}
