// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <juce_core/juce_core.h>

namespace docdj
{
    /** Convertit un texte UTF-8 (avec accents) en juce::String.

        Les fichiers sources sont en UTF-8 : tout texte affiché en français
        passe par fr ("..."), pour que les accents s'affichent correctement
        sur macOS comme sur Windows.
    */
    inline juce::String fr (const char* utf8Text)
    {
        return juce::String::fromUTF8 (utf8Text);
    }
}
