// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "UserInterface/MainComponent.h"

#include "MIDIManager/MidiManager.h"
#include "UserInterface/MidiComponent.h"
#include "UserInterface/AboutComponent.h"
#include "UserInterface/MainLayout.h"
#include "UserInterface/Theme.h"
#include "Core/Constants.h"
#include "Core/Text.h"

namespace docdj
{
    MainComponent::MainComponent (AppServices& services)
        : engine     (*services.engine),
          waveformA  (*services.engine, 0, theme::deckA),
          waveformB  (*services.engine, 1, theme::deckB),
          deckA      (services.decks->getDeck (0), *services.decks, *services.engine, theme::deckA),
          mixer      (*services.engine),
          deckB      (services.decks->getDeck (1), *services.decks, *services.engine, theme::deckB),
          library    (services),
          bpmPanel   (*services.engine),
          stemsPanel (services),
          effects    (services),
          sampler    (services),
          statusBar  (*services.engine)
    {
        library.loadOnDeck = [this] (int deck, const juce::File& file)
        {
            return (deck == 0 ? deckA : deckB).loadFile (file);
        };
        library.onToggleExpanded = [this]
        {
            libraryExpanded = ! libraryExpanded;
            resized();
        };

        topBar.onLibraryClicked = library.onToggleExpanded;
        if (services.midi != nullptr)
        {
            auto* midi = services.midi;
            midi->onBrowse = [this] (int delta) { library.moveSelection (delta); };
            midi->onLoadSelected = [this] (int deck) { library.loadSelected (deck); };
            topBar.onMidiClicked = [this, midi]
            {
                juce::DialogWindow::LaunchOptions options;
                options.content.setOwned (new MidiComponent (*midi));
                options.dialogTitle = "MIDI";
                options.dialogBackgroundColour = theme::background;
                options.componentToCentreAround = this;
                options.escapeKeyTriggersCloseButton = true;
                options.useNativeTitleBar = true;
                options.resizable = true;
                options.launchAsync();
            };
        }

        topBar.onAboutClicked = [this] { showAboutWindow(); };
        topBar.onSettingsClicked = [this] { showAudioSettingsWindow(); };
        addAndMakeVisible (topBar);

        overview.addAndMakeVisible (waveformA);
        overview.addAndMakeVisible (waveformB);
        for (auto* panel : { &overview, (juce::Component*) &library, (juce::Component*) &bpmPanel,
                             (juce::Component*) &stemsPanel, (juce::Component*) &effects, (juce::Component*) &sampler })
            addAndMakeVisible (panel);

        addAndMakeVisible (deckA);
        addAndMakeVisible (mixer);
        addAndMakeVisible (deckB);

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
        {
            auto waves = overview.getLocalBounds().reduced (theme::gap / 2);
            waveformA.setBounds (waves.removeFromTop (waves.getHeight() / 2).withTrimmedBottom (1));
            waveformB.setBounds (waves.withTrimmedTop (1));
        }
        deckA.setBounds (z.deckA);
        mixer.setBounds (z.mixer);
        deckB.setBounds (z.deckB);
        library.setBounds (z.library);
        // Bibliothèque agrandie : elle prend aussi la place des decks et du mixer.
        for (auto* c : { (juce::Component*) &deckA, (juce::Component*) &mixer, (juce::Component*) &deckB })
            c->setVisible (! libraryExpanded);
        if (libraryExpanded)
            library.setBounds (z.deckA.getUnion (z.deckB).getUnion (z.library));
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
