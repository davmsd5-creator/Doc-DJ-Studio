// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <array>

#include <juce_gui_basics/juce_gui_basics.h>

#include "UserInterface/Theme.h"

namespace docdj::ui
{
    /** Couleurs des 8 hot cues (dans l'ordre des pads). */
    inline const std::array<juce::Colour, 8> hotCueColours {
        juce::Colour (0xffff4d4d), juce::Colour (0xffff9b3d), juce::Colour (0xffffd93d), juce::Colour (0xff4cd964),
        juce::Colour (0xff3dd6ff), juce::Colour (0xff4d7cff), juce::Colour (0xffa45cff), juce::Colour (0xffff5cc8) };

    inline const juce::Colour loopColour { 0xff38e08c };
    inline const juce::Colour cueColour { 0xffffa23a };

    /** Bouton à deux états, allumé dans la couleur donnée (l'état vient du moteur, pas du clic). */
    inline void styleButton (juce::TextButton& button, juce::Colour onColour, float fontHeight = 13.0f)
    {
        button.setColour (juce::TextButton::buttonColourId, theme::panelRaised);
        button.setColour (juce::TextButton::buttonOnColourId, onColour);
        button.setColour (juce::TextButton::textColourOffId, theme::textPrimary);
        button.setColour (juce::TextButton::textColourOnId, juce::Colours::black);
        button.setColour (juce::ComboBox::outlineColourId, theme::border);
        button.getProperties().set ("fontHeight", fontHeight);
    }

    /** Fond et titre d'un panneau, comme les autres zones de l'écran. Renvoie la zone de contenu. */
    inline juce::Rectangle<int> paintPanel (juce::Graphics& g, juce::Rectangle<int> bounds, juce::Colour accent,
                                            const juce::String& title)
    {
        const auto r = bounds.toFloat().reduced ((float) theme::gap * 0.5f);
        g.setColour (theme::panel);
        g.fillRoundedRectangle (r, theme::cornerRadius);
        g.setColour (accent.withAlpha (0.45f));
        g.drawRoundedRectangle (r.reduced (0.75f), theme::cornerRadius, 1.2f);

        auto content = bounds.reduced (theme::gap / 2).reduced (10, 6);
        if (title.isNotEmpty())
        {
            g.setColour (accent);
            g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
            g.drawText (title, content.removeFromTop (18), juce::Justification::centredLeft, true);
        }
        return content;
    }

    /** Zone de contenu d'un panneau peint avec paintPanel (avec ou sans titre). */
    inline juce::Rectangle<int> panelContent (juce::Rectangle<int> bounds, bool withTitle)
    {
        auto content = bounds.reduced (theme::gap / 2).reduced (10, 6);
        if (withTitle)
            content.removeFromTop (18);
        return content;
    }

    /** « 1:23.4 » : minutes, secondes et dixièmes, comme sur les platines. */
    inline juce::String formatClock (double seconds)
    {
        const auto tenths = (juce::int64) std::floor (juce::jmax (0.0, seconds) * 10.0);
        return juce::String (tenths / 600) + ":" + juce::String ((tenths / 10) % 60).paddedLeft ('0', 2) + "."
               + juce::String (tenths % 10);
    }

    inline juce::String formatBpm (double value)
    {
        return value > 0.0 ? juce::String (value, 2) : juce::String ("--.--");
    }
}
