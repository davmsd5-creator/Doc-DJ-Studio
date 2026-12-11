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
        double sampleRate = 0.0;  // fréquence du morceau

        double nativeBpm = 0.0;   // BPM d'origine (0 = inconnu)
        double bpm = 0.0;         // BPM actuel
        double pitchPercent = 0.0;
        double beats = 0.0;       // temps depuis le 1er temps de la grille
        double firstBeat = 0.0;   // en secondes
        SyncStatus syncStatus = SyncStatus::off;
        bool keyLock = false, scratching = false, looping = false, stemsActive = false;
        double loopStart = -1.0, loopEnd = -1.0;                       // en secondes
        std::array<double, DeckPlayer::numHotCues> hotCues {};        // en secondes, -1 = vide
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

        /** Commande d'un deck (hot cues, boucles, grille...) : voir AudioCommand. */
        bool deckCommand (AudioCommand::Type type, int deck, double value = 0.0, double value2 = 0.0, std::uint64_t number = 0);
        /** Grille d'un deck : BPM d'origine (0 = inconnu) et 1er temps, en secondes. */
        void setDeckBeatgrid (int deck, double nativeBpm, double firstBeatSeconds);
        /** Hot cue n à une position donnée (en secondes ; négatif = effacer). */
        void setDeckHotCue (int deck, int index, double seconds);
        bool clockCommand (AudioCommand::Type type, double value = 0.0);

        DeckControls& getDeckControls (int deck) noexcept          { return renderer.getDeckControls (deck); }
        ClockParameters& getClockParameters() noexcept              { return renderer.getClockParameters(); }
        const ClockFeedback& getClockFeedback() const noexcept      { return renderer.getClockFeedback(); }
        /** Stems du morceau d'un deck (nullptr : le morceau d'origine). */
        void setDeckStems (int deck, std::shared_ptr<const StemSet> stems) { stemsHandOff.set (deck, std::move (stems)); }
        const std::shared_ptr<const StemSet>& getDeckStems (int deck) const noexcept { return stemsHandOff.get (deck); }

        /** Sampler : son d'un emplacement (nullptr : vide), jouer / arrêter, volume, état. */
        void setSample (int slot, std::shared_ptr<const SampleSound> sound) { sampleHandOff.set (slot, std::move (sound)); }
        const std::shared_ptr<const SampleSound>& getSample (int slot) const noexcept { return sampleHandOff.get (slot); }
        void triggerSample (int slot, bool play)
        {
            renderer.post (AudioCommand::forDeck (AudioCommand::Type::triggerSample, slot, play ? 1.0 : 0.0));
        }
        SamplerParameters& getSamplerParameters() noexcept { return renderer.getSamplerParameters(); }
        bool isSamplePlaying (int slot) const noexcept { return renderer.isSamplePlaying (slot); }

        /** Effets (étape 17) : 2 unités. */
        FxParameters& getFxParameters (int unit) noexcept { return renderer.getFxParameters (unit); }
        FxParameters& getPadFxParameters (int deck, int slot) noexcept { return renderer.getPadFxParameters (deck, slot); }

        /** Le morceau que le thread audio a (ou va avoir) sur ce deck. */
        std::shared_ptr<const LoadedTrack> getDeckTrack (int deck) const;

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
        StemsHandOff stemsHandOff { renderer, AudioCommand::Type::setStems };
        SampleHandOff sampleHandOff { renderer, AudioCommand::Type::loadSample };
        juce::String openError;
        bool isInitialised = false;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioEngine)
    };
}
