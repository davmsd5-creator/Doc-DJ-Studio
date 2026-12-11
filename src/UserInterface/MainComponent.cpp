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
#include "EffectsEngine/SampleLibrary.h"
#include "Settings/AppSettings.h"

namespace docdj
{
    MainComponent::MainComponent (AppServices& appServices)
        : services   (appServices),
          engine     (*appServices.engine),
          shortcuts  (appServices.settings),
          waveformA  (*appServices.engine, 0, theme::deckA),
          waveformB  (*appServices.engine, 1, theme::deckB),
          deckA      (appServices.decks->getDeck (0), *appServices.decks, *appServices.engine, theme::deckA),
          mixer      (*appServices.engine),
          deckB      (appServices.decks->getDeck (1), *appServices.decks, *appServices.engine, theme::deckB),
          padsA      (appServices, *appServices.samples, 0, theme::deckA),
          padsB      (appServices, *appServices.samples, 1, theme::deckB),
          effects    (appServices),
          library    (appServices),
          sampleBank (*appServices.samples),
          stemsPanel (appServices),
          bpmPanel   (*appServices.engine),
          side       (appServices.settings, { std::pair<juce::String, juce::Component*> { fr ("SAMPLES"), &sampleBank },
                                              std::pair<juce::String, juce::Component*> { "STEMS", &stemsPanel },
                                              std::pair<juce::String, juce::Component*> { fr ("BPM / HORLOGE"), &bpmPanel } }),
          statusBar  (*appServices.engine)
    {
        loadSession();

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
            midi->onPad = [this] (int deck, int tab, int function)
            {
                (deck == 0 ? padsA : padsB).press ((PerformancePanel::Tab) juce::jlimit (0, 3, tab), function, true);
            };
            midi->isPadOn = [this] (int deck, int tab, int function)
            {
                return (deck == 0 ? padsA : padsB).isOn ((PerformancePanel::Tab) juce::jlimit (0, 3, tab), function);
            };
            topBar.onMidiClicked = [this, midi] { showDialog (new MidiComponent (*midi), "MIDI", true); };
        }
        topBar.onKeysClicked = [this] { showDialog (new KeyboardShortcutsComponent (shortcuts), fr ("Raccourcis clavier"), true); };
        topBar.onAboutClicked = [this] { showAboutWindow(); };
        topBar.onSettingsClicked = [this] { showAudioSettingsWindow(); };
        addAndMakeVisible (topBar);

        overview.addAndMakeVisible (waveformA);
        overview.addAndMakeVisible (waveformB);
        for (auto* c : { &overview, (juce::Component*) &deckA, (juce::Component*) &mixer, (juce::Component*) &deckB,
                         (juce::Component*) &padsA, (juce::Component*) &effects, (juce::Component*) &padsB,
                         (juce::Component*) &library, (juce::Component*) &side, (juce::Component*) &statusBar })
            addAndMakeVisible (c);

        setWantsKeyboardFocus (true);
        addMouseListener (this, true);   // un clic hors d'un champ de texte rend les raccourcis clavier actifs
        setSize (kDefaultWindowWidth, kDefaultWindowHeight);
        startTimer (2000);
    }

    MainComponent::~MainComponent()
    {
        if (services.midi != nullptr)
        {
            services.midi->onPad = nullptr;
            services.midi->isPadOn = nullptr;
        }
        stopTimer();
        timerCallback();   // derniers réglages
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
        padsA.setBounds (z.padsA);
        effects.setBounds (z.effects);
        padsB.setBounds (z.padsB);
        library.setBounds (z.library);
        side.setBounds (z.side);

        // Bibliothèque agrandie : elle prend aussi la place des decks, du mixer et des pads.
        for (auto* c : { (juce::Component*) &deckA, (juce::Component*) &mixer, (juce::Component*) &deckB,
                         (juce::Component*) &padsA, (juce::Component*) &effects, (juce::Component*) &padsB })
            c->setVisible (! libraryExpanded);
        if (libraryExpanded)
            library.setBounds (z.deckA.getUnion (z.deckB).getUnion (z.padsA).getUnion (z.padsB).getUnion (z.library));
        statusBar.setBounds (z.statusBar);
    }

    // ------------------------------------------------------------------ clavier

    void MainComponent::mouseDown (const juce::MouseEvent& e)
    {
        // Un clic sur un champ de texte, une liste ou un arbre leur laisse le clavier ; ailleurs,
        // l'écran principal le reprend (les raccourcis marchent sans avoir à cliquer dans le vide).
        for (auto* c = e.eventComponent; c != nullptr && c != this; c = c->getParentComponent())
            if (c->getWantsKeyboardFocus())
                return;
        if (! hasKeyboardFocus (false))
            grabKeyboardFocus();
    }

    void MainComponent::parentHierarchyChanged()
    {
        juce::Component::SafePointer<MainComponent> safe (this);
        juce::MessageManager::callAsync ([safe]
        {
            if (safe != nullptr && safe->isShowing())
                safe->grabKeyboardFocus();
        });
    }

    bool MainComponent::keyPressed (const juce::KeyPress& key)
    {
        const auto action = shortcuts.findAction (key);
        if (action < 0)
            return false;
        for (const auto& held : heldKeys)
            if (held.keyCode == key.getKeyCode())
                return true;   // touche tenue : répétition automatique ignorée
        heldKeys.push_back ({ key.getKeyCode(), action });

        const auto a = KeyboardShortcuts::getAction (action);
        auto& pads = a.deck == 0 ? padsA : padsB;
        switch (a.kind)
        {
            case KeyboardShortcuts::playPause: engine.deckPlayPause (a.deck); break;
            case KeyboardShortcuts::cue:       engine.deckCue (a.deck, true); break;
            case KeyboardShortcuts::sync:
            {
                auto& sync = engine.getDeckControls (a.deck).sync;
                sync = ! sync.load();
                break;
            }
            default: pads.press ((PerformancePanel::Tab) a.kind, a.index, true); break;
        }
        return true;
    }

    bool MainComponent::keyStateChanged (bool)
    {
        // Relâchement : CUE et hot cues (aperçu à l'arrêt tant que la touche est tenue).
        for (auto it = heldKeys.begin(); it != heldKeys.end();)
        {
            if (juce::KeyPress::isKeyCurrentlyDown (it->keyCode))
            {
                ++it;
                continue;
            }
            const auto a = KeyboardShortcuts::getAction (it->action);
            if (a.kind == KeyboardShortcuts::cue)
                engine.deckCue (a.deck, false);
            else if (a.kind == KeyboardShortcuts::hotCuePad)
                (a.deck == 0 ? padsA : padsB).press (PerformancePanel::hotCues, a.index, false);
            it = heldKeys.erase (it);
        }
        return false;
    }

    // ------------------------------------------------------------------ réglages de la séance

    juce::String MainComponent::sessionSnapshot() const
    {
        juce::StringArray values;
        for (int u = 0; u < AudioRenderer::numFxUnits; ++u)
        {
            auto& p = engine.getFxParameters (u);
            values.add ("fx." + juce::String (u) + "=" + juce::String (p.type.load()) + "," + juce::String (p.depth.load()) + ","
                        + juce::String (p.beats.load()) + "," + juce::String (p.deck.load()) + "," + juce::String (p.source.load()));
        }
        for (int d = 0; d < 2; ++d)
        {
            auto& c = engine.getDeckControls (d);
            values.add ("deck." + juce::String (d) + "=" + juce::String (c.pitchRange.load()) + "," + juce::String ((int) c.keyLock.load())
                        + "," + juce::String ((int) c.quantize.load()));
        }
        auto& clock = engine.getClockParameters();
        values.add ("clock=" + juce::String (clock.source.load()) + "," + juce::String (clock.internalBpm.load()) + ","
                    + juce::String (clock.externalBpm.load()));
        values.add ("sampler.volume=" + juce::String (engine.getSamplerParameters().volume.load()));
        return values.joinIntoString ("\n");
    }

    void MainComponent::loadSession()
    {
        if (services.settings == nullptr)
            return;
        savedSession = services.settings->getString ("session");
        for (const auto& line : juce::StringArray::fromTokens (savedSession, "\n", {}))
        {
            const auto key = line.upToFirstOccurrenceOf ("=", false, false);
            const auto v = juce::StringArray::fromTokens (line.fromFirstOccurrenceOf ("=", false, false), ",", {});
            if (key.startsWith ("fx.") && v.size() == 5)
            {
                auto& p = engine.getFxParameters (key.getTrailingIntValue());
                p.type = juce::jlimit (0, FxParameters::numTypes - 1, v[0].getIntValue());
                p.depth = juce::jlimit (0.0f, 1.0f, v[1].getFloatValue());
                p.beats = juce::jlimit (0.125f, 8.0f, v[2].getFloatValue());
                p.deck = juce::jlimit (0, 1, v[3].getIntValue());
                p.source = juce::jlimit (0, FxParameters::numSources - 1, v[4].getIntValue());
            }
            else if (key.startsWith ("deck.") && v.size() == 3)
            {
                auto& c = engine.getDeckControls (juce::jlimit (0, 1, key.getTrailingIntValue()));
                c.pitchRange = juce::jlimit (1.0f, 100.0f, v[0].getFloatValue());
                c.keyLock = v[1].getIntValue() != 0;
                c.quantize = v[2].getIntValue() != 0;
            }
            else if (key == "clock" && v.size() == 3)
            {
                auto& clock = engine.getClockParameters();
                clock.source = juce::jlimit (0, 3, v[0].getIntValue());
                clock.internalBpm = juce::jlimit (40.0, 250.0, v[1].getDoubleValue());
                clock.externalBpm = juce::jlimit (40.0, 250.0, v[2].getDoubleValue());
            }
            else if (key == "sampler.volume" && v.size() == 1)
                engine.getSamplerParameters().volume = juce::jlimit (0.0f, 1.0f, v[0].getFloatValue());
        }
    }

    void MainComponent::timerCallback()
    {
        if (services.settings == nullptr)
            return;
        const auto now = sessionSnapshot();
        if (now != savedSession)
        {
            savedSession = now;
            services.settings->setString ("session", now);
            services.settings->save();
        }
    }

    void MainComponent::showDialog (juce::Component* content, const juce::String& title, bool resizable)
    {
        juce::DialogWindow::LaunchOptions options;
        options.content.setOwned (content);
        options.dialogTitle = title;
        options.dialogBackgroundColour = theme::background;
        options.componentToCentreAround = this;
        options.escapeKeyTriggersCloseButton = true;
        options.useNativeTitleBar = true;
        options.resizable = resizable;
        options.launchAsync();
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
