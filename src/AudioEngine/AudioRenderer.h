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
#include "DeckEngine/DeckControls.h"
#include "DeckEngine/DeckPlayer.h"
#include "EffectsEngine/BeatFx.h"
#include "EffectsEngine/SamplerBank.h"
#include "MasterClock/MasterClock.h"
#include "Mixer/Mixer.h"

namespace docdj
{
    /** Ce que le thread audio publie sur un deck, pour l'affichage. Positions en échantillons du morceau. */
    struct DeckFeedback
    {
        std::atomic<double> position { 0.0 };
        std::atomic<double> cuePoint { 0.0 };
        std::atomic<bool> playing { false };
        std::atomic<std::uint64_t> trackNumber { 0 };   // numéro de remise du morceau en cours

        std::atomic<double> nativeBpm { 0.0 };          // BPM d'origine (0 = inconnu)
        std::atomic<double> bpm { 0.0 };                // BPM actuel (avec pitch ou sync)
        std::atomic<double> pitchPercent { 0.0 };       // pitch réel, en %
        std::atomic<double> beats { 0.0 };              // temps depuis le 1er temps de la grille
        std::atomic<double> firstBeat { 0.0 };
        std::atomic<int> syncStatus { 0 };              // SyncStatus
        std::atomic<bool> keyLock { false };
        std::atomic<bool> scratching { false };
        std::atomic<bool> looping { false };
        std::atomic<double> loopStart { -1.0 };
        std::atomic<double> loopEnd { -1.0 };
        std::array<std::atomic<double>, DeckPlayer::numHotCues> hotCues {};
        std::atomic<bool> stemsActive { false };        // le deck joue ses stems
        std::atomic<std::uint64_t> stemsNumber { 0 };   // numéro de remise des stems en cours
    };

    /** Le travail du thread audio, bloc après bloc.

        Il ne dépend pas de la carte son : les tests l'appellent directement
        pour produire de l'audio hors ligne et le vérifier échantillon par
        échantillon.

        Qui appelle quoi :
        - post() : l'interface ou le MIDI (les écrivains passent l'un après l'autre) ;
        - prepare() : avant la lecture, quand le thread audio ne tourne pas (il alloue) ;
        - render() : le thread audio uniquement. Pas d'allocation, pas de
          verrou, pas d'accès disque, pas de journal.
    */
    class AudioRenderer
    {
    public:
        static constexpr std::size_t commandQueueSize = 1024;

        /** Canaux de la sortie Master (1 et 2) ; casque sur les canaux 3 et 4 quand la carte
            son (ou le contrôleur, comme le DDJ-FLX10) en a au moins 4. */
        static constexpr int masterChannels = 2;
        static constexpr int maxOutputChannels = 4;

        /** Les blocs plus longs sont traités en plusieurs morceaux de cette taille. */
        static constexpr int maxInternalBlockSize = 512;

        /** Correction de phase d'un deck synchronisé : ±2 % au plus. */
        static constexpr double maxPhaseCorrection = 0.02;

        AudioRenderer();

        /** Interface ou MIDI : envoie une commande au thread audio.
            Renvoie false si la file est pleine (la commande n'est pas envoyée). */
        bool post (const AudioCommand& command) noexcept;

        /** Avant la lecture, quand le thread audio ne tourne pas. Chaque (re)démarrage
            de la sortie coupe le son de test ; les decks gardent leur morceau et leur lecture. */
        void prepare (double sampleRate);

        /** Nombre de (re)démarrages de la sortie. */
        std::uint32_t getRestartCount() const noexcept { return restartCount.load (std::memory_order_acquire); }

        /** Thread audio : applique les commandes reçues, puis remplit les sorties. */
        void render (float* const* outputs, int numChannels, int numSamples) noexcept;

        bool isTestToneAudible() const noexcept { return testToneAudible.load (std::memory_order_relaxed); }

        /** Dernier numéro de remise de morceau appliqué par le thread audio. */
        std::uint64_t getAppliedTrackNumber() const noexcept { return appliedTrackNumber.load (std::memory_order_acquire); }
        /** Stems et sons du sampler : numéros de remise partagés (interface uniquement), et
            dernier numéro appliqué par le thread audio. */
        std::uint64_t nextObjectNumber() noexcept { return ++objectCounter; }
        std::uint64_t getAppliedObjectNumber() const noexcept { return appliedObjectNumber.load (std::memory_order_acquire); }

        const DeckFeedback& getDeckFeedback (int deck) const noexcept { return feedback[(size_t) deck]; }

        /** Réglages du mixer (écrits par l'interface) et niveaux (lus par les vu-mètres). */
        MixerParameters& getMixerParameters() noexcept     { return mixer.getParameters(); }
        const MixerMeters& getMixerMeters() const noexcept { return mixer.getMeters(); }

        /** Réglages continus des decks (pitch, Key Lock, SYNC, jog, stems). */
        DeckControls& getDeckControls (int deck) noexcept { return controls[(size_t) deck]; }

        ClockParameters& getClockParameters() noexcept       { return clockParameters; }

        /** Effets (2 unités) et sampler. */
        static constexpr int numFxUnits = 2;
        FxParameters& getFxParameters (int unit) noexcept    { return fxParameters[(size_t) juce::jlimit (0, numFxUnits - 1, unit)]; }
        /** Effets des pads (STEMS et STEMS+FX) : 4 emplacements par deck, chacun sur une source du deck. */
        static constexpr int numPadFx = 4;
        FxParameters& getPadFxParameters (int deck, int slot) noexcept
        {
            return padFxParameters[(size_t) juce::jlimit (0, kMaxDecks - 1, deck)][(size_t) juce::jlimit (0, numPadFx - 1, slot)];
        }
        SamplerParameters& getSamplerParameters() noexcept   { return samplerParameters; }
        bool isSamplePlaying (int slot) const noexcept       { return samplePlaying[(size_t) juce::jlimit (0, SamplerBank::numSlots - 1, slot)].load (std::memory_order_relaxed); }
        const ClockFeedback& getClockFeedback() const noexcept { return clockFeedback; }

    private:
        void handle (const AudioCommand& command) noexcept;
        void applyDeckControls (int deck, ClockSource source) noexcept;
        void publishFeedback() noexcept;
        void processDeckEffects (int deck, int blockSize) noexcept;

        SpscQueue<AudioCommand, commandQueueSize> commands;
        juce::SpinLock postLock;

        TestToneGenerator testTone;
        std::array<DeckPlayer, kMaxDecks> decks;
        std::array<DeckControls, kMaxDecks> controls;
        std::array<DeckFeedback, kMaxDecks> feedback;
        std::array<std::uint64_t, kMaxDecks> deckTrackNumbers {};
        std::array<std::uint64_t, kMaxDecks> deckStemsNumbers {};
        std::array<bool, kMaxDecks> previousSync {}, previousPlaying {};
        std::array<int, kMaxDecks> syncStatus {};
        std::array<double, kMaxDecks> displayRatio {};
        bool forcePhaseAlign = false;

        ClockParameters clockParameters;
        ClockFeedback clockFeedback;
        MasterClock clock;

        std::array<BeatFx, numFxUnits> fx;
        std::array<FxParameters, numFxUnits> fxParameters;
        std::array<std::array<BeatFx, numPadFx>, kMaxDecks> padFx;
        std::array<std::array<FxParameters, numPadFx>, kMaxDecks> padFxParameters;
        juce::AudioBuffer<float> vocalBuffers;  // voix à part : 2 canaux par deck
        SamplerBank sampler;
        SamplerParameters samplerParameters;
        std::array<std::atomic<bool>, SamplerBank::numSlots> samplePlaying {};
        juce::AudioBuffer<float> samplerBuffer;
        std::uint64_t objectCounter = 0;

        juce::AudioBuffer<float> deckBuffers;   // 2 canaux par deck
        juce::AudioBuffer<float> masterBuffer;  // sortie du mixer
        juce::AudioBuffer<float> phonesBuffer;  // casque
        Mixer mixer;

        std::atomic<bool> testToneAudible { false };
        std::atomic<std::uint32_t> restartCount { 0 };
        std::atomic<std::uint64_t> appliedTrackNumber { 0 };
        std::atomic<std::uint64_t> appliedObjectNumber { 0 };
    };
}
