// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "AudioEngine/AudioRenderer.h"

namespace docdj
{
    AudioRenderer::AudioRenderer()
        : deckBuffers (2 * kMaxDecks, maxInternalBlockSize)
    {
        deckBuffers.clear();
        prepare (48000.0);
    }

    bool AudioRenderer::post (const AudioCommand& command) noexcept
    {
        return commands.push (command);
    }

    void AudioRenderer::prepare (double sampleRate)
    {
        testTone.prepare (sampleRate);
        testToneAudible.store (false, std::memory_order_relaxed);

        for (auto& deck : decks)
            deck.prepare (sampleRate);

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

        // Pour l'instant (étape 5), chaque deck va droit sur la sortie Master, au volume 1 :
        // le mixer (gain, EQ, volumes, crossfader) arrive à l'étape 6.
        float* masterLeft  = numChannels > 0 ? outputs[0] : nullptr;
        float* masterRight = numChannels > 1 ? outputs[1] : nullptr;

        for (int start = 0; start < numSamples; start += maxInternalBlockSize)
        {
            const auto blockSize = juce::jmin (maxInternalBlockSize, numSamples - start);

            for (size_t d = 0; d < decks.size(); ++d)
            {
                auto* left  = deckBuffers.getWritePointer ((int) (2 * d));
                auto* right = deckBuffers.getWritePointer ((int) (2 * d + 1));

                decks[d].render (left, right, blockSize);

                if (masterLeft != nullptr)
                    juce::FloatVectorOperations::add (masterLeft + start, left, blockSize);

                if (masterRight != nullptr)
                    juce::FloatVectorOperations::add (masterRight + start, right, blockSize);
            }
        }

        testTone.addTo (outputs, juce::jmin (numChannels, masterChannels), numSamples);
        testToneAudible.store (testTone.isAudible(), std::memory_order_relaxed);

        publishFeedback();
    }

    void AudioRenderer::handle (const AudioCommand& command) noexcept
    {
        const auto deckIndex = (size_t) juce::jlimit (0, kMaxDecks - 1, (int) command.deck);
        auto& deck = decks[deckIndex];

        switch (command.type)
        {
            case AudioCommand::Type::setTestToneEnabled:
                testTone.setEnabled (command.value > 0.5);
                break;

            case AudioCommand::Type::loadTrack:
                deck.setTrack (command.track);
                deckTrackNumbers[deckIndex] = command.number;
                appliedTrackNumber.store (command.number, std::memory_order_release);
                break;

            case AudioCommand::Type::playPause:  deck.playPause();                     break;
            case AudioCommand::Type::setPlaying: deck.setPlaying (command.value > 0.5); break;
            case AudioCommand::Type::cueDown:    deck.cueDown();                       break;
            case AudioCommand::Type::cueUp:      deck.cueUp();                         break;
            case AudioCommand::Type::seek:       deck.seek (command.value);            break;
        }
    }

    void AudioRenderer::publishFeedback() noexcept
    {
        for (size_t d = 0; d < decks.size(); ++d)
        {
            feedback[d].position.store (decks[d].getPosition(), std::memory_order_relaxed);
            feedback[d].cuePoint.store (decks[d].getCuePoint(), std::memory_order_relaxed);
            feedback[d].playing.store (decks[d].isPlaying(), std::memory_order_relaxed);
            feedback[d].trackNumber.store (deckTrackNumbers[d], std::memory_order_release);
        }
    }
}
