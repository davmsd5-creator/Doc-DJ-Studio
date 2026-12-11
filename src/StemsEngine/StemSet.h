// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <array>

#include <juce_audio_basics/juce_audio_basics.h>

namespace docdj
{
    /** Les 4 stems d'un morceau, en mémoire, stéréo, à la fréquence et à la longueur du morceau.
        Melody = original − (Vocals + Bass + Drums) : la somme des 4 redonne exactement le morceau.
        Ne change plus une fois créé : le thread audio le lit sans verrou. */
    struct StemSet
    {
        enum Stem { vocals = 0, melody = 1, bass = 2, drums = 3, count = 4 };

        std::array<juce::AudioBuffer<float>, count> audio;

        static const char* getName (int stem) noexcept
        {
            static const char* names[] = { "VOCALS", "MELODY", "BASS", "DRUMS" };
            return names[juce::jlimit (0, count - 1, stem)];
        }
    };
}
