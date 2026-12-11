// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <array>
#include <atomic>
#include <deque>
#include <mutex>

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_events/juce_events.h>

#include "Core/Constants.h"
#include "DeckManager/LoadedTrack.h"
#include "StemsEngine/StemSeparator.h"
#include "StemsEngine/StemSet.h"

namespace docdj
{
    /** Les stems des morceaux, en arrière-plan (priorité basse, un morceau à la fois) :
        - cache disque (Ogg Vorbis) : Vocals, Drums et Bass ; Melody = original − (Vocals + Drums + Bass) ;
        - séparation si les stems ne sont pas dans le cache (et téléchargement des modèles, une fois,
          ≈ 90 Mo, depuis GitHub) ;
        - onStemsReady est appelé sur le thread de l'interface. Le morceau joue normalement en attendant. */
    class StemsService final : private juce::Thread, private juce::AsyncUpdater
    {
    public:
        enum class State { idle, waiting, loading, downloading, separating, ready, failed };

        struct Status
        {
            State state = State::idle;
            float progress = 0.0f;
            juce::String message;
        };

        /** appFolder : dossier des données de l'application (Stems/ et Models/ y sont créés).
            separator : nullptr pour MDX-Net ; les tests en donnent un autre. */
        explicit StemsService (juce::File appFolder, std::unique_ptr<ISeparator> separator = nullptr);
        ~StemsService() override;

        /** Stems du morceau d'un deck : du cache s'ils y sont, sinon séparés si separateIfMissing. */
        void request (int deck, std::shared_ptr<const LoadedTrack> track, bool separateIfMissing);

        /** Préparation à l'avance (bibliothèque) : les fichiers sont séparés un par un, en arrière-plan,
            quand aucun deck n'attend ses stems (un deck passe toujours devant). */
        void prepareFiles (const juce::Array<juce::File>& files);
        void cancelPreparation();
        int getPreparationPending() const;
        Status getPreparationStatus() const;
        void cancel (int deck);
        Status getStatus (int deck) const;

        bool hasCachedStems (const juce::File& file) const;
        bool areModelsInstalled() const;

        /** Qualité maximale (voix par BS-RoFormer) ou rapide (MDX-Net). Les stems de chaque qualité ont
            leur propre cache. */
        void setMaximumQuality (bool shouldUseMaximum);
        bool isMaximumQuality() const noexcept { return maximumQuality.load(); }
        juce::File getModelFolder() const { return modelFolder; }
        juce::int64 getCacheBytes() const;
        void clearCache();

        /** Stems déjà en mémoire pour un morceau, ou les fabrique depuis le cache (thread de fond). */
        static std::shared_ptr<StemSet> buildStemSet (const LoadedTrack& track, juce::AudioBuffer<float> vocals,
                                                      juce::AudioBuffer<float> drums, juce::AudioBuffer<float> bass,
                                                      juce::AudioBuffer<float> kick = {}, juce::AudioBuffer<float> hihat = {});

        /** Nombre de fichiers du cache : voix, batterie, basse, kick, charleston. */
        static constexpr int numCachedParts = 5;

        std::function<void (int deck, std::shared_ptr<const LoadedTrack> track, std::shared_ptr<const StemSet> stems)> onStemsReady;

    private:
        struct Job
        {
            int deck = -1;
            std::shared_ptr<const LoadedTrack> track;
            bool separate = false;
            std::uint64_t id = 0;
        };

        void run() override;
        void prepareOne (const juce::File& file);
        void handleAsyncUpdate() override;
        void process (const Job& job);
        bool downloadModels (const Job& job, juce::String& error);
        bool readCache (const juce::File& folder, const LoadedTrack& track, juce::AudioBuffer<float> (&parts)[numCachedParts]) const;
        bool writeCache (const juce::File& folder, double sampleRate, const juce::AudioBuffer<float> (&parts)[numCachedParts]) const;
        juce::File cacheFolderFor (const juce::File& file) const;
        void setStatus (int deck, State state, float progress, const juce::String& message = {});
        bool isCurrent (const Job& job) const;

        const juce::File stemsFolder, modelFolder;
        std::unique_ptr<ISeparator> separator;
        bool usesMdxModels = true;
        std::atomic<bool> maximumQuality { false };
        mutable juce::AudioFormatManager formats;

        mutable std::mutex lock;
        std::deque<Job> jobs;
        std::deque<juce::File> batch;
        Status batchStatus;
        bool batchCancelled = false;
        juce::File batchFile;
        std::array<std::uint64_t, kMaxDecks> currentJob {};
        std::array<Status, kMaxDecks> statuses;
        std::vector<std::tuple<int, std::shared_ptr<const LoadedTrack>, std::shared_ptr<const StemSet>>> ready;
        std::uint64_t nextId = 0;

        JUCE_DECLARE_NON_COPYABLE (StemsService)
    };
}
