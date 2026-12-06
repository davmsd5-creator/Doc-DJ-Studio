// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "UserInterface/TransportButton.h"
#include "UserInterface/Theme.h"

namespace docdj
{
    namespace
    {
        // Couleur habituelle du CUE sur les platines : orange.
        const juce::Colour cueColour { 0xffffa23a };
    }

    TransportButton::TransportButton (Kind buttonKind, juce::Colour accentColour)
        : juce::Button (buttonKind == Kind::cue ? "CUE" : "PLAY"),
          kind (buttonKind),
          accent (accentColour)
    {
        setTitle (kind == Kind::cue ? "CUE" : "Lecture / pause");
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setWantsKeyboardFocus (false);
    }

    void TransportButton::setLit (bool shouldBeLit)
    {
        if (lit != shouldBeLit)
        {
            lit = shouldBeLit;
            repaint();
        }
    }

    void TransportButton::setShowsPause (bool shouldShowPause)
    {
        if (showsPause != shouldShowPause)
        {
            showsPause = shouldShowPause;
            repaint();
        }
    }

    void TransportButton::mouseDown (const juce::MouseEvent& event)
    {
        juce::Button::mouseDown (event);

        if (isEnabled() && ! pressed)
        {
            pressed = true;

            if (onPressChanged)
                onPressChanged (true);
        }
    }

    void TransportButton::mouseUp (const juce::MouseEvent& event)
    {
        juce::Button::mouseUp (event);

        if (pressed)
        {
            pressed = false;

            if (onPressChanged)
                onPressChanged (false);
        }
    }

    void TransportButton::paintButton (juce::Graphics& g, bool isHighlighted, bool isDown)
    {
        const auto colour = kind == Kind::cue ? cueColour : accent;
        auto bounds = getLocalBounds().toFloat().reduced (1.5f);

        g.setColour (isDown ? theme::panelRaised.brighter (0.15f)
                            : (isHighlighted ? theme::panelRaised.brighter (0.06f) : theme::panelRaised));
        g.fillRoundedRectangle (bounds, 8.0f);

        g.setColour (lit ? colour : colour.withAlpha (isEnabled() ? 0.45f : 0.2f));
        g.drawRoundedRectangle (bounds, 8.0f, lit ? 2.5f : 1.5f);

        const auto symbolColour = isEnabled() ? (lit ? colour : theme::textPrimary) : theme::textSecondary.withAlpha (0.5f);
        g.setColour (symbolColour);

        if (kind == Kind::cue)
        {
            g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
            g.drawText ("CUE", bounds, juce::Justification::centred, false);
            return;
        }

        const auto size = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.42f;
        const auto symbol = bounds.withSizeKeepingCentre (size, size);

        if (showsPause)
        {
            const auto barWidth = size * 0.3f;
            g.fillRoundedRectangle (symbol.withWidth (barWidth), 1.5f);
            g.fillRoundedRectangle (symbol.withLeft (symbol.getRight() - barWidth), 1.5f);
        }
        else
        {
            juce::Path triangle;
            triangle.addTriangle (symbol.getX() + size * 0.1f, symbol.getY(),
                                  symbol.getX() + size * 0.1f, symbol.getBottom(),
                                  symbol.getRight(), symbol.getCentreY());
            g.fillPath (triangle);
        }
    }
}
