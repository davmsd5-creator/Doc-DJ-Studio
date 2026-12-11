// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <atomic>

namespace docdj
{
    /** D'où vient le tempo de référence : horloge interne, Deck A, Deck B ou BPM du DJ précédent. */
    enum class ClockSource : int { internal = 0, deckA = 1, deckB = 2, external = 3 };

    /** État d'un SYNC de deck, pour l'affichage. */
    enum class SyncStatus : int { off = 0, locked, master, noBpm, noMaster, outOfRange };

    /** Réglages de l'horloge, écrits par l'interface ou le MIDI. */
    struct ClockParameters
    {
        std::atomic<int> source { (int) ClockSource::deckA };
        std::atomic<double> internalBpm { 120.0 };
        std::atomic<double> externalBpm { 120.0 };   // BPM du DJ précédent, saisi ou tapé
    };

    /** Ce que l'horloge publie pour l'affichage (flash des temps). */
    struct ClockFeedback
    {
        std::atomic<double> bpm { 0.0 };
        std::atomic<double> beats { 0.0 };
        std::atomic<bool> valid { false };
    };

    /** Ce que l'horloge sait d'un deck au début du bloc. */
    struct DeckClockInfo
    {
        double bpm = 0.0;      // tempo actuel (BPM d'origine × vitesse), 0 si inconnu
        double beats = 0.0;    // temps comptés depuis le 1er temps de la grille
        bool playing = false;
    };

    /** L'horloge Master, dans le thread audio (aucune allocation, aucun verrou).

        Internal et External : un compteur de temps qui tourne au BPM choisi. Le BPM saisi donne
        le tempo, jamais la phase : la phase se cale avec alignBeat() (TAP) et shiftPhase().
        Deck A ou B : tempo et phase du deck. Quand ce deck s'arrête, l'horloge continue
        sur sa lancée (même tempo, même phase), comme un volant d'inertie.
    */
    class MasterClock
    {
    public:
        void prepare (double sampleRate) noexcept { rate = sampleRate > 0.0 ? sampleRate : 48000.0; }

        /** Début du bloc : calcule le tempo et la phase de référence. */
        void update (ClockSource source, double manualBpm, const DeckClockInfo& deckA, const DeckClockInfo& deckB) noexcept;

        /** Fin du bloc : le compteur avance de numSamples. */
        void advance (int numSamples) noexcept;

        /** Un temps tombe maintenant (la phase est arrondie au temps le plus proche). */
        void alignBeat() noexcept;
        void shiftPhase (double beats) noexcept { freeBeats += beats; }

        double getBpm() const noexcept   { return bpm; }
        double getBeats() const noexcept { return beats; }
        bool isValid() const noexcept    { return bpm > 0.0; }

    private:
        double rate = 48000.0;
        double bpm = 0.0, beats = 0.0;
        double freeBeats = 0.0;   // compteur libre (internal, external, deck arrêté)
    };
}
