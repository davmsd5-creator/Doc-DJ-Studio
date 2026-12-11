// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <array>

#include <juce_gui_basics/juce_gui_basics.h>

#include "AudioEngine/AudioEngine.h"
#include "BPMEngine/BpmMath.h"

namespace docdj
{
    /** Panneau « BPM MANUEL · MASTER CLOCK » (étapes 8 et 9) : choix de l'horloge Master
        (Interne, Deck A, Deck B, Externe), BPM saisi au 0,01 près, TAP, flash des temps,
        décalage de phase. Le BPM saisi donne le tempo, jamais la phase. */
    class BpmPanel final : public juce::Component, private juce::Timer
    {
    public:
        explicit BpmPanel (AudioEngine& engine);

        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        void timerCallback() override;
        ClockSource getSource() const;
        double getManualBpm() const;
        void setManualBpm (double value);
        void tap();

        AudioEngine& engine;
        ClockParameters& clock;
        std::array<juce::TextButton, 4> sourceButtons;
        juce::Label bpmEditor;
        juce::TextButton minusOne, minusFine, plusFine, plusOne, halve, twice, tapButton, phaseBack, phaseForward;
        TapTempo tapTempo;
        juce::Rectangle<int> flashArea, infoArea;
        double shownBeats = 0.0;

        JUCE_DECLARE_NON_COPYABLE (BpmPanel)
    };
}
