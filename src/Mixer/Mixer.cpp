// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "Mixer/Mixer.h"

#include <cmath>

namespace docdj
{
    namespace
    {
        /** Ajoute source × gain (qui va de from à to en ligne droite) dans destination. */
        void addWithRamp (float* destination, const float* source, int numSamples, float from, float to) noexcept
        {
            if (juce::exactlyEqual (from, to))
            {
                if (! juce::exactlyEqual (to, 0.0f))
                    juce::FloatVectorOperations::addWithMultiply (destination, source, to, numSamples);

                return;
            }

            const auto step = (to - from) / (float) numSamples;
            auto gain = from;

            for (int i = 0; i < numSamples; ++i)
            {
                gain += step;
                destination[i] += source[i] * gain;
            }
        }

        float crossfaderGainFor (CrossfaderAssign assign, float leftGain, float rightGain) noexcept
        {
            switch (assign)
            {
                case CrossfaderAssign::left:  return leftGain;
                case CrossfaderAssign::right: return rightGain;
                case CrossfaderAssign::thru:  break;
            }

            return 1.0f;
        }
    }

    void Mixer::prepare (double sampleRate, int maximumBlockSize)
    {
        for (auto& strip : strips)
            strip.prepare (sampleRate, maximumBlockSize);

        cueBus.setSize (2, maximumBlockSize, false, true, false);
    }

    void Mixer::process (juce::AudioBuffer<float>& deckBuffers,
                         const std::array<bool, kMaxDecks>& active,
                         int numSamples,
                         float* masterLeft, float* masterRight,
                         float* headphoneLeft, float* headphoneRight,
                         const float* extraLeft, const float* extraRight) noexcept
    {
        jassert (numSamples <= cueBus.getNumSamples());

        juce::FloatVectorOperations::clear (masterLeft, numSamples);
        juce::FloatVectorOperations::clear (masterRight, numSamples);
        cueBus.clear (0, numSamples);

        float leftSide, rightSide;
        mixing::crossfaderGains (parameters.crossfader.load(),
                                 (CrossfaderCurve) parameters.crossfaderCurve.load(),
                                 leftSide, rightSide);

        for (size_t d = 0; d < strips.size(); ++d)
        {
            auto& channel = parameters.channels[d];
            const auto assign = (CrossfaderAssign) juce::jlimit (0, 2, channel.assign.load());
            const auto targetGain = active[d] ? mixing::faderGain (channel.fader.load())
                                                  * crossfaderGainFor (assign, leftSide, rightSide)
                                              : 0.0f;
            const auto targetCue = (active[d] && channel.cue.load()) ? 1.0f : 0.0f;

            if (! active[d])
            {
                // Deck sans morceau : rien à traiter, ses filtres repartiront de zéro.
                channelGains[d] = 0.0f;
                cueGains[d] = 0.0f;
                wasActive[d] = false;
                meters.channelPeak[d].store (0.0f, std::memory_order_relaxed);
                continue;
            }

            if (! wasActive[d])
            {
                strips[d].reset();
                wasActive[d] = true;
            }

            auto* left = deckBuffers.getWritePointer ((int) (2 * d));
            auto* right = deckBuffers.getWritePointer ((int) (2 * d + 1));

            const auto peak = strips[d].process (left, right, numSamples, channel);
            meters.channelPeak[d].store (peak, std::memory_order_relaxed);

            addWithRamp (masterLeft, left, numSamples, channelGains[d], targetGain);
            addWithRamp (masterRight, right, numSamples, channelGains[d], targetGain);
            channelGains[d] = targetGain;

            // Préécoute : la voie après EQ et filtre, avant son volume (comme sur une table DJ).
            addWithRamp (cueBus.getWritePointer (0), left, numSamples, cueGains[d], targetCue);
            addWithRamp (cueBus.getWritePointer (1), right, numSamples, cueGains[d], targetCue);
            cueGains[d] = targetCue;
        }

        // Sampler (étape 17 bis) : ajouté au Master, avant le volume Master et la protection.
        if (extraLeft != nullptr && extraRight != nullptr)
        {
            juce::FloatVectorOperations::add (masterLeft, extraLeft, numSamples);
            juce::FloatVectorOperations::add (masterRight, extraRight, numSamples);
        }

        // Volume Master, puis protection contre la saturation.
        const auto targetMaster = mixing::masterGain (parameters.master.load());
        const auto masterStep = (targetMaster - masterGainNow) / (float) numSamples;
        float peakLeft = 0.0f, peakRight = 0.0f;
        bool limited = false;

        for (int i = 0; i < numSamples; ++i)
        {
            masterGainNow += masterStep;
            const auto l = masterLeft[i] * masterGainNow;
            const auto r = masterRight[i] * masterGainNow;
            peakLeft = juce::jmax (peakLeft, std::abs (l));
            peakRight = juce::jmax (peakRight, std::abs (r));
            masterLeft[i] = mixing::softLimit (l);
            masterRight[i] = mixing::softLimit (r);
            limited = limited || ! juce::exactlyEqual (masterLeft[i], l) || ! juce::exactlyEqual (masterRight[i], r);
        }

        masterGainNow = targetMaster;
        meters.masterPeakLeft.store (peakLeft, std::memory_order_relaxed);
        meters.masterPeakRight.store (peakRight, std::memory_order_relaxed);
        meters.limiting.store (limited, std::memory_order_relaxed);

        if (headphoneLeft == nullptr || headphoneRight == nullptr)
            return;

        // Casque : mélange CUE ↔ Master (à puissance constante), puis volume casque.
        const auto mix = juce::jlimit (-1.0f, 1.0f, parameters.cueMix.load());
        const auto angle = (mix + 1.0f) * 0.25f * juce::MathConstants<float>::pi;
        const auto targetCueMix = std::cos (angle);
        const auto targetMasterMix = std::sin (angle);
        const auto targetPhones = mixing::faderGain (parameters.headphones.load());

        juce::FloatVectorOperations::clear (headphoneLeft, numSamples);
        juce::FloatVectorOperations::clear (headphoneRight, numSamples);
        addWithRamp (headphoneLeft, cueBus.getReadPointer (0), numSamples, cueMixCueGain * headphoneGain, targetCueMix * targetPhones);
        addWithRamp (headphoneRight, cueBus.getReadPointer (1), numSamples, cueMixCueGain * headphoneGain, targetCueMix * targetPhones);
        addWithRamp (headphoneLeft, masterLeft, numSamples, cueMixMasterGain * headphoneGain, targetMasterMix * targetPhones);
        addWithRamp (headphoneRight, masterRight, numSamples, cueMixMasterGain * headphoneGain, targetMasterMix * targetPhones);

        cueMixCueGain = targetCueMix;
        cueMixMasterGain = targetMasterMix;
        headphoneGain = targetPhones;

        for (int i = 0; i < numSamples; ++i)
        {
            headphoneLeft[i] = mixing::softLimit (headphoneLeft[i]);
            headphoneRight[i] = mixing::softLimit (headphoneRight[i]);
        }
    }
}
