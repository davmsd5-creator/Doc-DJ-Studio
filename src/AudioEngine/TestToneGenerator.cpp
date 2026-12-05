// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "AudioEngine/TestToneGenerator.h"

#include <cmath>

namespace docdj
{
    void TestToneGenerator::prepare (double sampleRate) noexcept
    {
        jassert (sampleRate > 0.0);

        phase = 0.0;
        phaseIncrement = frequencyHz / sampleRate;

        gain.reset (sampleRate, fadeSeconds);
        gain.setCurrentAndTargetValue (0.0f);
        enabled = false;
    }

    void TestToneGenerator::setEnabled (bool shouldBeEnabled) noexcept
    {
        enabled = shouldBeEnabled;
        gain.setTargetValue (enabled ? peakLevel() : 0.0f);
    }

    bool TestToneGenerator::isAudible() const noexcept
    {
        return gain.isSmoothing() || gain.getCurrentValue() > 0.0f;
    }

    void TestToneGenerator::addTo (float* const* channels, int numChannels, int numSamples) noexcept
    {
        if (! isAudible())
            return;

        for (int i = 0; i < numSamples; ++i)
        {
            const auto sample = gain.getNextValue()
                              * (float) std::sin (juce::MathConstants<double>::twoPi * phase);

            phase += phaseIncrement;

            if (phase >= 1.0)
                phase -= 1.0;

            for (int channel = 0; channel < numChannels; ++channel)
                if (channels[channel] != nullptr)
                    channels[channel][i] += sample;
        }
    }
}
