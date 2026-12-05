// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <juce_core/juce_core.h>

namespace docdj
{
    /** Nombre à virgule à la française : 10.7 → « 10,7 ». */
    juce::String withDecimalComma (double value, int decimals);

    /** 48000 → « 48 kHz », 44100 → « 44,1 kHz ». */
    juce::String formatSampleRate (double sampleRate);

    /** Durée en millisecondes avec une décimale et une virgule : « 10,7 ms ». */
    juce::String formatMilliseconds (int samples, double sampleRate);

    /** Durée d'un morceau : « 3:45 », ou « 1:02:03 » au-delà d'une heure. */
    juce::String formatDuration (double seconds);
}
