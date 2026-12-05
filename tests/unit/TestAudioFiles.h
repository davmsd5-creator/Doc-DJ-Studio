// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Fabrique de petits fichiers audio pour les tests.

#pragma once

#include <juce_audio_formats/juce_audio_formats.h>

namespace docdj::test
{
    /** Signal de test : des valeurs différentes sur chaque canal, entre -0,5 et 0,5, toutes
        multiples de 1/32768. Elles s'écrivent donc sans aucune perte en 16 et 24 bits. */
    inline juce::AudioBuffer<float> makeTestSignal (int numChannels, int numSamples)
    {
        juce::AudioBuffer<float> audio (numChannels, numSamples);

        for (int channel = 0; channel < numChannels; ++channel)
            for (int i = 0; i < numSamples; ++i)
            {
                const auto step = (i * (channel + 3) * 37) % 32768;   // de 0 à 32767
                audio.setSample (channel, i, (float) (step - 16384) / 32768.0f);
            }

        return audio;
    }

    /** Écrit audio dans file avec ce format. Renvoie false si l'écriture a échoué. */
    inline bool writeAudioFile (juce::AudioFormat& format,
                                const juce::File& file,
                                const juce::AudioBuffer<float>& audio,
                                double sampleRate,
                                int bitsPerSample,
                                bool floatingPoint = false)
    {
        file.deleteFile();

        auto fileStream = std::make_unique<juce::FileOutputStream> (file);

        if (! fileStream->openedOk())
            return false;

        std::unique_ptr<juce::OutputStream> stream (std::move (fileStream));

        using SampleFormat = juce::AudioFormatWriterOptions::SampleFormat;

        const auto options = juce::AudioFormatWriterOptions{}
                                 .withSampleRate (sampleRate)
                                 .withNumChannels (audio.getNumChannels())
                                 .withBitsPerSample (bitsPerSample)
                                 .withSampleFormat (floatingPoint ? SampleFormat::floatingPoint
                                                                  : SampleFormat::automatic);

        auto writer = format.createWriterFor (stream, options);

        if (writer == nullptr)
            return false;

        return writer->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples());
    }

    /** Fichier WAV 16 bits, 44,1 kHz, stéréo, de la durée demandée. */
    inline bool writeWav (const juce::File& file, double seconds, double sampleRate = 44100.0)
    {
        juce::WavAudioFormat wav;
        return writeAudioFile (wav, file, makeTestSignal (2, (int) (seconds * sampleRate)), sampleRate, 16);
    }
}
