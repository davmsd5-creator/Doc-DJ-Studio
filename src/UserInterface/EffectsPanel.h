// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <array>

#include <juce_gui_basics/juce_gui_basics.h>

#include "UserInterface/AppServices.h"

namespace docdj
{
    struct FxParameters;

    /** Panneau EFFETS : 2 unités d'effets calées sur le BPM. Pour chacune : la voie (A ou B), la source
        dans le deck (ENSEMBLE, VOCAL ou INSTRU, avec les stems), l'effet, ON, le dosage et la durée
        en temps (1/8 à 8). */
    class EffectsPanel final : public juce::Component, private juce::Timer
    {
    public:
        explicit EffectsPanel (AppServices& services);
        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        struct Unit
        {
            int index = 0;
            juce::TextButton deckButton, sourceButton, onButton, shorter, longer;
            std::array<juce::TextButton, 6> types;
            juce::Slider depth;
            juce::Rectangle<int> beatsArea, titleArea;
        };
        void timerCallback() override;

        AppServices& services;
        std::array<Unit, 2> units;

        JUCE_DECLARE_NON_COPYABLE (EffectsPanel)
    };
}
