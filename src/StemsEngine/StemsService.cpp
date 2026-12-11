// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "StemsEngine/StemsService.h"

#include <juce_cryptography/juce_cryptography.h>

#include "StemsEngine/DrumSplitter.h"

namespace docdj
{
    namespace
    {
        const char* const partNames[] = { "vocals", "drums", "bass", "kick", "hihat" };
    }

    StemsService::StemsService (juce::File appFolder, std::unique_ptr<ISeparator> customSeparator)
        : juce::Thread ("Stems"),
          stemsFolder (appFolder.getChildFile ("Stems")),
          modelFolder (appFolder.getChildFile ("Models")),
          separator (std::move (customSeparator))
    {
        usesMdxModels = separator == nullptr;
        if (separator == nullptr)
            separator = std::make_unique<MdxSeparator> (modelFolder);
        formats.registerBasicFormats();
    }

    StemsService::~StemsService()
    {
        cancelPendingUpdate();
        stopThread (8000);
    }

    juce::File StemsService::cacheFolderFor (const juce::File& file) const
    {
        const auto key = file.getFullPathName() + "|" + juce::String (file.getSize()) + "|"
                         + juce::String (file.getLastModificationTime().toMilliseconds())
                         + "|v" + juce::String (maximumQuality.load() ? MdxSeparator::maximumVersion : MdxSeparator::version);
        return stemsFolder.getChildFile (juce::MD5 (key.toUTF8()).toHexString());
    }

    bool StemsService::hasCachedStems (const juce::File& file) const
    {
        return cacheFolderFor (file).getChildFile ("ok").existsAsFile();
    }

    bool StemsService::areModelsInstalled() const
    {
        for (const auto& model : MdxSeparator::getRequiredFiles (maximumQuality.load()))
            if (modelFolder.getChildFile (model.fileName).getSize() != model.size)
                return false;
        return true;
    }

    void StemsService::setMaximumQuality (bool shouldUseMaximum)
    {
        maximumQuality = shouldUseMaximum;
    }

    juce::int64 StemsService::getCacheBytes() const
    {
        juce::int64 total = 0;
        for (const auto& entry : juce::RangedDirectoryIterator (stemsFolder, true, "*", juce::File::findFiles))
            total += entry.getFileSize();
        return total;
    }

    void StemsService::clearCache()
    {
        stemsFolder.deleteRecursively();
    }

    void StemsService::request (int deck, std::shared_ptr<const LoadedTrack> track, bool separateIfMissing)
    {
        if (deck < 0 || deck >= kMaxDecks || track == nullptr)
            return;
        {
            const std::lock_guard guard (lock);
            jobs.erase (std::remove_if (jobs.begin(), jobs.end(), [deck] (const Job& j) { return j.deck == deck; }), jobs.end());
            const auto id = ++nextId;
            currentJob[(size_t) deck] = id;
            jobs.push_back ({ deck, std::move (track), separateIfMissing, id });
            statuses[(size_t) deck] = { State::waiting, 0.0f, juce::String::fromUTF8 ("En attente…") };
        }
        if (! isThreadRunning())
            startThread (juce::Thread::Priority::low);
        notify();
    }

    void StemsService::cancel (int deck)
    {
        if (deck < 0 || deck >= kMaxDecks)
            return;
        const std::lock_guard guard (lock);
        jobs.erase (std::remove_if (jobs.begin(), jobs.end(), [deck] (const Job& j) { return j.deck == deck; }), jobs.end());
        currentJob[(size_t) deck] = 0;
        statuses[(size_t) deck] = {};
    }

    StemsService::Status StemsService::getStatus (int deck) const
    {
        const std::lock_guard guard (lock);
        return deck >= 0 && deck < kMaxDecks ? statuses[(size_t) deck] : Status {};
    }

    bool StemsService::isCurrent (const Job& job) const
    {
        const std::lock_guard guard (lock);
        if (job.deck < 0)   // préparation à l'avance : s'efface dès qu'un deck attend
            return ! batchCancelled && jobs.empty() && ! threadShouldExit();
        return currentJob[(size_t) job.deck] == job.id && ! threadShouldExit();
    }

    void StemsService::prepareFiles (const juce::Array<juce::File>& files)
    {
        {
            const std::lock_guard guard (lock);
            batchCancelled = false;
            for (const auto& f : files)
                if (f.existsAsFile() && std::find (batch.begin(), batch.end(), f) == batch.end() && f != batchFile)
                    batch.push_back (f);
        }
        if (! isThreadRunning())
            startThread (juce::Thread::Priority::low);
        notify();
    }

    void StemsService::cancelPreparation()
    {
        const std::lock_guard guard (lock);
        batch.clear();
        batchCancelled = true;
        batchStatus = {};
    }

    int StemsService::getPreparationPending() const
    {
        const std::lock_guard guard (lock);
        return (int) batch.size() + (batchFile != juce::File() ? 1 : 0);
    }

    StemsService::Status StemsService::getPreparationStatus() const
    {
        const std::lock_guard guard (lock);
        return batchStatus;
    }

    void StemsService::setStatus (int deck, State state, float progress, const juce::String& message)
    {
        const std::lock_guard guard (lock);
        if (deck < 0)
            batchStatus = { state, progress, message };
        else
            statuses[(size_t) deck] = { state, progress, message };
    }

    void StemsService::prepareOne (const juce::File& file)
    {
        if (hasCachedStems (file))
            return;
        setStatus (-1, State::loading, 0.0f, juce::String::fromUTF8 ("Lecture de ") + file.getFileName());
        std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
        if (reader == nullptr || reader->lengthInSamples <= 0 || reader->lengthInSamples > (juce::int64) (30.0 * 60.0 * reader->sampleRate))
        {
            setStatus (-1, State::failed, 0.0f, juce::String::fromUTF8 ("Fichier illisible : ") + file.getFileName());
            return;
        }
        auto track = std::make_shared<LoadedTrack>();
        track->audio.setSize (2, (int) reader->lengthInSamples);
        reader->read (&track->audio, 0, (int) reader->lengthInSamples, 0, true, true);
        track->info.file = file;
        track->info.sampleRate = reader->sampleRate;
        track->info.lengthInSamples = reader->lengthInSamples;
        reader.reset();

        Job job;
        job.deck = -1;
        job.track = track;
        job.separate = true;
        process (job);

        // Interrompu pour laisser passer un deck : on le reprendra plus tard.
        const std::lock_guard guard (lock);
        if (! hasCachedStems (file) && ! batchCancelled && batchStatus.state != State::failed)
            batch.push_front (file);
    }

    void StemsService::run()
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
                }
            }
            if (job.track == nullptr)
            {
                // Rien pour les decks : un fichier à préparer à l'avance ?
                juce::File file;
                {
                    const std::lock_guard guard (lock);
                    if (! batch.empty())
                    {
                        file = batch.front();
                        batch.pop_front();
                        batchFile = file;
                    }
                }
                if (file == juce::File())
                {
                    wait (1000);
                    continue;
                }
                prepareOne (file);
                const std::lock_guard guard (lock);
                batchFile = juce::File();
                continue;
            }
            process (job);
        }
    }

    void StemsService::process (const Job& job)
    {
        const auto& track = *job.track;
        const auto folder = cacheFolderFor (track.info.file);
        juce::AudioBuffer<float> parts[numCachedParts];

        if (folder.getChildFile ("ok").existsAsFile())
        {
            setStatus (job.deck, State::loading, 0.0f, juce::String::fromUTF8 ("Lecture du cache…"));
            if (readCache (folder, track, parts) && isCurrent (job))
            {
                auto stems = buildStemSet (track, std::move (parts[0]), std::move (parts[1]), std::move (parts[2]),
                                           std::move (parts[3]), std::move (parts[4]));
                setStatus (job.deck, State::ready, 1.0f, juce::String::fromUTF8 ("Stems prêts"));
                if (job.deck < 0)
                    return;
                const std::lock_guard guard (lock);
                ready.emplace_back (job.deck, job.track, std::move (stems));
                triggerAsyncUpdate();
                return;
            }
        }

        if (! job.separate || ! isCurrent (job))
        {
            setStatus (job.deck, State::idle, 0.0f);
            return;
        }

        juce::String error;
        if (usesMdxModels && ! areModelsInstalled() && ! downloadModels (job, error))
        {
            setStatus (job.deck, State::failed, 0.0f, error);
            return;
        }

        if (usesMdxModels)
            if (auto* mdx = dynamic_cast<MdxSeparator*> (separator.get()))
                mdx->setMaximumQuality (maximumQuality.load());

        // Séparation à 44,1 kHz, puis retour à la fréquence du morceau.
        setStatus (job.deck, State::separating, 0.0f, juce::String::fromUTF8 ("Séparation…"));
        const auto rate = track.info.sampleRate;
        const auto mix = resampleBuffer (track.audio, rate, MdxModel::sampleRate);
        juce::AudioBuffer<float> separated[3];
        const auto started = juce::Time::getMillisecondCounterHiRes();
        const bool ok = separator->separate (mix, separated[0], separated[1], separated[2], [this, &job, started] (float p)
        {
            const auto elapsed = (juce::Time::getMillisecondCounterHiRes() - started) / 1000.0;
            juce::String message = juce::String::fromUTF8 ("Séparation… ") + juce::String (juce::roundToInt (p * 100.0f)) + " %";
            if (p > 0.05f)
                message << juce::String::fromUTF8 (" (reste ≈ ") << juce::roundToInt (elapsed / p * (1.0f - p)) << " s)";
            setStatus (job.deck, State::separating, p, message);
            return isCurrent (job);
        }, error);

        if (! ok)
        {
            if (isCurrent (job))
                setStatus (job.deck, State::failed, 0.0f, error.isNotEmpty() ? error : juce::String::fromUTF8 ("Séparation impossible"));
            return;
        }

        for (int i = 0; i < 3; ++i)
            parts[i] = resampleBuffer (separated[i], MdxModel::sampleRate, rate, track.audio.getNumSamples());

        // Kick et charleston tirés de la batterie (quelques secondes).
        setStatus (job.deck, State::separating, 0.99f, juce::String::fromUTF8 ("Kick et charleston…"));
        if (! DrumSplitter::split (parts[1], rate, parts[3], parts[4], [this, &job] { return isCurrent (job); }))
            return;
        writeCache (folder, rate, parts);

        if (job.deck < 0)
        {
            setStatus (job.deck, State::ready, 1.0f, juce::String::fromUTF8 ("Stems prêts : ") + track.info.file.getFileName());
            return;
        }
        if (! isCurrent (job))
            return;
        auto stems = buildStemSet (track, std::move (parts[0]), std::move (parts[1]), std::move (parts[2]),
                                   std::move (parts[3]), std::move (parts[4]));
        setStatus (job.deck, State::ready, 1.0f, juce::String::fromUTF8 ("Stems prêts"));
        const std::lock_guard guard (lock);
        ready.emplace_back (job.deck, job.track, std::move (stems));
        triggerAsyncUpdate();
    }

    std::shared_ptr<StemSet> StemsService::buildStemSet (const LoadedTrack& track, juce::AudioBuffer<float> vocals,
                                                         juce::AudioBuffer<float> drums, juce::AudioBuffer<float> bass,
                                                         juce::AudioBuffer<float> kick, juce::AudioBuffer<float> hihat)
    {
        auto stems = std::make_shared<StemSet>();
        const auto length = track.audio.getNumSamples();
        auto fit = [length] (juce::AudioBuffer<float>& b)
        {
            b.setSize (2, length, true, true, false);
        };
        fit (vocals);
        fit (drums);
        fit (bass);

        // Melody = original − (Vocals + Drums + Bass) : la somme de toutes les parties redonne le morceau exact.
        juce::AudioBuffer<float> melody (2, length);
        for (int c = 0; c < 2; ++c)
        {
            melody.copyFrom (c, 0, track.audio, juce::jmin (c, track.audio.getNumChannels() - 1), 0, length);
            for (auto* part : { &vocals, &drums, &bass })
                melody.addFrom (c, 0, *part, c, 0, length, -1.0f);
        }

        // Batterie en 3 parties : kick, charleston et le reste (= batterie − kick − charleston).
        if (kick.getNumSamples() > 0 && hihat.getNumSamples() > 0)
        {
            fit (kick);
            fit (hihat);
            for (int c = 0; c < 2; ++c)
            {
                drums.addFrom (c, 0, kick, c, 0, length, -1.0f);
                drums.addFrom (c, 0, hihat, c, 0, length, -1.0f);
            }
            stems->audio[StemSet::kick] = std::move (kick);
            stems->audio[StemSet::hihat] = std::move (hihat);
            stems->hasDrumParts = true;
        }

        stems->audio[StemSet::vocals] = std::move (vocals);
        stems->audio[StemSet::melody] = std::move (melody);
        stems->audio[StemSet::bass] = std::move (bass);
        stems->audio[StemSet::drums] = std::move (drums);
        return stems;
    }

    bool StemsService::readCache (const juce::File& folder, const LoadedTrack& track, juce::AudioBuffer<float> (&parts)[numCachedParts]) const
    {
        for (int i = 0; i < numCachedParts; ++i)
        {
            std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (folder.getChildFile (juce::String (partNames[i]) + ".ogg")));
            if (reader == nullptr)
                return false;
            parts[i].setSize (2, track.audio.getNumSamples());
            parts[i].clear();
            reader->read (&parts[i], 0, (int) juce::jmin ((juce::int64) track.audio.getNumSamples(), reader->lengthInSamples), 0, true, true);
        }
        return true;
    }

    bool StemsService::writeCache (const juce::File& folder, double sampleRate, const juce::AudioBuffer<float> (&parts)[numCachedParts]) const
    {
        folder.createDirectory();
        juce::OggVorbisAudioFormat ogg;
        for (int i = 0; i < numCachedParts; ++i)
        {
            const auto file = folder.getChildFile (juce::String (partNames[i]) + ".ogg");
            file.deleteFile();
            std::unique_ptr<juce::OutputStream> out (file.createOutputStream());
            if (out == nullptr)
                return false;
            std::unique_ptr<juce::AudioFormatWriter> writer (ogg.createWriterFor (out.get(), sampleRate, 2, 16, {}, 9));   // ≈ 320 kbit/s
            if (writer == nullptr)
                return false;
            out.release();
            writer->writeFromAudioSampleBuffer (parts[i], 0, parts[i].getNumSamples());
        }
        return folder.getChildFile ("ok").replaceWithText ("DOC DJ STUDIO stems v" + juce::String (MdxSeparator::version));
    }

    bool StemsService::downloadModels (const Job& job, juce::String& error)
    {
        modelFolder.createDirectory();
        const auto models = MdxSeparator::getRequiredFiles (maximumQuality.load());
        juce::int64 totalBytes = 0, doneBefore = 0;
        for (const auto& model : models)
            totalBytes += model.size;
        for (size_t m = 0; m < models.size(); ++m)
        {
            const auto& model = models[m];
            const auto target = modelFolder.getChildFile (model.fileName);
            if (m > 0)
                doneBefore += models[m - 1].size;
            if (MdxSeparator::isValidFile (model, target))
                continue;

            const auto part = target.withFileExtension (".part");
            part.deleteFile();
            auto stream = juce::URL (MdxSeparator::downloadUrl (model.fileName))
                              .createInputStream (juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                                                      .withConnectionTimeoutMs (20000)
                                                      .withNumRedirectsToFollow (8));
            if (stream == nullptr)
            {
                error = juce::String::fromUTF8 ("Téléchargement des modèles impossible (connexion Internet ?)");
                return false;
            }
            {
                juce::FileOutputStream out (part);
                if (! out.openedOk())
                {
                    error = juce::String::fromUTF8 ("Impossible d'écrire dans ") + modelFolder.getFullPathName();
                    return false;
                }
                juce::HeapBlock<char> buffer (1 << 16);
                juce::int64 done = 0;
                while (! stream->isExhausted())
                {
                    if (! isCurrent (job))
                        return false;
                    const auto n = stream->read (buffer, 1 << 16);
                    if (n <= 0)
                        break;
                    out.write (buffer, (size_t) n);
                    done += n;
                    const auto p = (float) (doneBefore + done) / (float) totalBytes;
                    setStatus (job.deck, State::downloading, p,
                               juce::String::fromUTF8 ("Téléchargement des modèles (une seule fois, ")
                                   + juce::String (juce::roundToInt ((double) totalBytes / 1.0e6)) + " Mo)… "
                                   + juce::String (juce::roundToInt (p * 100.0f)) + " %");
                }
            }
            if (! MdxSeparator::isValidFile (model, part) || ! part.moveFileTo (target))
            {
                part.deleteFile();
                error = juce::String::fromUTF8 ("Modèle téléchargé incomplet : ") + model.fileName;
                return false;
            }
        }
        return true;
    }

    void StemsService::handleAsyncUpdate()
    {
        decltype (ready) done;
        {
            const std::lock_guard guard (lock);
            done.swap (ready);
        }
        for (auto& [deck, track, stems] : done)
            if (onStemsReady)
                onStemsReady (deck, track, stems);
    }
}
