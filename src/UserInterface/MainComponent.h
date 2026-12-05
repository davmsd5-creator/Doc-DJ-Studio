// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "UserInterface/PlaceholderPanel.h"
#include "UserInterface/StatusBar.h"
#include "UserInterface/TopBar.h"

namespace docdj
{
    /** Écran principal, organisé comme la maquette de référence.

        Au Jalon 1, chaque zone est un panneau « À venir » : la mise en page
        est en place, les fonctions arrivent étape par étape.
    */
    class MainComponent final : public juce::Component
    {
    public:
        MainComponent();

        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        void showAboutWindow();

        TopBar topBar;
        PlaceholderPanel overview, deckA, mixer, deckB, library, bpmPanel, stemsPanel, effects, sampler;
        StatusBar statusBar;
        juce::TooltipWindow tooltipWindow { this, 600 };

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
    };
}
