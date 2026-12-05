// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "UserInterface/PlaceholderPanel.h"
#include "UserInterface/Theme.h"
#include "Core/Text.h"

namespace docdj
{
    PlaceholderPanel::PlaceholderPanel (juce::String name, juce::String work, juce::Colour accentColour)
        : zoneName (std::move (name)), plannedWork (std::move (work)), accent (accentColour)
    {
        setTitle (zoneName);
        setDescription (fr ("À venir : ") + plannedWork);
        setInterceptsMouseClicks (false, false);
    }

    void PlaceholderPanel::paint (juce::Graphics& g)
    {
        const auto bounds = getLocalBounds().toFloat().reduced ((float) theme::gap * 0.5f);

        g.setColour (theme::panel);
        g.fillRoundedRectangle (bounds, theme::cornerRadius);

        g.setColour (accent.withAlpha (0.6f));
        g.drawRoundedRectangle (bounds.reduced (0.75f), theme::cornerRadius, 1.5f);

        auto text = bounds.reduced (14.0f, 8.0f).toNearestInt();
        const auto status = fr ("À venir · ") + plannedWork;

        if (text.getHeight() < 44)
        {
            // Zone basse : titre et statut sur une seule ligne.
            const juce::Font titleFont (juce::FontOptions (14.0f, juce::Font::bold));
            const int titleWidth = juce::jmin (text.getWidth() / 2,
                                               juce::GlyphArrangement::getStringWidthInt (titleFont, zoneName) + 16);
            g.setColour (accent);
            g.setFont (titleFont);
            g.drawText (zoneName, text.removeFromLeft (titleWidth), juce::Justification::centredLeft, true);

            g.setColour (theme::textSecondary);
            g.setFont (juce::FontOptions (13.0f));
            g.drawText (status, text, juce::Justification::centredLeft, true);
            return;
        }

        g.setColour (accent);
        g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
        g.drawText (zoneName, text.removeFromTop (22), juce::Justification::centredLeft, true);

        g.setColour (theme::textSecondary);
        g.setFont (juce::FontOptions (13.0f));
        g.drawFittedText (status, text.removeFromTop (36), juce::Justification::topLeft, 2, 1.0f);
    }
}
