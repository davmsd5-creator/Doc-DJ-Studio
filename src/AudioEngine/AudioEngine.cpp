// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "AudioEngine/AudioEngine.h"

namespace docdj
{
    AudioEngine::~AudioEngine()
    {
        shutdown();
    }

    juce::String AudioEngine::initialise (const juce::XmlElement* savedState)
    {
        jassert (! isInitialised);

        // 0 entrée, 2 sorties (Master). Si la sortie enregistrée n'est pas branchée,
        // JUCE prend celle du système, sans effacer le choix enregistré.
        openError = deviceManager.initialise (0, AudioRenderer::masterChannels, savedState, true);
        deviceManager.addAudioCallback (this);
        isInitialised = true;

        return openError;
    }

    void AudioEngine::shutdown()
    {
        if (! isInitialised)
            return;

        fadeOutBeforeClosing();

        deviceManager.removeAudioCallback (this);
        deviceManager.closeAudioDevice();
        isInitialised = false;
    }

    void AudioEngine::fadeOutBeforeClosing()
    {
        // Fermer la sortie en plein son ferait un clic : on demande l'arrêt du son de test
        // et on laisse le thread audio finir son fondu (10 ms), 200 ms au plus.
        if (! renderer.isTestToneAudible())
            return;

        renderer.post (AudioCommand::testTone (false));

        const auto deadline = juce::Time::getMillisecondCounter() + 200;

        while (renderer.isTestToneAudible() && juce::Time::getMillisecondCounter() < deadline)
            juce::Thread::sleep (5);

        // Le dernier bloc (fin du fondu) doit encore sortir de la carte son.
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
        }
        else
        {
            status.openError = openError;
        }

        return status;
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
