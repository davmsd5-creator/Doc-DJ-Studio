// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "UserInterface/MainLayout.h"

namespace docdj
{
    LayoutZones computeMainLayout (juce::Rectangle<int> area)
    {
        LayoutZones z;
        auto r = area;

        z.topBar    = r.removeFromTop (44);
        z.statusBar = r.removeFromBottom (24);

        // En bas : effets, et sampler sous la colonne de droite.
        const int sideWidth = juce::jlimit (240, 360, area.getWidth() / 5);
        auto bottomRow = r.removeFromBottom (juce::jlimit (80, 130, r.getHeight() / 7));
        z.sampler = bottomRow.removeFromRight (sideWidth);
        z.effects = bottomRow;

        // Colonne de droite : BPM manuel (horloge Master) puis Stems Mixer.
        auto side = r.removeFromRight (sideWidth);
        z.bpmPanel   = side.removeFromTop (juce::roundToInt (side.getHeight() * 0.42));
        z.stemsPanel = side;

        // Waveforms des deux decks, puis decks et mixer, puis bibliothèque.
        z.overview = r.removeFromTop (juce::jlimit (90, 220, r.getHeight() / 5));
        const int decksHeight = juce::jlimit (juce::jmin (300, r.getHeight()), 440, juce::roundToInt (r.getHeight() * 0.62));
        auto decksRow = r.removeFromTop (decksHeight);
        const int mixerWidth = juce::jlimit (220, 360, decksRow.getWidth() / 5);
        const int deckWidth  = (decksRow.getWidth() - mixerWidth) / 2;
        z.deckA = decksRow.removeFromLeft (deckWidth);
        z.deckB = decksRow.removeFromRight (deckWidth);
        z.mixer = decksRow;
        z.library = r;
        return z;
    }
}
