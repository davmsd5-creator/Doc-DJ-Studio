// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <juce_audio_devices/juce_audio_devices.h>

#include "AudioEngine/AudioRenderer.h"
#include "AudioEngine/AudioStatus.h"
#include "AudioEngine/TrackHandOff.h"

namespace docdj
{
    /** État d'un deck tel que le thread audio le voit, pour l'affichage. */
    struct DeckPlaybackState
    {
        bool hasTrack = false;    // le thread audio a reçu le morceau du deck
        bool playing = false;
        double position = 0.0;    // en secondes
        double cuePoint = 0.0;    // en secondes
        double length = 0.0;      // en secondes
    };

    /** Moteur audio : ouvre la sortie audio et y envoie le travail du thread audio.

        Il joue les decks (étape 5) et le son de test. Toutes les méthodes publiques
        s'appellent depuis le thread de l'interface.
    */
    class AudioEngine final : private juce::AudioIODeviceCallback,
                              private juce::Timer
    {
    public:
        AudioEngine();
        ~AudioEngine() override;

        /** Ouvre la sortie audio : celle enregistrée si elle est branchée, sinon celle
            du système. Pas d'entrée audio, donc pas d'autorisation micro demandée.
            Renvoie un message d'erreur, ou une chaîne vide si tout va bien. */
        juce::String initialise (const juce::XmlElement* savedState);

        /** Ferme la sortie audio, après le fondu de fin du son de test s'il joue encore.
            Sans effet si elle est déjà fermée. */
        void shutdown();

        juce::AudioDeviceManager& getDeviceManager() noexcept { return deviceManager; }

        /** Réglages à enregistrer, ou nullptr si rien n'a été choisi à la main. */
        std::unique_ptr<juce::XmlElement> createStateXml() const;

        /** Démarre ou arrête le son de test. Renvoie false si la commande n'a pas pu partir.
            Tout (re)démarrage de la sortie coupe le son de test (voir getRestartCount). */
        bool setTestToneEnabled (bool shouldBeEnabled);

        /** Augmente à chaque (re)démarrage de la sortie audio. */
        std::uint32_t getRestartCount() const noexcept { return renderer.getRestartCount(); }

        AudioStatus getStatus() const;

        //==============================================================================
        // Decks (étape 5)

        /** Le deck doit jouer ce morceau (nullptr : plus de morceau). */
        void setDeckTrack (int deck, std::shared_ptr<const LoadedTrack> track);

        void deckPlayPause (int deck);
        void deckSetPlaying (int deck, bool shouldPlay);
        void deckCue (int deck, bool pressed);

        /** Va à une position du morceau, en secondes. */
        void deckSeek (int deck, double seconds);

        DeckPlaybackState getDeckState (int deck) const;

        //==============================================================================
        // Mixer (étape 6) : réglages écrits directement (valeurs atomiques), niveaux lus.

        MixerParameters& getMixerParameters() noexcept     { return renderer.getMixerParameters(); }
        const MixerMeters& getMixerMeters() const noexcept { return renderer.getMixerMeters(); }

    private:
        void audioDeviceIOCallbackWithContext (const float* const* inputChannelData,
                                               int numInputChannels,
                                               float* const* outputChannelData,
                                               int numOutputChannels,
                                               int numSamples,
                                               const juce::AudioIODeviceCallbackContext& context) override;
        void audioDeviceAboutToStart (juce::AudioIODevice* device) override;
        void audioDeviceStopped() override;

        void timerCallback() override;
        void fadeOutBeforeClosing();
        void enableHeadphoneOutputs();
        bool postDeckCommand (AudioCommand::Type type, int deck, double value = 0.0);

        juce::AudioDeviceManager deviceManager;
        AudioRenderer renderer;
        TrackHandOff handOff { renderer };
        juce::String openError;
        bool isInitialised = false;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioEngine)
    };
}
