// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <juce_dsp/juce_dsp.h>

#include "Mixer/MixerParameters.h"

namespace docdj
{
    /** Une voie du mixer, dans le thread audio : gain d'entrée, EQ 3 bandes et filtre.
        (Le volume et le crossfader sont appliqués par le Mixer.)

        EQ isolateur : le son est coupé en 3 bandes (graves sous 250 Hz, médiums,
        aigus au-dessus de 2,5 kHz) par des filtres Linkwitz-Riley qui se recomposent
        sans bosse ni creux ; chaque bande peut être coupée complètement.
        Filtre : passe-bas à gauche, passe-haut à droite, neutre au centre.

        prepare() alloue ; process() n'alloue rien et ne prend aucun verrou.
    */
    class ChannelStrip
    {
    public:
        static constexpr float lowMidCrossover = 250.0f;
        static constexpr float midHighCrossover = 2500.0f;

        void prepare (double sampleRate, int maximumBlockSize);
        void reset() noexcept;

        /** Traite la voie sur place (stéréo) et renvoie la crête du résultat. */
        float process (float* left, float* right, int numSamples, const ChannelParameters& parameters) noexcept;

    private:
        void updateFilter (float knob) noexcept;

        juce::dsp::LinkwitzRileyFilter<float> lowSplit, highSplit, lowAllPass;
        juce::dsp::StateVariableTPTFilter<float> lowPass, highPass;

        float trimGain = 1.0f, lowGain = 1.0f, midGain = 1.0f, highGain = 1.0f;
        float filterKnob = 0.0f;
        float wet = 0.0f;
        float knobSmoothing = 0.0f;   // lissage du bouton de filtre, par paquet de 32 échantillons
    };
}
