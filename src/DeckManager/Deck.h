// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <cstdint>

#include "DeckManager/TrackLoadingService.h"

namespace docdj
{
    /** Un deck, vu depuis l'interface : le morceau chargé et l'état du chargement.

        La lecture (Play, Cue...) arrive à l'étape 5 dans le moteur audio.
        À utiliser depuis le thread de l'interface uniquement.
    */
    class Deck
    {
    public:
        enum class State
        {
            empty,     // aucun morceau
            loading,   // décodage en cours en arrière-plan
            loaded,    // morceau prêt en mémoire
            failed,    // le dernier chargement a échoué (voir getErrorMessage)
        };

        class Listener
        {
        public:
            virtual ~Listener() = default;

            /** L'état, le morceau ou le message d'erreur a changé. */
            virtual void deckChanged (Deck& deck) = 0;
        };

        /** index : 0 pour le Deck A, 1 pour le B, jusqu'à 3 pour le D. */
        Deck (int index, TrackLoadingService& loader);

        /** Annule un chargement en cours. */
        ~Deck();

        int getIndex() const noexcept { return index; }

        /** « DECK A », « DECK B »... */
        juce::String getName() const;

        State getState() const noexcept { return state; }

        /** Avancement du chargement, de 0 à 1. */
        float getLoadingProgress() const noexcept;

        /** Fichier chargé, en cours de chargement ou en échec (vide si le deck est vide). */
        const juce::File& getFile() const noexcept { return file; }

        /** Morceau en mémoire (nullptr si aucun). */
        std::shared_ptr<const LoadedTrack> getTrack() const noexcept { return track; }

        const juce::String& getErrorMessage() const noexcept { return errorMessage; }

        /** Tonalité du morceau (bibliothèque ou analyse), « 8A · Am ». Vide si inconnue. */
        const juce::String& getKey() const noexcept { return key; }
        void setKey (const juce::String& newKey);

        /** Charge un fichier. Le morceau précédent est retiré tout de suite, et un
            chargement déjà en cours sur ce deck est annulé. */
        void load (const juce::File& fileToLoad);

        /** Retire le morceau, ou annule le chargement en cours. */
        void eject();

        void addListener (Listener* listener)    { listeners.add (listener); }
        void removeListener (Listener* listener) { listeners.remove (listener); }

    private:
        void finishLoading (std::uint64_t number, DecodeResult result);
        void cancelLoading();
        void setState (State newState);

        const int index;
        TrackLoadingService& loader;

        State state = State::empty;
        juce::File file;
        std::shared_ptr<const LoadedTrack> track;
        std::shared_ptr<TrackLoadingService::Ticket> ticket;
        std::uint64_t loadNumber = 0;   // un résultat qui n'a pas le dernier numéro est ignoré
        juce::String errorMessage;
        juce::String key;
        juce::ListenerList<Listener> listeners;

        JUCE_DECLARE_WEAK_REFERENCEABLE (Deck)
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Deck)
    };
}
