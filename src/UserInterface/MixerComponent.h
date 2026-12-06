// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "AudioEngine/AudioEngine.h"

namespace docdj
{
    /** Le mixer à l'écran : pour les decks A et B, gain, EQ (HI, MID, LOW), filtre, volume
        et préécoute casque (CUE) ; au centre, volume Master, vu-mètres, réglages du casque ;
        en bas, le crossfader et sa courbe.

        Les réglages sont écrits directement dans le moteur audio (valeurs atomiques).
        Ils suivent aussi les changements venus d'ailleurs (MIDI) 15 fois par seconde.
    */
    class MixerComponent final : public juce::Component,
                                 private juce::Timer
    {
    public:
        explicit MixerComponent (AudioEngine& engine);
        ~MixerComponent() override;

        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        struct Channel
        {
            juce::Slider trim, high, mid, low, filter, fader;
            juce::TextButton cue;
        };

        void timerCallback() override;
        void setUpKnob (juce::Slider& knob, const juce::String& tooltip, double min, double max, double initial,
                        juce::Colour colour, bool bipolar, std::function<void (float)> onChange);
        void setUpChannel (int index, juce::Colour colour);
        void updateCurveButton();
        void paintMeter (juce::Graphics&, juce::Rectangle<float> area, float level, bool clipped) const;

        AudioEngine& engine;
        MixerParameters& parameters;

        std::array<Channel, 2> channels;
        juce::Slider master, crossfader, cueMix, headphones;
        juce::TextButton curveButton;

        // Positions mémorisées pour les étiquettes et les vu-mètres.
        juce::Rectangle<int> titleArea;
        std::array<juce::Rectangle<int>, 2> meterAreas;
        juce::Rectangle<int> masterMeterArea;
        std::vector<std::pair<juce::Rectangle<int>, juce::String>> labels;

        std::array<float, 2> channelLevels {};
        float masterLevelLeft = 0.0f, masterLevelRight = 0.0f;
        juce::uint32 limitingUntil = 0;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MixerComponent)
    };
}
