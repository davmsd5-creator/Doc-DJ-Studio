// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <juce_graphics/juce_graphics.h>

namespace docdj
{
    /** Emplacement de chaque zone de l'écran principal, d'après la maquette de référence. */
    struct LayoutZones
    {
        juce::Rectangle<int> topBar;     // logo, onglets, horloge, À propos
        juce::Rectangle<int> overview;   // waveforms des decks
        juce::Rectangle<int> deckA;
        juce::Rectangle<int> mixer;
        juce::Rectangle<int> deckB;
        juce::Rectangle<int> library;
        juce::Rectangle<int> bpmPanel;   // MANUAL BPM / EXTERNAL MASTER CLOCK
        juce::Rectangle<int> stemsPanel; // STEMS MIXER
        juce::Rectangle<int> effects;
        juce::Rectangle<int> sampler;
        juce::Rectangle<int> statusBar;
    };

    /** Calcule les zones pour une fenêtre de la taille donnée.

        Fonction pure, sans composant graphique : elle est vérifiée par les
        tests automatiques (aucun chevauchement, toute la fenêtre est utilisée).
    */
    LayoutZones computeMainLayout (juce::Rectangle<int> area);
}
