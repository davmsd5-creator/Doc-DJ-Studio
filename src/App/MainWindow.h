// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include "UserInterface/AppServices.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include "AudioEngine/AudioEngine.h"
#include "DeckManager/DeckManager.h"

namespace docdj
{
    /** Fenêtre principale : redimensionnable, avec la barre de titre du système. */
    class MainWindow final : public juce::DocumentWindow
    {
    public:
        MainWindow (const juce::String& name, AppServices& services);

        void closeButtonPressed() override;

    private:
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainWindow)
    };
}
