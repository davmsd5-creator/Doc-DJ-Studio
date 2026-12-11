// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "DeckManager/Deck.h"

namespace docdj
{
    Deck::Deck (int deckIndex, TrackLoadingService& trackLoader)
        : index (deckIndex),
          loader (trackLoader)
    {
        jassert (index >= 0 && index < 26);
    }

    Deck::~Deck()
    {
        cancelLoading();
    }

    juce::String Deck::getName() const
    {
        return juce::String ("DECK ") + juce::String::charToString ((juce::juce_wchar) ('A' + index));
    }

    float Deck::getLoadingProgress() const noexcept
    {
        if (ticket != nullptr)
            return ticket->progress.load();

        return state == State::loaded ? 1.0f : 0.0f;
    }

    void Deck::setKey (const juce::String& newKey)
    {
        if (newKey == key)
            return;
        key = newKey;
        listeners.call ([this] (Listener& l) { l.deckChanged (*this); });
    }

    void Deck::load (const juce::File& fileToLoad)
    {
        cancelLoading();

        track.reset();   // la mémoire de l'ancien morceau est libérée tout de suite
        errorMessage.clear();
        file = fileToLoad;

        const auto number = ++loadNumber;
        const juce::WeakReference<Deck> weakThis (this);

        ticket = loader.load (fileToLoad, [weakThis, number] (DecodeResult result)
        {
            // Le deck a pu être détruit pendant le chargement (fermeture de l'application).
            if (auto* deck = weakThis.get())
                deck->finishLoading (number, std::move (result));
        });

        key.clear();
        setState (State::loading);
    }

    void Deck::eject()
    {
        cancelLoading();
        ++loadNumber;   // un résultat encore en route sera ignoré

        track.reset();
        file = juce::File();
        errorMessage.clear();
        key.clear();
        setState (State::empty);
    }

    void Deck::finishLoading (std::uint64_t number, DecodeResult result)
    {
        if (number != loadNumber || state != State::loading)
            return;   // résultat d'un chargement remplacé ou annulé entre-temps

        ticket.reset();

        if (result.succeeded())
        {
            track = std::move (result.track);
            setState (State::loaded);
        }
        else
        {
            errorMessage = result.errorMessage;
            setState (State::failed);
        }
    }

    void Deck::cancelLoading()
    {
        if (ticket != nullptr)
            ticket->cancelled = true;

        ticket.reset();
    }

    void Deck::setState (State newState)
    {
        state = newState;
        listeners.call ([this] (Listener& listener) { listener.deckChanged (*this); });
    }
}
