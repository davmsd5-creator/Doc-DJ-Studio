// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "MusicLibrary/LibraryScanner.h"

namespace docdj
{
    LibraryScanner::LibraryScanner (MusicLibrary& musicLibrary, juce::StringArray audioExtensions)
        : juce::Thread ("Import bibliotheque"), library (musicLibrary), extensions (std::move (audioExtensions))
    {
    }

    LibraryScanner::~LibraryScanner()
    {
        cancelPendingUpdate();
        stopThread (4000);
    }

    bool LibraryScanner::isAudioFile (const juce::File& file) const
    {
        return extensions.contains (file.getFileExtension(), true);
    }

    void LibraryScanner::scan (const juce::Array<juce::File>& filesOrFolders)
    {
        {
            const std::lock_guard lock (queueLock);
            for (const auto& f : filesOrFolders)
                queue.push_back (f);
        }
        busy = true;
        if (! isThreadRunning())
            startThread (juce::Thread::Priority::low);
        else
            notify();
    }

    void LibraryScanner::run()
    {
        while (! threadShouldExit())
        {
            juce::File next;
            {
                const std::lock_guard lock (queueLock);
                if (! queue.empty())
                {
                    next = queue.front();
                    queue.pop_front();
                }
            }

            if (next == juce::File())
            {
                busy = false;
                wait (500);
                continue;
            }
            busy = true;

            juce::Array<juce::File> files;
            if (next.isDirectory())
            {
                for (const auto& entry : juce::RangedDirectoryIterator (next, true, "*", juce::File::findFiles))
                {
                    if (threadShouldExit())
                        return;
                    if (isAudioFile (entry.getFile()) && ! entry.isHidden())
                        files.add (entry.getFile());
                }
            }
            else if (next.existsAsFile() && isAudioFile (next))
                files.add (next);

            found += files.size();
            std::vector<std::pair<juce::File, TrackTags>> batch;
            juce::Array<juce::File> batchFiles;

            auto flush = [&]
            {
                if (batch.empty())
                    return;
                library.addTracks (batch);
                {
                    const std::lock_guard lock (queueLock);
                    finishedFiles.addArray (batchFiles);
                }
                batch.clear();
                batchFiles.clear();
            };

            for (const auto& file : files)
            {
                if (threadShouldExit())
                    return;
                batch.emplace_back (file, readTags (file));
                batchFiles.add (file);
                ++done;
                if (batch.size() >= 100)
                    flush();
            }
            flush();

            bool empty = false;
            {
                const std::lock_guard lock (queueLock);
                empty = queue.empty();
            }
            if (empty)
            {
                busy = false;
                triggerAsyncUpdate();
            }
        }
    }

    void LibraryScanner::handleAsyncUpdate()
    {
        juce::Array<juce::File> files;
        {
            const std::lock_guard lock (queueLock);
            files.swapWith (finishedFiles);
        }
        found = done = 0;
        if (onFinished)
            onFinished (files);
    }
}
