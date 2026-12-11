// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <functional>

#include <juce_audio_basics/juce_audio_basics.h>

namespace docdj
{
    /** Kick et charleston (hi-hat) tirés du stem de batterie, hors du temps réel.

        Méthode : factorisation en matrices non négatives (NMF, divergence de Kullback-Leibler) du
        spectre de la batterie, avec 12 composantes contraintes par bandes : 4 pour le kick (sous
        1,5 kHz), 4 pour le charleston (au-dessus de 4 kHz), 4 pour le reste (caisse claire, toms…).
        Chaque partie est ensuite tirée du spectre par un masque doux.

        Mesuré sur une batterie connue (docs/STEMS.md) : le kick sort très proprement ; le charleston
        reste mêlé au souffle aigu de la caisse claire (c'est une limite de la méthode). */
    class DrumSplitter
    {
    public:
        static constexpr int fftSize = 2048, hop = 512, componentsPerPart = 4, iterations = 60;

        /** drums : stéréo. Remplit kick et hihat (stéréo, même longueur).
            keepGoing renvoie false pour annuler (la fonction renvoie alors false). */
        static bool split (const juce::AudioBuffer<float>& drums, double sampleRate,
                           juce::AudioBuffer<float>& kick, juce::AudioBuffer<float>& hihat,
                           const std::function<bool()>& keepGoing = {});
    };
}
