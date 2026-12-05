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

        // Bandeaux fixes : barre du haut, barre d'état, ligne effets + sampler.
        z.topBar    = r.removeFromTop (44);
        z.statusBar = r.removeFromBottom (24);

        // Colonne de droite : même largeur pour le sampler et les panneaux BPM / Stems.
        const int sideWidth = juce::jlimit (240, 360, area.getWidth() / 5);

        auto bottomRow = r.removeFromBottom (56);
        z.sampler = bottomRow.removeFromRight (sideWidth);
        z.effects = bottomRow;

        // Waveforms des decks, en haut.
        z.overview = r.removeFromTop (juce::jlimit (48, 96, r.getHeight() / 10));

        // Deck A, mixer au centre, Deck B.
        auto decksRow = r.removeFromTop (juce::roundToInt (r.getHeight() * 0.55));
        const int mixerWidth = juce::jlimit (220, 360, decksRow.getWidth() / 5);
        const int deckWidth  = (decksRow.getWidth() - mixerWidth) / 2;
        z.deckA = decksRow.removeFromLeft (deckWidth);
        z.deckB = decksRow.removeFromRight (deckWidth);
        z.mixer = decksRow;

        // Bibliothèque en bas, panneaux BPM manuel et Stems Mixer à droite.
        auto side = r.removeFromRight (sideWidth);
        z.library    = r;
        z.bpmPanel   = side.removeFromTop (juce::roundToInt (side.getHeight() * 0.45));
        z.stemsPanel = side;

        return z;
    }
}
