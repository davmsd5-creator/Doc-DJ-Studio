// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "AudioEngine/AudioEngine.h"

namespace docdj
{
    /** Le jog, d'après le fonctionnement de Serato (dessin original) :
        anneau de progression, alerte de fin de morceau (30 s), repère qui tourne
        à 33⅓ tours/min, hot cues et point CUE sur l'anneau, BPM et pitch au centre.
        Main posée (clic) et glisser en rond = scratch ; molette = nudge. */
    class JogWheel final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        JogWheel (AudioEngine& engine, int deckIndex, juce::Colour accentColour);

        void update (const DeckPlaybackState& newState);

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    private:
        float angleAt (juce::Point<float> p) const;

        AudioEngine& engine;
        const int deck;
        const juce::Colour accent;
        DeckPlaybackState state;
        float lastAngle = 0.0f;
        bool touching = false;

        JUCE_DECLARE_NON_COPYABLE (JogWheel)
    };
}
