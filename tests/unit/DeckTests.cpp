// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Tests des decks (étape 4) : chargement en arrière-plan, remplacement,
// éjection, fermeture pendant un chargement.

#include <catch2/catch_test_macros.hpp>

#include <functional>
#include <mutex>
#include <vector>

#include "Core/Text.h"
#include "DeckManager/DeckManager.h"
#include "TestAudioFiles.h"

using docdj::Deck;
using docdj::fr;

namespace
{
    /** Remplace la boucle de messages de l'interface : les résultats des chargements
        attendent ici, et le test les fait passer quand il veut. */
    class ManualDispatcher
    {
    public:
        docdj::TrackLoadingService::Dispatcher make()
        {
            return [this] (std::function<void()> function)
            {
                const std::scoped_lock lock (mutex);
                pending.push_back (std::move (function));
            };
        }

        void runPending()
        {
            std::vector<std::function<void()>> now;

            {
                const std::scoped_lock lock (mutex);
                now.swap (pending);
            }

            for (auto& function : now)
                function();
        }

        /** Fait passer les résultats jusqu'à ce que la condition soit vraie (10 s au plus). */
        bool runUntil (const std::function<bool()>& condition)
        {
            const auto deadline = juce::Time::getMillisecondCounter() + 10000;

            for (;;)
            {
                runPending();

                if (condition())
                    return true;

                if (juce::Time::getMillisecondCounter() > deadline)
                    return false;

                juce::Thread::sleep (2);
            }
        }

        /** Laisse tourner un moment, pour vérifier qu'aucun résultat inattendu n'arrive. */
        void runFor (int milliseconds)
        {
            const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) milliseconds;

            while (juce::Time::getMillisecondCounter() < end)
            {
                runPending();
                juce::Thread::sleep (2);
            }

            runPending();
        }

    private:
        std::mutex mutex;
        std::vector<std::function<void()>> pending;
    };

    struct RecordingListener final : Deck::Listener
    {
        std::vector<Deck::State> states;

        void deckChanged (Deck& deck) override
        {
            states.push_back (deck.getState());
        }
    };
}

//==============================================================================
TEST_CASE ("Il y a 4 emplacements de decks, dont 2 utilisés", "[decks]")
{
    ManualDispatcher dispatcher;
    docdj::DeckManager manager (dispatcher.make());

    REQUIRE (docdj::DeckManager::getNumActiveDecks() == 2);
    REQUIRE (manager.getDeck (0).getName() == "DECK A");
    REQUIRE (manager.getDeck (1).getName() == "DECK B");
    REQUIRE (manager.getDeck (3).getName() == "DECK D");

    for (int i = 0; i < docdj::kMaxDecks; ++i)
    {
        REQUIRE (manager.getDeck (i).getIndex() == i);
        REQUIRE (manager.getDeck (i).getState() == Deck::State::empty);
        REQUIRE (manager.getDeck (i).getTrack() == nullptr);
    }
}

TEST_CASE ("Un morceau se charge en arrière-plan", "[decks]")
{
    const juce::TemporaryFile temporary (".wav");
    REQUIRE (docdj::test::writeWav (temporary.getFile(), 1.0));

    ManualDispatcher dispatcher;
    docdj::DeckManager manager (dispatcher.make());
    auto& deck = manager.getDeck (0);

    RecordingListener listener;
    deck.addListener (&listener);

    deck.load (temporary.getFile());

    // Tout de suite : l'interface sait que le chargement a commencé.
    REQUIRE (deck.getState() == Deck::State::loading);
    REQUIRE (deck.getFile() == temporary.getFile());
    REQUIRE (listener.states == std::vector<Deck::State> { Deck::State::loading });

    REQUIRE (dispatcher.runUntil ([&deck] { return deck.getState() != Deck::State::loading; }));

    REQUIRE (deck.getState() == Deck::State::loaded);
    REQUIRE (listener.states == std::vector<Deck::State> { Deck::State::loading, Deck::State::loaded });
    REQUIRE (deck.getTrack() != nullptr);
    REQUIRE (deck.getTrack()->info.lengthInSamples == 44100);
    REQUIRE (juce::exactlyEqual (deck.getLoadingProgress(), 1.0f));
    REQUIRE (deck.getErrorMessage().isEmpty());

    // L'autre deck n'a pas bougé.
    REQUIRE (manager.getDeck (1).getState() == Deck::State::empty);

    deck.eject();
    REQUIRE (deck.getState() == Deck::State::empty);
    REQUIRE (deck.getTrack() == nullptr);
    REQUIRE (deck.getFile() == juce::File());

    deck.removeListener (&listener);
}

TEST_CASE ("Un fichier introuvable met le deck en échec, avec un message", "[decks]")
{
    ManualDispatcher dispatcher;
    docdj::DeckManager manager (dispatcher.make());
    auto& deck = manager.getDeck (1);

    deck.load (juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("docdj-absent.wav"));
    REQUIRE (dispatcher.runUntil ([&deck] { return deck.getState() != Deck::State::loading; }));

    REQUIRE (deck.getState() == Deck::State::failed);
    REQUIRE (deck.getTrack() == nullptr);
    REQUIRE (deck.getErrorMessage() == fr ("Fichier introuvable : « docdj-absent.wav »"));
}

TEST_CASE ("Un nouveau chargement remplace celui en cours", "[decks]")
{
    const juce::TemporaryFile longTrack (".wav"), shortTrack (".wav");
    REQUIRE (docdj::test::writeWav (longTrack.getFile(), 30.0));
    REQUIRE (docdj::test::writeWav (shortTrack.getFile(), 0.5));

    ManualDispatcher dispatcher;
    docdj::DeckManager manager (dispatcher.make());
    auto& deck = manager.getDeck (0);

    deck.load (longTrack.getFile());
    deck.load (shortTrack.getFile());   // change d'avis tout de suite

    REQUIRE (dispatcher.runUntil ([&deck] { return deck.getState() != Deck::State::loading; }));
    REQUIRE (deck.getState() == Deck::State::loaded);
    REQUIRE (deck.getTrack()->info.file == shortTrack.getFile());

    // Si l'ancien chargement finit quand même, son résultat est ignoré.
    dispatcher.runFor (300);
    REQUIRE (deck.getTrack()->info.file == shortTrack.getFile());
}

TEST_CASE ("Éjecter pendant le chargement l'annule", "[decks]")
{
    const juce::TemporaryFile longTrack (".wav");
    REQUIRE (docdj::test::writeWav (longTrack.getFile(), 30.0));

    ManualDispatcher dispatcher;
    docdj::DeckManager manager (dispatcher.make());
    auto& deck = manager.getDeck (0);

    deck.load (longTrack.getFile());
    deck.eject();

    REQUIRE (deck.getState() == Deck::State::empty);

    dispatcher.runFor (300);
    REQUIRE (deck.getState() == Deck::State::empty);
    REQUIRE (deck.getTrack() == nullptr);
}

TEST_CASE ("Fermer l'application pendant un chargement ne plante pas", "[decks]")
{
    const juce::TemporaryFile longTrack (".wav");
    REQUIRE (docdj::test::writeWav (longTrack.getFile(), 30.0));

    ManualDispatcher dispatcher;

    {
        docdj::DeckManager manager (dispatcher.make());
        manager.getDeck (0).load (longTrack.getFile());
        manager.getDeck (1).load (longTrack.getFile());
    }   // les decks et leurs threads disparaissent ici

    // Un résultat arrivé juste avant la fermeture vise un deck qui n'existe plus : il est ignoré.
    dispatcher.runFor (50);
    SUCCEED ("aucun plantage");
}
