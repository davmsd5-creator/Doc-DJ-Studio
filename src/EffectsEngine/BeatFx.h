// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <array>
#include <atomic>
#include <vector>

#include <juce_audio_basics/juce_audio_basics.h>

namespace docdj
{
    /** Réglages d'une unité d'effets, écrits par l'interface ou le MIDI. */
    struct FxParameters
    {
        enum Type { echo = 0, reverb, flanger, phaser, roll, crush, numTypes };

        std::atomic<int> type { echo };
        std::atomic<bool> on { false };
        std::atomic<float> depth { 0.5f };   // dosage, de 0 à 1
        std::atomic<float> beats { 0.5f };   // durée en temps : 1/8 à 8
        std::atomic<int> deck { 0 };         // voie traitée : 0 = Deck A, 1 = Deck B
        /** Source dans le deck : tout le deck, la voix seule ou l'instrumental seul (avec les stems). */
        enum Source { ensemble = 0, vocal, instrumental, numSources };
        std::atomic<int> source { ensemble };

        /** Nom court, pour les petits boutons. */
        static const char* getShortName (int type) noexcept
        {
            static const char* names[] = { "ECHO", "VERB", "FLNG", "PHSR", "ROLL", "CRSH" };
            return names[juce::jlimit (0, numTypes - 1, type)];
        }

        static const char* getSourceName (int source) noexcept
        {
            static const char* names[] = { "ENSEMBLE", "VOCAL", "INSTRU" };
            return names[juce::jlimit (0, numSources - 1, source)];
        }

        static const char* getName (int type) noexcept
        {
            static const char* names[] = { "ECHO", "REVERB", "FLANGER", "PHASER", "ROLL", "CRUSH" };
            return names[juce::jlimit (0, numTypes - 1, type)];
        }
    };

    /** Une unité d'effets « beat FX », dans le thread audio : écho, réverbération, flanger, phaser,
        roll (répétition d'un bout de temps) et crush, calés sur le BPM du deck.
        Un effet coupé laisse finir sa traîne (écho, réverbération) : pas de coupure sèche.
        prepare() alloue ; process() n'alloue rien et ne prend aucun verrou. */
    class BeatFx
    {
    public:
        void prepare (double sampleRate);
        void process (float* left, float* right, int numSamples, const FxParameters& parameters, double bpm) noexcept;
        void reset() noexcept;

        /** L'effet s'entend-il encore (allumé, ou traîne en cours) ? */
        bool isActive() const noexcept { return wet > 1.0e-4f || inputGain > 1.0e-4f || tailSamples > 0; }

    private:
        /** Niveau de la traîne après l'arrêt : 0,6, puis fondu sur la dernière demi-seconde. */
        float tailLevel() const noexcept
        {
            return 0.6f * (1.0f - inputGain) * juce::jmin (1.0f, (float) tailSamples / (0.5f * (float) rate));
        }

        void processEcho (float* l, float* r, int n, double beatsSeconds, float depth) noexcept;
        void processReverb (float* l, float* r, int n, double beatsSeconds) noexcept;
        void processFlanger (float* l, float* r, int n, double beatsSeconds) noexcept;
        void processPhaser (float* l, float* r, int n, double beatsSeconds) noexcept;
        void processRoll (float* l, float* r, int n, double beatsSeconds, bool on) noexcept;
        void processCrush (float* l, float* r, int n, float depth) noexcept;

        double rate = 48000.0;
        int currentType = -1;
        float wet = 0.0f, inputGain = 0.0f;
        int tailSamples = 0;

        // Écho et roll : lignes à retard (10 s)
        std::array<std::vector<float>, 2> delay;
        int writeIndex = 0;
        std::array<float, 2> echoDamp {};

        juce::Reverb reverb;
        std::array<std::vector<float>, 2> dryCopy;

        // Flanger et phaser
        std::array<std::vector<float>, 2> shortDelay;
        int shortIndex = 0;
        double lfoPhase = 0.0;
        std::array<std::array<float, 6>, 2> allpass {};
        std::array<float, 2> phaserFeedback {};

        // Roll
        bool rolling = false;
        int rollStart = 0, rollLength = 0, rollPosition = 0;

        // Crush
        std::array<float, 2> held {};
        int holdCounter = 0;
    };
}
