// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <array>

#include <juce_gui_basics/juce_gui_basics.h>

namespace docdj
{
    class AppSettings;

    /** Colonne de droite, en bas : des onglets (banque de samples, stems, BPM et horloge) au-dessus
        d'un seul panneau visible à la fois. Le dernier onglet choisi est gardé. */
    class SidePanel final : public juce::Component
    {
    public:
        SidePanel (AppSettings* settings, std::array<std::pair<juce::String, juce::Component*>, 3> pages);

        void showPage (int index);
        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        AppSettings* settings;
        std::array<std::pair<juce::String, juce::Component*>, 3> pages;
        std::array<juce::TextButton, 3> buttons;
        int current = 0;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SidePanel)
    };
}
