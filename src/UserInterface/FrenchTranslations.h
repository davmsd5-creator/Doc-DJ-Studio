// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <juce_core/juce_core.h>

namespace docdj
{
    /** Traductions françaises des textes affichés par JUCE lui-même
        (fenêtre de choix de la sortie audio, messages d'erreur des pilotes),
        au format des fichiers de traduction de JUCE. */
    juce::String frenchTranslationsText();

    /** Active ces traductions pour toute l'application. */
    void installFrenchTranslations();

    /** Retire les traductions (à la fermeture de l'application). */
    void removeTranslations();
}
