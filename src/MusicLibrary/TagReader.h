// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <juce_core/juce_core.h>

namespace docdj
{
    /** Tags d'un fichier audio (TagLib). Sans tag de titre, le titre est le nom du fichier. */
    struct TrackTags
    {
        juce::String title, artist, album, genre, key;
        double durationSeconds = 0.0;
        double bpm = 0.0;   // tag BPM s'il y en a un
    };

    /** Lit les tags (thread de fond conseillé : le fichier est ouvert). Jamais d'exception. */
    TrackTags readTags (const juce::File& file);
}
