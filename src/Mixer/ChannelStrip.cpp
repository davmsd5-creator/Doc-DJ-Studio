// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "Mixer/ChannelStrip.h"

#include <cmath>

namespace docdj
{
    namespace
    {
        constexpr int filterStep = 32;   // le filtre suit son bouton tous les 32 échantillons
    }

    void ChannelStrip::prepare (double sampleRate, int maximumBlockSize)
    {
        const juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) juce::jmax (1, maximumBlockSize), 2 };

        lowSplit.setType (juce::dsp::LinkwitzRileyFilterType::lowpass);
        lowSplit.setCutoffFrequency (lowMidCrossover);
        lowSplit.prepare (spec);

        highSplit.setType (juce::dsp::LinkwitzRileyFilterType::lowpass);
        highSplit.setCutoffFrequency (midHighCrossover);
        highSplit.prepare (spec);

        // Les graves passent aussi par le déphasage du 2e filtre : la somme des 3 bandes reste plate.
        lowAllPass.setType (juce::dsp::LinkwitzRileyFilterType::allpass);
        lowAllPass.setCutoffFrequency (midHighCrossover);
        lowAllPass.prepare (spec);

        lowPass.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
        lowPass.setResonance (0.8f);
        lowPass.prepare (spec);

        highPass.setType (juce::dsp::StateVariableTPTFilterType::highpass);
        highPass.setResonance (0.8f);
        highPass.prepare (spec);

        // Lissage du filtre : environ 30 ms pour parcourir 63 % du chemin.
        knobSmoothing = (float) std::exp (-filterStep / (0.03 * sampleRate));

        reset();
    }

    void ChannelStrip::reset() noexcept
    {
        lowSplit.reset();
        highSplit.reset();
        lowAllPass.reset();
        lowPass.reset();
        highPass.reset();
        updateFilter (filterKnob);
    }

    void ChannelStrip::updateFilter (float knob) noexcept
    {
        lowPass.setCutoffFrequency (knob < 0.0f ? mixing::lowPassCutoff (knob) : 20000.0f);
        highPass.setCutoffFrequency (knob > 0.0f ? mixing::highPassCutoff (knob) : 15.0f);
    }

    float ChannelStrip::process (float* left, float* right, int numSamples, const ChannelParameters& parameters) noexcept
    {
        if (numSamples <= 0)
            return 0.0f;

        // Gains visés pour ce bloc ; on y va en ligne droite, échantillon par échantillon.
        const auto targetTrim = std::pow (10.0f, juce::jlimit (-12.0f, 12.0f, parameters.trimDb.load()) / 20.0f);
        const auto targetLow  = mixing::eqGain (parameters.low.load());
        const auto targetMid  = mixing::eqGain (parameters.mid.load());
        const auto targetHigh = mixing::eqGain (parameters.high.load());
        const auto targetKnob = juce::jlimit (-1.0f, 1.0f, parameters.filter.load());

        const auto steps = (float) numSamples;
        const auto trimStep = (targetTrim - trimGain) / steps;
        const auto lowStep  = (targetLow - lowGain) / steps;
        const auto midStep  = (targetMid - midGain) / steps;
        const auto highStep = (targetHigh - highGain) / steps;

        float peak = 0.0f;
        float* channels[] = { left, right };

        for (int start = 0; start < numSamples; start += filterStep)
        {
            const auto end = juce::jmin (numSamples, start + filterStep);

            filterKnob = targetKnob + knobSmoothing * (filterKnob - targetKnob);
            updateFilter (filterKnob);
            const auto targetWet = mixing::filterWet (filterKnob);
            const auto wetStep = (targetWet - wet) / (float) (end - start);

            for (int i = start; i < end; ++i)
            {
                trimGain += trimStep;
                lowGain += lowStep;
                midGain += midStep;
                highGain += highStep;
                wet += wetStep;

                for (int channel = 0; channel < 2; ++channel)
                {
                    const auto input = channels[channel][i] * trimGain;

                    float lows, rest, mids, highs;
                    lowSplit.processSample (channel, input, lows, rest);
                    highSplit.processSample (channel, rest, mids, highs);
                    lows = lowAllPass.processSample (channel, lows);

                    const auto equalised = lows * lowGain + mids * midGain + highs * highGain;
                    const auto filtered = highPass.processSample (channel, lowPass.processSample (channel, equalised));
                    const auto output = equalised + wet * (filtered - equalised);

                    channels[channel][i] = output;
                    peak = juce::jmax (peak, std::abs (output));
                }
            }
        }

        // Valeurs exactes en fin de bloc (pas d'erreur d'arrondi qui s'accumule).
        trimGain = targetTrim;
        lowGain = targetLow;
        midGain = targetMid;
        highGain = targetHigh;

        lowSplit.snapToZero();
        highSplit.snapToZero();
        lowAllPass.snapToZero();
        lowPass.snapToZero();
        highPass.snapToZero();

        return peak;
    }
}
