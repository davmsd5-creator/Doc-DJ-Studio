// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <array>
#include <atomic>

#include "Core/Constants.h"

namespace docdj
{
    /** Côté du crossfader où va une voie. */
    enum class CrossfaderAssign : int { left = 0, thru = 1, right = 2 };

    /** Courbe du crossfader : douce (mix) ou franche (scratch). */
    enum class CrossfaderCurve : int { smooth = 0, scratch = 1 };

    /** Réglages d'une voie du mixer. Écrits par l'interface (ou le MIDI), lus par le
        thread audio : ce sont des valeurs atomiques, sans verrou. */
    struct ChannelParameters
    {
        std::atomic<float> trimDb { 0.0f };    // gain d'entrée, de -12 à +12 dB
        std::atomic<float> high { 0.0f };      // EQ : de -1 (bande coupée) à +1 (+6 dB), 0 = neutre
        std::atomic<float> mid { 0.0f };
        std::atomic<float> low { 0.0f };
        std::atomic<float> filter { 0.0f };    // -1 = passe-bas au maximum, 0 = neutre, +1 = passe-haut
        std::atomic<float> fader { 1.0f };     // volume de la voie, de 0 à 1
        std::atomic<int> assign { (int) CrossfaderAssign::thru };
        std::atomic<bool> cue { false };       // préécoute au casque (étape 7)
    };

    struct MixerParameters
    {
        MixerParameters();

        std::array<ChannelParameters, kMaxDecks> channels;
        std::atomic<float> crossfader { 0.0f };   // de -1 (gauche) à +1 (droite)
        std::atomic<int> crossfaderCurve { (int) CrossfaderCurve::smooth };
        std::atomic<float> master { 1.0f };       // volume Master, de 0 à 1 (1 = 0 dB)

        // Casque (étape 7)
        std::atomic<float> cueMix { -1.0f };      // -1 = voies en CUE seulement, +1 = Master seulement
        std::atomic<float> headphones { 0.7f };   // volume casque, de 0 à 1
    };

    /** Niveaux publiés par le thread audio pour les vu-mètres (valeurs crête du dernier bloc). */
    struct MixerMeters
    {
        std::array<std::atomic<float>, kMaxDecks> channelPeak {};
        std::atomic<float> masterPeakLeft { 0.0f };
        std::atomic<float> masterPeakRight { 0.0f };
        std::atomic<bool> limiting { false };     // la protection a dû réduire le son
    };

    /** Correspondances entre les boutons et les gains : petites fonctions testées une à une. */
    namespace mixing
    {
        /** EQ isolateur : -1 coupe la bande, 0 la laisse, +1 l'augmente de 6 dB. */
        float eqGain (float knob) noexcept;

        /** Volume d'une voie : courbe carrée (la moitié du fader donne -12 dB). */
        float faderGain (float position) noexcept;

        /** Volume Master : même courbe, 1 = 0 dB. */
        float masterGain (float position) noexcept;

        /** Gains des côtés gauche et droit du crossfader pour la position x (-1 à +1).
            Douce : les deux côtés à fond au centre, puis fondu à puissance constante. */
        void crossfaderGains (float x, CrossfaderCurve curve, float& leftGain, float& rightGain) noexcept;

        /** Filtre : fréquences de coupure (Hz) et part du son filtré (0 au centre). */
        float lowPassCutoff (float knob) noexcept;    // pour knob < 0
        float highPassCutoff (float knob) noexcept;   // pour knob > 0
        float filterWet (float knob) noexcept;

        /** Protection contre la saturation : ne touche à rien sous -1 dBFS, puis arrondit
            doucement pour ne jamais dépasser 0 dBFS. */
        float softLimit (float sample) noexcept;
    }
}
