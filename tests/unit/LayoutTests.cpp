// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "UserInterface/MainLayout.h"

#include <vector>

namespace
{
    std::vector<juce::Rectangle<int>> allZones (const docdj::LayoutZones& z)
    {
        return { z.topBar,  z.overview,  z.deckA,      z.mixer,   z.deckB,    z.library,
                 z.bpmPanel, z.stemsPanel, z.effects, z.sampler, z.statusBar };
    }
}

TEST_CASE ("La disposition remplit toute la fenetre, sans chevauchement", "[layout]")
{
    // Tailles courantes, plus un petit ecran de portable Windows (1366 x 768 a 125 %).
    const auto [width, height] = GENERATE (std::pair (1280, 720), std::pair (1440, 900), std::pair (1920, 1080),
                                           std::pair (2560, 1440), std::pair (1093, 614));

    const juce::Rectangle<int> area (0, 0, width, height);
    const auto zones = allZones (docdj::computeMainLayout (area));

    long long totalArea = 0;

    for (size_t i = 0; i < zones.size(); ++i)
    {
        INFO ("zone " << i << " pour une fenetre de " << width << " x " << height);
        REQUIRE_FALSE (zones[i].isEmpty());
        REQUIRE (area.contains (zones[i]));

        totalArea += (long long) zones[i].getWidth() * zones[i].getHeight();

        for (size_t j = i + 1; j < zones.size(); ++j)
            REQUIRE_FALSE (zones[i].intersects (zones[j]));
    }

    REQUIRE (totalArea == (long long) width * height);
}

TEST_CASE ("Les decks A et B ont la meme taille, de part et d'autre du mixer", "[layout]")
{
    const auto z = docdj::computeMainLayout ({ 0, 0, 1440, 900 });

    REQUIRE (z.deckA.getWidth() == z.deckB.getWidth());
    REQUIRE (z.deckA.getHeight() == z.deckB.getHeight());
    REQUIRE (z.deckA.getRight() == z.mixer.getX());
    REQUIRE (z.mixer.getRight() == z.deckB.getX());
}

TEST_CASE ("Le sampler est aligne sous les panneaux BPM manuel et Stems", "[layout]")
{
    const auto z = docdj::computeMainLayout ({ 0, 0, 1440, 900 });

    REQUIRE (z.bpmPanel.getX() == z.sampler.getX());
    REQUIRE (z.bpmPanel.getRight() == z.sampler.getRight());
    REQUIRE (z.stemsPanel.getBottom() == z.sampler.getY());
}
