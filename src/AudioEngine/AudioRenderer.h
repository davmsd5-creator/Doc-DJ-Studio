// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <atomic>

#include "Core/AudioCommand.h"
#include "AudioEngine/TestToneGenerator.h"
#include "Core/SpscQueue.h"

namespace docdj
{
    /** Le travail du thread audio, bloc après bloc.

        Il ne dépend pas de la carte son : les tests l'appellent directement
        pour produire de l'audio hors ligne et le vérifier échantillon par
        échantillon.

        Qui appelle quoi :
        - post() : l'interface uniquement (un seul écrivain) ;
        - prepare() : avant la lecture, quand le thread audio ne tourne pas ;
        - render() : le thread audio uniquement. Pas d'allocation, pas de
          verrou, pas d'accès disque, pas de journal.
    */
    class AudioRenderer
    {
    public:
        static constexpr std::size_t commandQueueSize = 256;

        /** Canaux de la sortie Master (1 et 2). Le casque viendra à l'étape 7. */
        static constexpr int masterChannels = 2;

        /** Interface : envoie une commande au thread audio.
            Renvoie false si la file est pleine (la commande n'est pas envoyée). */
        bool post (const AudioCommand& command) noexcept;

        /** Avant la lecture, quand le thread audio ne tourne pas. Chaque (re)démarrage
            de la sortie repart en silence : le son de test est coupé. */
        void prepare (double sampleRate) noexcept;

        /** Nombre de (re)démarrages de la sortie. L'interface s'en sert pour savoir
            que le son de test a été coupé par un changement de sortie ou de réglage. */
        std::uint32_t getRestartCount() const noexcept { return restartCount.load (std::memory_order_acquire); }

        /** Thread audio : applique les commandes reçues, puis remplit les sorties.
            Tous les canaux sont remis à zéro ; le son de test va sur la sortie Master. */
        void render (float* const* outputs, int numChannels, int numSamples) noexcept;

        /** Lisible depuis l'interface : le son de test s'entend-il en ce moment ? */
        bool isTestToneAudible() const noexcept { return testToneAudible.load (std::memory_order_relaxed); }

    private:
        void handle (const AudioCommand& command) noexcept;

        SpscQueue<AudioCommand, commandQueueSize> commands;
        TestToneGenerator testTone;
        std::atomic<bool> testToneAudible { false };
        std::atomic<std::uint32_t> restartCount { 0 };
    };
}
