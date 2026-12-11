// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <atomic>
#include <deque>
#include <mutex>

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_events/juce_events.h>

#include "DeckManager/LoadedTrack.h"
#include "TrackAnalyzer/TrackAnalyzer.h"

namespace docdj
{
    /** Analyse des morceaux en arrière-plan (priorité basse, un morceau à la fois).
        Un morceau déjà en mémoire (chargé sur un deck) passe avant les autres et n'est pas relu.
        onAnalysed est appelé sur le thread de l'interface. */
    class AnalysisService final : private juce::Thread, private juce::AsyncUpdater
    {
    public:
        explicit AnalysisService (juce::AudioFormatManager& formats);
        ~AnalysisService() override;

        void analyse (const juce::File& file, std::shared_ptr<const LoadedTrack> alreadyLoaded = nullptr);
        int getPendingCount() const;

        std::function<void (const juce::File& file, const AnalysisResult& result)> onAnalysed;

    private:
        struct Job
        {
            juce::File file;
            std::shared_ptr<const LoadedTrack> track;
        };

        void run() override;
        void handleAsyncUpdate() override;

        juce::AudioFormatManager& formats;
        mutable std::mutex lock;
        std::deque<Job> jobs;
        std::vector<std::pair<juce::File, AnalysisResult>> results;
        std::atomic<int> working { 0 };

        JUCE_DECLARE_NON_COPYABLE (AnalysisService)
    };
}
