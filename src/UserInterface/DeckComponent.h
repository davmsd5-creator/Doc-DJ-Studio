// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <array>

#include <juce_gui_basics/juce_gui_basics.h>

#include "AudioEngine/AudioEngine.h"
#include "DeckManager/DeckManager.h"
#include "UserInterface/JogWheel.h"
#include "UserInterface/TransportButton.h"
#include "UserInterface/WaveformView.h"

namespace docdj
{
    /** Un deck à l'écran : chargement (bouton, glisser-déposer depuis un dossier ou la bibliothèque),
        jog, pitch, SYNC, MASTER, Key Lock, BPM du morceau, vue du morceau entier, 8 hot cues,
        boucles et saut de temps, CUE et lecture. */
    class DeckComponent final : public juce::Component,
                                public juce::FileDragAndDropTarget,
                                public juce::DragAndDropTarget,
                                private Deck::Listener,
                                private juce::Timer
    {
    public:
        DeckComponent (Deck& deck, DeckManager& manager, AudioEngine& engine, juce::Colour accentColour);
        ~DeckComponent() override;

        void paint (juce::Graphics&) override;
        void resized() override;

        bool isInterestedInFileDrag (const juce::StringArray& files) override;
        void fileDragEnter (const juce::StringArray& files, int x, int y) override;
        void fileDragExit (const juce::StringArray& files) override;
        void filesDropped (const juce::StringArray& files, int x, int y) override;

        bool isInterestedInDragSource (const SourceDetails&) override;
        void itemDragEnter (const SourceDetails&) override { isDragOver = true; repaint(); }
        void itemDragExit (const SourceDetails&) override  { isDragOver = false; repaint(); }
        void itemDropped (const SourceDetails&) override;

        /** Charge un fichier sur ce deck (refusé si le deck joue). Renvoie true si le chargement part. */
        bool loadFile (const juce::File& file);

        /** Message bref sous le deck (4 s). */
        void showNotice (const juce::String& text);

    private:
        void deckChanged (Deck&) override;
        void timerCallback() override;
        void chooseFile();
        bool refuseIfPlaying();
        void updateControls();
        void showBpmMenu();
        void setNativeBpm (double value);
        void command (AudioCommand::Type type, double value = 0.0, std::uint64_t number = 0);

        Deck& deck;
        DeckManager& manager;
        AudioEngine& engine;
        DeckControls& controls;
        const juce::Colour accent;
        const juce::String supportedFormats;

        juce::TextButton loadButton, ejectButton;
        JogWheel jog;
        TrackOverview overview;
        juce::Slider pitchFader;
        juce::TextButton rangeButton, syncButton, masterButton, keyLockButton, quantizeButton, bpmButton;
        std::array<juce::TextButton, 8> hotCuePads;
        juce::TextButton padModeButton;
        bool stemPads = false;   // pads : hot cues, ou mute (1-4) et solo (5-8) des stems
        juce::TextButton jumpBackButton, halveButton, loopButton, doubleButton, loopInButton, loopOutButton,
                         reloopButton, jumpForwardButton;
        TransportButton cueButton, playButton;

        std::unique_ptr<juce::FileChooser> chooser;
        bool isDragOver = false;
        DeckPlaybackState playback;
        double loopBeats = 4.0;
        int rangeIndex = 1;   // ±8 %
        juce::Rectangle<int> headerArea, infoArea, timeArea, footerArea;
        juce::String notice;
        juce::uint32 noticeUntil = 0;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DeckComponent)
    };
}
