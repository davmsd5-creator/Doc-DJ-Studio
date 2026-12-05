// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "DeckManager/TrackLoadingService.h"

#include <juce_events/juce_events.h>

#include <algorithm>

namespace docdj
{
    namespace
    {
        TrackLoadingService::Dispatcher messageThreadDispatcher()
        {
            return [] (std::function<void()> function)
            {
                juce::MessageManager::callAsync (std::move (function));
            };
        }
    }

    TrackLoadingService::TrackLoadingService (Dispatcher dispatcherToUse)
        : dispatcher (dispatcherToUse != nullptr ? std::move (dispatcherToUse) : messageThreadDispatcher()),
          pool (juce::ThreadPoolOptions{}
                    .withThreadName ("DOC DJ STUDIO chargement")
                    .withNumberOfThreads (2)
                    .withDesiredThreadPriority (juce::Thread::Priority::low))
    {
        formats.registerBasicFormats();
    }

    TrackLoadingService::~TrackLoadingService()
    {
        for (auto& weakTicket : tickets)
            if (auto ticket = weakTicket.lock())
                ticket->cancelled = true;

        // Chaque décodage vérifie l'annulation tous les 1,5 s de son : l'attente est courte.
        pool.removeAllJobs (true, 10000);
    }

    std::shared_ptr<TrackLoadingService::Ticket> TrackLoadingService::load (const juce::File& file,
                                                                             std::function<void (DecodeResult)> onFinished)
    {
        auto ticket = std::make_shared<Ticket>();

        tickets.erase (std::remove_if (tickets.begin(), tickets.end(),
                                       [] (const auto& weakTicket) { return weakTicket.expired(); }),
                       tickets.end());
        tickets.push_back (ticket);

        pool.addJob ([this, file, ticket, finished = std::move (onFinished)]
        {
            auto result = decodeTrack (formats, file, [&ticket] (float progress)
            {
                ticket->progress = progress;
                return ! ticket->cancelled.load();
            });

            if (ticket->cancelled)
                return;   // personne n'attend plus ce morceau : sa mémoire est libérée ici

            dispatcher ([finished, result]
            {
                finished (result);
            });
        });

        return ticket;
    }
}
