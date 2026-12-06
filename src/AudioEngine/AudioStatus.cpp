// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "AudioEngine/AudioStatus.h"
#include "Core/Text.h"

namespace docdj
{
    namespace
    {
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

        if (status.activeOutputChannels >= 4)
            parts.add (fr ("casque 3-4"));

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
             << (status.xrunCount >= 0 ? juce::String (status.xrunCount) : fr ("non signalés par ce pilote")) << "\n"
             << fr ("Casque : ")
             << (status.activeOutputChannels >= 4 ? fr ("sorties 3 et 4")
                                                  : fr ("pas de sorties 3 et 4 sur cette carte son"));

        if (! status.isRunning)
            text << fr ("\n\nLa sortie est ouverte mais ne tourne pas.");

        return text;
    }
}
