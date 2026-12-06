// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "Mixer/MixerParameters.h"

#include <juce_core/juce_core.h>

#include <cmath>

namespace docdj
{
    MixerParameters::MixerParameters()
    {
        // Comme sur la plupart des logiciels DJ : Deck A à gauche, Deck B à droite.
        channels[0].assign = (int) CrossfaderAssign::left;
        channels[1].assign = (int) CrossfaderAssign::right;
    }

    namespace mixing
    {
        namespace
        {
            constexpr float killThreshold = -0.98f;      // en dessous : bande coupée net
            constexpr float limiterThreshold = 0.891251f; // -1 dBFS
        }

        float eqGain (float knob) noexcept
        {
            knob = juce::jlimit (-1.0f, 1.0f, knob);

            if (knob <= killThreshold)
                return 0.0f;

            const auto decibels = knob < 0.0f ? 40.0f * knob : 6.0f * knob;
            return std::pow (10.0f, decibels / 20.0f);
        }

        float faderGain (float position) noexcept
        {
            position = juce::jlimit (0.0f, 1.0f, position);
            return position * position;
        }

        float masterGain (float position) noexcept
        {
            return faderGain (position);
        }

        void crossfaderGains (float x, CrossfaderCurve curve, float& leftGain, float& rightGain) noexcept
        {
            x = juce::jlimit (-1.0f, 1.0f, x);

            if (curve == CrossfaderCurve::scratch)
            {
                // À fond partout, coupure franche sur les 5 derniers % de chaque côté.
                leftGain  = juce::jlimit (0.0f, 1.0f, (1.0f - x) / 0.05f);
                rightGain = juce::jlimit (0.0f, 1.0f, (1.0f + x) / 0.05f);
                return;
            }

            const auto halfPi = juce::MathConstants<float>::halfPi;
            leftGain  = x <= 0.0f ? 1.0f : std::cos (x * halfPi);
            rightGain = x >= 0.0f ? 1.0f : std::cos (-x * halfPi);
        }

        float lowPassCutoff (float knob) noexcept
        {
            // De 20 kHz (près du centre) à 60 Hz (tout à gauche), sur une échelle logarithmique.
            const auto amount = juce::jlimit (0.0f, 1.0f, -knob);
            return 20000.0f * std::pow (60.0f / 20000.0f, amount);
        }

        float highPassCutoff (float knob) noexcept
        {
            // De 15 Hz (près du centre) à 8 kHz (tout à droite).
            const auto amount = juce::jlimit (0.0f, 1.0f, knob);
            return 15.0f * std::pow (8000.0f / 15.0f, amount);
        }

        float filterWet (float knob) noexcept
        {
            // Zone morte de ±2 % au centre, puis entrée progressive jusqu'à ±10 %.
            return juce::jlimit (0.0f, 1.0f, (std::abs (knob) - 0.02f) / 0.08f);
        }

        float softLimit (float sample) noexcept
        {
            const auto magnitude = std::abs (sample);

            if (magnitude <= limiterThreshold)
                return sample;

            const auto room = 1.0f - limiterThreshold;
            const auto limited = limiterThreshold + room * std::tanh ((magnitude - limiterThreshold) / room);
            return sample < 0.0f ? -limited : limited;
        }
    }
}
