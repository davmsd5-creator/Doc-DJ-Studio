// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "DeckManager/TrackDecoder.h"

#include "MusicLibrary/TagReader.h"
#include "Core/Formatting.h"
#include "Core/Text.h"

#include <limits>
#include <new>

namespace docdj
{
    namespace
    {
        using Status = DecodeResult::Status;

        DecodeResult failure (Status status, const juce::String& message = {})
        {
            DecodeResult result;
            result.status = status;
            result.errorMessage = message;
            return result;
        }

        juce::String quoted (const juce::File& file)
        {
            return fr ("« ") + file.getFileName() + fr (" »");
        }

        bool isLossless (const juce::String& extension)
        {
            return juce::StringArray { "wav", "wave", "aif", "aiff", "aifc", "flac" }
                       .contains (extension, true);
        }
    }

    DecodeResult decodeTrack (juce::AudioFormatManager& formats,
                              const juce::File& file,
                              const DecodeProgress& progress,
                              juce::int64 maximumBytes)
    {
        if (! file.existsAsFile())
            return failure (Status::fileNotFound, fr ("Fichier introuvable : ") + quoted (file));

        std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));

        if (reader == nullptr)
            return failure (Status::unsupportedFormat,
                            fr ("Format non reconnu ou fichier abîmé : ") + quoted (file));

        const auto length = reader->lengthInSamples;
        const auto sampleRate = reader->sampleRate;

        if (sampleRate <= 0.0 || reader->numChannels == 0 || length <= 0)
            return failure (Status::readError, fr ("Ce fichier ne contient pas de son lisible : ") + quoted (file));

        // Toujours 2 canaux en mémoire, 4 octets par échantillon.
        const auto bytesNeeded = length * 2 * (juce::int64) sizeof (float);

        if (bytesNeeded > maximumBytes || length > std::numeric_limits<int>::max())
        {
            const auto maxMinutes = (int) ((double) maximumBytes / (2.0 * sizeof (float) * sampleRate * 60.0));
            return failure (Status::tooLong,
                            fr ("Morceau trop long (") + formatDuration ((double) length / sampleRate)
                              + fr (") : pour l'instant, un deck charge au plus ") + juce::String (maxMinutes)
                              + fr (" min à ") + formatSampleRate (sampleRate) + ".");
        }

        auto track = std::make_shared<LoadedTrack>();

        try
        {
            track->audio.setSize (2, (int) length, false, false, false);
        }
        catch (const std::bad_alloc&)
        {
            return failure (Status::outOfMemory, fr ("Mémoire insuffisante pour charger ") + quoted (file));
        }

        // Par morceaux d'environ 1,5 s : on peut annuler et montrer l'avancement.
        constexpr int chunkSize = 1 << 16;

        for (juce::int64 position = 0; position < length; position += chunkSize)
        {
            if (progress && ! progress ((float) ((double) position / (double) length)))
                return failure (Status::cancelled);

            const auto numSamples = (int) juce::jmin ((juce::int64) chunkSize, length - position);

            if (! reader->read (&track->audio, (int) position, numSamples, position, true, true))
                return failure (Status::readError, fr ("Erreur de lecture dans ") + quoted (file));
        }

        if (progress && ! progress (1.0f))
            return failure (Status::cancelled);

        const auto extension = file.getFileExtension().trimCharactersAtStart (".");

        auto& info = track->info;
        info.file = file;
        const auto tags = readTags (file);
        info.title = tags.title;
        info.artist = tags.artist;
        info.album = tags.album;
        info.genre = tags.genre;
        info.formatLabel = extension.toUpperCase();
        info.sampleRate = sampleRate;
        info.sourceChannels = (int) reader->numChannels;
        info.bitsPerSample = isLossless (extension) ? (int) reader->bitsPerSample : 0;
        info.lengthInSamples = length;

        track->waveform = computeWaveform (track->audio, sampleRate);

        DecodeResult result;
        result.status = Status::loaded;
        result.track = std::move (track);
        return result;
    }

    bool canLoadFile (const juce::AudioFormatManager& formats, const juce::File& file)
    {
        const auto extension = file.getFileExtension();
        return extension.isNotEmpty() && formats.findFormatForFileExtension (extension) != nullptr;
    }

    juce::String describeSupportedFormats (const juce::AudioFormatManager& formats)
    {
        juce::StringArray names;

        for (const auto* extension : { "mp3", "wav", "aiff", "flac", "ogg", "opus", "m4a" })
            if (formats.findFormatForFileExtension (juce::String (".") + extension) != nullptr)
                names.add (juce::String (extension).toUpperCase());

        return names.joinIntoString (", ");
    }
}
