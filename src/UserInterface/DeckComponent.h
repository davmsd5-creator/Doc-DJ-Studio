// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "DeckManager/DeckManager.h"

namespace docdj
{
    /** Un deck à l'écran (étape 4) : chargement d'un morceau par bouton ou glisser-déposer,
        avancement du décodage, infos du morceau, erreurs.

        Pas de bouton Play ni Cue tant que la lecture n'existe pas (étape 5).
    */
    class DeckComponent final : public juce::Component,
                                public juce::FileDragAndDropTarget,
                                private Deck::Listener,
                                private juce::Timer
    {
    public:
        DeckComponent (Deck& deck, DeckManager& manager, juce::Colour accentColour);
        ~DeckComponent() override;

        void paint (juce::Graphics&) override;
        void resized() override;

        bool isInterestedInFileDrag (const juce::StringArray& files) override;
        void fileDragEnter (const juce::StringArray& files, int x, int y) override;
        void fileDragExit (const juce::StringArray& files) override;
        void filesDropped (const juce::StringArray& files, int x, int y) override;

    private:
        void deckChanged (Deck&) override;
        void timerCallback() override;

        void chooseFile();
        void loadFile (const juce::File& file);
        void updateControls();

        void paintEmpty (juce::Graphics&, juce::Rectangle<int> area) const;
        void paintLoading (juce::Graphics&, juce::Rectangle<int> area) const;
        void paintLoaded (juce::Graphics&, juce::Rectangle<int> area) const;
        void paintFailed (juce::Graphics&, juce::Rectangle<int> area) const;

        Deck& deck;
        DeckManager& manager;
        const juce::Colour accent;
        const juce::String supportedFormats;

        juce::TextButton loadButton, ejectButton;
        std::unique_ptr<juce::FileChooser> chooser;
        bool isDragOver = false;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DeckComponent)
    };
}
