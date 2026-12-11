// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

namespace docdj
{
    class AudioEngine;
    class DeckManager;
    class MusicLibrary;
    class LibraryScanner;
    class AnalysisService;
    class StemsService;
    class MidiManager;
    class AppSettings;
    class SampleLibrary;

    /** Ce que l'application donne à l'interface : moteur, decks, bibliothèque, analyse, stems, MIDI.
        Tout est créé et détruit par l'application (App/Main.cpp) ; l'interface ne fait qu'emprunter.
        Un service absent (nullptr) : la partie de l'interface qui s'en sert l'indique. */
    struct AppServices
    {
        AudioEngine* engine = nullptr;
        DeckManager* decks = nullptr;
        MusicLibrary* library = nullptr;
        LibraryScanner* scanner = nullptr;
        AnalysisService* analysis = nullptr;
        StemsService* stems = nullptr;
        MidiManager* midi = nullptr;
        AppSettings* settings = nullptr;
        SampleLibrary* samples = nullptr;   // banque de samples (pads SAMPLER)
    };
}
