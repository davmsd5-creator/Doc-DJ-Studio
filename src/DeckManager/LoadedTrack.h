// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include "DeckManager/Waveform.h"

namespace docdj
{
    /** Ce qu'on sait d'un morceau chargé. */
    struct TrackInfo
    {
        juce::File file;
        juce::String title;             // nom du fichier sans l'extension (les tags arrivent à l'étape 12)
        juce::String artist, album, genre;   // tags du fichier (bibliothèque, étape 12)
        juce::String key;                   // tonalité (analyse, étape 13), ex. « 8A · Am »
        juce::String formatLabel;       // MP3, WAV, FLAC... (l'extension en majuscules)
        double sampleRate = 0.0;        // fréquence du fichier, en Hz
        int sourceChannels = 0;         // canaux du fichier : 1 = mono, 2 = stéréo
        int bitsPerSample = 0;          // seulement pour les formats sans perte, sinon 0
        juce::int64 lengthInSamples = 0;

        double getDurationSeconds() const noexcept
        {
            return sampleRate > 0.0 ? (double) lengthInSamples / sampleRate : 0.0;
        }
    };

    /** Morceau décodé en entier en mémoire, prêt pour le deck.

        Il ne change plus une fois chargé : plusieurs threads peuvent donc le lire
        en même temps sans verrou (le thread audio le lira à l'étape 5).
    */
    struct LoadedTrack
    {
        TrackInfo info;
        juce::AudioBuffer<float> audio;   // toujours stéréo, à la fréquence du fichier
        WaveformData waveform;            // calculée au chargement
    };

    /** Ligne d'infos : « 3:45 · MP3 · 44,1 kHz · stéréo », avec « · 16 bits » pour les formats sans perte. */
    juce::String describeTrack (const TrackInfo& info);
}
