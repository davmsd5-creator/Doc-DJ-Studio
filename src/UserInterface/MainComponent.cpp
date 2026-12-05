// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "UserInterface/MainComponent.h"
#include "UserInterface/AboutComponent.h"
#include "UserInterface/MainLayout.h"
#include "UserInterface/Theme.h"
#include "Core/Constants.h"
#include "Core/Text.h"

namespace docdj
{
    MainComponent::MainComponent (AudioEngine& audioEngine)
        : engine     (audioEngine),
          overview   ("WAVEFORMS", fr ("étape 11 : les waveforms des deux decks, l'une au-dessus de l'autre"),
                      theme::neutral),
          deckA      ("DECK A", fr ("étapes 4 et 5 : chargement et lecture d'un morceau, jog, pitch, hot cues"),
                      theme::deckA),
          mixer      ("MIXER", fr ("étapes 6 et 7 : gain, EQ, filtre, volumes, crossfader, casque"),
                      theme::neutral),
          deckB      ("DECK B", fr ("étapes 4 et 5 : chargement et lecture d'un morceau, jog, pitch, hot cues"),
                      theme::deckB),
          library    (fr ("BIBLIOTHÈQUE"), fr ("étape 12 : morceaux, recherche, playlists, historique"),
                      theme::neutral),
          bpmPanel   ("BPM MANUEL", fr ("étapes 8 et 9 : BPM du DJ précédent, TAP, Manual Master"),
                      theme::accent),
          stemsPanel ("STEMS MIXER", fr ("étapes 14 à 16 : Vocals, Drums, Bass, Melody"),
                      theme::neutral),
          effects    ("EFFETS", fr ("étape 17 : Echo, Reverb, Flanger, Phaser, Filter, Delay"),
                      theme::neutral),
          sampler    ("SAMPLER", fr ("étape 17 bis"),
                      theme::neutral),
          statusBar  (audioEngine)
    {
        topBar.onAboutClicked = [this] { showAboutWindow(); };
        topBar.onSettingsClicked = [this] { showAudioSettingsWindow(); };
        addAndMakeVisible (topBar);

        for (auto* panel : { &overview, &deckA, &mixer, &deckB, &library, &bpmPanel, &stemsPanel, &effects, &sampler })
            addAndMakeVisible (panel);

        addAndMakeVisible (statusBar);

        setSize (kDefaultWindowWidth, kDefaultWindowHeight);
    }

    MainComponent::~MainComponent()
    {
        // La fenêtre des réglages se sert du moteur audio : on la ferme d'abord.
        audioSettingsWindow = nullptr;
    }

    void MainComponent::paint (juce::Graphics& g)
    {
        g.fillAll (theme::background);
    }

    void MainComponent::resized()
    {
        const auto z = computeMainLayout (getLocalBounds());

        topBar.setBounds (z.topBar);
        overview.setBounds (z.overview);
        deckA.setBounds (z.deckA);
        mixer.setBounds (z.mixer);
        deckB.setBounds (z.deckB);
        library.setBounds (z.library);
        bpmPanel.setBounds (z.bpmPanel);
        stemsPanel.setBounds (z.stemsPanel);
        effects.setBounds (z.effects);
        sampler.setBounds (z.sampler);
        statusBar.setBounds (z.statusBar);
    }

    void MainComponent::showAboutWindow()
    {
        juce::DialogWindow::LaunchOptions options;
        options.content.setOwned (new AboutComponent());
        options.dialogTitle = fr ("À propos de DOC DJ STUDIO");
        options.dialogBackgroundColour = theme::background;
        options.componentToCentreAround = this;
        options.escapeKeyTriggersCloseButton = true;
        options.useNativeTitleBar = true;
        options.resizable = false;
        options.launchAsync();
    }

    void MainComponent::showAudioSettingsWindow()
    {
        // Une fenêtre cachée est en train de se fermer : on en ouvre une neuve.
        if (audioSettingsWindow != nullptr && ! audioSettingsWindow->isVisible())
            audioSettingsWindow = nullptr;

        if (audioSettingsWindow == nullptr)
        {
            audioSettingsWindow = std::make_unique<AudioSettingsWindow> (engine, *this, [this] { closeAudioSettingsWindow(); });
            ++audioSettingsWindowNumber;
        }

        audioSettingsWindow->toFront (true);
    }

    void MainComponent::closeAudioSettingsWindow()
    {
        if (audioSettingsWindow == nullptr)
            return;

        audioSettingsWindow->setVisible (false);

        // La fenêtre n'est pas détruite pendant qu'elle traite son propre clic :
        // on attend le tour suivant de la boucle de messages.
        juce::MessageManager::callAsync ([safeThis = juce::Component::SafePointer<MainComponent> (this),
                                          number = audioSettingsWindowNumber]
        {
            if (safeThis != nullptr && safeThis->audioSettingsWindowNumber == number)
                safeThis->audioSettingsWindow = nullptr;
        });
    }
}
