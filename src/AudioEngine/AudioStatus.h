// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <juce_core/juce_core.h>

namespace docdj
{
    /** Photo de l'état de la sortie audio, prise par l'interface. */
    struct AudioStatus
    {
        bool isOpen = false;              // un périphérique de sortie est ouvert
        bool isRunning = false;           // et il appelle bien le moteur audio
        juce::String driverName;          // CoreAudio, Windows Audio, ASIO...
        juce::String deviceName;          // Haut-parleurs MacBook Pro, DDJ-FLX10...
        double sampleRate = 0.0;          // en Hz
        int bufferSizeSamples = 0;
        int outputLatencySamples = 0;     // latence totale de sortie, tampon compris
        int xrunCount = -1;               // décrochages ; -1 si le pilote ne les compte pas
        double cpuLoad = 0.0;             // part du temps passée dans le moteur audio, de 0 à 1
        bool testToneAudible = false;
        juce::String openError;           // erreur à l'ouverture, s'il y en a eu une
    };

    /** Texte court pour la barre d'état. */
    juce::String formatAudioStatus (const AudioStatus& status);

    /** Détails pour la bulle d'aide de la barre d'état (plusieurs lignes). */
    juce::String describeAudioStatus (const AudioStatus& status);

    /** 48000 → « 48 kHz », 44100 → « 44,1 kHz ». */
    juce::String formatSampleRate (double sampleRate);

    /** Durée en millisecondes avec une décimale et une virgule : « 10,7 ms ». */
    juce::String formatMilliseconds (int samples, double sampleRate);
}
