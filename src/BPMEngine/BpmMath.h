// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <array>
#include <cmath>

namespace docdj
{
    /** Calculs de tempo (voir docs/ARCHITECTURE.md, « Manual BPM / External Master Clock »).
        Petites fonctions pures, testées une à une. */
    namespace bpm
    {
        inline constexpr double minBpm = 40.0;
        inline constexpr double maxBpm = 300.0;

        /** Plages de pitch proposées, en %. */
        inline constexpr std::array<double, 6> pitchRanges { 6.0, 8.0, 10.0, 16.0, 25.0, 50.0 };

        /** Pitch Ratio = Target BPM ÷ Native BPM (1 si un des deux est inconnu). */
        inline double pitchRatio (double targetBpm, double nativeBpm) noexcept
        {
            return (targetBpm > 0.0 && nativeBpm > 0.0) ? targetBpm / nativeBpm : 1.0;
        }

        /** Pitch (%) = (Pitch Ratio − 1) × 100. */
        inline double pitchPercent (double ratio) noexcept { return (ratio - 1.0) * 100.0; }
        inline double ratioFromPercent (double percent) noexcept { return 1.0 + percent / 100.0; }

        /** Décalage de tonalité sans Key Lock, en demi-tons : 12 × log2(ratio). */
        inline double semitoneShift (double ratio) noexcept { return ratio > 0.0 ? 12.0 * std::log2 (ratio) : 0.0; }

        /** Arrondi à 0,01 BPM, borné entre minBpm et maxBpm (0 reste 0 : tempo inconnu). */
        double clean (double value) noexcept;

        /** Résultat d'une demande de synchronisation. multiplier : 1, ou 2 / 0,5 quand le morceau
            se cale en demi ou double tempo (×2 / ×½) pour rester dans la plage. */
        struct SyncTarget
        {
            bool possible = false;
            double ratio = 1.0;
            double multiplier = 1.0;   // tempo du deck = tempo Master × multiplier
        };

        /** Trouve le ratio qui amène nativeBpm sur masterBpm dans la plage de pitch (±rangePercent).
            Essaie d'abord le tempo exact, puis ×½ et ×2. Hors plage : possible = false, le deck ne bouge pas. */
        SyncTarget findSyncTarget (double masterBpm, double nativeBpm, double rangePercent) noexcept;

        /** Ramène une différence de phase (en temps) entre -0,5 et +0,5. */
        inline double wrapPhase (double beats) noexcept { return beats - std::floor (beats + 0.5); }
    }

    /** TAP tempo : la moyenne des derniers intervalles entre les tapes.
        Une pause de plus de 2 s recommence le comptage ; un écart aberrant (plus de 30 %
        de la moyenne) aussi. Thread de l'interface uniquement. */
    class TapTempo
    {
    public:
        static constexpr int maxIntervals = 8;
        static constexpr double resetAfterSeconds = 2.0;

        /** Une tape, à l'instant donné (en secondes). Renvoie le BPM, ou 0 s'il en faut encore. */
        double tap (double timeSeconds) noexcept;
        double getBpm() const noexcept { return currentBpm; }
        int getTapCount() const noexcept { return taps; }
        void reset() noexcept;

    private:
        std::array<double, maxIntervals> intervals {};
        int numIntervals = 0, next = 0, taps = 0;
        double lastTap = -1.0, currentBpm = 0.0;
    };
}
