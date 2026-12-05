// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <juce_core/juce_core.h>

namespace docdj::system
{
    /** Nom du système d'exploitation, par exemple « Mac OSX 15.2 » ou « Windows 11 ». */
    juce::String operatingSystemName();

    /** Architecture du processeur pour laquelle l'application a été compilée. */
    juce::String processorArchitecture();

    /** Résumé court pour la barre d'état : système et processeur. */
    juce::String summary();
}
