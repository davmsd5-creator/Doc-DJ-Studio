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

    void DocLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                           float position, float startAngle, float endAngle, juce::Slider& slider)
    {
        const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (2.0f);
        const auto radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto centre = bounds.getCentre();
        const auto arcRadius = radius - 2.0f;
        const auto angle = startAngle + position * (endAngle - startAngle);
        const bool bipolar = (bool) slider.getProperties().getWithDefault ("bipolar", false);
        const auto fill = slider.findColour (juce::Slider::rotarySliderFillColourId);

        // Rail complet, puis la partie réglée (depuis le centre pour un bouton bipolaire).
        juce::Path track;
        track.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, endAngle, true);
        g.setColour (theme::border);
        g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const auto from = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;

        if (std::abs (angle - from) > 0.01f)
        {
            juce::Path value;
            value.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f,
                                 juce::jmin (from, angle), juce::jmax (from, angle), true);
            g.setColour (slider.isEnabled() ? fill : fill.withAlpha (0.3f));
            g.strokePath (value, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // Le bouton lui-même et son index.
        const auto knobRadius = arcRadius - 4.0f;
        g.setColour (theme::panelRaised.brighter (slider.isMouseOverOrDragging() ? 0.08f : 0.0f));
        g.fillEllipse (juce::Rectangle<float> (knobRadius * 2.0f, knobRadius * 2.0f).withCentre (centre));
        g.setColour (theme::border.brighter (0.2f));
        g.drawEllipse (juce::Rectangle<float> (knobRadius * 2.0f, knobRadius * 2.0f).withCentre (centre), 1.0f);

        const auto tip = centre.getPointOnCircumference (knobRadius - 1.5f, angle);
        const auto base = centre.getPointOnCircumference (knobRadius * 0.35f, angle);
        g.setColour (theme::textPrimary);
        g.drawLine ({ base, tip }, 2.0f);
    }

    void DocLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height,
                                           float sliderPos, float, float, juce::Slider::SliderStyle style, juce::Slider& slider)
    {
        const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat();
        const bool vertical = style == juce::Slider::LinearVertical;
        const auto fill = slider.findColour (juce::Slider::trackColourId);

        if (vertical)
        {
            const auto rail = juce::Rectangle<float> (3.0f, bounds.getHeight()).withCentre (bounds.getCentre());
            g.setColour (theme::background);
            g.fillRoundedRectangle (rail, 1.5f);
            g.setColour (fill.withAlpha (slider.isEnabled() ? 0.9f : 0.3f));
            g.fillRoundedRectangle (rail.withTop (sliderPos), 1.5f);

            const auto cap = juce::Rectangle<float> (juce::jmin (34.0f, bounds.getWidth()), 14.0f)
                                 .withCentre ({ bounds.getCentreX(), sliderPos });
            g.setColour (theme::panelRaised.brighter (0.25f));
            g.fillRoundedRectangle (cap, 3.0f);
            g.setColour (theme::textPrimary);
            g.fillRect (cap.withSizeKeepingCentre (cap.getWidth() - 8.0f, 1.5f));
        }
        else
        {
            const auto rail = juce::Rectangle<float> (bounds.getWidth(), 3.0f).withCentre (bounds.getCentre());
            g.setColour (theme::background);
            g.fillRoundedRectangle (rail, 1.5f);

            // Repère du centre du crossfader.
            g.setColour (theme::border.brighter (0.3f));
            g.fillRect (juce::Rectangle<float> (1.0f, 10.0f).withCentre (bounds.getCentre()));

            const auto cap = juce::Rectangle<float> (14.0f, juce::jmin (30.0f, bounds.getHeight()))
                                 .withCentre ({ sliderPos, bounds.getCentreY() });
            g.setColour (theme::panelRaised.brighter (0.25f));
            g.fillRoundedRectangle (cap, 3.0f);
            g.setColour (theme::textPrimary);
            g.fillRect (cap.withSizeKeepingCentre (1.5f, cap.getHeight() - 8.0f));
        }
    }

    juce::Font DocLookAndFeel::getTextButtonFont (juce::TextButton& button, int buttonHeight)
    {
        const auto wanted = button.getProperties().getWithDefault ("fontHeight", 13.0);
        return juce::Font (juce::FontOptions (juce::jmin ((float) (double) wanted, (float) buttonHeight * 0.62f)));
    }
}
