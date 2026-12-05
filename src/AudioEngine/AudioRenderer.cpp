// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "AudioEngine/AudioRenderer.h"

namespace docdj
{
    bool AudioRenderer::post (const AudioCommand& command) noexcept
    {
        return commands.push (command);
    }

    void AudioRenderer::prepare (double sampleRate) noexcept
    {
        testTone.prepare (sampleRate);
        testToneAudible.store (false, std::memory_order_relaxed);
        restartCount.fetch_add (1, std::memory_order_release);
    }

    void AudioRenderer::render (float* const* outputs, int numChannels, int numSamples) noexcept
    {
        AudioCommand command;

        while (commands.pop (command))
            handle (command);

        for (int channel = 0; channel < numChannels; ++channel)
            if (outputs[channel] != nullptr)
                juce::FloatVectorOperations::clear (outputs[channel], numSamples);

        testTone.addTo (outputs, juce::jmin (numChannels, masterChannels), numSamples);

        testToneAudible.store (testTone.isAudible(), std::memory_order_relaxed);
    }

    void AudioRenderer::handle (const AudioCommand& command) noexcept
    {
        switch (command.type)
        {
            case AudioCommand::Type::setTestToneEnabled:
                testTone.setEnabled (command.value > 0.5f);
                break;
        }
    }
}
