// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "UserInterface/FrenchTranslations.h"
#include "Core/Text.h"

namespace docdj
{
    juce::String frenchTranslationsText()
    {
        // Le bouton « Test » de JUCE n'est pas traduit : DOC DJ STUDIO le cache
        // et utilise son propre son de test (voir AudioSettingsComponent).
        return fr (R"TXT(
language: Français
countries: fr be ch lu mc ca

"Audio device type:" = "Type de pilote :"
"Device:" = "Périphérique :"
"Output:" = "Sortie :"
"Input:" = "Entrée :"
"Sample rate:" = "Fréquence :"
"Audio buffer size:" = "Tampon audio :"
"Active output channels:" = "Canaux de sortie :"
"Active input channels:" = "Canaux d'entrée :"
"(no audio output channels found)" = "(aucun canal de sortie trouvé)"
"(no audio input channels found)" = "(aucun canal d'entrée trouvé)"
"none" = "aucun"
"Show advanced settings..." = "Réglages avancés..."
"Control Panel" = "Panneau du pilote"
"Opens the device's own control panel" = "Ouvre le panneau de réglages du pilote"
"Reset Device" = "Réinitialiser"
"Resets the audio interface - sometimes needed after changing a device's properties in its custom control panel" = "Réinitialise la carte son, parfois utile après un changement dans son propre panneau de réglages"
"Error when trying to open audio device!" = "Erreur à l'ouverture de la sortie audio !"
"Failed to set buffer size" = "Impossible de régler le tampon"
"Failed to set sample rate" = "Impossible de régler la fréquence"
"Failed to start device" = "Impossible de démarrer la sortie audio"
"No matching sample rates" = "Aucune fréquence compatible"
"Couldn't open the output device!" = "Impossible d'ouvrir la sortie audio !"
"Couldn't open the output device (buffer size mismatch)" = "Impossible d'ouvrir la sortie audio (taille de tampon refusée)"
"Couldn't start the output device!" = "Impossible de démarrer la sortie audio !"
)TXT");
    }

    void installFrenchTranslations()
    {
        // JUCE garde ces traductions et les supprimera lui-même.
        juce::LocalisedStrings::setCurrentMappings (new juce::LocalisedStrings (frenchTranslationsText(), false));
    }

    void removeTranslations()
    {
        juce::LocalisedStrings::setCurrentMappings (nullptr);
    }
}
