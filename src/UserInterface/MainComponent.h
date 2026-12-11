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
#include "UserInterface/SamplerPanel.h"
#include "UserInterface/DeckComponent.h"
#include "UserInterface/WaveformView.h"
#include "UserInterface/MixerComponent.h"
#include "UserInterface/PlaceholderPanel.h"
#include "UserInterface/StatusBar.h"
#include "UserInterface/TopBar.h"

namespace docdj
{
    /** Écran principal, organisé comme la maquette de référence.

        Les zones encore vides sont des panneaux « À venir » : la mise en page
        est en place, les fonctions arrivent étape par étape.
    */
    class MainComponent final : public juce::Component,
                                  public juce::DragAndDropContainer
    {
    public:
        explicit MainComponent (AppServices& services);
        ~MainComponent() override;

        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        void showAboutWindow();
        void showAudioSettingsWindow();
        void closeAudioSettingsWindow();

        AudioEngine& engine;
        TopBar topBar;
        juce::Component overview;
        ScrollingWaveform waveformA, waveformB;
        DeckComponent deckA;
        MixerComponent mixer;
        DeckComponent deckB;
        LibraryComponent library;
        bool libraryExpanded = false;
        BpmPanel bpmPanel;
        StemsPanel stemsPanel;
        EffectsPanel effects;
        SamplerPanel sampler;
        StatusBar statusBar;
        juce::TooltipWindow tooltipWindow { this, 600 };

        // Détruite avant le moteur audio, puisque l'écran principal l'est aussi.
        std::unique_ptr<AudioSettingsWindow> audioSettingsWindow;
        int audioSettingsWindowNumber = 0;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
    };
}
