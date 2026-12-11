// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <atomic>
#include <deque>
#include <mutex>

#include <juce_events/juce_events.h>

#include "MusicLibrary/MusicLibrary.h"

namespace docdj
{
    /** Importe des dossiers et des fichiers dans la bibliothèque, en arrière-plan :
        cherche les fichiers audio (sous-dossiers compris), lit leurs tags et les ajoute
        par paquets de 100. onFinished est appelé sur le thread de l'interface avec les
        fichiers ajoutés (pour les faire analyser). */
    class LibraryScanner final : private juce::Thread, private juce::AsyncUpdater
    {
    public:
        /** extensions : « .mp3 », « .wav »… (celles que les decks savent lire). */
        LibraryScanner (MusicLibrary& library, juce::StringArray extensions);
        ~LibraryScanner() override;

        void scan (const juce::Array<juce::File>& filesOrFolders);

        bool isScanning() const noexcept { return busy.load(); }
        int getFoundCount() const noexcept { return found.load(); }
        int getDoneCount() const noexcept { return done.load(); }

        std::function<void (const juce::Array<juce::File>& addedFiles)> onFinished;

    private:
        void run() override;
        void handleAsyncUpdate() override;
        bool isAudioFile (const juce::File& file) const;

        MusicLibrary& library;
        const juce::StringArray extensions;
        std::mutex queueLock;
        std::deque<juce::File> queue;
        juce::Array<juce::File> finishedFiles;
        std::atomic<bool> busy { false };
        std::atomic<int> found { 0 }, done { 0 };

        JUCE_DECLARE_NON_COPYABLE (LibraryScanner)
    };
}
