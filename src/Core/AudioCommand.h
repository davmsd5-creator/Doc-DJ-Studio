// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <cstdint>

namespace docdj
{
    /** Commande envoyée par l'interface au thread audio.

        C'est une simple donnée, copiée telle quelle dans la file sans verrou.
        Les commandes des decks (charger, lecture, cue, pitch...) s'ajouteront
        ici aux étapes suivantes.
    */
    struct AudioCommand
    {
        enum class Type : std::uint8_t
        {
            setTestToneEnabled,   // value : 1 = marche, 0 = arrêt
        };

        Type type = Type::setTestToneEnabled;
        float value = 0.0f;

        static constexpr AudioCommand testTone (bool enabled) noexcept
        {
            return { Type::setTestToneEnabled, enabled ? 1.0f : 0.0f };
        }
    };
}
