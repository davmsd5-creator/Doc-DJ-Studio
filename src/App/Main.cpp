// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Point d'entrée de l'application.

#include <juce_gui_basics/juce_gui_basics.h>

#include "App/DeckAudioLink.h"
#include "App/LibraryDeckLink.h"
#include "App/StemsDeckLink.h"
#include "MIDIManager/MidiManager.h"
#include "MusicLibrary/LibraryScanner.h"
#include "App/MainWindow.h"
#include "AudioEngine/AudioEngine.h"
#include "Core/BuildInfo.h"
#include "DeckManager/DeckManager.h"
#include "DeckManager/TrackDecoder.h"
#include "EffectsEngine/SampleLibrary.h"
#include "Settings/AppSettings.h"
#include "UserInterface/DocLookAndFeel.h"
#include "UserInterface/FrenchTranslations.h"

namespace docdj
{
    class DocDJApplication final : public juce::JUCEApplication,
                                   private juce::ChangeListener
    {
    public:
        DocDJApplication() = default;

        const juce::String getApplicationName() override    { return build::productName; }
        const juce::String getApplicationVersion() override { return build::version; }
        bool moreThanOneInstanceAllowed() override          { return false; }

        void initialise (const juce::String& commandLine) override
        {
            lookAndFeel = std::make_unique<DocLookAndFeel>();
            juce::LookAndFeel::setDefaultLookAndFeel (lookAndFeel.get());
            installFrenchTranslations();

            // La sortie audio s'ouvre avant la fenêtre : la barre d'état montre tout de suite son état.
            settings = std::make_unique<AppSettings>();
            audioEngine = std::make_unique<AudioEngine>();

            const auto savedAudioState = settings->getAudioDeviceState();
            audioEngine->initialise (savedAudioState.get());
            audioEngine->getDeviceManager().addChangeListener (this);

            // Les decks et leur chargement en arrière-plan (étape 4), reliés au moteur audio (étape 5).
            deckManager = std::make_unique<DeckManager>();
            deckAudioLink = std::make_unique<DeckAudioLink> (*deckManager, *audioEngine);

            // Bibliothèque (étape 12) et analyse (étape 13), reliées aux decks.
            library = std::make_unique<MusicLibrary>();
            if (! library->open (MusicLibrary::getDefaultFile()))
                DBG ("Bibliotheque indisponible : " << library->getLastError());
            juce::StringArray extensions;
            for (auto* format : deckManager->getFormats())
                extensions.addArray (format->getFileExtensions());
            scanner = std::make_unique<LibraryScanner> (*library, extensions);
            analysis = std::make_unique<AnalysisService> (deckManager->getFormats());
            libraryDeckLink = std::make_unique<LibraryDeckLink> (*deckManager, *audioEngine, *library, *analysis);
            analysis->onAnalysed = [this] (const juce::File& file, const AnalysisResult& result)
            {
                libraryDeckLink->analysed (file, result);
            };
            scanner->onFinished = [this] (const juce::Array<juce::File>& added)
            {
                for (const auto& file : added)
                    if (const auto record = library->getTrack (file); record.has_value() && ! record->analyzed)
                        analysis->analyse (file);
            };

            // Stems (étapes 14 à 16) : cache et modèles dans le dossier de l'application.
            stems = std::make_unique<StemsService> (MusicLibrary::getDefaultFile().getParentDirectory());
            stemsDeckLink = std::make_unique<StemsDeckLink> (*deckManager, *audioEngine, *stems);
            // Qualité des stems : maximale par défaut sur Mac (calcul matriciel Accelerate), rapide ailleurs.
           #if JUCE_MAC
            const juce::String defaultQuality ("max");
           #else
            const juce::String defaultQuality ("fast");
           #endif
            stems->setMaximumQuality (settings->getString ("stems.quality", defaultQuality) == "max");

            // MIDI (étapes 18 et 19) : réglage gardé dans le dossier de l'application.
            midi = std::make_unique<MidiManager> (*audioEngine, *deckManager,
                                                  MusicLibrary::getDefaultFile().getSiblingFile ("midi-mapping.xml"));

            // Banque de samples (version 1.1) : sons copiés dans le dossier « Samples » de l'application.
            samples = std::make_unique<SampleLibrary> (*audioEngine, settings.get(),
                                                       MusicLibrary::getDefaultFile().getParentDirectory().getChildFile ("Samples"));

            services.engine = audioEngine.get();
            services.samples = samples.get();
            services.midi = midi.get();
            services.settings = settings.get();
            services.stems = stems.get();
            services.decks = deckManager.get();
            services.library = library->isOpen() ? library.get() : nullptr;
            services.scanner = scanner.get();
            services.analysis = analysis.get();

            mainWindow = std::make_unique<MainWindow> (getApplicationName(), services);
            loadFilesFrom (commandLine);
        }

        /** Morceaux passés au lancement (« Ouvrir avec », ou en ligne de commande) : Deck A, puis Deck B. */
        void loadFilesFrom (const juce::String& commandLine)
        {
            int deckIndex = 0;
            for (const auto& argument : juce::StringArray::fromTokens (commandLine, true))
            {
                const juce::File file (argument.unquoted());
                if (deckIndex < kDefaultActiveDecks && juce::File::isAbsolutePath (argument.unquoted()) && file.existsAsFile()
                    && canLoadFile (deckManager->getFormats(), file))
                    deckManager->getDeck (deckIndex++).load (file);
            }
        }

        void anotherInstanceStarted (const juce::String& commandLine) override
        {
            if (mainWindow != nullptr)
                mainWindow->toFront (true);
            if (deckManager != nullptr)
                loadFilesFrom (commandLine);
        }

        void shutdown() override
        {
            if (auto* modalManager = juce::ModalComponentManager::getInstance())
                modalManager->cancelAllModalComponents();

            // Ordre de fermeture : l'interface (qui utilise les decks et le moteur), puis les decks
            // (les chargements en cours sont annulés), le moteur audio, les réglages, et enfin
            // les traductions et l'apparence.
            mainWindow = nullptr;
            samples = nullptr;
            midi = nullptr;
            libraryDeckLink = nullptr;
            stemsDeckLink = nullptr;
            stems = nullptr;
            analysis = nullptr;
            scanner = nullptr;
            library = nullptr;
            deckAudioLink = nullptr;
            deckManager = nullptr;

            if (audioEngine != nullptr)
            {
                audioEngine->getDeviceManager().removeChangeListener (this);
                saveAudioSettings();
                audioEngine->shutdown();
                audioEngine = nullptr;
            }

            settings = nullptr;
            removeTranslations();
            juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        }

        void systemRequestedQuit() override
        {
            quit();
        }


    private:
        // Appelé quand la sortie audio change (choix dans Settings, contrôleur branché...).
        void changeListenerCallback (juce::ChangeBroadcaster*) override
        {
            saveAudioSettings();
        }

        void saveAudioSettings()
        {
            if (audioEngine == nullptr || settings == nullptr)
                return;

            // Si rien n'a été choisi à la main, il n'y a rien à garder : la sortie
            // du système sera reprise au prochain lancement.
            if (const auto state = audioEngine->createStateXml())
            {
                settings->setAudioDeviceState (state.get());
                settings->save();
            }
        }

        // L'apparence vit aussi longtemps que l'application : elle est détruite après toutes les fenêtres.
        std::unique_ptr<DocLookAndFeel> lookAndFeel;
        std::unique_ptr<AppSettings> settings;
        std::unique_ptr<AudioEngine> audioEngine;
        std::unique_ptr<DeckManager> deckManager;
        std::unique_ptr<DeckAudioLink> deckAudioLink;
        std::unique_ptr<MusicLibrary> library;
        std::unique_ptr<LibraryScanner> scanner;
        std::unique_ptr<AnalysisService> analysis;
        std::unique_ptr<LibraryDeckLink> libraryDeckLink;
        std::unique_ptr<StemsService> stems;
        std::unique_ptr<MidiManager> midi;
        std::unique_ptr<StemsDeckLink> stemsDeckLink;
        std::unique_ptr<SampleLibrary> samples;
        AppServices services;
        std::unique_ptr<MainWindow> mainWindow;
    };
}

START_JUCE_APPLICATION (docdj::DocDJApplication)
