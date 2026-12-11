// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "TrackAnalyzer/AnalysisService.h"

#include "DeckManager/TrackDecoder.h"

namespace docdj
{
    AnalysisService::AnalysisService (juce::AudioFormatManager& formatManager)
        : juce::Thread ("Analyse"), formats (formatManager)
    {
    }

    AnalysisService::~AnalysisService()
    {
        cancelPendingUpdate();
        stopThread (6000);
    }

    void AnalysisService::analyse (const juce::File& file, std::shared_ptr<const LoadedTrack> alreadyLoaded)
    {
        {
            const std::lock_guard guard (lock);
            for (auto it = jobs.begin(); it != jobs.end(); ++it)
                if (it->file == file)
                {
                    if (alreadyLoaded == nullptr)
                        return;   // déjà prévu
                    jobs.erase (it);
                    break;
                }
            if (alreadyLoaded != nullptr)
                jobs.push_front ({ file, std::move (alreadyLoaded) });
            else
                jobs.push_back ({ file, nullptr });
        }
        if (! isThreadRunning())
            startThread (juce::Thread::Priority::low);
        notify();
    }

    int AnalysisService::getPendingCount() const
    {
        const std::lock_guard guard (lock);
        return (int) jobs.size() + working.load();
    }

    void AnalysisService::run()
    {
        while (! threadShouldExit())
        {
            Job job;
            {
                const std::lock_guard guard (lock);
                if (! jobs.empty())
                {
                    job = jobs.front();
                    jobs.pop_front();
                    working = 1;
                }
            }
            if (job.file == juce::File())
            {
                wait (1000);
                continue;
            }

            auto keepGoing = [this] { return ! threadShouldExit(); };
            auto track = job.track;
            if (track == nullptr)
            {
                auto decoded = decodeTrack (formats, job.file, [this] (float) { return ! threadShouldExit(); });
                track = decoded.track;
            }

            AnalysisResult result;
            if (track != nullptr)
                result = analyzeTrack (track->audio, track->info.sampleRate, keepGoing);
            track = nullptr;
            job.track = nullptr;

            {
                const std::lock_guard guard (lock);
                results.emplace_back (job.file, result);
                working = 0;
            }
            triggerAsyncUpdate();
        }
    }

    void AnalysisService::handleAsyncUpdate()
    {
        std::vector<std::pair<juce::File, AnalysisResult>> done;
        {
            const std::lock_guard guard (lock);
            done.swap (results);
        }
        for (const auto& [file, result] : done)
            if (onAnalysed)
                onAnalysed (file, result);
    }
}
