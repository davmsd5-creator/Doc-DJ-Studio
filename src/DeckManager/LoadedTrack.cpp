// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "DeckManager/LoadedTrack.h"
#include "Core/Formatting.h"
#include "Core/Text.h"

namespace docdj
{
    juce::String describeTrack (const TrackInfo& info)
    {
        juce::StringArray parts;
        parts.add (formatDuration (info.getDurationSeconds()));
        parts.add (info.formatLabel);
        parts.add (formatSampleRate (info.sampleRate));

        if (info.sourceChannels == 1)
            parts.add ("mono");
        else if (info.sourceChannels == 2)
            parts.add (fr ("stéréo"));
        else
            parts.add (juce::String (info.sourceChannels) + fr (" canaux (1 et 2 utilisés)"));

        if (info.bitsPerSample > 0)
            parts.add (juce::String (info.bitsPerSample) + " bits");

        return parts.joinIntoString (fr (" · "));
    }
}
