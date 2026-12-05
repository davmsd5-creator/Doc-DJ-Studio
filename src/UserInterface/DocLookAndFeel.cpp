// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "UserInterface/DocLookAndFeel.h"
#include "UserInterface/Theme.h"

namespace docdj
{
    namespace
    {
        juce::LookAndFeel_V4::ColourScheme makeDocColourScheme()
        {
            // Ordre imposé par JUCE : windowBackground, widgetBackground, menuBackground,
            // outline, defaultText, defaultFill, highlightedText, highlightedFill, menuText.
            return { theme::background, theme::panel,       theme::panelRaised,
                     theme::border,     theme::textPrimary, theme::panelRaised,
                     theme::textPrimary, theme::accent,     theme::textPrimary };
        }
    }

    DocLookAndFeel::DocLookAndFeel()
        : juce::LookAndFeel_V4 (makeDocColourScheme())
    {
        setColour (juce::ResizableWindow::backgroundColourId, theme::background);
        setColour (juce::DocumentWindow::textColourId, theme::textPrimary);
        setColour (juce::Label::textColourId, theme::textPrimary);
        setColour (juce::TextButton::buttonColourId, theme::panelRaised);
        setColour (juce::TextButton::buttonOnColourId, theme::accent);
        setColour (juce::TextButton::textColourOffId, theme::textPrimary);
        setColour (juce::TextButton::textColourOnId, theme::textPrimary);
        setColour (juce::HyperlinkButton::textColourId, theme::accent);
        setColour (juce::TooltipWindow::backgroundColourId, theme::panelRaised);
        setColour (juce::TooltipWindow::textColourId, theme::textPrimary);
        setColour (juce::TooltipWindow::outlineColourId, theme::border);
    }
}
