// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <array>
#include <atomic>

namespace docdj
{
    /** Réglages continus d'un deck, écrits par l'interface ou le MIDI et lus par le thread
        audio : des valeurs atomiques, sans verrou (les événements passent par AudioCommand). */
    struct DeckControls
    {
        static constexpr int numStems = 4;   // Vocals, Melody, Bass, Drums

        std::atomic<float> pitch { 0.0f };        // fader de pitch, de -1 (haut) à +1 (bas, plus rapide)
        std::atomic<float> pitchRange { 8.0f };   // plage du fader, en %
        std::atomic<float> bend { 0.0f };         // pitch bend tenu (boutons), de -1 à +1 : ±4 %
        std::atomic<bool> keyLock { false };
        std::atomic<bool> sync { false };
        std::atomic<bool> quantize { true };      // hot cues et boucles calés sur les temps
        std::atomic<bool> jogTouched { false };   // main posée sur le jog : scratch
        std::atomic<double> jogTurns { 0.0 };     // tours de jog en attente (le thread audio les vide)

        std::array<std::atomic<float>, numStems> stemLevel { 1.0f, 1.0f, 1.0f, 1.0f };   // 0 à 1
        std::array<std::atomic<bool>, numStems> stemMute {};
        std::array<std::atomic<bool>, numStems> stemSolo {};
        std::atomic<bool> kickMute { false };     // parties de la batterie (pads KICK et HI-HAT)
        std::atomic<bool> hihatMute { false };

        /** Ajoute des tours de jog (interface ou MIDI, plusieurs écrivains possibles). */
        void addJogTurns (double turns) noexcept
        {
            auto current = jogTurns.load (std::memory_order_relaxed);
            while (! jogTurns.compare_exchange_weak (current, current + turns, std::memory_order_relaxed))
            {
            }
        }
    };
}
