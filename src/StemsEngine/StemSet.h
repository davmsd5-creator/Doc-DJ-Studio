// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <array>

#include <juce_audio_basics/juce_audio_basics.h>

namespace docdj
{
    /** Les stems d'un morceau, en mémoire, stéréo, à la fréquence et à la longueur du morceau.
        4 stems pour l'utilisateur : Vocals, Melody, Bass, Drums. La batterie est en plus coupée
        en 3 parties (kick, charleston, reste) quand hasDrumParts : audio[drums] est alors le reste
        de la batterie, audio[kick] et audio[hihat] le kick et le charleston.
        Melody = original − (les autres) : la somme de toutes les parties redonne le morceau.
        Ne change plus une fois créé : le thread audio le lit sans verrou. */
    struct StemSet
    {
        enum Stem { vocals = 0, melody = 1, bass = 2, drums = 3, count = 4 };
        enum Part { kick = 4, hihat = 5, numParts = 6 };
        std::array<juce::AudioBuffer<float>, numParts> audio;
        bool hasDrumParts = false;

        static const char* getName (int stem) noexcept
        {
            static const char* names[] = { "VOCALS", "MELODY", "BASS", "DRUMS", "KICK", "HI-HAT" };
            return names[juce::jlimit (0, numParts - 1, stem)];
        }
    };
}
