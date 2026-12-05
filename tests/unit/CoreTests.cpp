// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include <catch2/catch_test_macros.hpp>

#include "Core/BuildInfo.h"
#include "Core/Constants.h"
#include "Core/SystemInfo.h"
#include "Core/Text.h"

TEST_CASE ("Le moteur est prevu pour 4 decks, dont 2 actifs au depart", "[core]")
{
    STATIC_REQUIRE (docdj::kMaxDecks == 4);
    STATIC_REQUIRE (docdj::kDefaultActiveDecks == 2);
    STATIC_REQUIRE (docdj::kMinWindowWidth <= docdj::kDefaultWindowWidth);
    STATIC_REQUIRE (docdj::kMinWindowHeight <= docdj::kDefaultWindowHeight);
}

TEST_CASE ("Les informations de version sont remplies", "[core]")
{
    REQUIRE (juce::String (docdj::build::productName) == "DOC DJ STUDIO");
    REQUIRE (juce::String (docdj::build::version).matchesWildcard ("*.*.*", true));
    REQUIRE (juce::String (docdj::build::sourceUrl).startsWith ("https://github.com/"));
    REQUIRE (juce::String (docdj::build::juceVersion).startsWith ("9."));
}

TEST_CASE ("Le systeme et le processeur sont reconnus", "[core]")
{
    REQUIRE (docdj::system::operatingSystemName().isNotEmpty());
    REQUIRE (docdj::system::processorArchitecture().isNotEmpty());
    REQUIRE (docdj::system::summary().contains (docdj::system::processorArchitecture()));
}

TEST_CASE ("Les textes accentues restent intacts", "[core]")
{
    const auto text = docdj::fr ("À venir · étape 11");

    REQUIRE (text.length() == 18);
    REQUIRE (text.startsWithChar (0x00c0)); // « À »
    REQUIRE (text.containsChar (0x00e9));   // « é »
}
