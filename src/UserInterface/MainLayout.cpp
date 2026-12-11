// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "UserInterface/MainLayout.h"

namespace docdj
{
    LayoutZones computeMainLayout (juce::Rectangle<int> area)
    {
        LayoutZones z;
        const auto w = area.getWidth(), h = area.getHeight();
        z.topBar = area.removeFromTop (44);
        z.statusBar = area.removeFromBottom (24);
        z.overview = area.removeFromTop (juce::jlimit (70, 190, h / 8));

        const auto centreWidth = juce::jlimit (230, 360, w / 5);
        const auto sideWidth = (area.getWidth() - centreWidth) / 2;

        auto decks = area.removeFromTop (juce::jlimit (210, 400, h * 32 / 100));
        z.deckA = decks.removeFromLeft (sideWidth);
        z.deckB = decks.removeFromRight (sideWidth);
        z.mixer = decks;

        auto pads = area.removeFromTop (juce::jlimit (118, 210, h * 18 / 100));
        z.padsA = pads.removeFromLeft (sideWidth);
        z.padsB = pads.removeFromRight (sideWidth);
        z.effects = pads;

        z.side = area.removeFromRight (juce::jlimit (300, 460, w * 26 / 100));
        z.library = area;
        return z;
    }
}
