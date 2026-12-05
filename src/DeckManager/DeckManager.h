// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <array>

#include "Core/Constants.h"
#include "DeckManager/Deck.h"

namespace docdj
{
    /** Les decks et leur chargement en arrière-plan.

        Il y a 4 emplacements (kMaxDecks) ; 2 sont utilisés pour l'instant (kDefaultActiveDecks).
        À utiliser depuis le thread de l'interface.
    */
    class DeckManager
    {
    public:
        explicit DeckManager (TrackLoadingService::Dispatcher dispatcher = {});
        ~DeckManager();

        static constexpr int getNumActiveDecks() noexcept { return kDefaultActiveDecks; }

        Deck& getDeck (int index) noexcept;

        juce::AudioFormatManager& getFormats() noexcept { return loader.getFormats(); }

        /** Dossier ouvert la dernière fois par « Charger… » (pendant cette session). */
        const juce::File& getLastBrowseFolder() const noexcept { return lastBrowseFolder; }
        void setLastBrowseFolder (const juce::File& folder) { lastBrowseFolder = folder; }

    private:
        TrackLoadingService loader;                           // détruit en dernier
        std::array<std::unique_ptr<Deck>, kMaxDecks> decks;   // détruits avant le service
        juce::File lastBrowseFolder;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DeckManager)
    };
}
