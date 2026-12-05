// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Tests du décodage des morceaux (étape 4).

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <cstring>
#include <vector>

#include "Core/Formatting.h"
#include "Core/Text.h"
#include "DeckManager/TrackDecoder.h"
#include "TestAudioFiles.h"

using docdj::DecodeResult;
using docdj::fr;

namespace
{
    /** Les formats audio, comme dans l'application. Un par test : un objet global serait
        détruit après le détecteur de fuites de JUCE, qui le signalerait à tort. */
    struct TestFormats
    {
        TestFormats() { manager.registerBasicFormats(); }
        juce::AudioFormatManager manager;
    };

    bool sameSamples (const juce::AudioBuffer<float>& a, int channelA, const juce::AudioBuffer<float>& b, int channelB)
    {
        return a.getNumSamples() == b.getNumSamples()
            && std::memcmp (a.getReadPointer (channelA), b.getReadPointer (channelB),
                            sizeof (float) * (size_t) a.getNumSamples()) == 0;
    }

    float peak (const juce::AudioBuffer<float>& audio, int channel, int from, int to)
    {
        return audio.getMagnitude (channel, from, to - from);
    }

    int risingZeroCrossings (const float* samples, int from, int to)
    {
        int count = 0;

        for (int i = from + 1; i < to; ++i)
            if (samples[i - 1] < 0.0f && samples[i] >= 0.0f)
                ++count;

        return count;
    }

    struct LosslessCase
    {
        const char* name;
        const char* extension;
        int bitsPerSample;
        bool floatingPoint;
        double sampleRate;
    };
}

//==============================================================================
TEST_CASE ("Les fichiers sans perte sont décodés à l'identique, en plusieurs morceaux", "[decks][decodage]")
{
    const auto testCase = GENERATE (LosslessCase { "WAV 16 bits",         ".wav",  16, false, 44100.0 },
                                    LosslessCase { "WAV 24 bits",         ".wav",  24, false, 48000.0 },
                                    LosslessCase { "WAV 32 bits flottant", ".wav", 32, true,  96000.0 },
                                    LosslessCase { "AIFF 16 bits",        ".aiff", 16, false, 44100.0 },
                                    LosslessCase { "FLAC 16 bits",        ".flac", 16, false, 44100.0 },
                                    LosslessCase { "FLAC 24 bits",        ".flac", 24, false, 48000.0 });
    CAPTURE (testCase.name);

    TestFormats formats;

    // 100 000 échantillons : plus d'un bloc de décodage (65 536).
    const auto original = docdj::test::makeTestSignal (2, 100000);
    const juce::TemporaryFile temporary (testCase.extension);
    const auto file = temporary.getFile();

    auto* format = formats.manager.findFormatForFileExtension (testCase.extension);
    REQUIRE (format != nullptr);
    REQUIRE (docdj::test::writeAudioFile (*format, file, original, testCase.sampleRate,
                                          testCase.bitsPerSample, testCase.floatingPoint));

    std::vector<float> progressSteps;
    const auto result = docdj::decodeTrack (formats.manager, file, [&progressSteps] (float progress)
    {
        progressSteps.push_back (progress);
        return true;
    });

    REQUIRE (result.succeeded());
    REQUIRE (result.errorMessage.isEmpty());

    const auto& track = *result.track;
    REQUIRE (juce::exactlyEqual (track.info.sampleRate, testCase.sampleRate));
    REQUIRE (track.info.lengthInSamples == 100000);
    REQUIRE (track.info.sourceChannels == 2);
    REQUIRE (track.info.bitsPerSample == testCase.bitsPerSample);
    REQUIRE (track.info.formatLabel == juce::String (testCase.extension).substring (1).toUpperCase());
    REQUIRE (track.info.title == file.getFileNameWithoutExtension());
    REQUIRE (track.info.file == file);

    REQUIRE (track.audio.getNumChannels() == 2);
    REQUIRE (sameSamples (track.audio, 0, original, 0));
    REQUIRE (sameSamples (track.audio, 1, original, 1));   // canaux gauche et droit dans le bon ordre

    // Avancement : de 0 à 1, sans jamais reculer.
    REQUIRE (progressSteps.size() >= 3);
    REQUIRE (juce::exactlyEqual (progressSteps.front(), 0.0f));
    REQUIRE (juce::exactlyEqual (progressSteps.back(), 1.0f));
    REQUIRE (std::is_sorted (progressSteps.begin(), progressSteps.end()));
}

TEST_CASE ("Un fichier mono est copié sur les deux canaux", "[decks][decodage]")
{
    TestFormats formats;
    const auto mono = docdj::test::makeTestSignal (1, 4800);
    const juce::TemporaryFile temporary (".wav");
    juce::WavAudioFormat wav;
    REQUIRE (docdj::test::writeAudioFile (wav, temporary.getFile(), mono, 48000.0, 24));

    const auto result = docdj::decodeTrack (formats.manager, temporary.getFile());

    REQUIRE (result.succeeded());
    REQUIRE (result.track->info.sourceChannels == 1);
    REQUIRE (result.track->audio.getNumChannels() == 2);
    REQUIRE (sameSamples (result.track->audio, 0, mono, 0));
    REQUIRE (sameSamples (result.track->audio, 1, mono, 0));
    REQUIRE (docdj::describeTrack (result.track->info) == fr ("0:00 · WAV · 48 kHz · mono · 24 bits"));
}

TEST_CASE ("Un MP3 est décodé : durée, niveau, note et canaux dans l'ordre", "[decks][decodage]")
{
    TestFormats formats;
    // 1 s de « la » à 440 Hz : gauche à -6 dBFS (0,5), droite à -12 dBFS (0,25). Voir tests/data/README.md.
    const juce::File mp3 (juce::String (DOCDJ_TEST_DATA_DIR) + "/sine-440hz-1s.mp3");
    REQUIRE (mp3.existsAsFile());

    const auto result = docdj::decodeTrack (formats.manager, mp3);

    REQUIRE (result.succeeded());

    const auto& track = *result.track;
    REQUIRE (juce::exactlyEqual (track.info.sampleRate, 44100.0));
    REQUIRE (track.info.sourceChannels == 2);
    REQUIRE (track.info.formatLabel == "MP3");
    REQUIRE (track.info.bitsPerSample == 0);   // pas de « bits » pour un format compressé

    // Le décodeur peut ajouter le petit silence de l'encodeur : entre 1,00 et 1,10 s.
    CAPTURE (track.info.getDurationSeconds());
    REQUIRE (track.info.getDurationSeconds() >= 0.99);
    REQUIRE (track.info.getDurationSeconds() <= 1.10);

    // Milieu du morceau, loin des bords.
    const int from = 11025, to = 33075;
    REQUIRE (peak (track.audio, 0, from, to) == Catch::Approx (0.5).margin (0.03));
    REQUIRE (peak (track.audio, 1, from, to) == Catch::Approx (0.25).margin (0.02));

    const auto cycles = risingZeroCrossings (track.audio.getReadPointer (0), from, to);
    const auto frequency = cycles / ((double) (to - from) / 44100.0);
    CAPTURE (frequency);
    REQUIRE (std::abs (frequency - 440.0) <= 3.0);
}

//==============================================================================
TEST_CASE ("Les problèmes de chargement donnent un message clair", "[decks][decodage]")
{
    TestFormats formats;
    SECTION ("Fichier introuvable")
    {
        const auto missing = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("docdj-absent.mp3");
        const auto result = docdj::decodeTrack (formats.manager, missing);

        REQUIRE (result.status == DecodeResult::Status::fileNotFound);
        REQUIRE (result.track == nullptr);
        REQUIRE (result.errorMessage == fr ("Fichier introuvable : « docdj-absent.mp3 »"));
    }

    SECTION ("Texte déguisé en MP3")
    {
        const juce::TemporaryFile temporary (".mp3");
        REQUIRE (temporary.getFile().replaceWithText ("Ceci n'est pas de la musique."));

        const auto result = docdj::decodeTrack (formats.manager, temporary.getFile());

        REQUIRE (result.status == DecodeResult::Status::unsupportedFormat);
        REQUIRE (result.errorMessage.startsWith (fr ("Format non reconnu ou fichier abîmé")));
    }

    SECTION ("Extension inconnue")
    {
        const juce::TemporaryFile temporary (".xyz");
        REQUIRE (docdj::test::writeWav (temporary.getFile(), 0.1));

        REQUIRE (docdj::decodeTrack (formats.manager, temporary.getFile()).status == DecodeResult::Status::unsupportedFormat);
    }

    SECTION ("Fichier sans aucun son")
    {
        const juce::TemporaryFile temporary (".wav");
        juce::WavAudioFormat wav;
        REQUIRE (docdj::test::writeAudioFile (wav, temporary.getFile(), juce::AudioBuffer<float> (2, 0), 44100.0, 16));

        const auto result = docdj::decodeTrack (formats.manager, temporary.getFile());

        REQUIRE (result.status == DecodeResult::Status::readError);
        REQUIRE (result.errorMessage.startsWith (fr ("Ce fichier ne contient pas de son lisible")));
    }

    SECTION ("Morceau trop long pour la mémoire permise")
    {
        const juce::TemporaryFile temporary (".wav");
        REQUIRE (docdj::test::writeWav (temporary.getFile(), 0.5));

        // Limite de test : 1000 octets seulement.
        const auto result = docdj::decodeTrack (formats.manager, temporary.getFile(), {}, 1000);

        REQUIRE (result.status == DecodeResult::Status::tooLong);
        REQUIRE (result.track == nullptr);
        REQUIRE (result.errorMessage.startsWith (fr ("Morceau trop long (0:01)")));
        REQUIRE (result.errorMessage.endsWith (fr ("0 min à 44,1 kHz.")));
    }
}

TEST_CASE ("La limite normale accepte environ 25 minutes à 44,1 kHz", "[decks][decodage]")
{
    const auto minutesAt44k = (double) docdj::maxDecodedBytes / (2.0 * sizeof (float) * 44100.0 * 60.0);
    REQUIRE (minutesAt44k == Catch::Approx (25.36).margin (0.01));
}

TEST_CASE ("Un décodage peut être annulé", "[decks][decodage]")
{
    TestFormats formats;
    const juce::TemporaryFile temporary (".wav");
    REQUIRE (docdj::test::writeWav (temporary.getFile(), 5.0));

    int calls = 0;
    const auto result = docdj::decodeTrack (formats.manager, temporary.getFile(), [&calls] (float)
    {
        return ++calls < 2;   // on annule au deuxième bloc
    });

    REQUIRE (result.status == DecodeResult::Status::cancelled);
    REQUIRE (result.track == nullptr);
    REQUIRE (calls == 2);
}

//==============================================================================
TEST_CASE ("Les infos d'un morceau s'affichent en français", "[decks][affichage]")
{
    REQUIRE (docdj::formatDuration (0.0) == "0:00");
    REQUIRE (docdj::formatDuration (59.4) == "0:59");
    REQUIRE (docdj::formatDuration (59.6) == "1:00");
    REQUIRE (docdj::formatDuration (225.0) == "3:45");
    REQUIRE (docdj::formatDuration (3723.0) == "1:02:03");

    docdj::TrackInfo info;
    info.formatLabel = "MP3";
    info.sampleRate = 44100.0;
    info.sourceChannels = 2;
    info.lengthInSamples = 225 * 44100;

    REQUIRE (docdj::describeTrack (info) == fr ("3:45 · MP3 · 44,1 kHz · stéréo"));

    info.formatLabel = "FLAC";
    info.bitsPerSample = 24;
    info.sampleRate = 96000.0;
    info.lengthInSamples = 225 * 96000;
    REQUIRE (docdj::describeTrack (info) == fr ("3:45 · FLAC · 96 kHz · stéréo · 24 bits"));

    info.sourceChannels = 6;
    REQUIRE (docdj::describeTrack (info).contains (fr ("6 canaux (1 et 2 utilisés)")));
}

TEST_CASE ("Les formats lisibles dépendent du système", "[decks][formats]")
{
    TestFormats formats;
    const auto supported = docdj::describeSupportedFormats (formats.manager);
    CAPTURE (supported);

    for (const auto* name : { "MP3", "WAV", "AIFF", "FLAC", "OGG" })
        REQUIRE (supported.contains (name));

   #if JUCE_MAC
    REQUIRE (supported.contains ("M4A"));         // grâce à CoreAudio
   #else
    REQUIRE_FALSE (supported.contains ("M4A"));   // pas encore sur Windows
   #endif

    REQUIRE (docdj::canLoadFile (formats.manager, juce::File::getCurrentWorkingDirectory().getChildFile ("Morceau.mp3")));
    REQUIRE (docdj::canLoadFile (formats.manager, juce::File::getCurrentWorkingDirectory().getChildFile ("Morceau.FLAC")));
    REQUIRE_FALSE (docdj::canLoadFile (formats.manager, juce::File::getCurrentWorkingDirectory().getChildFile ("Notes.txt")));
    REQUIRE_FALSE (docdj::canLoadFile (formats.manager, juce::File::getCurrentWorkingDirectory().getChildFile ("Sans extension")));
}
