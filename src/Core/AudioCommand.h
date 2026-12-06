// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <cstdint>

namespace docdj
{
    struct LoadedTrack;

    /** Commande envoyée par l'interface au thread audio.

        C'est une simple donnée, copiée telle quelle dans la file sans verrou :
        pas de chaîne de caractères, pas de mémoire à libérer.
        Les réglages continus (volumes, EQ, pitch...) passent par des valeurs
        atomiques ; cette file sert aux événements (charger, lecture, cue...).
    */
    struct AudioCommand
    {
        enum class Type : std::uint8_t
        {
            setTestToneEnabled,   // value : 1 = marche, 0 = arrêt
            loadTrack,            // track : morceau (ou nullptr pour vider), number : numéro de remise
            playPause,            // bascule lecture / pause
            setPlaying,           // value : 1 = lecture, 0 = pause
            cueDown,              // bouton CUE enfoncé
            cueUp,                // bouton CUE relâché
            seek,                 // value : position en échantillons du morceau
        };

        Type type = Type::setTestToneEnabled;
        std::uint8_t deck = 0;
        double value = 0.0;
        const LoadedTrack* track = nullptr;
        std::uint64_t number = 0;

        static constexpr AudioCommand testTone (bool enabled) noexcept
        {
            return { Type::setTestToneEnabled, 0, enabled ? 1.0 : 0.0, nullptr, 0 };
        }

        static constexpr AudioCommand load (int deckIndex, const LoadedTrack* newTrack, std::uint64_t handOverNumber) noexcept
        {
            return { Type::loadTrack, (std::uint8_t) deckIndex, 0.0, newTrack, handOverNumber };
        }

        static constexpr AudioCommand forDeck (Type type, int deckIndex, double value = 0.0) noexcept
        {
            return { type, (std::uint8_t) deckIndex, value, nullptr, 0 };
        }
    };
}
