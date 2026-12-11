// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <array>

#include <juce_gui_basics/juce_gui_basics.h>

#include "UserInterface/AppServices.h"

namespace docdj
{
    struct DeckControls;

    /** Panneau « STEMS MIXER » (étapes 14 à 16) : pour les decks A et B, préparer les stems,
        voir l'avancement, puis régler Vocals, Melody, Bass et Drums (niveau, Mute, Solo).
        Les pads STEMS des decks et le MIDI agissent sur les mêmes réglages. */
    class StemsPanel final : public juce::Component, private juce::Timer
    {
    public:
        explicit StemsPanel (AppServices& services);
        ~StemsPanel() override;

        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        struct Strip
        {
            int deck = 0;
            juce::TextButton prepare;
            std::array<juce::Slider, 4> levels;
            std::array<juce::TextButton, 4> mutes, solos;
            juce::Rectangle<int> header;
            float progress = 0.0f;
            juce::String status;
        };

        void timerCallback() override;
        void prepareOrCancel (Strip& strip);

        AppServices& services;
        std::array<Strip, 2> strips;
        juce::TextButton clearCache, qualityButton;
        void updateQualityButton();
        juce::Rectangle<int> footer;
        juce::String cacheText;
        int ticks = 0;

        JUCE_DECLARE_NON_COPYABLE (StemsPanel)
    };
}
