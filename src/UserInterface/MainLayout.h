// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <juce_graphics/juce_graphics.h>

namespace docdj
{
    /** Emplacement de chaque zone de l'écran principal (version 1.1, ergonomie proche de VirtualDJ) :
        waveforms en haut ; decks A et B de part et d'autre du mixer ; sous chaque deck sa zone de pads
        (4 onglets), les effets au centre ; en bas l'explorateur et la bibliothèque, et à droite la
        banque de samples (avec les onglets STEMS et HORLOGE). */
    struct LayoutZones
    {
        juce::Rectangle<int> topBar;     // logo, horloge, boutons
        juce::Rectangle<int> overview;   // waveforms des decks
        juce::Rectangle<int> deckA;
        juce::Rectangle<int> mixer;
        juce::Rectangle<int> deckB;
        juce::Rectangle<int> padsA;      // pads du deck A (HOT CUES, STEMS, STEMS+FX, SAMPLER)
        juce::Rectangle<int> effects;    // unités d'effets, sous le mixer
        juce::Rectangle<int> padsB;
        juce::Rectangle<int> library;    // explorateur + bibliothèque
        juce::Rectangle<int> side;       // banque de samples, stems, horloge
        juce::Rectangle<int> statusBar;
    };

    /** Calcule les zones pour une fenêtre de la taille donnée.

        Fonction pure, sans composant graphique : elle est vérifiée par les
        tests automatiques (aucun chevauchement, toute la fenêtre est utilisée).
    */
    LayoutZones computeMainLayout (juce::Rectangle<int> area);
}
