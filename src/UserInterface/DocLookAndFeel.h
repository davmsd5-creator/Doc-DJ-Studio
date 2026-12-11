// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace docdj
{
    /** Apparence sombre de DOC DJ STUDIO, utilisée par toutes les fenêtres. */
    class DocLookAndFeel final : public juce::LookAndFeel_V4
    {
    public:
        DocLookAndFeel();

        /** Boutons rotatifs du mixer. Un bouton « bipolaire » (propriété "bipolar" du Slider)
            part du centre : EQ, filtre, gain. */
        void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                               float sliderPosProportional, float rotaryStartAngle,
                               float rotaryEndAngle, juce::Slider&) override;

        /** Faders (volumes) et crossfader : un rail fin et un curseur bien visible. */
        void drawLinearSlider (juce::Graphics&, int x, int y, int width, int height,
                               float sliderPos, float minSliderPos, float maxSliderPos,
                               juce::Slider::SliderStyle, juce::Slider&) override;

        /** Police des boutons : taille demandée par ui::styleButton (propriété « fontHeight »),
            jamais plus grande que le bouton ne le permet. */
        juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;

    private:
        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DocLookAndFeel)
    };
}
