// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <juce_audio_formats/juce_audio_formats.h>

#include <functional>
#include <memory>

#include "DeckManager/LoadedTrack.h"

namespace docdj
{
    /** Résultat d'un décodage. */
    struct DecodeResult
    {
        enum class Status
        {
            loaded,
            cancelled,
            fileNotFound,
            unsupportedFormat,
            readError,
            tooLong,
            outOfMemory,
        };

        Status status = Status::readError;
        std::shared_ptr<const LoadedTrack> track;   // seulement si le morceau est chargé
        juce::String errorMessage;                   // en français, pour l'utilisateur

        bool succeeded() const noexcept { return status == Status::loaded; }
    };

    /** Taille maximale d'un morceau décodé en mémoire : 512 Mo, soit environ 25 min à 44,1 kHz. */
    inline constexpr juce::int64 maxDecodedBytes = juce::int64 (512) * 1024 * 1024;

    /** Reçoit l'avancement (de 0 à 1). Renvoie false pour annuler le décodage. */
    using DecodeProgress = std::function<bool (float progress)>;

    /** Décode tout le fichier en mémoire, en stéréo à virgule flottante : un fichier mono
        est copié sur les deux canaux, un fichier à plus de 2 canaux garde les canaux 1 et 2.

        C'est long : à appeler depuis un thread de chargement, jamais depuis le thread
        audio ni depuis celui de l'interface. */
    DecodeResult decodeTrack (juce::AudioFormatManager& formats,
                              const juce::File& file,
                              const DecodeProgress& progress = {},
                              juce::int64 maximumBytes = maxDecodedBytes);

    /** Le fichier a-t-il une extension que l'on sait lire ? (pour le glisser-déposer) */
    bool canLoadFile (const juce::AudioFormatManager& formats, const juce::File& file);

    /** Formats lisibles ici, pour l'affichage : « MP3, WAV, AIFF, FLAC, OGG, OPUS » (+ M4A sur Mac). */
    juce::String describeSupportedFormats (const juce::AudioFormatManager& formats);
}
