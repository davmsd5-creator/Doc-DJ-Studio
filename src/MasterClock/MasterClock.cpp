// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "MasterClock/MasterClock.h"

#include <cmath>

namespace docdj
{
    void MasterClock::update (ClockSource source, double manualBpm, const DeckClockInfo& deckA, const DeckClockInfo& deckB) noexcept
    {
        if (source == ClockSource::deckA || source == ClockSource::deckB)
        {
            const auto& deck = source == ClockSource::deckA ? deckA : deckB;
            if (deck.bpm > 0.0)
            {
                bpm = deck.bpm;
                if (deck.playing)
                    freeBeats = deck.beats;   // le volant suit le deck tant qu'il joue
            }
            else
            {
                bpm = 0.0;   // deck sans tempo connu : pas de référence
            }
        }
        else
        {
            bpm = manualBpm > 0.0 ? manualBpm : 0.0;
        }
        beats = freeBeats;
    }

    void MasterClock::advance (int numSamples) noexcept
    {
        if (bpm > 0.0)
            freeBeats += (double) numSamples / rate * bpm / 60.0;
        beats = freeBeats;   // ce qu'on publie correspond à la fin du bloc, comme la position des decks
    }

    void MasterClock::alignBeat() noexcept
    {
        freeBeats = std::round (freeBeats);
        beats = freeBeats;
    }
}
