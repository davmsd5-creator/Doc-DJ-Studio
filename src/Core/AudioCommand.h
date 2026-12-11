// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <cstdint>

namespace docdj
{
    struct LoadedTrack;

    /** Commande envoyée par l'interface (ou le MIDI) au thread audio.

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

            setBeatgrid,          // value : BPM d'origine (0 = inconnu), value2 : 1er temps (échantillons)
            anchorBeatgrid,       // pose un temps de la grille à la position actuelle
            hotCue,               // number : n° du hot cue ; value : 1 = enfoncé (pose ou saute)
            deleteHotCue,         // number : n° du hot cue
            setHotCueAt,          // number : n° ; value : position (échantillons du morceau)
            loopIn,
            loopOut,
            autoLoop,             // value : longueur en temps (0 : coupe la boucle)
            exitLoop,             // sort de la boucle (ou la relance si elle est coupée)
            resizeLoop,           // value : facteur (0,5 ou 2)
            beatJump,             // value : temps (négatif : en arrière)
            nudgePhase,           // value : temps à rattraper (en douceur)

            clockAlignBeat,       // horloge Master : un temps tombe maintenant (TAP)
            clockShiftPhase,      // horloge Master : décale la phase de value temps

            triggerSample,        // deck : emplacement du sampler ; value : 1 = jouer, 0 = arrêter
            loadSample,           // deck : emplacement ; track : SampleSound (ou nullptr) ; number : numéro de remise
            setStems,             // stems : stems du deck (ou nullptr) ; number : numéro de remise
        };

        Type type = Type::setTestToneEnabled;
        std::uint8_t deck = 0;
        double value = 0.0;
        double value2 = 0.0;
        const void* track = nullptr;   // LoadedTrack, SampleSound ou StemSet selon la commande
        std::uint64_t number = 0;

        static constexpr AudioCommand testTone (bool enabled) noexcept
        {
            return { Type::setTestToneEnabled, 0, enabled ? 1.0 : 0.0, 0.0, nullptr, 0 };
        }

        static constexpr AudioCommand load (int deckIndex, const LoadedTrack* newTrack, std::uint64_t handOverNumber) noexcept
        {
            return { Type::loadTrack, (std::uint8_t) deckIndex, 0.0, 0.0, newTrack, handOverNumber };
        }

        static constexpr AudioCommand forDeck (Type type, int deckIndex, double value = 0.0,
                                               double value2 = 0.0, std::uint64_t number = 0) noexcept
        {
            return { type, (std::uint8_t) deckIndex, value, value2, nullptr, number };
        }
    };
}
