// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "Core/Formatting.h"

#include <cmath>

namespace docdj
{
    juce::String withDecimalComma (double value, int decimals)
    {
        return juce::String (value, decimals).replaceCharacter ('.', ',');
    }

    juce::String formatSampleRate (double sampleRate)
    {
        const auto kiloHertz = sampleRate / 1000.0;
        const auto rounded = std::round (kiloHertz);

        if (std::abs (kiloHertz - rounded) < 0.001)
            return juce::String ((int) rounded) + " kHz";

        return withDecimalComma (kiloHertz, 1) + " kHz";
    }

    juce::String formatMilliseconds (int samples, double sampleRate)
    {
        if (sampleRate <= 0.0)
            return "? ms";

        return withDecimalComma (samples * 1000.0 / sampleRate, 1) + " ms";
    }

    juce::String formatDuration (double seconds)
    {
        // Arrondi à la seconde la plus proche, comme sur les platines.
        const auto total = (juce::int64) std::llround (juce::jmax (0.0, seconds));
        const auto hours = total / 3600;
        const auto minutes = (total / 60) % 60;
        const auto secs = total % 60;

        if (hours > 0)
            return juce::String (hours) + ":" + juce::String (minutes).paddedLeft ('0', 2)
                   + ":" + juce::String (secs).paddedLeft ('0', 2);

        return juce::String (minutes) + ":" + juce::String (secs).paddedLeft ('0', 2);
    }
}
