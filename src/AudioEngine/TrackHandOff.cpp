// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "AudioEngine/TrackHandOff.h"

#include <algorithm>

namespace docdj
{
    TrackHandOff::TrackHandOff (AudioRenderer& rendererToUse)
        : renderer (rendererToUse)
    {
    }

    void TrackHandOff::setTrack (int deck, std::shared_ptr<const LoadedTrack> track)
    {
        auto& slot = slots[(size_t) deck];
        slot.wanted = std::move (track);
        slot.waitingToBeSent = true;
        trySend (deck);
    }

    bool TrackHandOff::trySend (int deck)
    {
        auto& slot = slots[(size_t) deck];

        if (! slot.waitingToBeSent)
            return true;

        const auto number = lastNumber + 1;

        if (! renderer.post (AudioCommand::load (deck, slot.wanted.get(), number)))
            return false;   // file pleine : on réessaiera dans update()

        lastNumber = number;

        if (slot.sent != nullptr && slot.sent != slot.wanted)
            retired.push_back ({ std::move (slot.sent), number });

        slot.sent = slot.wanted;
        slot.number = number;
        slot.waitingToBeSent = false;
        return true;
    }

    void TrackHandOff::update()
    {
        for (int deck = 0; deck < kMaxDecks; ++deck)
            trySend (deck);

        const auto applied = renderer.getAppliedTrackNumber();

        retired.erase (std::remove_if (retired.begin(), retired.end(),
                                       [applied] (const Retired& r) { return r.replacedBy <= applied; }),
                       retired.end());
    }

    const std::shared_ptr<const LoadedTrack>& TrackHandOff::getTrack (int deck) const noexcept
    {
        return slots[(size_t) deck].sent;
    }

    std::uint64_t TrackHandOff::getNumber (int deck) const noexcept
    {
        return slots[(size_t) deck].number;
    }

    void TrackHandOff::releaseAllAtShutdown()
    {
        retired.clear();

        for (auto& slot : slots)
            slot = {};
    }

    void StemsHandOff::setStems (int deck, std::shared_ptr<const StemSet> stems)
    {
        auto& slot = slots[(size_t) deck];
        slot.wanted = std::move (stems);
        slot.waiting = true;
        trySend (deck);
    }

    bool StemsHandOff::trySend (int deck)
    {
        auto& slot = slots[(size_t) deck];
        if (! slot.waiting)
            return true;
        const auto number = lastNumber + 1;
        auto command = AudioCommand::forDeck (AudioCommand::Type::setStems, deck, 0.0, 0.0, number);
        command.track = slot.wanted.get();
        if (! renderer.post (command))
            return false;
        lastNumber = number;
        if (slot.sent != nullptr && slot.sent != slot.wanted)
            retired.push_back ({ std::move (slot.sent), number });
        slot.sent = slot.wanted;
        slot.waiting = false;
        return true;
    }

    void StemsHandOff::update()
    {
        for (int deck = 0; deck < kMaxDecks; ++deck)
            trySend (deck);
        const auto applied = renderer.getAppliedStemsNumber();
        retired.erase (std::remove_if (retired.begin(), retired.end(),
                                       [applied] (const Retired& r) { return r.replacedBy <= applied; }),
                       retired.end());
    }
}
