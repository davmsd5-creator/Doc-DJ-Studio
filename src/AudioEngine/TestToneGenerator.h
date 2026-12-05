// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

namespace docdj
{
    /** Son de test : un « la » (440 Hz) à −18 dBFS.

        Il sert à vérifier que le moteur audio arrive bien jusqu'aux
        haut-parleurs. Il démarre et s'arrête par un fondu de 10 ms, pour ne
        jamais faire de « clic ».

        Temps réel : addTo() n'alloue rien et ne prend aucun verrou.
    */
    class TestToneGenerator
    {
    public:
        static constexpr double frequencyHz   = 440.0;
        static constexpr float  levelDecibels = -18.0f;
        static constexpr double fadeSeconds   = 0.010;

        /** Amplitude crête du son (−18 dBFS, soit environ 0,126). */
        static float peakLevel() noexcept { return juce::Decibels::decibelsToGain (levelDecibels); }

        /** Avant la lecture, quand le thread audio ne tourne pas.
            Le son est coupé : une sortie qui démarre ou redémarre commence toujours en silence. */
        void prepare (double sampleRate) noexcept;

        /** Thread audio : démarre ou arrête le son, avec un fondu. */
        void setEnabled (bool shouldBeEnabled) noexcept;

        bool isEnabled() const noexcept { return enabled; }

        /** Vrai tant que le son s'entend, fondu de fin compris. */
        bool isAudible() const noexcept;

        /** Thread audio : ajoute le son aux canaux donnés (sans les effacer). */
        void addTo (float* const* channels, int numChannels, int numSamples) noexcept;

    private:
        double phase = 0.0;            // position dans la période, de 0 à 1
        double phaseIncrement = 0.0;
        juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> gain;
        bool enabled = false;
    };
}
