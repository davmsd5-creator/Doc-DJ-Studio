// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "AudioEngine/AudioEngine.h"
#include "DeckManager/DeckManager.h"
#include "UserInterface/AudioSettingsComponent.h"
#include "UserInterface/AppServices.h"
#include "UserInterface/BpmPanel.h"
#include "UserInterface/LibraryComponent.h"
#include "UserInterface/StemsPanel.h"
#include "UserInterface/EffectsPanel.h"
#include "UserInterface/KeyboardShortcuts.h"
#include "UserInterface/PerformancePanel.h"
#include "UserInterface/SampleBankPanel.h"
#include "UserInterface/SidePanel.h"
#include "UserInterface/DeckComponent.h"
#include "UserInterface/WaveformView.h"
#include "UserInterface/MixerComponent.h"
#include "UserInterface/PlaceholderPanel.h"
#include "UserInterface/StatusBar.h"
#include "UserInterface/TopBar.h"

namespace docdj
{
    /** Écran principal (version 1.1) : waveforms, decks et mixer, zones de pads et effets,
        explorateur et bibliothèque, banque de samples. Il reçoit aussi les raccourcis clavier et
        garde les réglages de la séance (effets, decks, horloge, sampler) d'un lancement à l'autre. */
    class MainComponent final : public juce::Component,
                                  public juce::DragAndDropContainer,
                                  private juce::Timer
    {
    public:
        explicit MainComponent (AppServices& services);
        ~MainComponent() override;

        void paint (juce::Graphics&) override;
        void resized() override;
        bool keyPressed (const juce::KeyPress& key) override;
        bool keyStateChanged (bool isKeyDown) override;
        void mouseDown (const juce::MouseEvent&) override;
        void parentHierarchyChanged() override;

    private:
        void timerCallback() override;
        void showAboutWindow();
        void showAudioSettingsWindow();
        void closeAudioSettingsWindow();
        void showDialog (juce::Component* content, const juce::String& title, bool resizable);
        void loadSession();
        juce::String sessionSnapshot() const;

        AppServices& services;
        AudioEngine& engine;
        KeyboardShortcuts shortcuts;

        TopBar topBar;
        juce::Component overview;
        ScrollingWaveform waveformA, waveformB;
        DeckComponent deckA;
        MixerComponent mixer;
        DeckComponent deckB;
        PerformancePanel padsA, padsB;
        EffectsPanel effects;
        LibraryComponent library;
        bool libraryExpanded = false;
        SampleBankPanel sampleBank;
        StemsPanel stemsPanel;
        BpmPanel bpmPanel;
        SidePanel side;
        StatusBar statusBar;
        juce::TooltipWindow tooltipWindow { this, 600 };

        struct HeldKey
        {
            int keyCode, action;
        };
        std::vector<HeldKey> heldKeys;   // touches enfoncées : pas de répétition automatique
        juce::String savedSession;

        // Détruite avant le moteur audio, puisque l'écran principal l'est aussi.
        std::unique_ptr<AudioSettingsWindow> audioSettingsWindow;
        int audioSettingsWindowNumber = 0;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
    };
}
