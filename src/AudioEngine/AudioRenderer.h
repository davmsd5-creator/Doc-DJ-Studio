// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <array>
#include <atomic>

#include "AudioEngine/TestToneGenerator.h"
#include "Core/AudioCommand.h"
#include "Core/Constants.h"
#include "Core/SpscQueue.h"
#include "DeckEngine/DeckPlayer.h"
#include "Mixer/Mixer.h"

namespace docdj
{
    /** Ce que le thread audio publie sur un deck, pour l'affichage. */
    struct DeckFeedback
    {
        std::atomic<double> position { 0.0 };          // en échantillons du morceau
        std::atomic<double> cuePoint { 0.0 };
        std::atomic<bool> playing { false };
        std::atomic<std::uint64_t> trackNumber { 0 };   // numéro de remise du morceau en cours
    };

    /** Le travail du thread audio, bloc après bloc.

        Il ne dépend pas de la carte son : les tests l'appellent directement
        pour produire de l'audio hors ligne et le vérifier échantillon par
        échantillon.

        Qui appelle quoi :
        - post() : l'interface uniquement (un seul écrivain) ;
        - prepare() : avant la lecture, quand le thread audio ne tourne pas (il alloue) ;
        - render() : le thread audio uniquement. Pas d'allocation, pas de
          verrou, pas d'accès disque, pas de journal.
    */
    class AudioRenderer
    {
    public:
        static constexpr std::size_t commandQueueSize = 256;

        /** Canaux de la sortie Master (1 et 2) ; casque sur les canaux 3 et 4 quand la carte
            son (ou le contrôleur, comme le DDJ-FLX10) en a au moins 4. */
        static constexpr int masterChannels = 2;
        static constexpr int maxOutputChannels = 4;

        /** Les blocs plus longs sont traités en plusieurs morceaux de cette taille. */
        static constexpr int maxInternalBlockSize = 512;

        AudioRenderer();

        /** Interface : envoie une commande au thread audio.
            Renvoie false si la file est pleine (la commande n'est pas envoyée). */
        bool post (const AudioCommand& command) noexcept;

        /** Avant la lecture, quand le thread audio ne tourne pas. Chaque (re)démarrage
            de la sortie coupe le son de test ; les decks gardent leur morceau et leur lecture. */
        void prepare (double sampleRate);

        /** Nombre de (re)démarrages de la sortie. L'interface s'en sert pour savoir
            que le son de test a été coupé par un changement de sortie ou de réglage. */
        std::uint32_t getRestartCount() const noexcept { return restartCount.load (std::memory_order_acquire); }

        /** Thread audio : applique les commandes reçues, puis remplit les sorties.
            Tous les canaux sont remis à zéro ; les decks passent par le mixer vers la sortie
            Master, le son de test y est ajouté. */
        void render (float* const* outputs, int numChannels, int numSamples) noexcept;

        /** Lisible depuis l'interface : le son de test s'entend-il en ce moment ? */
        bool isTestToneAudible() const noexcept { return testToneAudible.load (std::memory_order_relaxed); }

        /** Dernier numéro de remise de morceau appliqué par le thread audio : tout morceau
            remplacé avant ce numéro n'est plus lu et peut être libéré. */
        std::uint64_t getAppliedTrackNumber() const noexcept { return appliedTrackNumber.load (std::memory_order_acquire); }

        const DeckFeedback& getDeckFeedback (int deck) const noexcept { return feedback[(size_t) deck]; }

        /** Réglages du mixer (écrits par l'interface) et niveaux (lus par les vu-mètres). */
        MixerParameters& getMixerParameters() noexcept     { return mixer.getParameters(); }
        const MixerMeters& getMixerMeters() const noexcept { return mixer.getMeters(); }

    private:
        void handle (const AudioCommand& command) noexcept;
        void publishFeedback() noexcept;

        SpscQueue<AudioCommand, commandQueueSize> commands;
        TestToneGenerator testTone;
        std::array<DeckPlayer, kMaxDecks> decks;
        std::array<DeckFeedback, kMaxDecks> feedback;
        std::array<std::uint64_t, kMaxDecks> deckTrackNumbers {};
        juce::AudioBuffer<float> deckBuffers;   // 2 canaux par deck
        juce::AudioBuffer<float> masterBuffer;  // sortie du mixer
        juce::AudioBuffer<float> phonesBuffer;  // casque
        Mixer mixer;

        std::atomic<bool> testToneAudible { false };
        std::atomic<std::uint32_t> restartCount { 0 };
        std::atomic<std::uint64_t> appliedTrackNumber { 0 };
    };
}
