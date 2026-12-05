// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "App/MainWindow.h"
#include "UserInterface/MainComponent.h"
#include "UserInterface/Theme.h"
#include "Core/Constants.h"

namespace docdj
{
    MainWindow::MainWindow (const juce::String& name, AudioEngine& engine, DeckManager& deckManager)
        : juce::DocumentWindow (name, theme::background, juce::DocumentWindow::allButtons)
    {
        setUsingNativeTitleBar (true);
        setContentOwned (new MainComponent (engine, deckManager), true);
        setResizable (true, true);

        // Taille minimale 1280 x 720, réduite si l'écran est plus petit.
        auto minWidth  = kMinWindowWidth;
        auto minHeight = kMinWindowHeight;
        auto width     = kDefaultWindowWidth;
        auto height    = kDefaultWindowHeight;

        if (const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        {
            const auto screen = display->userBounds.toNearestInt();
            minWidth  = juce::jmin (minWidth, screen.getWidth());
            minHeight = juce::jmin (minHeight, screen.getHeight());
            width     = juce::jlimit (minWidth, screen.getWidth(), width);
            height    = juce::jlimit (minHeight, screen.getHeight(), height);
        }

        setResizeLimits (minWidth, minHeight, 16384, 16384);
        centreWithSize (width, height);
        setVisible (true);
    }

    void MainWindow::closeButtonPressed()
    {
        juce::JUCEApplication::getInstance()->systemRequestedQuit();
    }
}
