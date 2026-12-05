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
    StatusBar::StatusBar (AudioEngine& audioEngine)
        : engine (audioEngine),
          versionText (juce::String (build::productName) + " " + build::version + fr (" · ") + fr (build::milestone)),
          systemText (system::summary())
    {
        updateAudioStatus();
        startTimerHz (2);
    }

    StatusBar::~StatusBar()
    {
        stopTimer();
    }

    void StatusBar::paint (juce::Graphics& g)
    {
        g.setColour (theme::panel);
        g.fillRect (getLocalBounds());

        g.setColour (theme::border);
        g.drawHorizontalLine (0, 0.0f, (float) getWidth());

        const juce::Font font (juce::FontOptions (12.0f));
        g.setFont (font);

        // L'état audio est prioritaire : il garde toute sa place, le texte de gauche
        // est raccourci (avec « ... ») si la fenêtre est étroite.
        auto r = getLocalBounds().reduced (12, 0);
        const auto audioWidth = juce::jmin (r.getWidth(),
                                            juce::GlyphArrangement::getStringWidthInt (font, audioText) + 4);
        auto audioArea = r.removeFromRight (audioWidth);

        const auto dotArea = r.removeFromRight (16).withSizeKeepingCentre (6, 6).toFloat();
        g.setColour (audioIsHealthy ? theme::accent : theme::textSecondary.withAlpha (0.5f));
        g.fillEllipse (dotArea);

        g.setColour (theme::textSecondary);
        g.drawText (versionText + fr ("   ·   ") + systemText, r, juce::Justification::centredLeft, true);

        g.setColour (audioIsHealthy ? theme::textPrimary : theme::textSecondary);
        g.drawText (audioText, audioArea, juce::Justification::centredRight, true);
    }

    void StatusBar::timerCallback()
    {
        updateAudioStatus();
    }

    void StatusBar::updateAudioStatus()
    {
        const auto status = engine.getStatus();
        const auto newText = formatAudioStatus (status);
        const auto healthy = status.isOpen && status.isRunning;

        setTooltip (describeAudioStatus (status));

        if (newText != audioText || healthy != audioIsHealthy)
        {
            audioText = newText;
            audioIsHealthy = healthy;
            repaint();
        }
    }
}
