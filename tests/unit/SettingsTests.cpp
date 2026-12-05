// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include <catch2/catch_test_macros.hpp>

#include "Core/Text.h"
#include "Settings/AppSettings.h"
#include "UserInterface/FrenchTranslations.h"

TEST_CASE ("Le choix de la sortie audio est gardé d'un lancement à l'autre", "[reglages]")
{
    const juce::TemporaryFile temporary (".settings");
    const auto file = temporary.getFile();

    juce::XmlElement chosen ("DEVICESETUP");
    chosen.setAttribute ("deviceType", "CoreAudio");
    chosen.setAttribute ("audioOutputDeviceName", "DDJ-FLX10");
    chosen.setAttribute ("audioDeviceRate", 48000);
    chosen.setAttribute ("audioDeviceBufferSize", 256);

    {
        docdj::AppSettings firstLaunch (file);
        REQUIRE (firstLaunch.getAudioDeviceState() == nullptr);

        firstLaunch.setAudioDeviceState (&chosen);
        REQUIRE (firstLaunch.save());
        REQUIRE (file.existsAsFile());
    }

    {
        docdj::AppSettings secondLaunch (file);
        const auto restored = secondLaunch.getAudioDeviceState();

        REQUIRE (restored != nullptr);
        REQUIRE (restored->isEquivalentTo (&chosen, false));

        secondLaunch.setAudioDeviceState (nullptr);
        REQUIRE (secondLaunch.save());
    }

    {
        docdj::AppSettings thirdLaunch (file);
        REQUIRE (thirdLaunch.getAudioDeviceState() == nullptr);
    }
}

TEST_CASE ("Le fichier de réglages est rangé dans le dossier de DOC DJ STUDIO", "[reglages]")
{
    const docdj::AppSettings settings;
    const auto file = settings.getFile();

    REQUIRE (file.getFileName() == "DOC DJ STUDIO.settings");
    REQUIRE (file.getParentDirectory().getFileName() == "DOC DJ STUDIO");
}

TEST_CASE ("Les textes de la fenêtre audio de JUCE sont traduits en français", "[reglages][traductions]")
{
    using docdj::fr;

    const juce::LocalisedStrings strings (docdj::frenchTranslationsText(), false);

    REQUIRE (strings.getLanguageName() == fr ("Français"));
    REQUIRE (strings.getMappings().size() == 24);   // chaque ligne du fichier est bien lue

    REQUIRE (strings.translate ("Audio device type:") == "Type de pilote :");
    REQUIRE (strings.translate ("Output:") == "Sortie :");
    REQUIRE (strings.translate ("Sample rate:") == fr ("Fréquence :"));
    REQUIRE (strings.translate ("Audio buffer size:") == "Tampon audio :");
    REQUIRE (strings.translate ("Couldn't open the output device!") == fr ("Impossible d'ouvrir la sortie audio !"));

    // Le bouton « Test » de JUCE garde son nom : DOC DJ STUDIO le retrouve ainsi pour le cacher.
    REQUIRE (strings.translate ("Test") == "Test");
}
