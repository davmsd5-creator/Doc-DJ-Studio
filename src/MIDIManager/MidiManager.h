// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <deque>
#include <map>
#include <mutex>

#include <juce_audio_devices/juce_audio_devices.h>

#include "MIDIManager/MidiMapping.h"

namespace docdj
{
    class AudioEngine;
    class DeckManager;

    /** Le MIDI (étapes 18 et 19) : ouvre les contrôleurs branchés, applique les liens MIDI → commandes,
        MIDI Learn, et rallume les LED (PLAY, CUE, SYNC, hot cues…) sur le contrôleur.

        Thread MIDI : les réglages continus (faders, boutons rotatifs, jog) sont écrits tout de suite
        (valeurs atomiques) ; les appuis passent au thread de l'interface (quelques millisecondes).
        Un DDJ-FLX10 branché sans réglage enregistré reçoit son préréglage tout seul. */
    class MidiManager final : public juce::ChangeBroadcaster,
                              private juce::MidiInputCallback,
                              private juce::AsyncUpdater,
                              private juce::Timer
    {
    public:
        MidiManager (AudioEngine& engine, DeckManager& decks, juce::File mappingFile);
        ~MidiManager() override;

        /** Ouvre les entrées et sorties MIDI branchées (appelé aussi toutes les 2 s). */
        void refreshDevices();
        juce::StringArray getOpenInputs() const;

        MidiMapping getMapping() const;
        void setMapping (const MidiMapping& mapping, bool save = true);
        void clearControl (const juce::String& control);

        /** MIDI Learn : le prochain bouton ou fader touché sur le contrôleur est relié à cette commande. */
        void startLearning (const juce::String& control);
        void cancelLearning();
        juce::String getLearningControl() const;

        /** Dernier message reçu, pour la fenêtre MIDI (« Note 11 · canal 1 · 127 »). */
        juce::String getLastMessage() const;

        /** Bibliothèque : parcourir et charger (branchés par l'interface). */
        std::function<void (int delta)> onBrowse;
        std::function<void (int deck)> onLoadSelected;
        /** Pads de performance (onglets STEMS et SAMPLER des decks) : appui, et état pour les voyants. */
        std::function<void (int deck, int tab, int function)> onPad;
        std::function<bool (int deck, int tab, int function)> isPadOn;

        /** Traite un message comme s'il venait d'un contrôleur (tests). */
        void handleMessage (const juce::MidiMessage& message, bool runEventsNow);

        /** Tours de jog par « tick » reçu (le DDJ-FLX10 en envoie 5760 par tour). */
        static constexpr double jogTicksPerTurn = 5760.0;

    private:
        struct Event
        {
            juce::String control;
            float value = 0.0f;
            bool pressed = false;
        };

        void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage&) override;
        void handleAsyncUpdate() override;
        void timerCallback() override;

        /** Réglage continu : écrit tout de suite (n'importe quel thread). Renvoie false si c'est un événement. */
        bool applyContinuous (const juce::String& control, MidiControlKind kind, float value, int delta);
        void applyEvent (const Event& event);
        void sendFeedback();

        AudioEngine& engine;
        DeckManager& decks;
        const juce::File mappingFile;

        mutable std::mutex lock;
        MidiMapping mapping;
        juce::String learning, lastMessage;
        std::deque<Event> events;
        std::map<int, int> msbValues;   // (status << 8 | cc) → dernier MSB reçu

        juce::OwnedArray<juce::MidiInput> inputs;
        juce::OwnedArray<juce::MidiOutput> outputs;
        std::map<int, int> sentLeds;     // (status << 8 | note) → dernière valeur envoyée
        int ticks = 0;
        bool hadUserMapping = false;

        JUCE_DECLARE_NON_COPYABLE (MidiManager)
    };
}
