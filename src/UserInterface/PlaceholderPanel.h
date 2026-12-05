// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace docdj
{
    /** Zone de l'écran dont la fonction n'est pas encore développée.

        Elle affiche clairement « À venir » et l'étape de la feuille de route :
        aucune commande ne fait semblant de marcher.
    */
    class PlaceholderPanel final : public juce::Component
    {
    public:
        PlaceholderPanel (juce::String zoneName, juce::String plannedWork, juce::Colour accentColour);

        void paint (juce::Graphics&) override;

        const juce::String& getZoneName() const noexcept    { return zoneName; }
        const juce::String& getPlannedWork() const noexcept { return plannedWork; }

    private:
        juce::String zoneName, plannedWork;
        juce::Colour accent;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PlaceholderPanel)
    };
}
