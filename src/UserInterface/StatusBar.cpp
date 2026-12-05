// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "UserInterface/StatusBar.h"
#include "UserInterface/Theme.h"
#include "Core/BuildInfo.h"
#include "Core/SystemInfo.h"
#include "Core/Text.h"

namespace docdj
{
    StatusBar::StatusBar()
        : versionText (juce::String (build::productName) + " " + build::version + fr (" · ") + build::milestone),
          systemText (system::summary()),
          audioText (fr ("Audio : pas encore actif (étape 3)"))
    {
        setInterceptsMouseClicks (false, false);
    }

    void StatusBar::paint (juce::Graphics& g)
    {
        g.setColour (theme::panel);
        g.fillRect (getLocalBounds());

        g.setColour (theme::border);
        g.drawHorizontalLine (0, 0.0f, (float) getWidth());

        const auto r = getLocalBounds().reduced (12, 0);
        g.setFont (juce::FontOptions (12.0f));
        g.setColour (theme::textSecondary);
        g.drawText (versionText, r, juce::Justification::centredLeft, true);
        g.drawText (systemText, r, juce::Justification::centred, true);
        g.drawText (audioText, r, juce::Justification::centredRight, true);
    }
}
