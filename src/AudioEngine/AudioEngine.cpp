// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "AudioEngine/AudioEngine.h"

namespace docdj
{
    AudioEngine::AudioEngine() = default;

    AudioEngine::~AudioEngine()
    {
        shutdown();
    }

    juce::String AudioEngine::initialise (const juce::XmlElement* savedState)
    {
        jassert (! isInitialised);

        // 0 entrée, jusqu'à 4 sorties (Master 1-2, casque 3-4). Si la sortie enregistrée n'est
        // pas branchée, JUCE prend celle du système, sans effacer le choix enregistré.
        openError = deviceManager.initialise (0, AudioRenderer::maxOutputChannels, savedState, true);
        enableHeadphoneOutputs();
        deviceManager.addAudioCallback (this);
        isInitialised = true;

        // Libère régulièrement les morceaux que le thread audio ne lit plus.
        startTimerHz (4);

        return openError;
    }

    void AudioEngine::enableHeadphoneOutputs()
    {
        // Une carte son à 4 sorties ou plus (comme le DDJ-FLX10) : on ouvre aussi les sorties
        // 3 et 4 pour le casque, même si un ancien réglage n'en avait gardé que 2.
        auto* device = deviceManager.getCurrentAudioDevice();

        if (device == nullptr || device->getOutputChannelNames().size() < AudioRenderer::maxOutputChannels)
            return;

        auto setup = deviceManager.getAudioDeviceSetup();

        if (! setup.useDefaultOutputChannels
            && setup.outputChannels.countNumberOfSetBits() < AudioRenderer::maxOutputChannels)
        {
            setup.outputChannels.clear();
            setup.outputChannels.setRange (0, AudioRenderer::maxOutputChannels, true);
            deviceManager.setAudioDeviceSetup (setup, true);
        }
    }

    void AudioEngine::shutdown()
    {
        if (! isInitialised)
            return;

        stopTimer();
        fadeOutBeforeClosing();

        deviceManager.removeAudioCallback (this);
        deviceManager.closeAudioDevice();
        isInitialised = false;

        handOff.releaseAllAtShutdown();
        stemsHandOff.releaseAllAtShutdown();
        sampleHandOff.releaseAllAtShutdown();
    }

    void AudioEngine::fadeOutBeforeClosing()
    {
        // Fermer la sortie en plein son ferait un clic : on demande l'arrêt du son de test
        // et des decks, et on laisse le thread audio finir ses fondus (200 ms au plus).
        bool anythingAudible = renderer.isTestToneAudible();

        for (int deck = 0; deck < kMaxDecks; ++deck)
            anythingAudible = anythingAudible || renderer.getDeckFeedback (deck).playing.load();

        if (! anythingAudible)
            return;

        renderer.post (AudioCommand::testTone (false));

        for (int deck = 0; deck < kMaxDecks; ++deck)
            renderer.post (AudioCommand::forDeck (AudioCommand::Type::setPlaying, deck, 0.0));

        const auto deadline = juce::Time::getMillisecondCounter() + 200;

        auto stillAudible = [this]
        {
            if (renderer.isTestToneAudible())
                return true;

            for (int deck = 0; deck < kMaxDecks; ++deck)
                if (renderer.getDeckFeedback (deck).playing.load())
                    return true;

            return false;
        };

        while (stillAudible() && juce::Time::getMillisecondCounter() < deadline)
            juce::Thread::sleep (5);

        // Le dernier bloc (fin des fondus) doit encore sortir de la carte son.
        juce::Thread::sleep (30);
    }

    std::unique_ptr<juce::XmlElement> AudioEngine::createStateXml() const
    {
        return deviceManager.createStateXml();
    }

    bool AudioEngine::setTestToneEnabled (bool shouldBeEnabled)
    {
        return renderer.post (AudioCommand::testTone (shouldBeEnabled));
    }

    AudioStatus AudioEngine::getStatus() const
    {
        AudioStatus status;
        status.testToneAudible = renderer.isTestToneAudible();

        if (auto* device = deviceManager.getCurrentAudioDevice())
        {
            status.isOpen = true;
            status.isRunning = device->isPlaying();
            status.driverName = device->getTypeName();
            status.deviceName = device->getName();
            status.sampleRate = device->getCurrentSampleRate();
            status.bufferSizeSamples = device->getCurrentBufferSizeSamples();
            status.outputLatencySamples = device->getOutputLatencyInSamples();
            status.xrunCount = device->getXRunCount();
            status.cpuLoad = deviceManager.getCpuUsage();
            status.activeOutputChannels = device->getActiveOutputChannels().countNumberOfSetBits();
        }
        else
        {
            status.openError = openError;
        }

        return status;
    }

    //==============================================================================
    void AudioEngine::setDeckTrack (int deck, std::shared_ptr<const LoadedTrack> track)
    {
        handOff.setTrack (deck, std::move (track));
    }

    bool AudioEngine::postDeckCommand (AudioCommand::Type type, int deck, double value)
    {
        return renderer.post (AudioCommand::forDeck (type, deck, value));
    }

    void AudioEngine::deckPlayPause (int deck)                 { postDeckCommand (AudioCommand::Type::playPause, deck); }
    void AudioEngine::deckSetPlaying (int deck, bool play)     { postDeckCommand (AudioCommand::Type::setPlaying, deck, play ? 1.0 : 0.0); }
    void AudioEngine::deckCue (int deck, bool pressed)         { postDeckCommand (pressed ? AudioCommand::Type::cueDown : AudioCommand::Type::cueUp, deck); }

    void AudioEngine::deckSeek (int deck, double seconds)
    {
        if (const auto& track = handOff.getTrack (deck))
            postDeckCommand (AudioCommand::Type::seek, deck, seconds * track->info.sampleRate);
    }

    DeckPlaybackState AudioEngine::getDeckState (int deck) const
    {
        DeckPlaybackState state;
        const auto& track = handOff.getTrack (deck);

        if (track == nullptr)
            return state;

        const auto sampleRate = track->info.sampleRate;
        state.length = track->info.getDurationSeconds();

        // Tant que le thread audio n'a pas reçu ce morceau, ses infos de lecture concernent l'ancien.
        const auto& feedback = renderer.getDeckFeedback (deck);

        if (feedback.trackNumber.load (std::memory_order_acquire) != handOff.getNumber (deck))
            return state;

        state.hasTrack = true;
        state.sampleRate = sampleRate;
        state.playing = feedback.playing.load();
        state.position = feedback.position.load() / sampleRate;
        state.cuePoint = feedback.cuePoint.load() / sampleRate;
        state.nativeBpm = feedback.nativeBpm.load();
        state.bpm = feedback.bpm.load();
        state.pitchPercent = feedback.pitchPercent.load();
        state.beats = feedback.beats.load();
        state.firstBeat = feedback.firstBeat.load() / sampleRate;
        state.syncStatus = (SyncStatus) feedback.syncStatus.load();
        state.keyLock = feedback.keyLock.load();
        state.scratching = feedback.scratching.load();
        state.looping = feedback.looping.load();
        state.stemsActive = feedback.stemsActive.load();
        const auto loopStart = feedback.loopStart.load(), loopEnd = feedback.loopEnd.load();
        state.loopStart = loopStart >= 0.0 ? loopStart / sampleRate : -1.0;
        state.loopEnd = loopEnd >= 0.0 ? loopEnd / sampleRate : -1.0;
        for (size_t h = 0; h < state.hotCues.size(); ++h)
        {
            const auto cue = feedback.hotCues[h].load();
            state.hotCues[h] = cue >= 0.0 ? cue / sampleRate : -1.0;
        }
        return state;
    }

    bool AudioEngine::deckCommand (AudioCommand::Type type, int deck, double value, double value2, std::uint64_t number)
    {
        return renderer.post (AudioCommand::forDeck (type, deck, value, value2, number));
    }

    void AudioEngine::setDeckBeatgrid (int deck, double nativeBpm, double firstBeatSeconds)
    {
        if (const auto& track = handOff.getTrack (deck))
            deckCommand (AudioCommand::Type::setBeatgrid, deck, nativeBpm, firstBeatSeconds * track->info.sampleRate);
    }

    void AudioEngine::setDeckHotCue (int deck, int index, double seconds)
    {
        if (const auto& track = handOff.getTrack (deck))
            deckCommand (AudioCommand::Type::setHotCueAt, deck, seconds < 0.0 ? -1.0 : seconds * track->info.sampleRate,
                         0.0, (std::uint64_t) index);
    }

    bool AudioEngine::clockCommand (AudioCommand::Type type, double value)
    {
        return renderer.post (AudioCommand::forDeck (type, 0, value));
    }

    std::shared_ptr<const LoadedTrack> AudioEngine::getDeckTrack (int deck) const
    {
        return handOff.getTrack (deck);
    }

    void AudioEngine::timerCallback()
    {
        handOff.update();
        stemsHandOff.update();
        sampleHandOff.update();
    }

    //==============================================================================
    // Thread audio : rien d'autre que le rendu, sans allocation ni verrou.

    void AudioEngine::audioDeviceIOCallbackWithContext (const float* const*,
                                                        int,
                                                        float* const* outputChannelData,
                                                        int numOutputChannels,
                                                        int numSamples,
                                                        const juce::AudioIODeviceCallbackContext&)
    {
        const juce::ScopedNoDenormals noDenormals;
        renderer.render (outputChannelData, numOutputChannels, numSamples);
    }

    void AudioEngine::audioDeviceAboutToStart (juce::AudioIODevice* device)
    {
        renderer.prepare (device->getCurrentSampleRate());
    }

    void AudioEngine::audioDeviceStopped()
    {
    }
}
