// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "AudioEngine/AudioStatus.h"
#include "Core/Text.h"

#include <cmath>

namespace docdj
{
    namespace
    {
        juce::String withDecimalComma (double value, int decimals)
        {
            return juce::String (value, decimals).replaceCharacter ('.', ',');
        }

        juce::String formatCpu (double cpuLoad)
        {
            const auto percent = juce::roundToInt (cpuLoad * 100.0);
            return percent < 1 ? fr ("CPU < 1 %") : "CPU " + juce::String (percent) + " %";
        }

        juce::String formatXruns (int count)
        {
            return juce::String (count) + (count > 1 ? fr (" décrochages") : fr (" décrochage"));
        }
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

    juce::String formatAudioStatus (const AudioStatus& status)
    {
        if (! status.isOpen)
            return status.openError.isNotEmpty() ? fr ("Audio : sortie impossible à ouvrir (voir Settings)")
                                                 : fr ("Audio : aucune sortie (voir Settings)");

        juce::StringArray parts;
        parts.add (fr ("Audio : ") + status.deviceName);
        parts.add (formatSampleRate (status.sampleRate));
        parts.add (juce::String (status.bufferSizeSamples) + fr (" éch."));
        parts.add (fr ("latence ") + formatMilliseconds (status.outputLatencySamples, status.sampleRate));
        parts.add (formatCpu (status.cpuLoad));

        if (status.xrunCount >= 0)
            parts.add (formatXruns (status.xrunCount));

        if (! status.isRunning)
            parts.add (fr ("à l'arrêt"));
        else if (status.testToneAudible)
            parts.add (fr ("son de test en cours"));

        return parts.joinIntoString (fr (" · "));
    }

    juce::String describeAudioStatus (const AudioStatus& status)
    {
        if (! status.isOpen)
        {
            auto text = fr ("Aucune sortie audio n'est ouverte.\nCliquez sur Settings pour en choisir une.");

            if (status.openError.isNotEmpty())
                text << fr ("\n\nErreur : ") << status.openError;

            return text;
        }

        juce::String text;
        text << fr ("Pilote : ") << status.driverName << "\n"
             << fr ("Sortie : ") << status.deviceName << "\n"
             << fr ("Fréquence : ") << formatSampleRate (status.sampleRate) << "\n"
             << fr ("Tampon : ") << status.bufferSizeSamples << fr (" échantillons (")
             << formatMilliseconds (status.bufferSizeSamples, status.sampleRate) << ")\n"
             << fr ("Latence de sortie : ") << formatMilliseconds (status.outputLatencySamples, status.sampleRate) << "\n"
             << fr ("Charge du moteur audio : ") << formatCpu (status.cpuLoad).fromFirstOccurrenceOf ("CPU ", false, false) << "\n"
             << fr ("Décrochages : ")
             << (status.xrunCount >= 0 ? juce::String (status.xrunCount) : fr ("non signalés par ce pilote"));

        if (! status.isRunning)
            text << fr ("\n\nLa sortie est ouverte mais ne tourne pas.");

        return text;
    }
}
