// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

namespace docdj
{
    /** Le moteur est dimensionné pour 4 decks dès le départ (voir docs/ARCHITECTURE.md). */
    inline constexpr int kMaxDecks = 4;

    /** Nombre de decks affichés au démarrage. */
    inline constexpr int kDefaultActiveDecks = 2;

    /** Taille minimale souhaitée de la fenêtre principale (réduite si l'écran est plus petit). */
    inline constexpr int kMinWindowWidth  = 1280;
    inline constexpr int kMinWindowHeight = 720;

    /** Taille d'ouverture par défaut de la fenêtre principale. */
    inline constexpr int kDefaultWindowWidth  = 1440;
    inline constexpr int kDefaultWindowHeight = 900;

    static_assert (kDefaultActiveDecks >= 1 && kDefaultActiveDecks <= kMaxDecks);
}
