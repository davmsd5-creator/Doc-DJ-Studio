// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "DeckEngine/DeckPlayer.h"

#include <cmath>

namespace docdj
{
    void DeckPlayer::prepare (double deviceSampleRate) noexcept
    {
        jassert (deviceSampleRate > 0.0);
        deviceRate = deviceSampleRate;
        gainStep = (float) (1.0 / juce::jmax (1.0, declickSeconds * deviceRate));
        updateIncrement();
    }

    void DeckPlayer::setTrack (const LoadedTrack* newTrack) noexcept
    {
        // L'ancien morceau peut être libéré dès la fin de ce bloc : on ne le lit plus du tout.
        track = newTrack;
        trackRate = track != nullptr ? track->info.sampleRate : deviceRate;
        trackLength = track != nullptr ? (double) track->info.lengthInSamples : 0.0;
        playing = previewing = false;
        gain = targetGain = fadeGain = 0.0f;
        position = cuePoint = 0.0;
        updateIncrement();
    }

    void DeckPlayer::updateIncrement() noexcept
    {
        increment = tempoRatio * (track != nullptr ? trackRate : deviceRate) / deviceRate;
    }

    void DeckPlayer::setTempoRatio (double ratio) noexcept
    {
        tempoRatio = ratio;
        updateIncrement();
    }

    void DeckPlayer::updateTargetGain() noexcept
    {
        targetGain = (track != nullptr && (playing || previewing)) ? 1.0f : 0.0f;
    }

    void DeckPlayer::playPause() noexcept
    {
        setPlaying (! playing);
    }

    void DeckPlayer::setPlaying (bool shouldPlay) noexcept
    {
        if (track == nullptr)
            return;

        // PLAY pendant l'écoute du CUE : la lecture continue quand on lâche CUE.
        previewing = false;
        playing = shouldPlay && position < trackLength;
        updateTargetGain();
    }

    void DeckPlayer::cueDown() noexcept
    {
        if (track == nullptr)
            return;

        if (playing)
        {
            playing = false;
            jumpTo (cuePoint);
        }
        else
        {
            cuePoint = position;   // à l'arrêt : le point CUE se pose ici
            previewing = position < trackLength;
        }

        updateTargetGain();
    }

    void DeckPlayer::cueUp() noexcept
    {
        if (! previewing)
            return;

        previewing = false;
        updateTargetGain();
        jumpTo (cuePoint);
    }

    void DeckPlayer::seek (double positionInTrackSamples) noexcept
    {
        if (track == nullptr)
            return;

        jumpTo (juce::jlimit (0.0, trackLength, positionInTrackSamples));
    }

    void DeckPlayer::jumpTo (double newPosition) noexcept
    {
        // Si le son sort encore, l'ancienne position s'éteint pendant que la nouvelle monte.
        if (gain > 0.0f)
        {
            fadePosition = position;
            fadeGain = gain;
            gain = 0.0f;
        }

        position = newPosition;
    }

    void DeckPlayer::readFrame (double where, float& left, float& right) const noexcept
    {
        // Interpolation cubique (Catmull-Rom) entre 4 échantillons ; hors du morceau : silence.
        const auto length = (juce::int64) track->audio.getNumSamples();
        const auto base = (juce::int64) std::floor (where);
        const auto t = (float) (where - (double) base);

        const auto* l = track->audio.getReadPointer (0);
        const auto* r = track->audio.getReadPointer (1);

        float xl[4], xr[4];

        for (int k = 0; k < 4; ++k)
        {
            const auto index = base - 1 + k;
            const bool inside = index >= 0 && index < length;
            xl[k] = inside ? l[index] : 0.0f;
            xr[k] = inside ? r[index] : 0.0f;
        }

        auto cubic = [t] (const float* x)
        {
            const auto c1 = 0.5f * (x[2] - x[0]);
            const auto c2 = x[0] - 2.5f * x[1] + 2.0f * x[2] - 0.5f * x[3];
            const auto c3 = 0.5f * (x[3] - x[0]) + 1.5f * (x[1] - x[2]);
            return ((c3 * t + c2) * t + c1) * t + x[1];
        };

        left = cubic (xl);
        right = cubic (xr);
    }

    void DeckPlayer::render (float* left, float* right, int numSamples) noexcept
    {
        if (track == nullptr)
        {
            juce::FloatVectorOperations::clear (left, numSamples);
            juce::FloatVectorOperations::clear (right, numSamples);
            return;
        }

        const auto length = trackLength;

        for (int i = 0; i < numSamples; ++i)
        {
            float outLeft = 0.0f, outRight = 0.0f;

            // Tête principale : fondu vers le volume voulu, avance tant que le son sort.
            if (gain < targetGain)
                gain = juce::jmin (targetGain, gain + gainStep);
            else if (gain > targetGain)
                gain = juce::jmax (targetGain, gain - gainStep);

            if (gain > 0.0f)
            {
                float l, r;
                readFrame (position, l, r);
                outLeft += gain * l;
                outRight += gain * r;
                position += increment;

                if (position >= length)
                {
                    // Fin du morceau : arrêt au dernier échantillon.
                    position = length;
                    playing = previewing = false;
                    gain = targetGain = 0.0f;
                }
            }

            // Ancienne position d'un saut, qui s'éteint.
            if (fadeGain > 0.0f)
            {
                float l, r;
                readFrame (fadePosition, l, r);
                outLeft += fadeGain * l;
                outRight += fadeGain * r;
                fadePosition += increment;
                fadeGain = juce::jmax (0.0f, fadeGain - gainStep);
            }

            left[i] = outLeft;
            right[i] = outRight;
        }
    }
}
