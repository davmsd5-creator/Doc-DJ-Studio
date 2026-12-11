// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace docdj
{
    /** Barre du haut : logo, onglets, horloge et bouton « À propos ».

        « Decks » est l'écran actuel. « Settings » ouvre les réglages audio.
        Les autres onglets sont grisés et leur bulle d'aide indique l'étape où
        ils arriveront.
    */
    class TopBar final : public juce::Component,
                         private juce::Timer
    {
    public:
        TopBar();
        ~TopBar() override;

        /** Appelé quand on clique sur « À propos ». */
        std::function<void()> onAboutClicked;

        /** Appelé quand on clique sur « Settings ». */
        std::function<void()> onSettingsClicked;
        std::function<void()> onLibraryClicked;
        std::function<void()> onMidiClicked;
        std::function<void()> onKeysClicked;

        void paint (juce::Graphics&) override;
        void resized() override;

        /** Texte affiché par l'horloge (HH:MM:SS). */
        juce::String getClockText() const { return clock.getText(); }

    private:
        void timerCallback() override;
        void updateClock();

        juce::OwnedArray<juce::Label> tabs;
        juce::TextButton settingsButton, libraryButton, midiButton, keysButton;
        juce::Label clock;
        juce::TextButton aboutButton;
        juce::Rectangle<int> logoArea;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TopBar)
    };
}
