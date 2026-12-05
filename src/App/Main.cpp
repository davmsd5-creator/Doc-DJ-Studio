// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Point d'entrée de l'application.

#include <juce_gui_basics/juce_gui_basics.h>

#include "App/MainWindow.h"
#include "Core/BuildInfo.h"
#include "UserInterface/DocLookAndFeel.h"

namespace docdj
{
    class DocDJApplication final : public juce::JUCEApplication
    {
    public:
        DocDJApplication() = default;

        const juce::String getApplicationName() override    { return build::productName; }
        const juce::String getApplicationVersion() override { return build::version; }
        bool moreThanOneInstanceAllowed() override          { return false; }

        void initialise (const juce::String&) override
        {
            lookAndFeel = std::make_unique<DocLookAndFeel>();
            juce::LookAndFeel::setDefaultLookAndFeel (lookAndFeel.get());

            mainWindow = std::make_unique<MainWindow> (getApplicationName());
        }

        void shutdown() override
        {
            if (auto* modalManager = juce::ModalComponentManager::getInstance())
                modalManager->cancelAllModalComponents();

            mainWindow = nullptr;
            juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        }

        void systemRequestedQuit() override
        {
            quit();
        }

        void anotherInstanceStarted (const juce::String&) override
        {
            if (mainWindow != nullptr)
                mainWindow->toFront (true);
        }

    private:
        // L'apparence vit aussi longtemps que l'application : elle est détruite après toutes les fenêtres.
        std::unique_ptr<DocLookAndFeel> lookAndFeel;
        std::unique_ptr<MainWindow> mainWindow;
    };
}

START_JUCE_APPLICATION (docdj::DocDJApplication)
