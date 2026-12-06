// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "AudioEngine/AudioEngine.h"
#include "DeckManager/DeckManager.h"
#include "UserInterface/TransportButton.h"

namespace docdj
{
    /** Un deck à l'écran : chargement d'un morceau (bouton ou glisser-déposer),
        infos du morceau, lecture / pause, CUE, temps écoulé et restant, et une barre
        de position où l'on clique pour se déplacer dans le morceau.
    */
    class DeckComponent final : public juce::Component,
                                public juce::FileDragAndDropTarget,
                                private Deck::Listener,
                                private juce::Timer
    {
    public:
        DeckComponent (Deck& deck, DeckManager& manager, AudioEngine& engine, juce::Colour accentColour);
        ~DeckComponent() override;

        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;

        bool isInterestedInFileDrag (const juce::StringArray& files) override;
        void fileDragEnter (const juce::StringArray& files, int x, int y) override;
        void fileDragExit (const juce::StringArray& files) override;
        void filesDropped (const juce::StringArray& files, int x, int y) override;

    private:
        void deckChanged (Deck&) override;
        void timerCallback() override;

        void chooseFile();
        void loadFile (const juce::File& file);
        bool refuseIfPlaying();
        void updateControls();
        void seekToX (int x);

        void paintEmpty (juce::Graphics&, juce::Rectangle<int> area) const;
        void paintLoading (juce::Graphics&, juce::Rectangle<int> area) const;
        void paintLoaded (juce::Graphics&, juce::Rectangle<int> area) const;
        void paintFailed (juce::Graphics&, juce::Rectangle<int> area) const;
        void paintPlayback (juce::Graphics&) const;

        Deck& deck;
        DeckManager& manager;
        AudioEngine& engine;
        const juce::Colour accent;
        const juce::String supportedFormats;

        juce::TextButton loadButton, ejectButton;
        TransportButton cueButton, playButton;
        std::unique_ptr<juce::FileChooser> chooser;
        bool isDragOver = false;

        DeckPlaybackState playback;
        juce::Rectangle<int> timeArea, progressArea;
        juce::String notice;              // message bref (ex. : chargement refusé en pleine lecture)
        juce::uint32 noticeUntil = 0;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DeckComponent)
    };
}
