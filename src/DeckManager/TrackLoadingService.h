// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <atomic>
#include <functional>
#include <memory>
#include <vector>

#include "DeckManager/TrackDecoder.h"

namespace docdj
{
    /** Décode les morceaux en arrière-plan (2 threads de priorité basse : un chargement
        par deck en même temps), sans jamais bloquer l'interface ni le thread audio.

        À utiliser depuis le thread de l'interface.
    */
    class TrackLoadingService
    {
    public:
        /** Fait exécuter une fonction par le thread de l'interface.
            Par défaut : juce::MessageManager::callAsync. Les tests en fournissent un autre. */
        using Dispatcher = std::function<void (std::function<void()>)>;

        /** Suivi d'un chargement, partagé entre le deck et le thread de chargement. */
        struct Ticket
        {
            std::atomic<bool> cancelled { false };
            std::atomic<float> progress { 0.0f };
        };

        explicit TrackLoadingService (Dispatcher dispatcher = {});

        /** Annule les chargements en cours et attend que les threads aient fini. */
        ~TrackLoadingService();

        juce::AudioFormatManager& getFormats() noexcept { return formats; }

        /** Lance le décodage du fichier. onFinished est appelé plus tard sur le thread
            de l'interface, avec le résultat, sauf si le chargement a été annulé entre-temps. */
        std::shared_ptr<Ticket> load (const juce::File& file, std::function<void (DecodeResult)> onFinished);

    private:
        juce::AudioFormatManager formats;
        Dispatcher dispatcher;
        std::vector<std::weak_ptr<Ticket>> tickets;   // pour tout annuler à la fermeture

        // Déclaré en dernier, donc détruit en premier : les threads s'arrêtent avant
        // que le reste (formats, dispatcher) ne disparaisse.
        juce::ThreadPool pool;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TrackLoadingService)
    };
}
