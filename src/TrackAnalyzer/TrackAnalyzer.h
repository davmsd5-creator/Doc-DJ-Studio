// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <functional>
#include <vector>

#include <juce_audio_basics/juce_audio_basics.h>

namespace docdj
{
    /** Résultat de l'analyse d'un morceau (étape 13). */
    struct AnalysisResult
    {
        bool valid = false;
        double bpm = 0.0;          // 0 : pas de tempo net (morceau sans rythme)
        double firstBeat = 0.0;    // position d'un temps de la grille, en secondes (le premier après 0)
        int keyIndex = -1;         // 0 à 11 : Do à Si majeur ; 12 à 23 : Do à Si mineur ; -1 : inconnue
        juce::String key;          // « 8A · Am »
    };

    /** Analyse d'un morceau, hors du thread audio (plusieurs secondes de calcul pour un morceau entier).
        - Tempo : flux spectral, autocorrélation, puis recherche fine au 0,01 BPM (un tempo constant,
          comme en musique de danse) ; arrondi au BPM entier quand il en est à moins de 0,03.
        - Grille : la phase où les attaques tombent le plus souvent.
        - Tonalité : chromagramme et profils de Krumhansl, en notation Camelot.
        shouldContinue permet d'annuler (renvoie false : analyse abandonnée). */
    AnalysisResult analyzeTrack (const juce::AudioBuffer<float>& audio, double sampleRate,
                                 const std::function<bool()>& shouldContinue = {});

    namespace analysis
    {
        /** Signal mono ramené vers 11 025 Hz (facteur entier). */
        std::vector<float> downmix (const juce::AudioBuffer<float>& audio, double sampleRate, double& newRate);

        /** Enveloppe des attaques (flux spectral, toutes les fréquences ou les graves seuls), ≈ 100 valeurs/s. */
        std::vector<float> onsetEnvelope (const std::vector<float>& mono, double rate, double& frameRate, bool lowOnly);

        double estimateTempo (const std::vector<float>& onsets, double frameRate);
        double findFirstBeat (const std::vector<float>& onsets, double frameRate, double bpm);
        int detectKey (const std::vector<float>& mono, double rate);

        /** « 8A · Am » pour un indice de tonalité (0-11 majeur, 12-23 mineur). */
        juce::String keyName (int keyIndex);
    }
}
